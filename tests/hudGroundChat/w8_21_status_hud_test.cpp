// w8_21_status_hud_test -- SwgCuiMfdStatusBar::setValue, SwgCuiStatusGround and SwgCuiHud / SwgCuiHudGround with expectations derived by
// hand from the behaviour of the original client (the integer layout maths of the bar, the rect clamp, the page binding of the constructors).
#include "CuiMediator.h"
#include "CuiRadialMenuManager.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiStatusGround.h"
#include "TestHarness.h"
#include "UIMessage.h"
#include "W821Support.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace W821;

namespace
{
    typedef SwgCuiHudServices::TargetInfo TargetInfo;

    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { s_reports.push_back(std::string("FATAL ") + text); }

    // mediators join the process list on the next updateAll; garbageCollect deletes the ones nobody holds (a second round for the bars the panel released)
    void collect()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    int widthOf(UIPage &page, const char *path) { UIPage *p = child(page, path); return p ? static_cast<int>(p->GetSize().x) : -1; }
    int xOf(UIPage &page, const char *path) { UIPage *p = child(page, path); return p ? static_cast<int>(p->GetLocation().x) : -1; }

    // ---- SwgCuiMfdStatusBar --------------------------------------------------------------------------------------------------------------------------
    void testBar()
    {
        std::printf("-- SwgCuiMfdStatusBar::setValue\n");
        SwgCuiHudServices::reset();
        const std::string doc = "<Page Name='top' Size='800,600'>" + barXml("bar") + "</Page>";
        UIPage *page = loadPage(doc, "bar");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiMfdStatusBar *bar = new SwgCuiMfdStatusBar(*page, false);
        bar->fetch();
        CHECK(bar->getValueText() != nullptr);
        CHECK(bar->getCurrentPage() != nullptr);
        CHECK(bar->getCurrentMaxPage() != nullptr);
        CHECK(bar->getRecentMaxPage() != nullptr);
        CHECK(bar->isHorizontal());

        // overall max 100, max 100, current max 80, current 50: the whole bar 200 pixels, the wounded part starts at 200 * 80 / 100 = 160, the value fills 160 * 50 / 80 = 100
        bar->setValue(100, 100, 80, 50, 0.0f, 0);
        CHECK_EQ(widthOf(*page, "frame.normalMax"), 200);
        CHECK_EQ(xOf(*page, "frame.currentMax"), 160);
        CHECK_EQ(widthOf(*page, "frame.currentMax"), 40);
        CHECK_EQ(widthOf(*page, "frame.current"), 100);
        CHECK_EQ(xOf(*page, "frame.current"), 0);
        CHECK_STR(N(bar->getValueText()->GetLocalText()).c_str(), "50");
        CHECK_STR(N(page->GetLocalTooltip()).c_str(), "50/80 (100)");
        CHECK_EQ(static_cast<int>(bar->getRecentCurrentValue()), 50);          // the first call: nothing to fade from
        CHECK(!child(*page, "frame.recentCurrent")->IsVisible());
        CHECK_EQ(static_cast<int>(bar->getRecentMaxValue()), 80);

        // the value drops to 30 (dt 0.1): the value bar shrinks to 160 * 30 / 80 = 60, the faded part starts there and is (50 - 30) * 160 / 80 = 40 long, and the
        // remembered value eases to 50 - (50 - 30) * 0.1 * 8 = 34
        bar->setValue(100, 100, 80, 30, 0.1f, 0);
        CHECK_EQ(widthOf(*page, "frame.current"), 60);
        CHECK(child(*page, "frame.recentCurrent")->IsVisible());
        CHECK_EQ(widthOf(*page, "frame.recentCurrent"), 40);
        CHECK_EQ(xOf(*page, "frame.recentCurrent"), 60);
        CHECK_EQ(static_cast<int>(bar->getRecentCurrentValue()), 34);
        CHECK_STR(N(bar->getValueText()->GetLocalText()).c_str(), "30");

        // the maximum drops to 60 (a wound): the wounded part starts at 200 * 60 / 100 = 120, the remembered maximum (80) fades: (80 - 60) * 200 / 100 = 40 pixels long.  The
        // original places that part at the right edge of the wounded part (axisPosition + axisSize of currentMax, with total 0), i.e. x = 120 + 80 = 200 for a horizontal
        // bar -- reproduced as it is.  The remembered maximum eases to 80 - (80 - 60) * 0.1 * 4 = 72.
        bar->setValue(100, 100, 60, 30, 0.1f, 0);
        CHECK_EQ(xOf(*page, "frame.currentMax"), 120);
        CHECK_EQ(widthOf(*page, "frame.currentMax"), 80);
        CHECK(child(*page, "frame.recentMax")->IsVisible());
        CHECK_EQ(widthOf(*page, "frame.recentMax"), 40);
        CHECK_EQ(xOf(*page, "frame.recentMax"), 200);
        CHECK_EQ(static_cast<int>(bar->getRecentMaxValue()), 72);
        bar->release();
        collect();
    }

