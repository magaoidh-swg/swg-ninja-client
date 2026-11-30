// w17_05_flow_unit_test -- the links that connect the commerce screens to the player's actions (CommerceFlowBindings.cpp), with expectations derived by hand from the
// behaviour of the original client and the data tables of the game:
//   * the client command functions of the radial menu / chat commands: trade and tradeAccept (CuiSecureTradeManager::initiateTrade on the target),
//     auctionUse (CuiActionManager::performAction "terminalAuctionUse" / "vendorUse" with the object id as text, by game object type 0x4002 / 7 / the vendor condition bit);
//     they are registered by CommandCppFuncs::install
//   * the HUD action routes terminalAuctionUse / vendorUse (SwgCuiHudAction::performAction) in front of the HUD's router: CuiAuctionManager::handleStartAuction with
//     "WS_AuctionList" / handleStartVendor with "WS_Vendor"
//   * the CuiManagerManager update step (AuctionManagerClient::update: the one second clock of the listed auctions)
//   * the item type list request of the world entry (GroundScene)
// No assets, no GPU.
#include "TestHarness.h"

#include "../commerceManagers/TestHost.h"
#include "../swgCuiAuction/AuctionTestSupport.h"
#include "../swgCuiResource/ResourceTestSupport.h"
#include "Core3Commerce.h"

