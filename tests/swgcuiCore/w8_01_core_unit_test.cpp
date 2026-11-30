// w8_01_core_unit_test -- behaviour of the swgClientUserInterface game flow layer: the mediator factory setup table and
// install, the HUD factory, the game menu, CuiMessageQueueManager, SwgCuiManager (scene changed / connection closed / loading page / HUD creation) and the loading page picker.
// Every expected value is derived by hand.
#include "TestHarness.h"
#include "CuiCoreTestSupport.h"
#include "Object.h"
#include "PerThreadData.h"

#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiLoadingManager.h"
#include "CuiLoadingPicker.h"
#include "CuiManager.h"
#include "CuiManagerManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageQueueManager.h"
#include "DataTableManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "IffSource.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "Message.h"
#include "NetworkId.h"
#include "Random.h"
#include "Tag.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiGameMenu.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiManager.h"
#include "SwgCuiMediatorFactorySetup.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIRenderState.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

using namespace CuiTest;

namespace
{
    TestButton *btn(UIButton *b) { return static_cast<TestButton *>(static_cast<UIBaseObject *>(b)); }     // the stand-in button the test loader built

    LayeredProvider g_prov;                       // the in-memory data tables (DataTableManager is installed once, by main)

    std::vector<std::string> g_events;
    void ev(const std::string &s) { g_events.push_back(s); }
    std::string events()
    {
        std::string s;
        for (size_t i = 0; i < g_events.size(); ++i)
            s += (i ? "|" : "") + g_events[i];
        return s;
    }
    void expectEvents(const std::string &expected, int line)
    {
        ++TestHarness::checks();
        if (events() != expected)
        {
            ++TestHarness::failures();
            std::printf("FAIL %s:%d  events differ\n    expected: %s\n    actual:   %s\n", __FILE__, line, expected.c_str(), events().c_str());
        }
    }
#define EXPECT_EVENTS(expected) expectEvents(std::string(expected), __LINE__)

    bool has(const std::string &e)
    {
        for (size_t i = 0; i < g_events.size(); ++i)
            if (g_events[i] == e)
                return true;
        return false;
    }
    int indexOf(const std::string &e)
    {
        for (size_t i = 0; i < g_events.size(); ++i)
            if (g_events[i] == e)
                return static_cast<int>(i);
        return -1;
    }

    // a mediator named after its page that records its activation
    class RecMediator : public TestMediator
    {
    public:
        explicit RecMediator(UIPage &page) : TestMediator(page.GetName().c_str(), page) {}
        virtual ~RecMediator() {}
    protected:
        virtual void performActivate() { ev("activate:" + getPage().GetName()); }
        virtual void performDeactivate() { ev("deactivate:" + getPage().GetName()); }
    };

    typedef CuiMediatorFactory::Constructor<RecMediator> RecConstructor;
    void addRec(const char *name, bool duplicateOnly = false)
    {
        CuiMediatorFactory::addConstructor(name, new RecConstructor(std::string("/") + name, duplicateOnly));
    }

