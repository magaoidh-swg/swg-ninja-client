// CommerceFlowBindings.cpp -- the links that connect the commerce screens (secure trade, bazaar, vendors) and their managers to the player's actions: what starts
// them, what ticks the market's clock and what asks the server for the item type list at world entry.  This file
// binds, to the original's callers:
//
//   * the client command functions of the radial menu / chat commands (the datatable datatables/player/radial_menu.iff names them: TRADE_START "trade", TRADE_ACCEPT "tradeAccept",
//     TERMINAL_AUCTION_USE "auctionUse"; CommandCppFuncs::install registers the functions as forwarders)
//       trade  CuiSecureTradeManager::initiateTrade(target, NetworkId::cms_invalid)
//       tradeAccept  the same call (the accept of a pending request is decided by ClientSecureTradeManager::initiateTrade: the target is the requester)
//       auctionUse  the target object by its game object type: 0x4002 (the bazaar terminal) -> CuiActionManager::performAction("terminalAuctionUse", <id>)
//                             7 (a vendor) or a tangible with the condition bit 1 (+0x38c, a vendor droid) -> performAction("vendorUse", <id>); any other object does nothing.
//                             The action ids are the static strings, the parameter is the network id as text ("%I64i") widened.
//   * the two HUD action routes of SwgCuiHudAction::performAction: the object named by the parameter (else the look-at
//     target) is handed to CuiAuctionManager::handleStartAuction with the mediator "WS_AuctionList" or CuiAuctionManager::handleStartVendor
//     with "WS_Vendor".  Both routes answer true.  The HUD's own router (GroundHudRoutes.cpp, swgUserInterface/core) cannot link this package, so the
//     routes wrap SwgCuiToolbarHost::Services::routeAction after the HUD has bound it (ClientScreenHosts::installAfterGame).
//   * the CuiManagerManager update step = AuctionManagerClient::update(elapsed): the one second tick that counts the remaining time of the listed auctions down.
//   * GroundScene's world entry (the branch that sends CmdSceneReady and sets +0xa4 ends with it): AuctionManagerClient::requestItemTypeList.  The captured sessions
//     of the original client show the CommoditiesItemTypeListRequest right after the scene is ready.
#include "ScreenHostsInternal.h"

#include "AuctionManagerClient.h"
#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "ClientCommandQueue.h"
#include "ClientWorldExternals.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CuiAuctionManager.h"
#include "CuiManagerManager.h"
#include "CuiManagersHost.h"
#include "CuiSecureTradeManager.h"
#include "Game.h"
#include "GameObjectTypes.h"
#include "GroundScene.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiToolbarHost.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <functional>
#include <set>
#include <string>

namespace
{
    void unimplementedOnce(const char *what)
    {
        static std::set<std::string> reported;
        if (reported.insert(what).second)
            std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }

    const char *const cs_terminalAuctionUse = "terminalAuctionUse";
    const char *const cs_vendorUse = "vendorUse";
    const char *const cs_auctionListMediator = "WS_AuctionList";
    const char *const cs_vendorMediator = "WS_Vendor";

    const unsigned int kVendorCondition = 0x2;                        // bit 1 of the tangible condition (+0x38c): the radial menu's C_VENDOR

    // the same body (the compiler folded nothing: two functions that call CuiSecureTradeManager::initiateTrade with the target and the invalid network id)
    void tradeCommand(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        if (!ClientSecureTradeManager::getHost())
        {
            unimplementedOnce("the trade commands: ClientSecureTradeManager has no host (ClientGameHosts::installSecureTradeManager has not run)");
            return;
        }
        CuiSecureTradeManager::initiateTrade(target, NetworkId::cms_invalid);
    }

