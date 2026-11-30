// w26_03_untarget_test -- SwgCuiHud::selectTargetRadial and selectTargetTabbed: a click on nothing clears the look-at target when the HUD service
// getTargetNothingUntargets (CuiPreferences, byte, default 1) is true, and keeps it when it is false.  Expectations derived by hand.
#include "CuiMediator.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "TestHarness.h"
#include "W821Support.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W821;

namespace
{
    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { s_reports.push_back(std::string("FATAL ") + text); }

    struct World
    {
        float now = 5.0f;
        NetworkId player, picked, target;
        UIPoint mouse;
        bool untargets = true;
        std::vector<std::string> log;
    };
    World *s_world = nullptr;

    const char *const kHudDoc =
        "<Page Name='top' Size='800,600'><Page Name='hud' Size='800,600'>"
        "<Data Name='CodeData' reticleImage='reticle' selectionBoxPage='box'/>"
        "<Image Name='reticle' Size='32,32'/><Page Name='box' Size='40,40' MinimumSize='24,16' GetsInput='false'><Image Name='corner' Size='8,8' GetsInput='false'/></Page></Page></Page>";

    void install(World &w)
    {
        s_world = &w;
        SwgCuiHudServices::reset();
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        s.getElapsedTime = [] { return s_world->now; };
        s.getPlayerId = [] { return s_world->player; };
        s.isSpace = [] { return false; };
        s.getMouseLocation = [] { return s_world->mouse; };
        s.pickObject = [](const UIPoint &, const NetworkId &) { return s_world->picked; };
        s.projectObjectBounds = [](const NetworkId &, SwgCuiHudServices::ScreenRect &) { return false; };
        s.hasTerrain = [] { return true; };
        s.isShipMode = [] { return false; };
        s.getLookAtTarget = [](const NetworkId &) { return s_world->target; };
        s.getFirstDefender = [](const NetworkId &) { return NetworkId(); };
        s.setIntendedTarget = [](const NetworkId &, const NetworkId &t) { s_world->target = t; s_world->log.push_back("intend:" + std::to_string(t.getValue())); };
        s.getGameColor = [](int index) { return UIColor(static_cast<unsigned char>(index), 0, 0, 255); };
        s.setReticleCursor = [](const std::string &) {};
        s.getSettingsPath = [] { return std::string("login/cluster/name"); };
        s.getTargetNothingUntargets = [] { return s_world->untargets; };
    }

    void collect()
    {
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }

    void run(bool tabbed)
    {
        World world;
        world.player = NetworkId(1);
        install(world);
        SwgCuiHudGround::resetHooks();
        UIPage *page = loadPage(kHudDoc, "hud");
        CHECK(page != nullptr);
        if (!page)
            return;
        struct Wm : SwgCuiHud::WindowManager { void update() override {} };
        Wm *wm = new Wm;
        SwgCuiHudGround::hooks().createWindowManager = [wm](SwgCuiHud &) -> SwgCuiHud::WindowManager * { return wm; };
        SwgCuiHudGround *hud = new SwgCuiHudGround(*page);
        hud->fetch();
        world.mouse = UIPoint(100, 100);
        // the key flavour is chosen by the tab targeting preference: getShowPlayerNames here, like the original test of the key
        SwgCuiHudServices::services().getShowPlayerNames = [tabbed] { return tabbed; };

        for (int pass = 0; pass < 2; ++pass)
        {
            const bool untargets = (pass == 0);
            world.untargets = untargets;
            world.target = NetworkId(5);
            world.picked = NetworkId();                  // nothing under the cursor
            hud->update(0.05f);
            CHECK(hud->getHoveredId() == NetworkId());
            world.log.clear();
            world.now += 1.0f;
            hud->selectTargetKey(true);
            world.now += 0.1f;
            hud->selectTargetKey(false);
            if (untargets)
            {
                CHECK(world.target == NetworkId());      // the click on nothing cleared the target
                CHECK(world.log.size() == 1 && world.log[0] == "intend:" + std::to_string(NetworkId().getValue()));
            }
            else
            {
                CHECK(world.target == NetworkId(5));     // the preference is off: the target stays
                CHECK(world.log.empty());
            }
            hud->selectTargetKey(false);                 // a stray release never selects anything
        }
        hud->release();
        collect();
    }
}

int main()
{
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);
    run(false);   // selectTargetRadial (clears on the press)
    run(true);    // selectTargetTabbed (clears on a quick release)
    for (size_t i = 0; i < s_reports.size(); ++i)
        if (s_reports[i].find("FATAL") == 0)
            std::printf("report: %s\n", s_reports[i].c_str());
    std::printf("w26_03_untarget_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