    void resetAll()
    {
        g_events.clear();
        SwgCuiCoreHost::reset();
        SwgCuiLoginHost::reset();
        SwgCuiManager::resetStateForTesting();
        SwgCuiManager::setFadeWaitSeconds(0.0f);
        CuiLoadingPicker::resetForTesting();
        CuiLoadingStages::setLoadingGroundShowing(false);
        CuiLoadingStages::setGenericLoadingData(false);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testRegistrationTable()
    {
        std::printf("-- SwgCuiMediatorFactorySetup: the table of\n");
        using namespace SwgCuiMediatorFactorySetup;
        CHECK_EQ(static_cast<int>(getRegistrationCount()), 94);
        std::set<std::string> names;
        for (size_t i = 0; i < getRegistrationCount(); ++i)
        {
            const Registration &r = getRegistration(i);
            CHECK(r.name && r.path && r.mediatorClass && r.constructorVtable >= 0x15ee000 && r.constructorVtable < 0x15ef000);
            CHECK(names.insert(r.name).second);                                      // every name once
        }
        CHECK_STR(getRegistration(0).name, "Backdrop");                              // the first and the last call of the original
        CHECK_STR(getRegistration(93).name, "WS_IMEIndicatorSpace");
        // a few rows read from the strings of the original (page paths ..., names 0x18b9d..)
        const Registration *menu = findRegistration("GameMenu");
        CHECK(menu && std::strcmp(menu->path, "/GameMenu") == 0 && !menu->duplicateOnly && std::strcmp(menu->mediatorClass, "SwgCuiGameMenu") == 0 && menu->constructorVtable == 0x15ee940u);
        const Registration *hud = findRegistration("HudGround");
        CHECK(hud && std::strcmp(hud->path, "/GroundHUD") == 0 && !hud->duplicateOnly && hud->constructorVtable == 0x15ee924u);
        const Registration *space = findRegistration("HudSpace");
        CHECK(space && std::strcmp(space->path, "/HudSpace") == 0 && !space->duplicateOnly);
        const Registration *ime = findRegistration("WS_IMEIndicatorSpace");
        CHECK(ime && std::strcmp(ime->path, "/pda.imeSpace") == 0 && ime->duplicateOnly);
        const Registration *unused = findRegistration("ColorPicker");
        CHECK(unused && std::strcmp(unused->path, "DO NOT USE") == 0 && !unused->duplicateOnly);
        const Registration *vendor = findRegistration("WS_Vendor");
        CHECK(vendor && std::strcmp(vendor->path, "/Auction.AuctionList") == 0 && vendor->duplicateOnly);   // the vendor window shares the auction list page
        CHECK(findRegistration("Nothing") == nullptr);
        // the workspace windows (duplicateOnly) are the "WS_" names (plus none of the others)
        int duplicates = 0;
        for (size_t i = 0; i < getRegistrationCount(); ++i)
        {
            const Registration &r = getRegistration(i);
            const bool ws = std::strncmp(r.name, "WS_", 3) == 0;
            const bool exception = std::strcmp(r.name, "PopupHelp") == 0 || std::strcmp(r.name, "InputBox") == 0 || std::strcmp(r.name, "SetName") == 0 ||
                                   std::strcmp(r.name, "Notepad") == 0;
            CHECK_EQ(r.duplicateOnly, ws || exception);
            duplicates += r.duplicateOnly ? 1 : 0;
        }
        CHECK_EQ(duplicates, 59);
    }

    void testFactorySetupInstall()
    {
        std::printf("-- SwgCuiMediatorFactorySetup::install against the libraries of the client\n");
        using namespace SwgCuiMediatorFactorySetup;
        resetAll();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'/>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        CHECK(!isInstalled());
        install();
        CHECK(isInstalled());

        // every registration that exists in the factory has the path, flag and screen class of the table
        int bound = 0;
        for (size_t i = 0; i < getRegistrationCount(); ++i)
        {
            const Registration &r = getRegistration(i);
            CuiMediatorFactory::ConstructorBase *const c = CuiMediatorFactory::findConstructor(r.name);
            if (!c)
                continue;
            ++bound;
            CHECK_STR(c->getPath().c_str(), r.path);
            CHECK_EQ(c->isDuplicateOnly(), r.duplicateOnly);
            const std::string typeName = c->getTypeId().name();                      // "class SwgCuiGameMenu"
            CHECK(typeName.find(std::string(r.mediatorClass)) != std::string::npos);
            if (typeName.find(std::string(r.mediatorClass)) == std::string::npos)
                std::printf("   %s: type %s, table class %s\n", r.name, typeName.c_str(), r.mediatorClass);
        }
        // the screens that are registered: 7 login, 9 dialogs, 3 character, WS_NetStatus, 5 datapad, WS_Examine, Inventory, 2 mission, 2 social, GameMenu, HudGround,
        // 2 trade (WS_Trade, ResourceSplitter), 2 crafting (WS_CraftAssembly, WS_CraftDraft), 4 crafting result, WS_Opt
        // and PopupHelp + WS_TicketPurchase, + 4 creation (WS_BiographyEdit, AvatarLocation2, AvatarSetupProf, AvatarSummary), + WS_AuctionList
        // WS_CommandBrowser + WS_ControlsMenu, + WS_ImageDesignerDesigner + WS_ImageDesignerRecipient, + AvatarCreation, AvatarCustomize
        // WS_AuctionBid, WS_AuctionBuy, WS_AuctionDetails, WS_AuctionSell, WS_Vendor, WS_VendorSetPrice and StructurePlacement
        // WS_Holocron + WS_TicketListAddComment + WS_HarassmentReport, + WS_ChatRooms
        // WS_ResourceExtraction, WS_ResourceExtraction_Hopper, WS_ResourceExtraction_Quantity, WS_ResourceExtraction_SetResource
        // News, WS_IMEIndicator, + LoadingSpace, + Credits and WS_StatMigration, + WS_DroidCommand, + WS_ShipComponentDetail, WS_WeaponGroupAssignment, WS_ShipComponentManagement, WS_ShipChoose, WS_ShipView
        // HudSpace, WS_ShipSelfInfo, WS_ShipTargetInfo
        // WS_HyperspaceMap and WS_SpaceZoneMap
        // WS_SpaceConversation, WS_SpaceAssignPlayerFormation, WS_SpaceGroupLaunch
        // WS_IMEIndicatorSpace
        CHECK_EQ(bound, 90);
        const std::vector<std::string> pending = getPendingNames();
        CHECK_EQ(static_cast<int>(pending.size()), 94 - 90);
        bool avatarCreationPending = false;
        for (size_t i = 0; i < pending.size(); ++i)
            avatarCreationPending = avatarCreationPending || pending[i] == "BugSubmission";
        CHECK(avatarCreationPending);
        CHECK(CuiMediatorFactory::findConstructor("Backdrop") != nullptr && CuiMediatorFactory::findConstructor("WS_Trade") != nullptr && CuiMediatorFactory::findConstructor("WS_Opt") != nullptr);

        // install again: the factory keeps the first constructor of every name
        CuiMediatorFactory::ConstructorBase *const before = CuiMediatorFactory::findConstructor("GameMenu");
        install();
        CHECK(CuiMediatorFactory::findConstructor("GameMenu") == before);

        // a package registrar adds its own constructors: "BugSubmission" stops being pending (News and WS_IMEIndicator have been registered)
        addPackageRegistrar([]() { CuiMediatorFactory::addConstructor("BugSubmission", new RecConstructor("/Debug.Bug", false)); });
        install();
        CHECK(CuiMediatorFactory::findConstructor("BugSubmission") != nullptr);
        CHECK_EQ(static_cast<int>(getPendingNames().size()), 94 - 91);
        clearPackageRegistrars();
        remove();
        CHECK(!isInstalled());
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testHudFactory()
    {
        std::printf("-- SwgCuiHudFactory\n");
        resetAll();
        CHECK_STR(SwgCuiHudFactory::getHudName(0), "HudGround");
        CHECK_STR(SwgCuiHudFactory::getHudName(1), "HudSpace");
        CHECK(SwgCuiHudFactory::getHudName(2) == nullptr && SwgCuiHudFactory::getHudName(3) == nullptr && SwgCuiHudFactory::getHudName(-1) == nullptr);
        CHECK_STR(SwgCuiHudFactory::getPageName(0), "GroundHUD");
        CHECK_STR(SwgCuiHudFactory::getTemplatePageName(0), "templateGroundHUD");
        CHECK_STR(SwgCuiHudFactory::getPageName(1), "HudSpace");
        CHECK_STR(SwgCuiHudFactory::getTemplatePageName(1), "templateHudSpace");

        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Page Name='GroundHUD' Size='10,10'><Button Name='b1'/></Page><Page Name='HudSpace' Size='20,20'/></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("HudGround", new RecConstructor("/GroundHUD", false));
        CuiMediatorFactory::addConstructor("HudSpace", new RecConstructor("/HudSpace", false));

        // install: both pages become templates
        SwgCuiHudFactory::install();
        CHECK(top->GetChild("GroundHUD") == nullptr && top->GetChild("templateGroundHUD") != nullptr);
        CHECK(top->GetChild("HudSpace") == nullptr && top->GetChild("templateHudSpace") != nullptr);
        SwgCuiHudFactory::install();                                                  // nothing left to rename
        CHECK(top->GetChild("templateGroundHUD") != nullptr);

        // createPageFromTemplate: a copy named after the page, before the template
        SwgCuiHudFactory::createPageFromTemplate("GroundHUD", "templateGroundHUD");
        UIBaseObject *copy = top->GetChild("GroundHUD");
        CHECK(copy != nullptr && copy != top->GetChild("templateGroundHUD") && copy->GetChild("b1") != nullptr);
        SwgCuiHudFactory::createPageFromTemplate("GroundHUD", "templateGroundHUD");   // the old copy is removed first
        {
            UIBaseObject::UIObjectList children;
            top->GetChildren(children);
            int named = 0;
            for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
                named += (*it)->GetName() == "GroundHUD" ? 1 : 0;
            CHECK_EQ(named, 1);                                                        // the old copy is gone, one new copy
        }
        SwgCuiHudFactory::createPageFromTemplate("Missing", "templateMissing");       // no template: nothing happens
        CHECK(top->GetChild("Missing") == nullptr);

        // setHudActive / getHud follow the scene kind
        SwgCuiCoreHost::services().isSpaceInterface = []() { return false; };
        CHECK(SwgCuiHudFactory::getHud() == nullptr);                                  // not created (create = false)
        SwgCuiHudFactory::setHudActive(true);                                          // activate(name, 0, create = false) -> nothing exists
        CHECK(g_events.empty());
        CuiMediator *ground = CuiMediatorFactory::get("HudGround", true);
        CHECK(ground != nullptr && SwgCuiHudFactory::getHud() == ground);
        SwgCuiHudFactory::setHudActive(true);
        CHECK(ground->isActive() && has("activate:GroundHUD"));
        SwgCuiHudFactory::deactivateHud();
        CHECK(!ground->isActive());
        SwgCuiCoreHost::services().isSpaceInterface = []() { return true; };
        CHECK(SwgCuiHudFactory::getHud() == nullptr);                                  // HudSpace does not exist yet
        SwgCuiHudFactory::setHudActive(true);                                          // no HudSpace: not created
        CHECK(CuiMediatorFactory::get("HudSpace", false) == nullptr);

        // needsNewHud: no SwgCuiHud -> true
        CHECK(SwgCuiHudFactory::needsNewHud());

        // the settings path: <login id>/<cluster>/<network id>
        CHECK_STR(SwgCuiHudFactory::getSettingsPath().c_str(), "//0");                 // no hook: empty strings and the id 0
        SwgCuiLoginHost::services().getPlayerLoginInfo = [](std::string &account, std::string &cluster, int64_t &id) { account = "dummy"; cluster = "Test Galaxy"; id = 12345; return true; };
        CHECK_STR(SwgCuiHudFactory::getSettingsPath().c_str(), "dummy/Test Galaxy/12345");
        SwgCuiLoginHost::services().getPlayerLoginInfo = [](std::string &, std::string &, int64_t &id) { id = -7; return false; };
        CHECK_STR(SwgCuiHudFactory::getSettingsPath().c_str(), "//-7");                // the result of getPlayerPath is not tested, only its outputs are used

        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    void testHudFactoryCreate()
    {
        std::printf("-- SwgCuiHudFactory::createHud\n");
        resetAll();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Page Name='GroundHUD' Size='10,10'/><Page Name='HudSpace' Size='20,20'/></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        CuiMediatorFactory::addConstructor("HudGround", new RecConstructor("/GroundHUD", false));
        CuiMediatorFactory::addConstructor("HudSpace", new RecConstructor("/HudSpace", false));
        SwgCuiHudFactory::install();

        SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        s.isSpaceInterface = []() { return false; };
        s.setCuiSettingsPrefix = [](const std::string &p) { ev("prefix:" + p); };
        s.loadCuiSettings = []() { ev("settings"); };
        s.loadCuiPreferences = []() { ev("preferences"); };
        s.resetGroundInputScheme = []() { ev("inputScheme"); };
        s.updateHudCursor = [](bool space) { ev(space ? "cursor:space" : "cursor:ground"); };
        s.setImeIndicator = [](const char *name, bool on) { ev(std::string("ime:") + name + (on ? ":1" : ":0")); };

        UIRenderState::SetBrightTextShadows(true);
        SwgCuiHudFactory::createHud();                                                 // ground, no HUD yet
        EXPECT_EVENTS("prefix:|settings|preferences|inputScheme|activate:GroundHUD|cursor:ground|ime:WS_IMEIndicator:1");
        CHECK(!top->GetChild("GroundHUD") == false);                                   // the page is a copy of the template
        CHECK(UIRenderState::GetBrightTextShadows());                                  // 1 - space

        // a second call: the HUD exists but is no SwgCuiHud -> rebuilt; the old HUD is released (attemptRelease), its page replaced
        UIBaseObject *firstPage = top->GetChild("GroundHUD");
        g_events.clear();
        SwgCuiHudFactory::createHud();
        CHECK(top->GetChild("GroundHUD") != nullptr && top->GetChild("GroundHUD") != firstPage);
        CHECK(has("activate:GroundHUD") && has("deactivate:GroundHUD"));
        CHECK(indexOf("deactivate:GroundHUD") < indexOf("activate:GroundHUD"));

        // the space interface
        s.isSpaceInterface = []() { return true; };
        g_events.clear();
        SwgCuiHudFactory::createHud();
        EXPECT_EVENTS("prefix:space_|settings|preferences|inputScheme|activate:HudSpace|cursor:space|ime:WS_IMEIndicatorSpace:1");
        CHECK(!UIRenderState::GetBrightTextShadows());

        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        UIRenderState::SetBrightTextShadows(false);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    const char *const kGameMenuDoc =
        "<Page Name='top' Size='200,100'>"
        "<Page Name='GameMenu' Size='100,100'>"
        "<Data Name='CodeData' ResumeButton='bResume' DisconnectButton='bDisc' ExitButton='bExit' locationsButton='bLoc' buttonCredits='bCred'/>"
        "<Button Name='bResume'/><Button Name='bDisc'/><Button Name='bExit'/><Button Name='bLoc'/><Button Name='bCred'/>"
        "</Page>"
        "<Page Name='HudGround' Size='10,10'/><Page Name='Backdrop'/><Page Name='AvatarSelection'/><Page Name='SceneSelection'/><Page Name='Credits'/><Page Name='Locations'/>"
        "</Page>";

    void setUpGameMenuWorld()
    {
        resetAll();
        UIPage *top = loadPage(kGameMenuDoc, nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        addRec("HudGround");
        addRec("Backdrop");
        addRec("AvatarSelection");
        addRec("SceneSelection");
        addRec("Credits");
        addRec("Locations");
        CuiMediatorFactory::addConstructor("GameMenu", new CuiMediatorFactory::Constructor<SwgCuiGameMenu>("/GameMenu", false));
        SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        s.isSpaceInterface = []() { return false; };
        s.setDone = []() { ev("setDone"); };
        s.cleanupScene = []() { ev("cleanupScene"); };
        SwgCuiLoginHost::Services &l = SwgCuiLoginHost::services();
        l.disconnectConnectionServer = []() { ev("disconnectConnectionServer"); };
    }

    void testGameMenu()
    {
        std::printf("-- SwgCuiGameMenu\n");
        setUpGameMenuWorld();
        SwgCuiGameMenu *menu = dynamic_cast<SwgCuiGameMenu *>(CuiMediatorFactory::get("GameMenu"));
        CHECK(menu != nullptr);
        if (!menu)
            return;
        CHECK(menu->getButtonResume() && menu->getButtonDisconnect() && menu->getButtonExit() && menu->getButtonLocations() && menu->getButtonCredits());
        CHECK_EQ(menu->getActionFor(menu->getButtonResume()), SwgCuiGameMenu::A_resume);
        CHECK_EQ(menu->getActionFor(menu->getButtonDisconnect()), SwgCuiGameMenu::A_disconnect);
        CHECK_EQ(menu->getActionFor(menu->getButtonExit()), SwgCuiGameMenu::A_exit);
        CHECK_EQ(menu->getActionFor(menu->getButtonLocations()), SwgCuiGameMenu::A_locations);
        CHECK_EQ(menu->getActionFor(menu->getButtonCredits()), SwgCuiGameMenu::A_credits);
        CHECK_EQ(menu->getActionFor(nullptr), SwgCuiGameMenu::A_none);
        CHECK(!menu->getButtonLocations()->IsVisible());                              // hidden by the constructor (vtable +0xb4)
        CHECK(menu->getButtonResume()->IsVisible());

        // activation claims the pointer and releases the keyboard toggle
        const int pointerBefore = CuiMediator::getCountPointerInputActive();
        const int toggleBefore = CuiMediator::getCountInputToggleActive();
        menu->activate();
        CHECK(menu->isActive() && menu->getPointerInputActive() && !menu->getInputToggleActive());
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), pointerBefore + 1);
        CHECK_EQ(CuiMediator::getCountInputToggleActive(), toggleBefore);
        CHECK(menu->getButtonExit()->IsEnabled());                                    // the install argument is not 1

        // Resume: close() puts the HUD back and deactivates the menu
        CuiMediator *hud = CuiMediatorFactory::get("HudGround", true);
        CHECK(hud != nullptr && !hud->isActive());
        btn(menu->getButtonResume())->press();
        CHECK(hud->isActive() && !menu->isActive());
        CHECK_EQ(CuiMediator::getCountPointerInputActive(), pointerBefore);
        CHECK(!menu->getInputToggleActive());                                         // CuiMediator::deactivate drops the toggle claim performDeactivate made

        // Exit: Game::setDone unless the install argument is 1
        menu->activate();
        g_events.clear();
        SwgCuiLoginHost::services().getGameMode = []() { return 0; };
        btn(menu->getButtonExit())->press();
        EXPECT_EVENTS("setDone");
        menu->deactivate();
        SwgCuiLoginHost::services().getGameMode = []() { return 1; };
        menu->activate();
        CHECK(!menu->getButtonExit()->IsEnabled());                                   // performActivate disables the button
        g_events.clear();
        menu->OnButtonPressed(menu->getButtonExit());                                 // pressed anyway: nothing happens
        CHECK(g_events.empty());
        menu->deactivate();
        SwgCuiLoginHost::services().getGameMode = []() { return 0; };

        // Log out, online, with a scene: the cluster disconnect (twice, then again), the scene cleanup, Backdrop, AvatarSelection
        SwgCuiLoginHost::services().hasScene = []() { return true; };
        SwgCuiLoginHost::services().getSinglePlayer = []() { return false; };
        menu->activate();
        g_events.clear();
        btn(menu->getButtonDisconnect())->press();
        EXPECT_EVENTS("disconnectConnectionServer|cleanupScene|activate:Backdrop|disconnectConnectionServer|activate:AvatarSelection");
        CHECK(!menu->isActive());

        // single player, no scene: Backdrop, SceneSelection; nothing is disconnected
        SwgCuiLoginHost::services().hasScene = []() { return false; };
        SwgCuiLoginHost::services().getSinglePlayer = []() { return true; };
        CuiMediatorFactory::deactivateAll();
        menu->activate();
        g_events.clear();
        menu->OnButtonPressed(menu->getButtonDisconnect());
        EXPECT_EVENTS("activate:Backdrop|activate:SceneSelection");
        CHECK(!menu->isActive());

        // the hidden buttons and any other widget
        CuiMediatorFactory::deactivateAll();
        menu->activate();
        g_events.clear();
        menu->OnButtonPressed(menu->getButtonCredits());
        EXPECT_EVENTS("activate:Credits");
        CHECK(!menu->isActive());
        CuiMediatorFactory::deactivateAll();
        menu->activate();
        g_events.clear();
        menu->OnButtonPressed(menu->getButtonLocations());
        EXPECT_EVENTS("activate:Locations");
        menu->activate();
        g_events.clear();
        menu->OnButtonPressed(nullptr);
        CHECK(g_events.empty() && menu->isActive());
        menu->deactivate();

        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    struct PlayerPath
    {
        std::string account, cluster;
        int64_t id;
        bool ok;
    };
    PlayerPath g_player = { "dummy", "Test Galaxy", 12345, true };
    bool g_sameCharacter = false;
    bool g_hasScene = true;
    bool g_singlePlayer = false;
    int g_hudSceneType = 3;
    bool g_space = false;

    const char *const kManagerDoc =
        "<Page Name='top' Size='200,100'>"
        "<Page Name='ServerDisconnected'/><Page Name='Backdrop'/><Page Name='AvatarSelection'/><Page Name='SceneSelection'/><Page Name='Console'/>"
        "<Page Name='GroundHUD'/><Page Name='HudSpace'/><Page Name='LoadingGround'/><Page Name='LoadingSpace'/><Page Name='Other'/>"
        "</Page>";

    void setUpManagerWorld()
    {
        resetAll();
        g_player.account = "dummy"; g_player.cluster = "Test Galaxy"; g_player.id = 12345; g_player.ok = true;
        g_sameCharacter = false; g_hasScene = true; g_singlePlayer = false; g_hudSceneType = 3; g_space = false;
        UIPage *top = loadPage(kManagerDoc, nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiMediatorFactory::install();
        const char *const fakes[] = { "ServerDisconnected", "Backdrop", "AvatarSelection", "SceneSelection", "Console", "LoadingGround", "LoadingSpace", "Other" };
        for (size_t i = 0; i < sizeof(fakes) / sizeof(fakes[0]); ++i)
            addRec(fakes[i]);
        CuiMediatorFactory::addConstructor("HudGround", new RecConstructor("/GroundHUD", false));
        CuiMediatorFactory::addConstructor("HudSpace", new RecConstructor("/HudSpace", false));

        SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        s.isSpaceInterface = []() { return g_space; };
        s.isSceneLoading = []() { return false; };
        s.isSameCharacterAsLast = []() { ev("isSameCharacter"); return g_sameCharacter; };
        s.scheduleSceneCleanup = []() { ev("scheduleSceneCleanup"); };
        s.announceSceneChanged = []() { ev("announceSceneChanged"); };
        s.getHudSceneType = []() { return g_hudSceneType; };
        s.resetInventoryState = []() { ev("resetInventoryState"); };
        s.resetChatRooms = []() { ev("resetChatRooms"); };
        s.resetResourceIcons = []() { ev("resetResourceIcons"); };
        s.resetDraftSchematics = []() { ev("resetDraftSchematics"); };
        s.clearLastRegion = []() { ev("clearLastRegion"); };
        s.saveUserOptions = []() { ev("saveUserOptions"); };
        s.setUserOptionsFileName = [](const std::string &n) { ev("optionsFile:" + n); };
        s.customerServiceGameStart = []() { ev("customerServiceGameStart"); };
        s.communityGameStart = []() { ev("communityGameStart"); };
        s.chatLogGameStart = []() { ev("chatLogGameStart"); };
        s.resetShipWeaponGroups = []() { ev("resetShipWeaponGroups"); };
        s.setActionManagerSceneType = [](int t) { ev("actionSceneType:" + std::to_string(t)); };
        s.resetAwayFromKeyboard = []() { ev("resetAFK"); };
        s.loadClientText = []() { ev("loadClientText"); };
        s.loadMatchMakingSettings = []() { ev("loadMatchMaking"); };
        s.stopSounds = []() { ev("stopSounds"); };
        s.alterAudio = [](float) {};
        s.updateHudCursor = [](bool space) { ev(space ? "cursor:space" : "cursor:ground"); };
        s.setCuiSettingsPrefix = [](const std::string &p) { ev("prefix:" + p); };
        s.loadCuiSettings = []() { ev("settings"); };
        s.loadCuiPreferences = []() { ev("preferences"); };
        s.resetGroundInputScheme = []() { ev("inputScheme"); };
        s.setImeIndicator = [](const char *name, bool on) { ev(std::string("ime:") + name + (on ? ":1" : ":0")); };
        s.formatCurrentDate = []() { return std::string("Tue Oct 20 12:00:00 2026"); };
        s.enqueueCommand = [](const std::string &c, const NetworkId &id, const Unicode::String &p) { ev("command:" + c + ":" + std::to_string(id.getValue()) + ":" + std::to_string(p.size())); };
        s.printToChat = [](const std::string &t) { ev("chat:" + t); };
        SwgCuiLoginHost::Services &l = SwgCuiLoginHost::services();
        l.hasScene = []() { return g_hasScene; };
        l.getSinglePlayer = []() { return g_singlePlayer; };
        l.getSceneId = []() { return std::string("tatooine"); };
        l.getPlayerLoginInfo = [](std::string &a, std::string &c, int64_t &id) { a = g_player.account; c = g_player.cluster; id = g_player.id; return g_player.ok; };
        l.disconnectConnectionServer = []() { ev("disconnectConnectionServer"); };
        CuiLoadingStages::setLoadingGroundShowing(true);       // the loading page is up: a scene change does not pick a loading screen (testManagerLoading switches this off)
    }

    void emitMessage(const MessageDispatch::Emitter &emitter, const char *name)
    {
        emitter.emitMessage(MessageDispatch::MessageBase(name));
    }

    void testManagerSceneChanged()
    {
        std::printf("-- SwgCuiManager: Game::SCENE_CHANGED / ConnectionServerConnectionClosed\n");
        setUpManagerWorld();
        CHECK(!SwgCuiManager::isInstalled() && SwgCuiManager::getListener() == nullptr);
        SwgCuiManager::install();
        CHECK(SwgCuiManager::isInstalled() && SwgCuiManager::getListener() != nullptr && SwgCuiMediatorFactorySetup::isInstalled());
        CHECK(CuiMediatorFactory::findConstructor("GameMenu") != nullptr);
        MessageDispatch::Emitter emitter;
        struct Scene
        {
            static void changed(const MessageDispatch::Emitter &e)
            {
                CuiMediatorFactory::deactivateAll();
                g_events.clear();
                emitMessage(e, "Game::SCENE_CHANGED");
            }
        };

        // the scene is gone: Backdrop + AvatarSelection (online) and the managers are not started
        g_hasScene = false;
        CuiMediator *console = CuiMediatorFactory::get("Console", true);
        console->activate();
        g_events.clear();
        emitMessage(emitter, "Game::SCENE_CHANGED");
        EXPECT_EVENTS("deactivate:Console|resetInventoryState|resetResourceIcons|activate:Backdrop|activate:AvatarSelection|activate:Console|cursor:ground");
        CHECK(!SwgCuiManager::isHudPending());
        CHECK_EQ(CuiIconManager::getActiveStyleMapIndex(), 0);

        // single player: SceneSelection
        g_singlePlayer = true;
        Scene::changed(emitter);
        CHECK(has("activate:SceneSelection") && !has("activate:AvatarSelection"));
        g_singlePlayer = false;

        // a scene of a different character: the user options of the old one are saved, the new file is set and the managers start; the HUD is built by the next update
        g_hasScene = true;
        g_sameCharacter = false;
        g_space = false;
        Scene::changed(emitter);
        const std::string expected =
            "resetInventoryState|isSameCharacter|resetDraftSchematics|clearLastRegion|saveUserOptions|optionsFile:profiles/dummy/Test Galaxy/12345.opt|customerServiceGameStart|"
            "communityGameStart|chatLogGameStart|resetShipWeaponGroups|actionSceneType:-1|resetAFK|loadClientText|loadMatchMaking|stopSounds|cursor:ground";
        expectEvents(expected, __LINE__);
        CHECK(SwgCuiManager::isHudPending());

        // the same character: no reset / start of the managers
        g_sameCharacter = true;
        Scene::changed(emitter);
        EXPECT_EVENTS("resetInventoryState|isSameCharacter|actionSceneType:-1|resetAFK|loadClientText|loadMatchMaking|stopSounds|cursor:ground");

        // a failing getPlayerPath: the options file name is not set
        g_sameCharacter = false;
        g_player.ok = false;
        Scene::changed(emitter);
        CHECK(!has("optionsFile:profiles//0.opt") && has("customerServiceGameStart") && !(events().find("optionsFile") != std::string::npos));
        g_player.ok = true;

        // the space interface selects style map 1 for the icons
        g_space = true;
        Scene::changed(emitter);
        CHECK_EQ(CuiIconManager::getActiveStyleMapIndex(), 1);
        CHECK(has("cursor:space"));
        g_space = false;

        // ConnectionServerConnectionClosed: logged out, the ServerDisconnected page and the scene cleanup timer
        g_events.clear();
        emitMessage(emitter, "ConnectionServerConnectionClosed");
        EXPECT_EVENTS("resetChatRooms|activate:ServerDisconnected|scheduleSceneCleanup");
        g_hasScene = false;
        g_events.clear();
        emitMessage(emitter, "ConnectionServerConnectionClosed");
        EXPECT_EVENTS("resetChatRooms");
        g_hasScene = true;
        SwgCuiCoreHost::services().isSceneLoading = []() { return true; };
        g_events.clear();
        emitMessage(emitter, "ConnectionServerConnectionClosed");                      // the scene still loads: no page, no timer
        EXPECT_EVENTS("resetChatRooms");
        SwgCuiCoreHost::services().isSceneLoading = []() { return false; };

        // an unrelated message
        g_events.clear();
        emitMessage(emitter, "SomethingElse");
        CHECK(g_events.empty());

        SwgCuiManager::remove();
        CHECK(!SwgCuiManager::isInstalled() && SwgCuiManager::getListener() == nullptr && !SwgCuiMediatorFactorySetup::isInstalled());
        Scene::changed(emitter);                                   // the listener is gone
        CHECK(g_events.empty());
        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        CuiLoadingStages::setLoadingGroundShowing(false);
    }

    void testManagerUpdate()
    {
        std::printf("-- SwgCuiManager::update\n");
        setUpManagerWorld();
        SwgCuiManager::install();
        MessageDispatch::Emitter emitter;

        // no HUD pending: the interface kind decides whether the scene change is announced again
        g_hudSceneType = 3;
        g_space = true;
        g_events.clear();
        SwgCuiManager::update(0.0f);
        CHECK(g_events.empty());                                                       // 3: no scene yet
        g_hudSceneType = 0;
        SwgCuiManager::update(0.0f);
        EXPECT_EVENTS("announceSceneChanged");                       // the player sits in a ship now (space != 0)
        g_events.clear();
        g_space = false;
        g_hudSceneType = 0;
        SwgCuiManager::update(0.0f);
        CHECK(g_events.empty());                                                       // same kind

        // a scene change makes the HUD pending; the next update builds it and logs in
        g_hasScene = true;
        g_sameCharacter = true;
        emitMessage(emitter, "Game::SCENE_CHANGED");
        CHECK(SwgCuiManager::isHudPending() && !SwgCuiManager::isLoggedIn());
        g_events.clear();
        SwgCuiManager::update(0.0f);
        CHECK(!SwgCuiManager::isHudPending() && SwgCuiManager::isLoggedIn());
        EXPECT_EVENTS("actionSceneType:0|prefix:|settings|preferences|inputScheme|activate:GroundHUD|cursor:ground|ime:WS_IMEIndicator:1|"
                                       "command:requestQuestTimersAndCounters:0:0|chat:Logging In [Tue Oct 20 12:00:00 2026]\n");
        // the second scene (same login): no new login lines
        emitMessage(emitter, "Game::SCENE_CHANGED");
        g_events.clear();
        SwgCuiManager::update(0.0f);
        CHECK(has("activate:GroundHUD") || has("deactivate:GroundHUD"));
        CHECK(!has("command:requestQuestTimersAndCounters:0:0"));
        // the connection loss logs out: the next login prints again
        emitMessage(emitter, "ConnectionServerConnectionClosed");
        CHECK(!SwgCuiManager::isLoggedIn());
        emitMessage(emitter, "Game::SCENE_CHANGED");
        g_events.clear();
        SwgCuiManager::update(0.0f);
        CHECK(has("command:requestQuestTimersAndCounters:0:0"));

        // the announcement from update does not wait (one wait fewer): it is counted through the flag while announceSceneChanged runs
        bool flagDuringAnnounce = false;
        SwgCuiCoreHost::services().announceSceneChanged = [&flagDuringAnnounce]() { flagDuringAnnounce = true; };
        g_hudSceneType = 1;
        g_space = false;
        SwgCuiManager::update(0.0f);
        CHECK(flagDuringAnnounce);

        // test answers false
        std::string result;
        CHECK(!SwgCuiManager::test(result));
        SwgCuiManager::remove();
        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    void testManagerLoading()
    {
        std::printf("-- SwgCuiManager: the loading page\n");
        setUpManagerWorld();
        CuiLoadingStages::setLoadingGroundShowing(false);                              // setUpManagerWorld switches the loading page flag on
        SwgCuiManager::install();
        MessageDispatch::Emitter emitter;

        // in-memory loading tables
        g_prov.files.clear();
        LayeredProvider &prov = g_prov;
        {
            std::string cols;
            iffw::le32(cols, 3); iffw::cstr(cols, "title"); iffw::cstr(cols, "image"); iffw::cstr(cols, "text");
            std::string types;
            iffw::cstr(types, "s"); iffw::cstr(types, "s"); iffw::cstr(types, "s");
            std::string rows;
            iffw::cstr(rows, "loading:tatooine_title"); iffw::cstr(rows, "loading/tatooine/ui_load_tatooine"); iffw::cstr(rows, "loading:tatooine_text");
            std::string rowsChunk;
            iffw::le32(rowsChunk, 1);
            rowsChunk += rows;
            prov.files["datatables/loading/tatooine.iff"] =
                iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", rowsChunk)));
            std::string grows;
            iffw::cstr(grows, "loading:generic_title"); iffw::cstr(grows, "loading/generic/ui_load_generic"); iffw::cstr(grows, "loading:generic_text");
            std::string growsChunk;
            iffw::le32(growsChunk, 1);
            growsChunk += grows;
            prov.files["datatables/loading/general.iff"] =
                iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", growsChunk)));
        }
        Random::setSeed(1234);

        // FullscreenLoadingEnabled (the message CuiLoadingManager emits): the page of the planet is shown; the planet name comes from Game's scene id
        g_events.clear();
        CuiLoadingManager::setFullscreenLoadingEnabled(true);
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingEnabled");
        CHECK_STR(CuiLoadingManager::getPlanetName().c_str(), "tatooine");
        CHECK(has("activate:LoadingGround") && !has("activate:LoadingSpace"));
        CHECK(!SwgCuiManager::wasPreviousPlanetNameEmpty());
        // the picker ran (a table was opened and closed again)
        CHECK(!DataTableManager::isOpen("datatables/loading/tatooine.iff") && !DataTableManager::isOpen("datatables/loading/general.iff"));

        // FullscreenLoadingDisabled: while the loading ground page is flagged as showing the page goes down and the planet is forgotten
        g_events.clear();
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingDisabled");
        CHECK(g_events.empty());                                                       // the page flag (loading ground showing) is false: nothing to hide
        CuiLoadingStages::setLoadingGroundShowing(true);
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingDisabled");
        CHECK(has("deactivate:LoadingGround"));
        CHECK(CuiLoadingManager::getPlanetName().empty());

        // returns at once while the page is showing
        CuiLoadingStages::setLoadingGroundShowing(true);
        g_events.clear();
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingEnabled");
        CHECK(g_events.empty());
        CuiLoadingStages::setLoadingGroundShowing(false);

        // a space scene uses the LoadingSpace page (a fake here)
        SwgCuiLoginHost::services().getSceneId = []() { return std::string("space_tatooine"); };
        g_events.clear();
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingEnabled");
        CHECK(has("activate:LoadingSpace") && !has("activate:LoadingGround"));
        CuiLoadingStages::setLoadingGroundShowing(true);
        g_events.clear();
        emitMessage(emitter, "CuiLoadingManager::FullscreenLoadingDisabled");
        CHECK(has("deactivate:LoadingSpace"));

        // after a scene change with a scene the page is shown again unless it already shows
        CuiLoadingStages::setLoadingGroundShowing(false);
        SwgCuiLoginHost::services().getSceneId = []() { return std::string("tatooine"); };
        g_hasScene = true;
        g_sameCharacter = true;
        g_events.clear();
        emitMessage(emitter, "Game::SCENE_CHANGED");
        CHECK(has("activate:LoadingGround"));
        CuiLoadingStages::setLoadingGroundShowing(true);
        g_events.clear();
        emitMessage(emitter, "Game::SCENE_CHANGED");
        CHECK(!has("activate:LoadingGround"));                                         // showing already, and the previous planet name was not empty

        g_prov.files.clear();
        SwgCuiManager::remove();
        CuiMediator::garbageCollect(true);
        CuiMediatorFactory::remove();
        UIManager::gUIManager().SetRootPage(nullptr);
        CuiLoadingStages::setLoadingGroundShowing(false);
        CuiLoadingManager::setPlanetName(std::string());
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testPicker()
    {
        std::printf("-- CuiLoadingPicker\n");
        resetAll();
        bool generic = false;
        // a planet table: neither empty, nor "tutorial" / "simple", and the first random value not divisible by 3
        CHECK_EQ(CuiLoadingPicker::getTableName("tatooine", 1, generic), std::string("datatables/loading/tatooine.iff"));
        CHECK(!generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("tatooine", 3, generic), std::string("datatables/loading/general.iff"));       // r % 3 == 0
        CHECK(generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("tatooine", 0, generic), std::string("datatables/loading/general.iff"));
        CHECK_EQ(CuiLoadingPicker::getTableName("", 1, generic), std::string("datatables/loading/general.iff"));              // no planet
        CHECK(generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("tutorial", 1, generic), std::string("datatables/loading/general.iff"));
        CHECK(generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("simple", 2, generic), std::string("datatables/loading/general.iff"));
        CHECK(generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("Tutorial", 1, generic), std::string("datatables/loading/Tutorial.iff"));      // the comparison is exact
        CHECK(!generic);
        // a space scene never falls back
        CHECK_EQ(CuiLoadingPicker::getTableName("space_tatooine", 3, generic), std::string("datatables/loading/space_tatooine.iff"));
        CHECK(!generic);
        CHECK_EQ(CuiLoadingPicker::getTableName("SPACE_x", 0, generic), std::string("datatables/loading/SPACE_x.iff"));
        CHECK(!generic);

        // the first-screen flag
        CHECK(CuiLoadingPicker::isFirstLoadingScreenPending());
        CuiLoadingPicker::clearFirstLoadingScreenPending();
        CHECK(!CuiLoadingPicker::isFirstLoadingScreenPending());
        CuiLoadingPicker::resetForTesting();

        // the rows: two rows, the second random value picks one, the columns are title / screenshot / description
        g_prov.files.clear();
        LayeredProvider &prov = g_prov;
        std::string cols;
        iffw::le32(cols, 3); iffw::cstr(cols, "a"); iffw::cstr(cols, "b"); iffw::cstr(cols, "c");
        std::string types;
        iffw::cstr(types, "s"); iffw::cstr(types, "s"); iffw::cstr(types, "s");
        std::string rows;
        iffw::cstr(rows, "t:one"); iffw::cstr(rows, "img/one"); iffw::cstr(rows, "d:one");
        iffw::cstr(rows, "t:two"); iffw::cstr(rows, "img/two"); iffw::cstr(rows, "d:two");
        std::string rowsChunk;
        iffw::le32(rowsChunk, 2);
        rowsChunk += rows;
        const std::string table = iffw::form("DTII", iffw::form("0001", iffw::chunk("COLS", cols) + iffw::chunk("TYPE", types) + iffw::chunk("ROWS", rowsChunk)));
        prov.files["datatables/loading/naboo.iff"] = table;
        prov.files["datatables/loading/general.iff"] = table;
        CuiLoadingManager::setPlanetName("naboo");
        for (int trial = 0; trial < 20; ++trial)
        {
            const uint32_t seed = static_cast<uint32_t>(1000 + trial);
            Random::setSeed(seed);
            const int first = Random::random();
            const int second = Random::random();
            Random::setSeed(seed);
            StringId title, description;
            std::string shot;
            CHECK(CuiLoadingPicker::pick(title, description, shot));
            const bool general = first % 3 == 0;
            CHECK_EQ(CuiLoadingStages::isGenericLoadingData(), general);
            const int row = second % 2;
            CHECK_EQ(shot, std::string(row == 0 ? "img/one" : "img/two"));
            CHECK_EQ(title.getCanonicalRepresentation(), std::string(row == 0 ? "t:one" : "t:two"));
            CHECK_EQ(description.getCanonicalRepresentation(), std::string(row == 0 ? "d:one" : "d:two"));
        }
        // a missing table: false, outputs cleared
        CuiLoadingManager::setPlanetName("endor");
        Random::setSeed(5);
        const int first = Random::random();
        Random::setSeed(5);
        StringId title("x", "y"), description("x", "y");
        std::string shot = "keep";
        FoundationDebug::resetWarningCount();
        const bool picked = CuiLoadingPicker::pick(title, description, shot);
        if (first % 3 != 0)
            CHECK(!picked && shot.empty() && title.isInvalid());
        g_prov.files.clear();
        CuiLoadingManager::setPlanetName(std::string());
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    const int cs_command = 0x144;
    std::vector<std::string> g_requests;
    struct RequestReceiver
    {
        bool handle;
        void onRequest(std::pair<const std::string, bool> &request) { g_requests.push_back(request.first); }
    };

    void testMessageQueueManager()
    {
        std::printf("-- CuiMessageQueueManager\n");
        resetAll();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'>"
                               "<Button Name='byName' CmdName='uiToolbarSlot03'/>"
                               "<Button Name='byString' CmdStr='/attack+all+now'/>"
                               "<Button Name='neither'/>"
                               "<Button Name='macro' DragType='Macro' DragInfoName='MyMacro' CmdName='fire' />"
                               "<Button Name='cmdOnly' DragType='Command' CmdStr='/hello+there'/>"
                               "<Button Name='plain' DragType='GameObject'/>"
                               "</Page>",
                               nullptr);
        UIManager::gUIManager().SetRootPage(top);

        // executeCommandByString: '+' becomes ' ' with the flag, the request goes out through the transceiver, the answer is always true
        RequestReceiver receiver;
        MessageDispatch::Callback callback;
        callback.connect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        g_requests.clear();
        CHECK(CuiMessageQueueManager::executeCommandByString("/a+b c", true));
        CHECK(CuiMessageQueueManager::executeCommandByString("/a+b c", false));
        CHECK(CuiMessageQueueManager::executeCommandByString("", true));
        CHECK(CuiMessageQueueManager::executeCommandByString("++", true));
        CHECK_EQ(static_cast<int>(g_requests.size()), 4);
        if (g_requests.size() == 4)
        {
            CHECK_EQ(g_requests[0], std::string("/a b c"));
            CHECK_EQ(g_requests[1], std::string("/a+b c"));
            CHECK_EQ(g_requests[2], std::string(""));
            CHECK_EQ(g_requests[3], std::string("  "));
        }

        // without an input map a command by name fails without a warning (the Warning only follows a failing execute)
        FoundationDebug::resetWarningCount();
        CHECK(!CuiMessageQueueManager::executeCommandByName("anything"));
        CHECK_EQ(FoundationDebug::getWarningCount(), 0);
        std::string text;
        CHECK(!CuiMessageQueueManager::findInputMapCommandText("anything", text, true));

        // the action listener: "CmdName" first, then "CmdStr"
        g_requests.clear();
        CHECK(!CuiMessageQueueManager::performActionForObject(*top->GetChild("byName")));       // no input map -> false
        CHECK(CuiMessageQueueManager::performActionForObject(*top->GetChild("byString")));
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);
        if (!g_requests.empty())
            CHECK_EQ(g_requests[0], std::string("/attack all now"));
        CHECK(!CuiMessageQueueManager::performActionForObject(*top->GetChild("neither")));
        UIActionListener *listener = CuiMessageQueueManager::getActionListener();
        CHECK(listener != nullptr);
        CHECK(!UIManager::gUIManager().NotifyActionListener(*top->GetChild("byString")));     // not installed
        CuiMessageQueueManager::install();
        g_requests.clear();
        CHECK(UIManager::gUIManager().NotifyActionListener(*top->GetChild("byString")));
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);
        CuiMessageQueueManager::remove();
        CHECK(!UIManager::gUIManager().NotifyActionListener(*top->GetChild("byString")));

        // the tooltip
        UIString tooltip;
        CHECK(!CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("neither"), tooltip) && tooltip.empty());       // no DragType property
        CHECK(!CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("plain"), tooltip) && tooltip.empty());         // GameObject
        CHECK(CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("cmdOnly"), tooltip));                           // a command without a name: the text
        FoundationDebug::resetWarningCount();
        tooltip.clear();
        CHECK(CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("macro"), tooltip));
        CHECK(UIUnicode::wideToNarrow(tooltip).find("Macro: MyMacro") == 0);
        SwgCuiCoreHost::services().getGameInputMap = []() -> InputMap * { return reinterpret_cast<InputMap *>(0x1000); };       // the pointer is only passed on
        SwgCuiCoreHost::services().getInputMapKeyBinding = [](InputMap &, const std::string &cmd, Unicode::String &binding) { binding = Unicode::narrowToWide("Ctrl+1"); return cmd == "fire"; };
        tooltip.clear();
        CHECK(CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("macro"), tooltip));
        CHECK_EQ(UIUnicode::wideToNarrow(tooltip), std::string("Macro: MyMacro (Ctrl+1)"));
        SwgCuiCoreHost::services().getInputMapKeyBinding = [](InputMap &, const std::string &, Unicode::String &) { return false; };
        FoundationDebug::resetWarningCount();
        tooltip.clear();
        CHECK(CuiMessageQueueManager::constructTooltipForObject(*top->GetChild("macro"), tooltip));
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);                               // "No such input map command: 'fire'"
        CHECK_EQ(UIUnicode::wideToNarrow(tooltip), std::string("Macro: MyMacro"));
        SwgCuiCoreHost::services().getGameInputMap = nullptr;