    void auctionUseCommand(const Command &, const NetworkId &, const NetworkId &target, const Unicode::String &)
    {
        ClientObject *const object = dynamic_cast<ClientObject *>(NetworkIdManager::getObjectById(target));
        if (!object)
            return;
        const TangibleObject *const tangible = dynamic_cast<const TangibleObject *>(object);
        const char *const action = ScreenHostsInternal::getAuctionUseAction(object->getGameObjectType(), tangible != nullptr,
                                                                            tangible && tangible->hasCondition(kVendorCondition));
        if (!action)
            return;
        // the network id as text ("%I64i"), narrow to wide, then CuiActionManager::performAction
        CuiManagersHost::get().performAction(action, Unicode::narrowToWide(object->getNetworkId().getValueString()));
    }

    bool s_commandsBound = false;
    bool s_stepBound = false;

    // ---- the HUD routes ---------------------------------------------------------------------------------------------------------------------------
    // the object the parameter names, else the look-at target
    NetworkId findActionObject(const Unicode::String &params)
    {
        const SwgCuiHudServices::Services &services = SwgCuiHudServices::services();
        if (!services.findActionObject)
        {
            unimplementedOnce("the terminalAuctionUse / vendorUse routes: SwgCuiHudServices::findActionObject is not installed");
            return NetworkId::cms_invalid;
        }
        return services.findActionObject(UIString(params.begin(), params.end()), true);
    }

    bool routeCommerceActionImpl(const std::string &id, const Unicode::String &params)
    {
        if (id == cs_terminalAuctionUse)
        {
            const NetworkId market = findActionObject(params);
            if (market != NetworkId::cms_invalid)
                CuiAuctionManager::handleStartAuction(market, cs_auctionListMediator);
            return true;
        }
        if (id == cs_vendorUse)
        {
            const NetworkId vendor = findActionObject(params);
            if (vendor != NetworkId::cms_invalid)
                CuiAuctionManager::handleStartVendor(vendor, cs_vendorMediator);
            return true;
        }
        return false;
    }

    typedef std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> RouteFunction;
    RouteFunction s_previousRoute;
    bool s_routesWrapped = false;

    // ---- the client commands ----------------------------------------------------------------------------------------------------------------------
    // ClientWorld::update starts with ClientCommandQueue::executeClientCommands: the commands with a C++ function (Command::m_cppHook, CommandCppFuncs) are queued
    // client side by ClientCommandQueue::enqueueCommand and run here.  Without this binding no radial menu / chat command with a
    // client function runs (trade, tradeAccept, auctionUse, examine, pickup, sit ...)
    void executeClientCommandsHook() { ClientCommandQueue::executeClientCommands(); }
    void (*s_previousExecute)() = nullptr;
    bool s_executeBound = false;

    // ---- the world entry --------------------------------------------------------------------------------------------------------------------------
    // The original's "ready sent" flag is a member of the scene (+0xa4, false in every new GroundScene), so each world entry asks once: the first login and every
    // later scene (planet travel replaces the GroundScene without a frame without a scene).  The poll keeps the scene it asked for and forgets it whenever it sees
    // no ground scene, another scene or a scene that is loading.
    bool s_itemTypeListRequested = false;
    const void *s_itemTypeListScene = nullptr;
}

void ScreenHostsInternal::installCommerceFlow()
{
    if (!s_commandsBound)
    {
        s_commandsBound = true;
        CommandCppFuncs::setHandler(0x00489540, &tradeCommand);
        CommandCppFuncs::setHandler(0x00489560, &tradeCommand);
        CommandCppFuncs::setHandler(0x00489c30, &auctionUseCommand);
    }
    if (!s_stepBound)
        s_stepBound = CuiManagerManager::setHandler(CuiManagerManager::Update, 0x004d3150,
                                                    [](const CuiManagerManager::StepArgs &args) { AuctionManagerClient::update(args.elapsedTime); });
    s_itemTypeListRequested = false;
    s_itemTypeListScene = nullptr;
}