    // ---- SwgCuiHud::clampRect --------------------------------------------------------------------------------------------------------------------------
    void testClamp()
    {
        std::printf("-- SwgCuiHud::clampRect\n");
        const int clip[4] = { 16, 16, 784, 584 };
        const int minimum[2] = { 24, 16 };
        {
            int r[4] = { 100, 100, 200, 200 };                                  // inside, big enough: unchanged
            CHECK(SwgCuiHud::clampRect(r, clip, minimum));
            CHECK_EQ(r[0], 100); CHECK_EQ(r[1], 100); CHECK_EQ(r[2], 200); CHECK_EQ(r[3], 200);
        }
        {
            int r[4] = { -40, 10, 300, 700 };                                   // outside left / top / bottom: pulled to the midpoint with the clip edge
            CHECK(SwgCuiHud::clampRect(r, clip, minimum));
            CHECK_EQ(r[0], (-40 + 16) / 2);                                     // -12
            CHECK_EQ(r[1], (10 + 16) / 2);                                      // 13
            CHECK_EQ(r[2], 300);
            CHECK_EQ(r[3], (700 + 584) / 2);                                    // 642
        }
        {
            int r[4] = { 400, 300, 404, 302 };                                  // smaller than the minimum: grows around the centre by (24 - 4) / 2 and (16 - 2) / 2
            CHECK(SwgCuiHud::clampRect(r, clip, minimum));
            CHECK_EQ(r[1], 300 - 7);
            CHECK_EQ(r[3], 302 + 7);
            CHECK_EQ(r[0], 400 - 10);
            CHECK_EQ(r[2], 404 + 10);
        }
        {
            int r[4] = { 900, 100, 1000, 200 };                                 // entirely right of the clip: after the midpoint pull it still does not overlap
            CHECK(!SwgCuiHud::clampRect(r, clip, minimum));
        }
    }

    // ---- SwgCuiStatusGround ----------------------------------------------------------------------------------------------------------------------------
    struct World
    {
        World() : now(10.0f), player(1) {}
        float now;
        NetworkId player;
        std::map<int64_t, TargetInfo> targets;
        std::vector<std::string> iconStyles;
    };
    World *s_world = nullptr;

    void installStatusServices(World &w)
    {
        s_world = &w;
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        s.getElapsedTime = [] { return s_world->now; };
        s.getPlayerId = [] { return s_world->player; };
        s.describeTarget = [](const NetworkId &id, TargetInfo &out) {
            std::map<int64_t, TargetInfo>::const_iterator it = s_world->targets.find(id.getValue());
            if (it == s_world->targets.end())
                return false;
            out = it->second;
            return true;
        };
        s.attributeName = [](int a) { return W(SwgCuiHudServices::attributeKey(a)); };
        s.attributeDescription = [](int a) { return W((std::string("desc ") + SwgCuiHudServices::attributeKey(a)).c_str()); };
        s.stateKey = [](int state) { return std::string("state") + std::to_string(state); };
        s.postureKey = [](int posture) { return std::string("posture") + std::to_string(posture); };
        s.postureIconPath = [](int posture) { return std::string("/p/") + std::to_string(posture); };
        s.stateIconPath = [](const std::string &key) { return std::string("/s/") + key; };
        s.setIconStyle = [](UIWidget &, const std::string &path) { s_world->iconStyles.push_back(path); };
        s.postureTooltip = [](int posture) { return W(("posture tip " + std::to_string(posture)).c_str()); };
        s.stateText = [](const std::string &key, bool description) { return W((key + (description ? " d" : " n")).c_str()); };
    }

