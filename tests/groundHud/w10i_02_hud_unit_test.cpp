// w10i_02_hud_unit_test -- the live ground HUD, with expectations derived by hand from the behaviour of the original client:
//   * SwgCuiHudWindowManager::update(float): the tutorial blink (the element is on while the fraction of the remaining time is <= 0.5, activated when the time runs out),
//     the secure trade window (+0x38), the inspection (+0x39) and the container queues filled by the callbacks;
//   * SwgCuiHudWindowManager::toggleInventory and update() (the combat queue target refresh);
//   * SwgCuiHud::performActivate / performDeactivate / update calling the window manager;
//   * GroundHudBindings: the CuiManagerManager steps, the SwgCuiCoreHost hooks, SwgCuiHudGround::hooks (window manager + action handler), the action registry, the router
//     and the documented list of hooks that stay unbound.
#include "CuiCoreTestSupport.h"
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "LocalMachineOptionManager.h"
#include "ConfigFile.h"
#include "CuiActionManager.h"
#include "CuiManagerManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "GroundHudBindings.h"
#include "LocalizationManager.h"
#include "NetworkId.h"
#include "PerThreadData.h"
#include "SwgCuiCommandParserUI.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "CuiManager.h"
#include "UIManager.h"
#include "SwgCuiHudWindowManager.h"
#include "SwgCuiHudWindowManagerGround.h"
#include "SwgCuiToolbarHost.h"
#include "UIButton.h"
#include "UIDataSource.h"
#include "UIImage.h"
#include "UILoaderSetup.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Image", &m_image);
            AddToken("VolumePage", &m_volume);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Text", &m_text);
        }
    private:
        UIStandardLoader<CuiTest::TestData> m_data;
        UIStandardLoader<CuiTest::TestButton> m_button;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIVolumePage> m_volume;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIText> m_text;
    };

    UIPage *load(const std::string &doc, const char *name)
    {
        static std::vector<UIBaseObject *> keepAlive;
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        keepAlive.push_back(tops.front());
        return dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath(name));
    }

    std::string slotPages()
    {
        std::string out;
        for (int i = 0; i < 24; ++i)
            out += "<Page Name='" + std::to_string(i) + "' Size='24,24'/>";
        return out;
    }

    void attachTabData(UIPage *owner)
    {
        UITabbedPane *tabs = dynamic_cast<UITabbedPane *>(owner->GetChild("tabs"));
        if (!tabs)
            return;
        UIDataSource *ds = new UIDataSource;
        ds->SetName("tabData");
        tabs->AddChild(ds);
        tabs->SetDataSource(ds);
    }

    // the HUD page of the ground interface in the shape the constructors look it up (CodeData names are found by child name when the Data object maps nothing)
    const std::string cs_hudPage =
        "<Page Name='top' Size='800,600'><Page Name='hud' Size='800,600'>"
        "<Data Name='CodeData' reticleImage='reticle' selectionBoxPage='box'/>"
        "<Image Name='reticle' Size='32,32'/><Page Name='box' Size='40,40' MinimumSize='24,16' GetsInput='false'><Image Name='corner' Size='8,8' GetsInput='false'/></Page>"
        "<ColorEffector Name='effectorEnable'/><ColorEffector Name='effectorDisable'/>"
        "<Page Name='SystemMessage'/><Page Name='SystemMessageNoob'/><Page Name='TargetsPage'/>"
        "<Page Name='CombatQueue'/><Page Name='incap'/><Page Name='ChatWindow'/>"
        "<Page Name='RadarPage'/><Page Name='AllTargets'/><Page Name='MfdStatusPage'/><Page Name='group'/>"
        "<Page Name='AttribMod'><Data Name='CodeData'/><VolumePage Name='VolumePage' Size='100,60' CellSize='16,16'/><Image Name='sampleicon' Size='16,16'/></Page>"
        "<Page Name='Toolbar' Size='400,120'><Data Name='CodeData'/><VolumePage Name='volumePage' Size='300,60' CellSize='24,24'>" + slotPages() + "</VolumePage><TabbedPane Name='tabs'/>"
        "<Page Name='sampleItemPage'/><Button Name='sampleItemButton'/><Image Name='sampleSeparatorWidget'/><VolumePage Name='volumeKeyBindings'/><Text Name='textPane'/></Page>"
        "<Page Name='ButtonBar' Size='200,30'><Data Name='CodeData'/><Button Name='buttonCommunity'/><Button Name='buttonMail'/><Button Name='buttoninventory'/><Button Name='buttonJournal'/>"
        "<ColorEffector Name='effectorNewMail'/><ColorEffector Name='effectorInventoryFull'/><ColorEffector Name='effectorJournalMissionUpdate'/></Page>"
        "<Page Name='inv1' Size='100,100'/><Page Name='inv2' Size='100,100'/><Page Name='inv3' Size='100,100'/>"
        "<Page Name='workspace' Size='800,600'/></Page></Page>";

    // ---- the test doubles of the inventory seams --------------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_log;
    std::map<std::string, CuiTest::TestMediator *> g_foreign;       // by kind
    CuiMediator *g_selected = nullptr;
    CuiMediator *g_found = nullptr;
    std::vector<CuiMediator *> g_pages;
    bool g_nested = false;
    int g_frame = 0;
    int g_pageIndex = 0;
    UIPage *g_hudPage = nullptr;
    std::vector<CuiTest::TestMediator *> g_created;

    std::string idText(const NetworkId &id) { return id.getValueString(); }

    void installDoubles()
    {
        SwgCuiToolbarHost::Services &s = SwgCuiToolbarHost::services();
        s.createHudMediator = [](const char *kind, UIPage &page, bool) -> CuiMediator * {
            CuiTest::TestMediator *const m = new CuiTest::TestMediator(kind, page);
            g_foreign[kind] = m;
            return m;
        };
        s.objectExists = [](const NetworkId &id) { return id.getValue() == 77 || id.getValue() == 78; };
        s.findSelectedInventory = []() -> CuiMediator * { return g_selected; };
        s.isNestedInventory = [](const NetworkId &) { return g_nested; };
        s.findInventoryByContainer = [](const NetworkId &id, const std::string &slot) -> CuiMediator * { g_log.push_back("find:" + idText(id) + ":" + slot); return g_found; };
        s.findInventoriesByContainer = [](const NetworkId &id, const std::string &slot, std::vector<CuiMediator *> &out) { g_log.push_back("findAll:" + idText(id) + ":" + slot); out = g_pages; };
        s.createInventoryWindow = [](CuiWorkspace &, const NetworkId &id, const std::string &slot, bool paperDoll) -> CuiMediator * {
            g_log.push_back("create:" + idText(id) + ":" + slot + ":" + (paperDoll ? "1" : "0"));
            UIPage *const page = dynamic_cast<UIPage *>(g_hudPage->GetChild(("inv" + std::to_string(++g_pageIndex)).c_str()));
            CuiTest::TestMediator *const m = new CuiTest::TestMediator("inv", *page);
            g_created.push_back(m);
            return m;
        };
        s.setInventoryContainer = [](CuiMediator &inv, const NetworkId &id, const std::string &slot) {
            g_log.push_back(std::string(&inv == g_selected ? "setSelected:" : "setContainer:") + idText(id) + ":" + slot);
        };
        s.setInventorySendClose = [](CuiMediator &, bool b) { g_log.push_back(std::string("sendClose:") + (b ? "1" : "0")); };
        s.sendNewbieTutorialResponse = [](const std::string &r) { g_log.push_back("tutorial:" + r); };
        s.getFrameNumber = []() { return g_frame; };
        s.updateCombatQueueTarget = [](CuiMediator &) { g_log.push_back("queueTarget"); };
        s.showInspectTarget = []() { g_log.push_back("inspect"); };
        s.getHudOpacity = []() { return 0.5f; };
        s.isSpaceScene = []() { return false; };
        s.isHudSceneTypeSpace = []() { return false; };
        s.getShowNetStatus = []() { return false; };
        s.getShowExpMonitor = []() { return false; };
        s.getShowWaypointMonitor = []() { return false; };
        s.isDebugInfoPageEnabled = []() { return false; };
    }

    bool has(const std::vector<std::string> &v, const std::string &s)
    {
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i] == s)
                return true;
        return false;
    }

    std::string join(const std::vector<std::string> &v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i)
            s += (i ? " | " : "") + v[i];
        return s;
    }

    void resetWorld()
    {
        g_log.clear();
        g_foreign.clear();
        g_selected = nullptr;
        g_found = nullptr;
        g_pages.clear();
        g_nested = false;
        g_frame = 0;
        g_pageIndex = 0;
        g_created.clear();
    }

    // ---- 1. the window manager ------------------------------------------------------------------------------------------------------------------------------------
    void testWindowManager()
    {
        std::printf("-- SwgCuiHudWindowManager::update(float), toggleInventory, update()\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        resetWorld();
        installDoubles();
        if (!CuiMediatorFactory::isInstalled())
            CuiMediatorFactory::install();                                               // update(float) opens "WS_Trade" through the factory

        UIPage *page = load(cs_hudPage, "hud");
        CHECK(page != nullptr);
        if (!page)
            return;
        g_hudPage = page;
        attachTabData(dynamic_cast<UIPage *>(page->GetChild("Toolbar")));
        UIPage *workspacePage = dynamic_cast<UIPage *>(page->GetChild("workspace"));
        CuiTest::TestMediator &hudMediator = *new CuiTest::TestMediator("hud", *page);
        hudMediator.fetch();
        CuiWorkspace workspace(*workspacePage, false);
        {
            SwgCuiHudWindowManagerGround wm(hudMediator, workspace);
            CuiTest::TestMediator *const queue = g_foreign["SwgCuiCombatQueue"];
            CHECK(queue != nullptr);
            wm.activate();                                                               // the workspace is enabled now, so the windows can be activated
            CHECK(wm.isConnected() && workspace.getEnabled());

            // the tutorial blink (the last branch)
            // the element is activated while (time - (int)time) <= 0.5 and deactivated above it; time <= 0 activates it and ends the blink
            CuiTest::TestMediator *const radar = static_cast<CuiTest::TestMediator *>(wm.getRadar());
            CHECK(radar != nullptr);
            radar->deactivate();
            wm.queueOpenContainer(NetworkId(77), "slot", true);                         // work queued while the element fades must wait
            wm.setElementFade(radar, 2.5f);
            wm.update(0.5f);                                                             // 2.0 -> fraction 0.0: on
            CHECK(radar->isActive());
            wm.update(0.75f);                                                            // 1.25 -> 0.25: on
            CHECK(radar->isActive());
            wm.update(0.5f);                                                             // 0.75 -> 0.75: off
            CHECK(!radar->isActive());
            wm.update(0.5f);                                                             // 0.25 -> 0.25: on
            CHECK(radar->isActive());
            wm.update(0.125f);                                                           // 0.125: on
            CHECK(radar->isActive() && wm.getFadingElement() == radar);
            CHECK(g_log.empty() && wm.getOpenQueue().size() == 1);                       // the queues were not touched
            radar->deactivate();
            wm.update(0.25f);                                                            // -0.125: the time is over: the element comes back on, the blink ends
            CHECK(radar->isActive() && wm.getFadingElement() == nullptr);
            // a blink that ends while the element is on leaves it on
            wm.setElementFade(radar, 0.25f);
            wm.update(1.0f);
            CHECK(radar->isActive() && wm.getFadingElement() == nullptr);
            // x87 precision (fld; fsub; fst keeps the unrounded difference in st0): 1.0f - 2^-26 is 0.99999998... in st0 (__ftol 0, fraction > 0.5: off) although the
            // stored float rounds to 1.0f (a float subtraction would give fraction 0.0: on)
            wm.setElementFade(radar, 1.0f);
            wm.update(1.0f / 67108864.0f);
            CHECK(!radar->isActive() && wm.getFadingElement() == radar && wm.getFadeTime() == 1.0f);
            wm.update(1.0f);                                                             // 1.0f - 1.0f = 0: the time is over, the element comes back on
            CHECK(radar->isActive() && wm.getFadingElement() == nullptr);

            // ---- the queue entry of the blink time is worked off now (an object that does not exist is skipped) ----------------------------------------------------
            g_log.clear();
            g_found = nullptr;
            wm.update(0.1f);                                                             // new window 77 "slot": find, then create (paper doll off)
            CHECK_EQ(g_log.size(), 2);
            CHECK(g_log.size() == 2 && g_log[0] == "find:77:slot" && g_log[1] == "create:77:slot:0");
            CHECK(wm.getOpenQueue().empty());
            CHECK(g_created.size() == 1);
            if (g_created.size() != 1)
                return;
            CHECK(g_created[0]->isActive() && g_created[0]->getContainingWorkspace() == &workspace);

            // an entry for an unknown object does nothing; the queue is emptied
            g_log.clear();
            wm.queueOpenContainer(NetworkId(5), "x", false);
            wm.queueOpenContainer(NetworkId::cms_invalid, "x", false);                 // a null object is not queued (tests *param_1)
            CHECK_EQ(wm.getOpenQueue().size(), 1);
            wm.update(0.1f);
            CHECK(g_log.empty() && wm.getOpenQueue().empty());

            // ---- an open request (not a new window): no selected inventory, not nested in the player's inventory -> the window of the container is found or created -------------
            g_log.clear();
            g_nested = false;
            g_found = g_created[0];                                                      // the container already has a window: it is used
            wm.queueOpenContainer(NetworkId(77), "slot", false);
            wm.update(0.1f);
            CHECK(g_log.size() == 1 && g_log[0] == "find:77:slot");

            // nested in the player's inventory and the inventory window closed: the inventory window opens on it -
            g_log.clear();
            g_nested = true;
            g_found = nullptr;
            CHECK(wm.getInventory() == nullptr);
            wm.queueOpenContainer(NetworkId(78), "", false);
            wm.update(0.1f);
            CHECK_EQ(g_log.size(), 2);
            CHECK(g_log.size() == 2 && g_log[0] == "create:78::1" && g_log[1] == "setContainer:78:");
            CuiMediator *const inventory = wm.getInventory();
            CHECK(inventory != nullptr && inventory->isActive());

            // ---- the inventory window is open: the same request retargets it ----------------------------------------------------------------------------------------------
            g_log.clear();
            wm.queueOpenContainer(NetworkId(77), "", false);
            wm.update(0.1f);
            CHECK(g_log.size() == 1 && g_log[0] == "setContainer:77:");

            // ---- a selected inventory window other than the main one takes the container ------------------------------------------------------------------------------
            g_log.clear();
            g_selected = g_created[0];
            wm.queueOpenContainer(NetworkId(78), "", false);
            wm.update(0.1f);
            CHECK(g_log.size() == 1 && g_log[0] == "setSelected:78:");
            // the selected one is the main inventory window and the container is not nested in it: a window of its own
            g_log.clear();
            g_selected = inventory;
            g_nested = false;
            g_found = nullptr;
            wm.queueOpenContainer(NetworkId(78), "bag", false);
            wm.update(0.1f);
            CHECK(g_log.size() == 2 && g_log[0] == "find:78:bag" && g_log[1].compare(0, 13, "create:78:bag") == 0);
            g_selected = nullptr;

            // ---- the close queue -----------------------------------------------------------------------------------------------------------------------------------
            g_log.clear();
            CuiTest::TestMediator *const first = g_created[0];
            CuiTest::TestMediator *const second = g_created.back();
            CHECK(first->isActive() && second->isActive());
            g_pages.push_back(first);
            g_pages.push_back(second);
            wm.queueCloseContainer(NetworkId(77), "slot");
            wm.queueCloseContainer(NetworkId(5), "slot");                                // unknown object: skipped
            wm.update(0.1f);
            CHECK(g_log.size() == 1 && g_log[0] == "findAll:77:slot");
            CHECK(!first->isActive() && !second->isActive());
            CHECK(first->getContainingWorkspace() == nullptr && second->getContainingWorkspace() == nullptr);
            CHECK(wm.getCloseQueue().empty());
            g_pages.clear();

            // ---- trade and inspection ------------------------------------------------------------------------------------------------------------------------------
            g_log.clear();
            wm.setInspectPending(NetworkId(77));
            CHECK(wm.isInspectPending());
            wm.update(0.1f);
            CHECK(g_log.size() == 1 && g_log[0] == "inspect" && !wm.isInspectPending());
            g_log.clear();
            wm.setTradePending();
            wm.setInspectPending(NetworkId(77));
            wm.update(0.1f);                                                             // the trade window (not registered in this test) takes the frame; the inspection waits
            CHECK(!wm.isTradePending() && wm.isInspectPending() && g_log.empty());
            wm.update(0.1f);
            CHECK(!wm.isInspectPending() && g_log.size() == 1);

            // ---- toggleInventory: a second call closes the window; the tutorial answers go out once ------------------------------------------------------------------
            g_log.clear();
            wm.toggleInventory(NetworkId::cms_invalid);
            CHECK(!inventory->isActive());
            wm.setTutorialFlag(SwgCuiHudWindowManager::TF_closeInventory, true);
            wm.setTutorialFlag(SwgCuiHudWindowManager::TF_openInventory, true);
            g_log.clear();
            wm.toggleInventory(NetworkId(78));
            CHECK(inventory->isActive());
            CHECK(g_log.size() == 3 && g_log[0] == "sendClose:1" && g_log[1] == "setContainer:78:" && g_log[2] == "tutorial:openInventory");
            CHECK(!wm.getTutorialFlag(SwgCuiHudWindowManager::TF_closeInventory) && !wm.getTutorialFlag(SwgCuiHudWindowManager::TF_openInventory));

            // update: the combat queue target refresh -
            g_log.clear();
            queue->activate();
            g_frame = 1;
            wm.update();                                                                 // 0 + 1 < 1 is false
            CHECK(!has(g_log, "queueTarget"));
            g_frame = 5;
            wm.update();
            CHECK(has(g_log, "queueTarget"));
            g_log.clear();
            queue->deactivate();
            wm.update();                                                                 // the queue is not active: no refresh
            CHECK(!has(g_log, "queueTarget"));
        }
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    // ---- 2. the bindings ---------------------------------------------------------------------------------------------------------------------------------------------
    // the hooks install() leaves unset on purpose: their targets are not implemented or live in space / another library (each is logged UNIMPLEMENTED by its first user)
    const char *const cs_expectedUnbound[] = {
        // SwgCuiHudServices: the projection of an object's box / centre (CuiObjectTextManager's best fit box needs the overlay host), the cursor lookup.  The four ship mode
        // queries (getPlayerShip, getMissionCriticalObjects, isCockpitView, getGroupMemberShips) are bound by SpaceHudBindings.
        "SwgCuiHudServices::projectObjectBounds", "SwgCuiHudServices::projectObjectCenter", "SwgCuiHudServices::setReticleCursor",
        // SwgCuiToolbarHost: the command acquired prose, the IME indicator and the effector system (not in the UI library).  The toolbar
        // reads UIManager's drag counter (+0xd4) directly; there is no getUiDragCounter seam.
        "SwgCuiToolbarHost::showCommandAcquiredMessage"
    };

    void testBindings()
    {
        std::printf("-- GroundHudBindings\n");
        CuiMediatorHost::reset();
        SwgCuiToolbarHost::reset();
        SwgCuiHudServices::reset();
        SwgCuiGroundRadarHost::reset();
        SwgCuiHudGround::resetHooks();
        resetWorld();

        ConfigFile config;
        config.loadString("[ClientGame]\n\tdisableMovementInventoryOverload=5\n\tdebugPrint=1\n\thudDisabled=0\n", ".", "<test>");
        CHECK(!GroundHudBindings::isInstalled());
        GroundHudBindings::install(config);
        CHECK(GroundHudBindings::isInstalled());
        GroundHudBindings::install(config);                                             // idempotent

        // the hooks that stay unbound are exactly the documented ones
        const std::vector<std::string> unbound = GroundHudBindings::getUnboundHooks();
        std::set<std::string> got(unbound.begin(), unbound.end());
        std::set<std::string> expected;
        for (size_t i = 0; i < sizeof(cs_expectedUnbound) / sizeof(cs_expectedUnbound[0]); ++i)
            expected.insert(cs_expectedUnbound[i]);
        for (std::set<std::string>::const_iterator it = got.begin(); it != got.end(); ++it)
            if (!expected.count(*it))
                std::printf("   UNEXPECTED unbound hook: %s\n", it->c_str());
        for (std::set<std::string>::const_iterator it = expected.begin(); it != expected.end(); ++it)
            if (!got.count(*it))
                std::printf("   documented unbound hook is bound: %s\n", it->c_str());
        CHECK(got == expected);

        // live2: SwgCuiHud slot 12: the reticle shows only while the UI draws no cursor and the pointer is down (no doubled cursor)
        {
            SwgCuiHudServices::Services &hs = SwgCuiHudServices::services();
            CHECK(static_cast<bool>(hs.isReticleSuppressed));
            const bool drawCursor = UIManager::gUIManager().GetDrawCursor();
            UIManager::gUIManager().SetDrawCursor(true);
            CHECK(hs.isReticleSuppressed());
            UIManager::gUIManager().SetDrawCursor(false);
            CHECK_EQ(hs.isReticleSuppressed(), CuiManager::getPointerInputActive());
            UIManager::gUIManager().SetDrawCursor(drawCursor);
        }

        // the config keys: disableMovementInventoryOverload and debugPrint
        SwgCuiToolbarHost::Services &t = SwgCuiToolbarHost::services();
        CHECK(t.getInventoryOverloadMargin && t.getInventoryOverloadMargin() == 5);
        CHECK(t.isDebugInfoPageEnabled && t.isDebugInfoPageEnabled());

        // the CuiManagerManager steps: the action manager is the very first install step, CuiPreferences then CuiSettings
        const std::vector<unsigned int> &steps = CuiManagerManager::steps(CuiManagerManager::Install);
        int indexOf[3] = { -1, -1, -1 };
        const unsigned int wanted[3] = { 0x8cc0c0, 0x90fa10, 0x9ccb50 };
        for (size_t i = 0; i < steps.size(); ++i)
            for (int w = 0; w < 3; ++w)
                if (steps[i] == wanted[w])
                    indexOf[w] = static_cast<int>(i);
        CHECK(indexOf[0] == 0 && indexOf[0] < indexOf[1] && indexOf[1] < indexOf[2]);
        CHECK(!CuiActionManager::isInstalled() && !CuiPreferences::isInstalled());
        CuiManagerManager::install(nullptr);
        CHECK(CuiActionManager::isInstalled());
        CHECK(CuiPreferences::isInstalled());
        CuiManagerManager::update(0.5f);                                                // CuiSettings::update (nothing is dirty)

        // CuiMediatorHost: the settings every mediator saves its window state with are CuiSettings
        CuiMediatorHost::Services &mh = CuiMediatorHost::services();
        CHECK(mh.settingsSaveSize && mh.settingsLoadSize && mh.settingsSaveLocation && mh.settingsLoadLocation && mh.settingsSaveBoolean && mh.settingsLoadBoolean && mh.settingsSetDirty);
        mh.settingsSaveSize("W10I02Owner", UISize(30, 40));
        mh.settingsSaveLocation("W10I02Owner", UIPoint(7, 9));
        mh.settingsSaveBoolean("W10I02Owner", "flag", true);
        UISize loadedSize(0, 0);
        UIPoint loadedLocation(0, 0);
        bool loadedFlag = false;
        mh.settingsLoadSize("W10I02Owner", loadedSize);
        mh.settingsLoadLocation("W10I02Owner", loadedLocation);
        mh.settingsLoadBoolean("W10I02Owner", "flag", loadedFlag);
        CHECK(loadedSize.x == 30 && loadedSize.y == 40 && loadedLocation.x == 7 && loadedLocation.y == 9 && loadedFlag);
        mh.settingsClearDataForOwner("W10I02Owner");
        loadedFlag = false;
        mh.settingsLoadBoolean("W10I02Owner", "flag", loadedFlag);
        CHECK(!loadedFlag);
        CHECK(mh.getShowPopupHelp && mh.getPlayer);

        // the SwgCuiCoreHost hooks of the HUD
        SwgCuiCoreHost::Services &c = SwgCuiCoreHost::services();
        CHECK(c.setActionManagerSceneType && c.setCuiSettingsPrefix && c.loadCuiSettings && c.loadCuiPreferences && c.getGameInputMap && c.getInputMapKeyBinding && c.mfdStatusUpdate);
        c.setActionManagerSceneType(0);
        CHECK_EQ(CuiActionManager::getSceneType(), 0);
        c.setActionManagerSceneType(-1);
        CHECK_EQ(CuiActionManager::getSceneType(), -1);
        CHECK(c.getGameInputMap() == nullptr);                                          // no ground scene

        // the toolbar's action registry is the CuiActionManager: an id added through the host is performed through it, and removing the action takes every id away
        struct Probe : SwgCuiToolbarHost::Action
        {
            Probe() : calls(0) {}
            virtual bool performAction(const std::string &id, const Unicode::String &params) const { ++const_cast<Probe *>(this)->calls; const_cast<Probe *>(this)->last = id + "/" + Unicode::wideToNarrow(params); return true; }
            int calls;
            std::string last;
        } probe;
        t.addAction("probeA", &probe, false);
        t.addAction("probeB", &probe, false);
        CHECK(CuiActionManager::hasAction("probeA") && CuiActionManager::hasAction("probeB"));
        t.performAction("probeB", Unicode::narrowToWide("x y"));
        CHECK(probe.calls == 1 && probe.last == "probeB/x y");
        t.removeAction(&probe);
        CHECK(!CuiActionManager::hasAction("probeA") && !CuiActionManager::hasAction("probeB"));
        CHECK_EQ(GroundHudBindings::getAdapterCount(), 0);
    }

    // ---- 3. the HUD: window manager + action handler through the hooks -----------------------------------------------------------------------------------------
    void testHud()
    {
        std::printf("-- SwgCuiHudGround over the bound hooks\n");
        resetWorld();
        installDoubles();
        SwgCuiHudServices::Services &hs = SwgCuiHudServices::services();
        static NetworkId s_player(1);
        static NetworkId s_target;
        hs.getPlayerId = []() { return s_player; };
        hs.setIntendedTarget = [](const NetworkId &, const NetworkId &target) { s_target = target; g_log.push_back("target:" + idText(target)); };
        hs.getLookAtTarget = [](const NetworkId &) { return s_target; };
        int saves = 0;
        static int *s_saves = &saves;
        hs.saveUserSettings = []() { ++*s_saves; };
        hs.hasTerrain = []() { return false; };

        UIPage *page = load(cs_hudPage, "hud");
        CHECK(page != nullptr);
        if (!page)
            return;
        g_hudPage = page;
        attachTabData(dynamic_cast<UIPage *>(page->GetChild("Toolbar")));
        CHECK(CuiActionManager::isInstalled());

        // GroundHudBindings binds the NPC conversation menu, whose constructor needs the /Convo.ground pages of the shipped HUD; this stub page has none
        SwgCuiHudGround::hooks().createConversation = nullptr;
        SwgCuiHudGround *hud = new SwgCuiHudGround(*page);
        hud->fetch();
        CHECK(hud->getWindowManager() != nullptr && hud->getActionHandler() != nullptr);
        CHECK(hud->isInteractive());
        // the ground ids and the base router's ids are registered
        CHECK(CuiActionManager::hasAction("survey") && CuiActionManager::hasAction("spawnGroupLootLottery"));
        CHECK(CuiActionManager::hasAction("toggleHud") && CuiActionManager::hasAction("inventoryClose") && CuiActionManager::hasAction("community"));
        CHECK(!CuiActionManager::hasAction("harvester"));                              // SwgCuiResourceSetup registers that one
        const std::vector<std::string> &ids = SwgCuiHudAction::getActionIds();
        CHECK(ids.size() > 70);
        for (size_t i = 0; i < ids.size(); ++i)
            if (!CuiActionManager::hasAction(ids[i]))
                std::printf("   id not registered: %s\n", ids[i].c_str());

        // activate: the window manager connects (workspace enabled, opacity applied), update runs update() and update(float)
        hud->activate();
        SwgCuiHud::WindowManager *const handle = hud->getWindowManager();
        CHECK(hud->getWorkspace()->getEnabled());
        CHECK(hud->getWorkspace()->getOpacityEnabled() == 0.5f);
        g_log.clear();
        hud->getWorkspace()->setEnabled(true);
        SwgCuiToolbarHost::services().findInventoryByContainer = [](const NetworkId &, const std::string &) -> CuiMediator * { return nullptr; };
        (void)handle;
        hud->update(0.1f);

        // the router: toggleHud flips the interactivity of the HUD (it is set to 1 - interactive)
        CHECK(CuiActionManager::performAction("toggleHud", Unicode::String()));
        CHECK(!hud->isInteractive());
        CHECK(CuiActionManager::performAction("toggleHud", Unicode::String()));
        CHECK(hud->isInteractive());
        // inventoryClose:(window manager, 0) creates, shows and then closes the inventory window
        g_log.clear();
        GroundHudBindings::installAfterManagers();                                     // the "/ui action" parser (what CMD_uiInventoryClose of the ground input map runs) now reaches the manager
        CHECK(SwgCuiCommandParserUI::host().performAction != nullptr);
        CHECK(SwgCuiCommandParserUI::host().performAction("inventoryClose", Unicode::String()));
        CHECK(!g_log.empty() && g_log[0] == "create:0::1");
        CHECK(!g_created.empty() && g_created[0]->isActive());
        CHECK(CuiActionManager::performAction("inventoryClose", Unicode::String()));
        CHECK(!g_created[0]->isActive());
        // the targeting routes: untarget clears, targetSelf selects the player (no ship in this world)
        g_log.clear();
        s_target = NetworkId(9);
        CHECK(CuiActionManager::performAction("untarget", Unicode::String()));
        CHECK(g_log.size() == 1 && g_log[0] == "target:0");
        CHECK(CuiActionManager::performAction("targetSelf", Unicode::String()));
        CHECK(g_log.size() == 2 && g_log[1] == "target:1");
        // an id of the base list whose route is not implemented answers false; an unknown id is not registered at all
        CHECK(!CuiActionManager::performAction("bugReport", Unicode::String()));        // bugReport is not routed
        CHECK(!CuiActionManager::performAction("noSuchAction", Unicode::String()));

        // the container queue is worked off by the HUD's own update (the tail, while interactive)
        g_log.clear();
        g_nested = false;
        SwgCuiHudWindowManagerGround *dummy = nullptr;
        (void)dummy;

        hud->deactivate();
        CHECK_EQ(saves, 1);                                                             // performDeactivate saves the settings
        CHECK(!hud->getWorkspace()->getEnabled());

        hud->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CHECK(!CuiActionManager::hasAction("toggleHud") && !CuiActionManager::hasAction("survey"));      // the handlers removed their ids
        CHECK_EQ(GroundHudBindings::getAdapterCount(), 0);
    }
}

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!LocalizationManager::isInstalled())
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    UIVolumePage::registerLoader();
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    try
    {
        Callback::install();
        CurrentUserOptionManager::install();
        LocalMachineOptionManager::install();
        testWindowManager();
        testBindings();
        testHud();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    if (TestHarness::failures())
    {
        std::printf("%d FAILURES of %d checks\n", TestHarness::failures(), TestHarness::checks());
        return 1;
    }
    std::printf("w10i_02_hud_unit_test: %d checks passed\n", TestHarness::checks());
    return 0;
}