        // processMessageQueue: every 0x144 message runs its string, then its slot and data are cleared
        MessageQueue queue;
        queue.appendMessage(0x144, 0.0f, new MessageQueueDataTemplateString("/echo+hi"));
        queue.appendMessage(0x99, 1.0f, nullptr);
        queue.appendMessage(0x144, 0.0f, new MessageQueueDataTemplateString("second"));
        queue.appendMessage(0x144, 0.0f, nullptr);                                     // "Bad string"
        queue.beginFrame();
        g_requests.clear();
        FoundationDebug::resetWarningCount();
        CuiMessageQueueManager::processMessageQueue(queue);
        CHECK_EQ(static_cast<int>(g_requests.size()), 2);
        if (g_requests.size() == 2)
        {
            CHECK_EQ(g_requests[0], std::string("/echo hi"));
            CHECK_EQ(g_requests[1], std::string("second"));
        }
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        int message = -1;
        float value = 0;
        MessageQueue::Data *data = nullptr;
        queue.getMessage(0, &message, &value, &data);
        CHECK(message == 0 && data == nullptr);                                        // cleared
        queue.getMessage(1, &message, &value, &data);
        CHECK_EQ(message, 0x99);                                                       // other messages stay
        queue.getMessage(3, &message, &value, &data);
        CHECK_EQ(message, 0x144);                                                      // the one without data is left in place