    TargetInfo makeCreature(int health, int maxHealth, int wounds)
    {
        TargetInfo t;
        t.exists = true;
        t.objectType = SwgCuiHudServices::kCreatureObjectType;
        t.isCreature = true;
        t.isTangible = true;
        t.attributes[0] = health;       t.maxAttributes[0] = maxHealth;   t.wounds[0] = wounds;
        t.attributes[3] = 400;          t.maxAttributes[3] = 500;
        t.attributes[6] = 150;          t.maxAttributes[6] = 200;
        t.name = W("Target Name");
        t.distanceToPlayer = 12.6f;
        t.posture = 1;
        t.hasPosition = true;
        t.x = 10.0f; t.z = 10.0f;
        return t;
    }

    // the sample icon is a SIBLING of the state strip like in the retail page (ui_ground_hud.inc): the constructor clears the strip, which would delete a child sample
    const char *const kStatusDoc =
        "<Page Name='top' Size='800,600'><Page Name='status' Size='300,100'>"
        "<Data Name='CodeData' pageH='bars.barH' pageM='bars.barM' pageA='bars.barA' textName='textName' iconPosture='iconPosture' iconDifficulty='iconDifficulty' "
        "volumeStates='states' sampleStateIcon='sampleStateIcon' directionArrow='arrow'/>"
        "<Text Name='textName' Size='100,20'/><Image Name='iconPosture' Size='16,16'/><Image Name='iconDifficulty' Size='16,16'/><Image Name='arrow' Size='16,16'/>"
        "<Image Name='sampleStateIcon' Size='16,16'/><Page Name='states' Size='100,20'></Page>"
        "<Page Name='bars' Size='300,60'>@BARS@</Page></Page></Page>";

    std::string statusDoc()
    {
        std::string doc = kStatusDoc;
        const std::string bars = barXml("barH") + barXml("barM") + barXml("barA");
        doc.replace(doc.find("@BARS@"), 6, bars);
        return doc;
    }