void ScreenHostsInternal::removeCommerceFlow()
{
    if (s_commandsBound)
    {
        s_commandsBound = false;
        CommandCppFuncs::setHandler(0x00489540, nullptr);
        CommandCppFuncs::setHandler(0x00489560, nullptr);
        CommandCppFuncs::setHandler(0x00489c30, nullptr);
    }
    if (s_stepBound)
    {
        CuiManagerManager::setHandler(CuiManagerManager::Update, 0x004d3150, CuiManagerManager::Handler());
        s_stepBound = false;
    }
    if (s_routesWrapped)
    {
        SwgCuiToolbarHost::services().routeAction = s_previousRoute;
        s_previousRoute = RouteFunction();
        s_routesWrapped = false;
    }
    if (s_executeBound)
    {
        if (ClientWorldExternals::hooks().executeClientCommands == &executeClientCommandsHook)
            ClientWorldExternals::hooks().executeClientCommands = s_previousExecute;
        s_previousExecute = nullptr;
        s_executeBound = false;
    }
}

bool ScreenHostsInternal::isClientCommandExecutionBound() { return s_executeBound && ClientWorldExternals::hooks().executeClientCommands == &executeClientCommandsHook; }

bool ScreenHostsInternal::isCommerceFlowInstalled() { return s_commandsBound && s_stepBound; }

// the game object type 0x4002 (the bazaar terminal) is "terminalAuctionUse"; 7 (a vendor) and a tangible with the vendor condition bit (a vendor droid) are
// "vendorUse"; anything else is not a market
const char *ScreenHostsInternal::getAuctionUseAction(int gameObjectType, bool isTangible, bool vendorCondition)
{
    if (gameObjectType == GameObjectTypes::GOT_terminal_bazaar)
        return cs_terminalAuctionUse;
    if (gameObjectType == 7)
        return cs_vendorUse;
    if (isTangible && vendorCondition)
        return cs_vendorUse;
    return nullptr;
}

void ScreenHostsInternal::installCommerceRoutes()
{
    if (!s_executeBound)
    {
        ClientWorldExternals::Hooks &world = ClientWorldExternals::hooks();
        s_previousExecute = world.executeClientCommands;
        world.executeClientCommands = &executeClientCommandsHook;
        s_executeBound = true;
    }
    if (s_routesWrapped)
        return;
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    s_previousRoute = services.routeAction;
    s_routesWrapped = true;
    services.routeAction = [](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager) -> bool
    {
        if (routeCommerceActionImpl(id, params))
            return true;
        return s_previousRoute ? s_previousRoute(id, params, hud, windowManager) : false;
    };
}

bool ScreenHostsInternal::isCommerceRoutesInstalled() { return s_routesWrapped; }

bool ScreenHostsInternal::routeCommerceAction(const std::string &id, const Unicode::String &params) { return routeCommerceActionImpl(id, params); }

// GroundScene::processEvent, the branch of the first frame the scene is no longer loading (after CmdSceneReady and +0xa4 = 1): AuctionManagerClient::requestItemTypeList
// A run without a market host has nobody to ask.
void ScreenHostsInternal::onCommerceWorldEntry()
{
    if (AuctionManagerClient::getHost())
        AuctionManagerClient::requestItemTypeList();
}

// true on the first poll that sees `groundScene` (a GroundScene, else null) no longer loading: the frame the original's +0xa4 flag of that scene goes from 0 to 1
bool ScreenHostsInternal::stepCommerceWorldEntry(const void *groundScene, bool sceneLoading)
{
    if (!groundScene || sceneLoading || groundScene != s_itemTypeListScene)
    {
        s_itemTypeListRequested = false;                       // the next ready ground scene is a new world entry
        s_itemTypeListScene = groundScene;
    }
    if (!groundScene || sceneLoading || s_itemTypeListRequested)
        return false;
    s_itemTypeListRequested = true;
    return true;
}

void ScreenHostsInternal::updateCommerceFlow(float)
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (stepCommerceWorldEntry(scene, scene && scene->isLoading()))
        onCommerceWorldEntry();
}
