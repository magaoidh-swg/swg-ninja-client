// SwgCuiShipManagementSetup.cpp -- see SwgCuiShipManagementSetup.h.
#include "SwgCuiShipManagementSetup.h"

#include "ClientObject.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "NetworkIdManager.h"
#include "SwgCuiCommandParserDefault.h"
#include "SwgCuiCommandParserShip.h"
#include "SwgCuiShipChoose.h"
#include "SwgCuiShipComponentDetail.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipStrings.h"
#include "SwgCuiShipView.h"
#include "SwgCuiToolbarHost.h"
#include "SwgCuiWeaponGroupAssignment.h"
#include "UnicodeUtils.h"

#include <functional>
#include <string>
#include <vector>

namespace
{
    bool s_hooksInstalled = false;

    ShipObject *shipOfId(const NetworkId &id)
    {
        Object *const object = NetworkIdManager::getObjectById(id);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;              // vtable +0x44
        return clientObject ? clientObject->asShipObject() : nullptr;                               // vtable +0x78
    }

    template <typename T> void add(const char *name, const char *path)
    {
        if (!CuiMediatorFactory::findConstructor(name))
            CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, true));
    }
}

const char *const SwgCuiShipManagementSetup::MediatorNames::ShipView = "WS_ShipView";
const char *const SwgCuiShipManagementSetup::MediatorNames::ShipChoose = "WS_ShipChoose";
const char *const SwgCuiShipManagementSetup::MediatorNames::ShipComponentManagement = "WS_ShipComponentManagement";
const char *const SwgCuiShipManagementSetup::MediatorNames::ShipComponentDetail = "WS_ShipComponentDetail";
const char *const SwgCuiShipManagementSetup::MediatorNames::WeaponGroupAssignment = "WS_WeaponGroupAssignment";

void SwgCuiShipManagementSetup::installMediators()
{
    add<SwgCuiShipComponentDetail>(MediatorNames::ShipComponentDetail, SwgCuiShipComponentDetail::PagePath);
    add<SwgCuiWeaponGroupAssignment>(MediatorNames::WeaponGroupAssignment, SwgCuiWeaponGroupAssignment::PagePath);
    add<SwgCuiShipComponentManagement>(MediatorNames::ShipComponentManagement, SwgCuiShipComponentManagement::PagePath);
    add<SwgCuiShipChoose>(MediatorNames::ShipChoose, SwgCuiShipChoose::PagePath);
    add<SwgCuiShipView>(MediatorNames::ShipView, SwgCuiShipView::PagePath);
    installHooks();
}

void SwgCuiShipManagementSetup::installHooks()
{
    if (s_hooksInstalled)
        return;
    s_hooksInstalled = true;

    // the windows the ground HUD window manager activated: SwgCuiHudWindowManagerGround::spawnShipChoose -> SwgCuiShipChoose::setTerminal
    // spawnShipView -> SwgCuiShipView::setShip (the ship of the id) + setTerminal
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    const std::function<void(const char *, CuiMediator *, const NetworkId &, const NetworkId &)> previousWindowAction = services.windowAction;
    services.windowAction = [previousWindowAction](const char *what, CuiMediator *mediator, const NetworkId &a, const NetworkId &b)
    {
        const std::string action(what ? what : "");
        if (action == "shipChoose")
        {
            if (SwgCuiShipChoose *const window = dynamic_cast<SwgCuiShipChoose *>(mediator))
                window->setTerminal(a);
            return;
        }
        if (action == "shipView")
        {
            if (SwgCuiShipView *const window = dynamic_cast<SwgCuiShipView *>(mediator))
            {
                if (ShipObject *const ship = shipOfId(a))
                {
                    window->setShip(ship);
                    window->setTerminal(b);
                }
            }
            return;
        }
        if (previousWindowAction)
            previousWindowAction(what, mediator, a, b);
    };

    // SwgCuiHudAction::performAction, the "manageShipComponents" branch: the parameters are "<ship id> [<terminal id>]"
    const std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> previousRoute = services.routeAction;
    services.routeAction = [previousRoute](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager)
    {
        if (id == "manageShipComponents")
        {
            Unicode::UnicodeStringVector tokens;
            Unicode::tokenize(params, tokens);
            if (!tokens.empty())
            {
                const NetworkId shipId(Unicode::wideToNarrow(tokens[0]));
                const NetworkId terminalId(tokens.size() > 1 ? Unicode::wideToNarrow(tokens[1]) : std::string());
                spawnShipComponentManagement(shipId, terminalId);
            }
            return true;
        }
        return previousRoute ? previousRoute(id, params, hud, windowManager) : false;
    };

    // the "Ship" parser (called by the constructor of the default command parser) with its "WeaponGroup" sub parser
    SwgCuiCommandParserDefault::Host &parserHost = SwgCuiCommandParserDefault::host();
    const std::function<std::vector<CommandParser *>()> previousParsers = parserHost.createSubParsers;
    parserHost.createSubParsers = [previousParsers]()
    {
        std::vector<CommandParser *> parsers = previousParsers ? previousParsers() : std::vector<CommandParser *>();
        parsers.push_back(new SwgCuiCommandParserShip);
        return parsers;
    };
}

void SwgCuiShipManagementSetup::resetHooksForTests() { s_hooksInstalled = false; }

bool SwgCuiShipManagementSetup::spawnShipComponentManagement(const NetworkId &shipId, const NetworkId &terminalId)
{
    ShipObject *const ship = shipOfId(shipId);
    if (!ship)
        return false;
    CuiMediator *const mediator = CuiMediatorFactory::activateInWorkspace(MediatorNames::ShipComponentManagement, false, true);
    SwgCuiShipComponentManagement *const window = dynamic_cast<SwgCuiShipComponentManagement *>(mediator);
    if (!window)
        return false;

    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    const SwgCuiShipComponentManagement::SetShipResult result = window->setShip(ship);
    if (result == SwgCuiShipComponentManagement::SSR_newbieShip)
        host.createInfoBox(SwgCuiShipStrings::ShipComponents::err_cannot_open_newbie_ship().localize());
    else if (result == SwgCuiShipComponentManagement::SSR_nonCombatShip)
        host.createInfoBox(SwgCuiShipStrings::ShipComponents::err_cannot_open_noncombat_ship().localize());
    if (!host.isAdmin() && result == SwgCuiShipComponentManagement::SSR_notCertifiedForShip)
        host.createInfoBox(SwgCuiShipStrings::ShipComponents::err_cannot_open_ship_not_certified().localize());

    window->setTerminal(terminalId);
    return true;
}

// spawnShipComponentDetail: final -- one body, SwgCuiHudWindowManagerSpace::spawnShipComponentDetail (called by the "shipComponentDetail" action of
// SwgCuiHudActionSpace); the production space HUD host hands the ship to SwgCuiShipComponentDetail::setShip (SpaceHudBindings)