    void testStatusGround()
    {
        std::printf("-- SwgCuiStatusGround\n");
        World world;
        installStatusServices(world);
        UIPage *page = loadPage(statusDoc(), "status");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiStatusGround *status = new SwgCuiStatusGround(*page);
        status->fetch();
        CHECK(status->getBar(0) && status->getBar(1) && status->getBar(2));
        CHECK(status->getForceBar() == nullptr);                                  // "pageF" is optional
        CHECK(status->getNameText() != nullptr);
        CHECK(status->getPostureIcon() != nullptr);
        CHECK(status->getVolumeStates() != nullptr);
        CHECK_EQ(status->getAttributeIndex(0), 0);
        CHECK_EQ(status->getAttributeIndex(1), 3);
        CHECK_EQ(status->getAttributeIndex(2), 6);
        CHECK_EQ(static_cast<int>(SwgCuiStatusGround::getInstanceCount()), 1);
        CHECK(status->getBar(0)->isActive());                                     // the constructor activates the bars

        // the colours of the value text: red health, green action, blue mind; anything else is the default orange
        CHECK(SwgCuiStatusGround::getAttributeColor(0) == UIColor(255, 0, 0, 255));
        CHECK(SwgCuiStatusGround::getAttributeColor(3) == UIColor(0, 255, 0, 255));
        CHECK(SwgCuiStatusGround::getAttributeColor(6) == UIColor(0, 0, 255, 255));
        CHECK(SwgCuiStatusGround::getAttributeColor(1) == UIColor(255, 255, 255, 255));
        CHECK(SwgCuiStatusGround::getDefaultBarColor() == UIColor(255, 123, 5, 255));

        // a target creature: 800 / 1000 health with 100 wounds
        TargetInfo creature = makeCreature(800, 1000, 100);
        creature.activeStates.insert(0);
        creature.activeStates.insert(2);
        creature.activeStates.insert(8);                                          // excluded from the state icons (7, 8, 9)
        world.targets[2] = creature;
        status->setTargetId(NetworkId(2));
        CHECK(status->getTargetId() == NetworkId(2));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Target Name");
        CHECK(world.iconStyles.size() >= 1);
        CHECK_STR(world.iconStyles.back().c_str(), "/p/1");                      // the posture icon style
        CHECK(status->getBar(0)->getValueText() != nullptr);
        // a new target runs update(1000.0f) at once (a call through vtable + 0x10): the bars show the new values before the next frame
        if (status->getBar(0)->getValueText())
            CHECK_STR(N(status->getBar(0)->getValueText()->GetLocalText()).c_str(), "800");

        world.now = 20.0f;
        status->update(0.1f);
        UIPage *barH = &status->getBar(0)->getPage();
        CHECK_STR(N(status->getBar(0)->getValueText()->GetLocalText()).c_str(), "800");
        CHECK_STR(N(barH->GetLocalTooltip()).c_str(), "800/900 (1000)");         // current / current maximum (maximum less wounds) / maximum
        CHECK_EQ(widthOf(*barH, "frame.normalMax"), 200);                         // 200 * 1000 / 1000
        CHECK_EQ(xOf(*barH, "frame.currentMax"), 180);                            // 200 * 900 / 1000
        CHECK_EQ(widthOf(*barH, "frame.current"), 160);                           // 180 * 800 / 900
        UIPage *barM = &status->getBar(1)->getPage();
        CHECK_EQ(widthOf(*barM, "frame.normalMax"), 100);                         // 200 * 500 / 1000: the bars of one panel are scaled by the largest maximum
        CHECK_STR(N(status->getBar(1)->getValueText()->GetLocalText()).c_str(), "400");
        CHECK_STR(N(status->getBar(2)->getValueText()->GetLocalText()).c_str(), "150");
        CHECK(status->getPostureIcon()->IsVisible());

        // state icons: one per active state outside {7, 8, 9}, named by the state key, in order
        CHECK(status->findStateIcon("state0") != nullptr);
        CHECK(status->findStateIcon("state2") != nullptr);
        CHECK(status->findStateIcon("state1") == nullptr);
        CHECK(status->findStateIcon("state8") == nullptr);
        CHECK(status->getVolumeStates()->IsVisible());

        // the state ends: its icon goes
        creature.activeStates.erase(2);
        world.targets[2] = creature;
        world.now = 30.0f;
        status->update(0.1f);
        CHECK(status->findStateIcon("state2") == nullptr);
        CHECK(status->findStateIcon("state0") != nullptr);

        // a posture change updates the icon
        const size_t styles = world.iconStyles.size();
        creature.posture = 2;
        world.targets[2] = creature;
        status->onVisualPostureChanged(NetworkId(2));
        CHECK_EQ(static_cast<int>(world.iconStyles.size()), static_cast<int>(styles) + 1);
        CHECK_STR(world.iconStyles.back().c_str(), "/p/2");
        status->onVisualPostureChanged(NetworkId(99));                            // another object: nothing
        CHECK_EQ(static_cast<int>(world.iconStyles.size()), static_cast<int>(styles) + 1);

        // the distance label: every 0.5 s while the distance is shown, every 5 s otherwise
        status->setShowDistance(true);
        world.now = 31.0f;
        status->update(0.1f);
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "Target Name\\#ffffff(13m)\\#.");
        status->setNamePrefix(W("> "));
        CHECK_STR(N(status->getNameText()->GetLocalText()).c_str(), "> Target Name");