        // update: the ground scene's queue
        MessageQueue queue2;
        queue2.appendMessage(0x144, 0.0f, new MessageQueueDataTemplateString("/queued"));
        queue2.beginFrame();
        SwgCuiCoreHost::services().getGameMessageQueue = [&queue2]() -> MessageQueue * { return &queue2; };
        g_requests.clear();
        CuiMessageQueueManager::update();
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);
        SwgCuiCoreHost::services().getGameMessageQueue = []() -> MessageQueue * { return nullptr; };
        CuiMessageQueueManager::update();
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);

        callback.disconnect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        UIManager::gUIManager().SetRootPage(nullptr);
    }


    // ------------------------------------------------------------------------------------------------------------------------------------------------
    // a minimal input map (one command file with one category and one command, a map file that refers to it)
    std::map<std::string, std::vector<uint8_t> > g_inputFiles;

    std::vector<uint8_t> miniCommandFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("CMDS"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CATE"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("character");
        w.exitChunk();
        w.insertChunk(TAG_STR("CMD "));
        w.insertChunkString("CMD_x");
        w.insertChunkData<uint32_t>(1);
        w.insertChunkData<uint8_t>(0);
        w.insertChunkData<uint8_t>(0);
        for (int e = 0; e < 4; ++e)
        {
            w.insertChunkData<int32_t>(0);
            w.insertChunkData<float>(0.0f);
            w.insertChunkString("");
        }
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    std::vector<uint8_t> miniMapFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("IMAP"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CMDS"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("input/mini_cmds.iff");
        w.exitChunk();
        w.exitForm();
        w.insertForm(TAG_STR("SHFT"));
        w.insertForm(TAG_STR("KEY "));
        w.exitForm();
        w.insertForm(TAG_STR("MOSB"));
        w.exitForm();
        w.insertForm(TAG_STR("JOYB"));
        w.exitForm();
        w.exitForm();
        w.insertForm(TAG_STR("MAP "));
        w.insertChunk(TAG_STR("INFO"));
        w.insertChunkData<uint32_t>(0);
        w.insertChunkData<uint8_t>(0);
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    void testInputMapCommands()
    {
        std::printf("-- CuiMessageQueueManager with a real input map\n");
        resetAll();
        RequestReceiver receiver;
        MessageDispatch::Callback callback;
        callback.connect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        g_inputFiles["input/mini_cmds.iff"] = miniCommandFile();
        g_inputFiles["input/mini.iff"] = miniMapFile();
        InputMap::setFileReader([](const char *path, std::vector<uint8_t> &out) -> bool {
            std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_inputFiles.find(path);
            if (it == g_inputFiles.end())
                return false;
            out = it->second;
            return true;
        });
        InputMap::setFileWriter([](const char *, const std::vector<uint8_t> &) -> bool { return true; });
        MessageQueue mq;
        InputMap im("input/mini.iff", nullptr, &mq);
        CHECK(im.addCustomCommand("CMD_say", cs_command, "/say+hello", true));
        SwgCuiCoreHost::services().getGameInputMap = [&im]() -> InputMap * { return &im; };

        std::string text;
        CHECK(CuiMessageQueueManager::findInputMapCommandText("CMD_say", text, true));
        CHECK_EQ(text, std::string("/say+hello"));
        FoundationDebug::resetWarningCount();
        text = "keep";
        CHECK(!CuiMessageQueueManager::findInputMapCommandText("CMD_x", text, false));          // a command without a string
        CHECK_EQ(FoundationDebug::getWarningCount(), 0);
        CHECK(!CuiMessageQueueManager::findInputMapCommandText("CMD_x", text, true));
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);                                        // "SwgCuiCommandBrowser imap command [CMD_x] has no string"
        CHECK_EQ(text, std::string("keep"));
        CHECK(!CuiMessageQueueManager::findInputMapCommandText("CMD_none", text, true));       // unknown: false, no warning
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);

        // executeCommandByName: the command's event goes to the input map's message queue, the pump runs its string through the command parser request
        FoundationDebug::resetWarningCount();
        CHECK(!CuiMessageQueueManager::executeCommandByName("CMD_none"));
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);                                        // "CuiMessageQueueManager failed to execute command by name: 'CMD_none'"
        CHECK(CuiMessageQueueManager::executeCommandByName("CMD_say"));
        CHECK_EQ(FoundationDebug::getWarningCount(), 1);
        mq.beginFrame();
        CHECK_EQ(mq.getNumberOfMessages(), 1);
        g_requests.clear();
        CuiMessageQueueManager::processMessageQueue(mq);
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);
        if (!g_requests.empty())
            CHECK_EQ(g_requests[0], std::string("/say hello"));
        SwgCuiCoreHost::services().getGameInputMap = nullptr;
        callback.disconnect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------
    void testBindToCuiManager()
    {
        std::printf("-- SwgCuiManager::bindToCuiManager\n");
        resetAll();
        UIPage *top = loadPage("<Page Name='top' Size='200,100'><Button Name='byString' CmdStr='/x+y'/></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(top);
        CuiManagerManager::clearHandlers();
        SwgCuiManager::bindToCuiManager();
        // the steps of CuiManagerManager::install / remove that belong to CuiMessageQueueManager install and remove the UIManager's action listener
        UIBaseObject *button = top->GetChild("byString");
        CHECK(!UIManager::gUIManager().NotifyActionListener(*button));
        CuiManagerManager::install(top);
        CHECK(CuiMediatorFactory::isInstalled());
        g_requests.clear();
        RequestReceiver receiver;
        MessageDispatch::Callback callback;
        callback.connect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        CHECK(UIManager::gUIManager().NotifyActionListener(*button));
        CHECK_EQ(static_cast<int>(g_requests.size()), 1);
        callback.disconnect(receiver, &RequestReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        CuiManagerManager::remove();
        CHECK(!UIManager::gUIManager().NotifyActionListener(*button));
        // the chat bubble and damage number update steps are bound
        CHECK(CuiManager::getUpdateStep(0x953a50) != nullptr);
        CHECK(CuiManager::getUpdateStep(0x9568e0) != nullptr);
        // the update step slot
        CHECK(CuiManager::setUpdateStep(0x9051e0, nullptr));
        CHECK(!CuiManager::setUpdateStep(0x123456, nullptr));
        SwgCuiManager::unbindFromCuiManager();
        CuiManagerManager::clearHandlers();
        UIManager::gUIManager().SetRootPage(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    try
    {
    PerThreadData::install();
    IffSource::setProvider(&g_prov);
    DataTableManager::install(false);
    Random::install(77);
    testRegistrationTable();
    testFactorySetupInstall();
    testHudFactory();
    testHudFactoryCreate();
    testGameMenu();
    testManagerSceneChanged();
    testManagerUpdate();
    testManagerLoading();
    testPicker();
    testMessageQueueManager();
    testInputMapCommands();
    testBindToCuiManager();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