#include "AuctionManagerClient.h"
#include "Callback.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientSecureTradeManager.h"
#include "ClientTangibleObjectTemplate.h"
#include "ClientWorldExternals.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CommandTable.h"
#include "ContainedByProperty.h"
#include "CreatureBuildingInstall.h"
#include "CuiAuctionManager.h"
#include "CuiManagerManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "Game.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "ScreenHostsInternal.h"
#include "StubGraphicsApi.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiToolbarHost.h"
#include "TangibleObject.h"
#include "Transform.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    typedef AuctionManagerClient AMC;
    typedef ClientSecureTradeManager CSTM;

    // ---- the managers host: records the actions the commands perform ------------------------------------------------------------------------------------------------------
    class RecordingManagers : public CuiManagersHost
    {
    public:
        struct Action { std::string id; std::string params; };
        std::vector<Action> actions;
        virtual void performAction(const std::string &actionId, const Unicode::String &params)
        {
            Action a;
            a.id = actionId;
            a.params = Unicode::wideToNarrow(params);
            actions.push_back(a);
        }
        virtual ClientObject *findClientObject(const NetworkId &) { return nullptr; }
    };

    // ---- the secure trade host ---------------------------------------------------------------------------------------------------------------------------------------------
    struct TradeHost : public CSTM::Host
    {
        std::set<int64_t> creatures;
        struct Append { CSTM::TradeMessageId id; int64_t initiator; int64_t recipient; };
        std::vector<Append> appended;
        std::vector<std::string> systemMessages;

        CSTM::ObjectInfo getObjectInfo(const NetworkId &id) override
        {
            CSTM::ObjectInfo info;
            if (creatures.count(id.getValue()))
            {
                info.exists = true;
                info.isCreature = true;
                info.localizedName = Unicode::narrowToWide("Player");
            }
            return info;
        }
        void appendSecureTradeMessage(CSTM::TradeMessageId id, const NetworkId &initiator, const NetworkId &recipient) override
        {
            Append a = { id, initiator.getValue(), recipient.getValue() };
            appended.push_back(a);
        }
        void sendNetworkMessage(const GameNetworkMessage &, bool) override {}
        Unicode::String process(const StringId &id, const Unicode::String &, const Unicode::String &, const Unicode::String &) override
        {
            return Unicode::narrowToWide(id.getText());
        }
        void sendSystemMessage(const Unicode::String &text) override { systemMessages.push_back(Unicode::wideToNarrow(text)); }
    };

    // the entry of CommandCppFuncs::install with that command name
    const CommandCppFuncs::Entry *findEntry(const char *name)
    {
        for (int i = 0; i < CommandCppFuncs::entryCount(); ++i)
            if (std::strcmp(CommandCppFuncs::entries()[i].name, name) == 0)
                return &CommandCppFuncs::entries()[i];
        return nullptr;
    }

    // what the command queue does after the command was queued (ClientCommandQueue::executeClientCommands): the function of the command table entry
    void runCommand(const char *name, const NetworkId &actor, const NetworkId &target, const char *params = "")
    {
        const CommandCppFuncs::Entry *const entry = findEntry(name);
        CHECK(entry != nullptr);
        if (!entry)
            return;
        Command command;
        entry->function(command, actor, target, Unicode::narrowToWide(params));
    }

    TangibleObject *makeTangible(int64_t id, const char *templateName)
    {
        TangibleObject *const o = new TangibleObject(new ClientTangibleObjectTemplate(templateName));
        o->setNetworkId(NetworkId(id));
        return o;
    }

    ClientObject *makeClientObject(int64_t id)
    {
        ClientObject *const o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(id));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        return o;
    }

    // ---- the bazaar fixture of the route tests ------------------------------------------------------------------------------------------------------------------------
    struct MarketFixture
    {
        CommerceTest::TestHost host;
        MarketFixture()
        {
            AuctionTest::installLocalization();
            if (!DataTableManager::isInstalled())
                DataTableManager::install(false);        // CuiSoundManager::play (the box sound) loads datatables/player/sounds.iff
            CuiMediatorFactory::install();
            CuiMessageBox::install();
            AuctionTest::installMsgBoxPage();
            AMC::resetAllForTests();
            AMC::setHost(&host);
            host.sceneId = "tatooine";
            CuiAuctionManager::TestAccess::resetForTests();
            CuiAuctionManager::install();
        }
        ~MarketFixture()
        {
            CuiAuctionManager::remove();
            CuiAuctionManager::TestAccess::resetForTests();
            AMC::resetAllForTests();
            AMC::setHost(nullptr);
            CuiMessageBox::remove();
            CuiMediatorFactory::remove();
        }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    AuctionTest::installLocalization();
    ClientObjectExternals::resetHooks();
    ResTest::installIdHooks();
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();
    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object * { return NetworkIdManager::getObjectById(p->getContainedByNetworkId()); };
    CommandTable::clear();
    DataTableManager::install(false);

    // =====================================================================================================================================================================
    // 1. auctionUse: which action does a game object type ask for
    // =====================================================================================================================================================================
    std::printf("-- auctionUse: the action by the game object type (0x4002 bazaar terminal, 7 vendor, a tangible with the vendor condition)\n");
    CHECK_EQ(std::string(ScreenHostsInternal::getAuctionUseAction(0x4002, false, false)), std::string("terminalAuctionUse"));
    CHECK_EQ(std::string(ScreenHostsInternal::getAuctionUseAction(0x4002, true, true)), std::string("terminalAuctionUse"));    // the type decides first
    CHECK_EQ(std::string(ScreenHostsInternal::getAuctionUseAction(7, false, false)), std::string("vendorUse"));
    CHECK_EQ(std::string(ScreenHostsInternal::getAuctionUseAction(0x2000, true, true)), std::string("vendorUse"));              // a vendor droid
    CHECK(ScreenHostsInternal::getAuctionUseAction(0x2000, true, false) == nullptr);                                           // a plain tangible
    CHECK(ScreenHostsInternal::getAuctionUseAction(0x2000, false, true) == nullptr);                                           // the condition bit only counts on a tangible
    CHECK(ScreenHostsInternal::getAuctionUseAction(0, false, false) == nullptr);

    // =====================================================================================================================================================================
    // 2. the command functions are bound to the original's callers
    // =====================================================================================================================================================================
    std::printf("-- the command functions trade / tradeAccept / auctionUse (CommandCppFuncs)\n");
    CommandCppFuncs::install();
    CHECK(findEntry("trade") && findEntry("tradeAccept") && findEntry("auctionUse"));
    CHECK(findEntry("trade")->originalAddress == 0x00489540u && findEntry("tradeAccept")->originalAddress == 0x00489560u && findEntry("auctionUse")->originalAddress == 0x00489c30u);
    CHECK(CommandCppFuncs::getHandler(0x00489540) == nullptr);        // unbound before the install
    ScreenHostsInternal::installCommerceFlow();
    CHECK(ScreenHostsInternal::isCommerceFlowInstalled());
    CHECK(CommandCppFuncs::getHandler(0x00489540) != nullptr);
    CHECK(CommandCppFuncs::getHandler(0x00489560) != nullptr);
    CHECK(CommandCppFuncs::getHandler(0x00489c30) != nullptr);

    NetworkScene scene("w17_05");
    Object player;
    player.setNetworkId(NetworkId(0x10));
    scene.setPlayer(&player);
    Game::setScene(&scene);
    const int64_t kThem = 0x0000000100000020ll;
    {
        TradeHost trade;
        trade.creatures.insert(kThem);
        RecordingManagers managers;
        CuiManagersHost::setHost(&managers);

        // no host yet: the command only reports (ClientGameHosts::installSecureTradeManager has not run)
        runCommand("trade", NetworkId(0x10), NetworkId(kThem));
        CHECK(trade.appended.empty());

        CSTM::setHost(&trade);
        CSTM::install();
        CSTM::TestAccess::resetAllForTests();

        // /trade on a player: ClientSecureTradeManager::initiateTrade sends the request (CM_secureTrade 0x115 with TMI_RequestTrade and the target as recipient)
        runCommand("trade", NetworkId(0x10), NetworkId(kThem));
        CHECK_EQ(trade.appended.size(), static_cast<size_t>(1));
        if (trade.appended.size() == 1)
        {
            CHECK(trade.appended[0].id == CSTM::TMI_RequestTrade);
            CHECK_EQ(trade.appended[0].initiator, static_cast<int64_t>(0));
            CHECK_EQ(trade.appended[0].recipient, kThem);
        }
        // the partner asks first (the server's request message: onTradeRequested), /tradeAccept on the requester accepts it: TMI_AcceptTrade
        CSTM::TestAccess::resetAllForTests();
        trade.appended.clear();
        CSTM::onTradeRequested(NetworkId(kThem));
        CHECK(CSTM::getRequestInitiator().getNetworkId() == NetworkId(kThem));
        runCommand("tradeAccept", NetworkId(0x10), NetworkId(kThem));
        CHECK_EQ(trade.appended.size(), static_cast<size_t>(1));
        if (trade.appended.size() == 1)
            CHECK(trade.appended[0].id == CSTM::TMI_AcceptTrade);
        CHECK(!CSTM::TestAccess::playerIsInitiator());
        // Core3 never sends onTradeRequested (it sends a system message): the partner answers with its own /tradeAccept, which is a plain request to the requester
        CSTM::TestAccess::resetAllForTests();
        trade.appended.clear();
        runCommand("tradeAccept", NetworkId(0x10), NetworkId(kThem));
        CHECK_EQ(trade.appended.size(), static_cast<size_t>(1));
        if (trade.appended.size() == 1)
        {
            CHECK(trade.appended[0].id == CSTM::TMI_RequestTrade);
            CHECK_EQ(trade.appended[0].recipient, kThem);
        }
        CSTM::remove();
        CSTM::setHost(nullptr);

        // auctionUse: the target is looked up by id; objects that are no market do nothing
        TangibleObject *const droid = makeTangible(0x7001, "object/tangible/vendor/shared_droid.iff");
        TangibleObject *const crate = makeTangible(0x7002, "object/tangible/container/shared_crate.iff");
        ClientObject *const plain = makeClientObject(0x7003);
        droid->setCondition(0x2);                                                // the vendor bit
        managers.actions.clear();
        runCommand("auctionUse", NetworkId(0x10), NetworkId(0x7001));
        CHECK_EQ(managers.actions.size(), static_cast<size_t>(1));
        if (managers.actions.size() == 1)
        {
            CHECK_EQ(managers.actions[0].id, std::string("vendorUse"));
            CHECK_EQ(managers.actions[0].params, std::string("28673"));          // the network id as text (%I64i)
        }
        runCommand("auctionUse", NetworkId(0x10), NetworkId(0x7002));            // a tangible without the vendor bit
        runCommand("auctionUse", NetworkId(0x10), NetworkId(0x7003));            // a client object that is no tangible
        runCommand("auctionUse", NetworkId(0x10), NetworkId(0x7fff));            // no such object
        CHECK_EQ(managers.actions.size(), static_cast<size_t>(1));
        delete droid;
        delete crate;
        delete plain;
        CuiManagersHost::setHost(nullptr);
    }

    // removing the flow unbinds everything
    ScreenHostsInternal::removeCommerceFlow();
    CHECK(!ScreenHostsInternal::isCommerceFlowInstalled());
    CHECK(CommandCppFuncs::getHandler(0x00489540) == nullptr);
    CHECK(CommandCppFuncs::getHandler(0x00489c30) == nullptr);
    ScreenHostsInternal::installCommerceFlow();

    // =====================================================================================================================================================================
    // 3. the market's clock: CuiManagerManager update step
    // =====================================================================================================================================================================
    std::printf("-- the update step ticks the auctions' clock\n");
    {
        MarketFixture f;
        AMC::DataVector none;
        const float before = AMC::TestAccess::timeSinceDecrement();
        CuiManagerManager::update(0.25f);
        CHECK(AMC::TestAccess::timeSinceDecrement() > before);
        CuiManagerManager::update(0.5f);
        CHECK(AMC::TestAccess::timeSinceDecrement() > 0.7f && AMC::TestAccess::timeSinceDecrement() < 0.8f);
        CuiManagerManager::update(0.5f);                                    // one second is over: the clock wraps and the listed times count down
        CHECK(AMC::TestAccess::timeSinceDecrement() < 0.3f);
    }

    // =====================================================================================================================================================================
    // 4. the HUD routes terminalAuctionUse / vendorUse
    // =====================================================================================================================================================================
    std::printf("-- the HUD action routes start the bazaar / vendor handshake\n");
    {
        MarketFixture f;
        // the HUD's own router stays reachable behind the wrapper
        std::vector<std::string> hudRouted;
        SwgCuiToolbarHost::services().routeAction = [&hudRouted](const std::string &id, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *) -> bool
        {
            hudRouted.push_back(id);
            return id == "planetMap";
        };
        // the object the parameter names
        SwgCuiHudServices::services().findActionObject = [](const UIString &params, bool useLookAtTarget) -> NetworkId
        {
            std::string text;
            for (size_t i = 0; i < params.size(); ++i)
                text.push_back(static_cast<char>(params[i]));
            return (useLookAtTarget && !text.empty()) ? NetworkId(std::atoll(text.c_str())) : NetworkId::cms_invalid;
        };
        CHECK(!ScreenHostsInternal::isClientCommandExecutionBound());
        ScreenHostsInternal::installCommerceRoutes();
        CHECK(ScreenHostsInternal::isCommerceRoutesInstalled());
        // ClientWorld::update -> ClientWorldExternals executeClientCommands -> ClientCommandQueue::executeClientCommands (SetupClientGame bound an empty function)
        CHECK(ScreenHostsInternal::isClientCommandExecutionBound());
        CHECK(ClientWorldExternals::hooks().executeClientCommands != nullptr);
        ScreenHostsInternal::installCommerceRoutes();                        // idempotent: the router is wrapped once
        const SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
        CHECK(static_cast<bool>(services.routeAction));

        // other ids reach the HUD's router and keep its answer
        CHECK(services.routeAction("planetMap", Unicode::String(), nullptr, nullptr));
        CHECK(!services.routeAction("somethingElse", Unicode::String(), nullptr, nullptr));
        CHECK_EQ(hudRouted.size(), static_cast<size_t>(2));

        // terminalAuctionUse: the market is the object named by the parameter; the bazaar window is "WS_AuctionList"; IsVendorOwnerMessage goes out
        CHECK(services.routeAction("terminalAuctionUse", Unicode::narrowToWide("12345"), nullptr, nullptr));
        CHECK_EQ(hudRouted.size(), static_cast<size_t>(2));                  // not handed on
        CHECK(CuiAuctionManager::TestAccess::waitingAuctionId() == NetworkId(12345));
        CHECK_EQ(CuiAuctionManager::TestAccess::auctionMediatorName(), std::string("WS_AuctionList"));
        CHECK_EQ(f.host.sent.size(), static_cast<size_t>(1));
        if (f.host.sent.size() == 1)
        {
            Core3::Reader r(f.host.sent[0].bytes);
            CHECK_EQ(r.crc(), GameNetworkMessage::calculateType("IsVendorOwnerMessage"));
            CHECK_EQ(static_cast<int64_t>(r.parseLong()), static_cast<int64_t>(12345));
        }

        // vendorUse: "WS_Vendor"
        CHECK(services.routeAction("vendorUse", Unicode::narrowToWide("777"), nullptr, nullptr));
        CHECK(CuiAuctionManager::TestAccess::waitingVendorId() == NetworkId(777));
        CHECK_EQ(CuiAuctionManager::TestAccess::vendorMediatorName(), std::string("WS_Vendor"));
        CHECK_EQ(f.host.sent.size(), static_cast<size_t>(2));

        // no object: the route answers true and starts nothing
        CuiAuctionManager::TestAccess::resetForTests();
        f.host.sent.clear();
        CHECK(services.routeAction("terminalAuctionUse", Unicode::String(), nullptr, nullptr));
        CHECK(f.host.sent.empty());
        CHECK(CuiAuctionManager::TestAccess::waitingAuctionId() == NetworkId::cms_invalid);

        // removing the flow gives the HUD's router back
        ScreenHostsInternal::removeCommerceFlow();
        CHECK(!ScreenHostsInternal::isCommerceRoutesInstalled());
        CHECK(!ScreenHostsInternal::isClientCommandExecutionBound());
        CHECK(!SwgCuiToolbarHost::services().routeAction("terminalAuctionUse", Unicode::narrowToWide("5"), nullptr, nullptr));
        CHECK_EQ(hudRouted.back(), std::string("terminalAuctionUse"));
        ScreenHostsInternal::installCommerceFlow();
        SwgCuiToolbarHost::services().routeAction = nullptr;
        SwgCuiHudServices::services().findActionObject = nullptr;
    }

    // =====================================================================================================================================================================
    // 5. the world entry asks for the item type list
    // =====================================================================================================================================================================
    std::printf("-- the world entry sends CommoditiesItemTypeListRequest\n");
    {
        MarketFixture f;
        f.host.sent.clear();
        ScreenHostsInternal::onCommerceWorldEntry();
        CHECK_EQ(f.host.sent.size(), static_cast<size_t>(1));
        if (f.host.sent.size() == 1)
        {
            Core3::Reader r(f.host.sent[0].bytes);
            CHECK_EQ(r.crc(), GameNetworkMessage::calculateType("CommoditiesItemTypeListRequest"));
            CHECK(r.parseAscii().empty());                                   // the version the client holds
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
        }
        // a frame outside a ground scene (the login screens, this NetworkScene) asks nothing
        f.host.sent.clear();
        ScreenHostsInternal::updateCommerceFlow(0.1f);
        CHECK(f.host.sent.empty());

        // the poll asks once per GroundScene (the original's +0xa4 flag is a member of each scene): the first login, then every later scene, also when the scene is
        // replaced without a frame without a scene (planet travel)
        int groundA = 0, groundB = 0;
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(nullptr, false));          // no ground scene
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundA, true));          // loading
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundA, true));
        CHECK(ScreenHostsInternal::stepCommerceWorldEntry(&groundA, false));          // ready: ask
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundA, false));         // once
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundA, false));
        CHECK(ScreenHostsInternal::stepCommerceWorldEntry(&groundB, false));          // another scene that loaded between two polls: a new world entry
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundB, false));
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(&groundB, true));          // a scene loading again (the same address reused by a new scene)
        CHECK(ScreenHostsInternal::stepCommerceWorldEntry(&groundB, false));
        CHECK(!ScreenHostsInternal::stepCommerceWorldEntry(nullptr, false));          // back to the login screens
        CHECK(ScreenHostsInternal::stepCommerceWorldEntry(&groundB, false));
    }

    ScreenHostsInternal::removeCommerceFlow();
    Game::setScene(nullptr);
    std::printf("w17_05_flow_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