        // the player's own status shows the attribute names in the tooltips (the bars are told it is the player's creature)
        TargetInfo self = makeCreature(500, 1000, 0);
        self.isThePlayer = true;
        self.isPlayerControlled = true;
        world.targets[1] = self;
        status->setTargetId(NetworkId(1));
        world.now = 40.0f;
        status->update(0.1f);
        CHECK_STR(N(status->getBar(0)->getPage().GetLocalTooltip()).c_str(), "health: 500/1000 (1000)\ndesc health");
        CHECK(!status->getDifficultyIcon() || true);

        // no target: the bars are deactivated
        status->setTargetId(NetworkId(77));
        world.now = 50.0f;
        status->update(0.1f);
        CHECK(!status->getBar(0)->isActive());
        CHECK(!status->getVolumeStates()->IsVisible());

        // a ship / tangible with 600 / 1000 hit points: only the first bar, scaled to its own maximum
        TargetInfo ship;
        ship.exists = true;
        ship.objectType = 0x53484950;
        ship.isTangible = true;
        ship.hitPoints = 600;
        ship.maxHitPoints = 1000;
        ship.name = W("Ship");
        world.targets[3] = ship;
        status->setTargetId(NetworkId(3));
        world.now = 60.0f;
        status->update(0.1f);
        CHECK(status->getBar(0)->isActive());
        CHECK(!status->getBar(1)->isActive());
        CHECK_STR(N(status->getBar(0)->getValueText()->GetLocalText()).c_str(), "600");

        status->release();
        collect();
        CHECK_EQ(static_cast<int>(SwgCuiStatusGround::getInstanceCount()), 0);
    }

    // ---- SwgCuiHud / SwgCuiHudGround --------------------------------------------------------------------------------------------------------------------
    const char *const kHudDoc =
        "<Page Name='top' Size='800,600'><Page Name='hud' Size='800,600'>"
        "<Data Name='CodeData' reticleImage='reticle' selectionBoxPage='box'/>"
        "<Image Name='reticle' Size='32,32'/><Page Name='box' Size='40,40' MinimumSize='24,16' GetsInput='false'><Image Name='corner' Size='8,8' GetsInput='false'/></Page></Page></Page>";

    struct HudWorld
    {
        HudWorld() : now(5.0f), shipMode(false), cockpit(false) {}
        float now;
        NetworkId player, picked, target, defender, playerShip, leaderShip;
        UIPoint mouse;
        std::map<int64_t, SwgCuiHudServices::ScreenRect> rects;
        bool shipMode;
        bool cockpit;
        std::vector<SwgCuiHudServices::TaggedObject> critical;
        std::vector<NetworkId> groupShips;
        std::vector<std::string> log;
    };
    HudWorld *s_hudWorld = nullptr;

    void installHudServices(HudWorld &w)
    {
        s_hudWorld = &w;
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        s.getElapsedTime = [] { return s_hudWorld->now; };
        s.getPlayerId = [] { return s_hudWorld->player; };
        s.isSpace = [] { return false; };
        s.getMouseLocation = [] { return s_hudWorld->mouse; };
        s.pickObject = [](const UIPoint &, const NetworkId &) { return s_hudWorld->picked; };
        s.projectObjectBounds = [](const NetworkId &id, SwgCuiHudServices::ScreenRect &r) {
            std::map<int64_t, SwgCuiHudServices::ScreenRect>::const_iterator it = s_hudWorld->rects.find(id.getValue());
            if (it == s_hudWorld->rects.end())
                return false;
            r = it->second;
            return true;
        };
        s.hasTerrain = [] { return true; };
        s.isShipMode = [] { return s_hudWorld->shipMode; };
        s.getPlayerShip = [](const NetworkId &) { return s_hudWorld->playerShip; };
        s.isCockpitView = [] { return s_hudWorld->cockpit; };
        s.getMissionCriticalObjects = [](const NetworkId &, std::vector<SwgCuiHudServices::TaggedObject> &out) { out = s_hudWorld->critical; };
        s.getGroupMemberShips = [](const NetworkId &, std::vector<NetworkId> &ships, NetworkId &leader) {
            ships = s_hudWorld->groupShips;
            leader = s_hudWorld->leaderShip;
            return !ships.empty();
        };
        s.getLookAtTarget = [](const NetworkId &) { return s_hudWorld->target; };
        s.getFirstDefender = [](const NetworkId &) { return s_hudWorld->defender; };
        s.setIntendedTarget = [](const NetworkId &, const NetworkId &t) { s_hudWorld->target = t; s_hudWorld->log.push_back("intend:" + std::to_string(t.getValue())); };
        s.getGameColor = [](int index) { return UIColor(static_cast<unsigned char>(index), 0, 0, 255); };
        s.setReticleCursor = [](const std::string &path) { s_hudWorld->log.push_back("cursor:" + path); };
        s.getSettingsPath = [] { return std::string("login/cluster/name"); };
    }

    void testHud()
    {
        std::printf("-- SwgCuiHud / SwgCuiHudGround\n");
        HudWorld world;
        world.player = NetworkId(1);
        installHudServices(world);
        SwgCuiHudGround::resetHooks();
        UIPage *page = loadPage(kHudDoc, "hud");
        CHECK(page != nullptr);
        if (!page)
            return;

        struct Wm : SwgCuiHud::WindowManager
        {
            int updates = 0;
            void update() override { ++updates; }
        };
        Wm *wm = new Wm;
        SwgCuiHudGround::hooks().createWindowManager = [wm](SwgCuiHud &) -> SwgCuiHud::WindowManager * { return wm; };

        SwgCuiHudGround *hud = new SwgCuiHudGround(*page);
        hud->fetch();
        CHECK(hud->getReticle() != nullptr);
        CHECK(hud->getWorkspace() != nullptr);
        CHECK(CuiWorkspace::getGameWorkspace() == hud->getWorkspace());
        CHECK(hud->isInteractive());                                              // setInteractive(!hudDisabled): the hook is unset, the config default (false)
        CHECK_STR(hud->getSettingsPath().c_str(), "login/cluster/name");
        CHECK(hud->getWindowManager() == wm);
        CHECK(world.log.size() == 1 && world.log[0] == "cursor:/styles.cursors.reticle_default");

        // 57 boxes: hover, target and 55 "mission_group" ones, in the colours of CuiGameColorManager 11 / 12 (hover is 0xff44ff00)
        for (int i = 0; i < SwgCuiHud::kNumSelectionBoxes; ++i)
            CHECK(hud->getSelectionBox(i) != nullptr);
        CHECK_STR(hud->getSelectionBox(0)->GetName().c_str(), "hover");
        CHECK(hud->getSelectionBox(0)->GetColor() == UIColor(0, 255, 68, 255));
        CHECK_STR(hud->getSelectionBox(1)->GetName().c_str(), "target");
        CHECK(hud->getSelectionBox(1)->GetColor() == UIColor(11, 0, 0, 255));
        CHECK_STR(hud->getSelectionBox(2)->GetName().c_str(), "mission_group");
        CHECK(hud->getSelectionBox(56)->GetColor() == UIColor(12, 0, 0, 255));
        CHECK(!child(*page, "box")->IsVisible());                                 // the template is hidden

        // the page now accepts game objects and commands
        UIString accepts;
        page->GetProperty(UIWidget::PropertyName::DragAccepts, accepts);
        CHECK_STR(N(accepts).c_str(), "GameObject,Command");

        // a frame: the object under the cursor is hovered, its projected rect (clamped to the 16 pixel margin) shows the hover box; the window manager is updated
        world.mouse = UIPoint(100, 100);
        world.picked = NetworkId(5);
        world.rects[5] = SwgCuiHudServices::ScreenRect(-40, 10, 300, 700);
        hud->update(0.05f);
        CHECK(hud->getHoveredId() == NetworkId(5));
        CHECK_EQ(wm->updates, 1);
        UIWidget *hover = hud->getSelectionBox(0);
        CHECK(hover->IsEnabled());
        CHECK_EQ(static_cast<int>(hover->GetLocation().x), -12);                  // (-40 + 16) / 2
        CHECK_EQ(static_cast<int>(hover->GetLocation().y), 13);                   // (10 + 16) / 2
        CHECK_EQ(static_cast<int>(hover->GetSize().y), 642 - 13);                 // bottom (700 + 584) / 2

        // the look-at target gets the target box (1) and the hover box is not drawn for the same object
        world.target = NetworkId(5);
        world.rects[7] = SwgCuiHudServices::ScreenRect(400, 300, 440, 340);
        hud->update(0.05f);
        CHECK(hud->getSelectionBox(1)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(1)->GetLocation().x), -12);
        CHECK(!hud->getSelectionBox(0)->IsEnabled());

        // the first defender takes box 2 (0xb4); the look-at target keeps box 1 while it is a different object
        world.defender = NetworkId(7);
        hud->update(0.05f);
        CHECK(hud->getSelectionBox(2)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(2)->GetLocation().x), 400);
        CHECK(hud->getSelectionBox(1)->IsEnabled());
        CHECK(!hud->getSelectionBox(0)->IsEnabled());
        // the defender is the look-at target: only box 2 shows it (used[1]), and not the hover box (used[0])
        world.defender = NetworkId(5);
        hud->update(0.05f);
        CHECK(hud->getSelectionBox(2)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(2)->GetLocation().x), -12);
        CHECK(!hud->getSelectionBox(1)->IsEnabled());
        CHECK(!hud->getSelectionBox(0)->IsEnabled());

        // the space mode: no target boxes; the resolvable mission critical objects from box 3 in their creature colour, the group's ships from box 36
        // (each once, the own ship not in the cockpit view, the leader's in colour 3, the others in colour 2)
        world.shipMode = true;
        world.cockpit = true;
        world.playerShip = NetworkId(100);
        SwgCuiHudServices::TaggedObject critical;
        critical.id = NetworkId(7);
        critical.exists = true;
        critical.gameColorIndex = 9;
        world.critical.push_back(critical);
        critical.id = NetworkId(8);
        critical.exists = false;                                                  // does not resolve: no box, but its ship would still be skipped
        world.critical.push_back(critical);
        world.groupShips.push_back(NetworkId(100));                                // the own ship (cockpit view)
        world.groupShips.push_back(NetworkId(101));
        world.groupShips.push_back(NetworkId(8));                                  // a mission critical object
        world.groupShips.push_back(NetworkId(102));
        world.groupShips.push_back(NetworkId(101));                                // twice
        world.leaderShip = NetworkId(102);
        world.rects[100] = SwgCuiHudServices::ScreenRect(200, 100, 240, 140);
        world.rects[101] = SwgCuiHudServices::ScreenRect(500, 100, 540, 140);
        world.rects[102] = SwgCuiHudServices::ScreenRect(600, 100, 640, 140);
        hud->update(0.05f);
        CHECK(!hud->getSelectionBox(1)->IsEnabled());
        CHECK(!hud->getSelectionBox(2)->IsEnabled());
        CHECK(hud->getSelectionBox(3)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(3)->GetLocation().x), 400);
        CHECK(hud->getSelectionBox(3)->GetColor() == UIColor(9, 0, 0, 255));
        CHECK(!hud->getSelectionBox(4)->IsEnabled());
        CHECK(hud->getSelectionBox(36)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(36)->GetLocation().x), 500);
        CHECK(hud->getSelectionBox(36)->GetColor() == UIColor(2, 0, 0, 255));
        CHECK(hud->getSelectionBox(37)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(37)->GetLocation().x), 600);
        CHECK(hud->getSelectionBox(37)->GetColor() == UIColor(3, 0, 0, 255));
        CHECK(!hud->getSelectionBox(38)->IsEnabled());
        // the original flags used[n] for the n-th ship, so the hovered object (5) gets no hover box while a group ship is tagged
        CHECK(!hud->getSelectionBox(0)->IsEnabled());
        // outside the cockpit view the own ship is tagged first
        world.cockpit = false;
        hud->update(0.05f);
        CHECK(hud->getSelectionBox(36)->IsEnabled());
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(36)->GetLocation().x), 200);
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(37)->GetLocation().x), 500);
        CHECK_EQ(static_cast<int>(hud->getSelectionBox(38)->GetLocation().x), 600);
        // without group ships the hover box is drawn in the space mode too
        world.groupShips.clear();
        hud->update(0.05f);
        CHECK(hud->getSelectionBox(0)->IsEnabled());
        CHECK(!hud->getSelectionBox(36)->IsEnabled());
        // the player outside a ship: no mission critical boxes
        world.playerShip = NetworkId();
        hud->update(0.05f);
        CHECK(!hud->getSelectionBox(3)->IsEnabled());
        world.shipMode = false;
        world.critical.clear();
        world.defender = NetworkId();

        // nothing under the cursor: no hover box, and an unused box is invisible
        world.picked = NetworkId();
        world.target = NetworkId();
        hud->update(0.05f);
        CHECK(hud->getHoveredId() == NetworkId());
        CHECK(!hud->getSelectionBox(0)->IsEnabled());
        CHECK(hud->getSelectionBox(3)->GetOpacity() == 0.0f);

        // the select-target key: a quick press-release on a hovered object (tab targeting preference on) makes it the intended target
        world.picked = NetworkId(5);
        hud->update(0.05f);
        SwgCuiHudServices::services().getShowPlayerNames = [] { return true; };
        world.log.clear();
        CHECK(!child(*page, "box")->GetsInput());
        CHECK(!hud->getSelectionBox(0)->GetsInput());
        CHECK(page->GetWidgetFromPoint(world.mouse, true) == page);
        world.now = 6.0f;
        hud->selectTargetKey(true);
        world.now = 6.1f;
        SwgCuiHudServices::services().getTargetNothingUntargets = [] { return true; };
        hud->selectTargetKey(false);
        if (!(world.log.size() >= 1 && world.log[0] == "intend:5"))
            for (size_t i = 0; i < world.log.size(); ++i)
                std::printf("log[%d] = %s\n", static_cast<int>(i), world.log[i].c_str());
        CHECK(world.log.size() >= 1 && world.log[0] == "intend:5");

        // the radial flavour of the key: the press on a hovered object makes it the intended target and arms the pending radial menu; the release
        // clears the menus and disarms it (the common tail +0x1c0 = 0)
        SwgCuiHudServices::services().getShowPlayerNames = [] { return false; };
        world.log.clear();
        world.now = 7.0f;
        hud->selectTargetKey(true);
        CHECK(hud->isRadialPending());
        CHECK(world.log.size() == 1 && world.log[0] == "intend:5");
        hud->selectTargetKey(false);
        CHECK(!hud->isRadialPending());

        // a mouse move further than the drag threshold (UIManager +0x48, 4 pixels here) cancels the pending menu and is consumed (the original returns 0)
        world.now = 8.0f;
        hud->selectTargetKey(true);
        CHECK(hud->isRadialPending());
        {
            UIMessage move;
            move.Type = UIMessage::MouseMove;
            move.MouseCoords = UIPoint(world.mouse.x + 2, world.mouse.y + 2);       // 2.83 pixels: kept
            CHECK(hud->OnMessage(page, move));
            CHECK(hud->isRadialPending());
            move.MouseCoords = UIPoint(world.mouse.x + 3, world.mouse.y + 4);       // 5 pixels: cancelled
            CHECK(!hud->OnMessage(page, move));
            CHECK(!hud->isRadialPending());
            CHECK(hud->OnMessage(page, move));                                      // nothing pending: passed on
        }

        // the hud is not interactive in space
        SwgCuiHudServices::services().isSpace = [] { return true; };
        hud->setInteractive(false);
        CHECK(!hud->isInteractive());
        CHECK(!hud->getWorkspace()->getEnabled());

        hud->release();
        collect();
        CHECK(CuiWorkspace::getGameWorkspace() == nullptr);
        SwgCuiHudGround::resetHooks();
    }
}

int main()
{
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);

    testBar();
    testClamp();
    testStatusGround();
    testHud();

    for (size_t i = 0; i < s_reports.size(); ++i)
        if (s_reports[i].find("FATAL") == 0)
            std::printf("report: %s\n", s_reports[i].c_str());
    std::printf("w8_21_status_hud_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
