// w33_05_pace_unit_test.cpp -- LoadingScreenPace, the loading screen's frames without the frame rate limit's pacing.
//
// Checks, with the real Clock (a simulated performance counter), the real HighFrameRate and the real UIManager pacing hook:
//   1. loadingLimit: the loading's limit for the configured limits (30, 144, 240, 300, none) and loading frame rates (240, 0 = none, below the limit);
//   2. the lift at the original's 30: from the first frame after beginLoading the Clock's limit is 240, the original's pacing is emulated (HighFrameRate::isActive)
//      and the UI clock's pacing hook is installed; from the first frame after endLoading everything is as before (30, not emulated, no hook);
//   3. at 144 (emulated already): the limit is lifted, the emulation and the application's UI hook are left alone; at none / 300: nothing changes;
//      fastLoadingScreenFrameRate=0: no limit while loading;
//   4. the key off (and enabled=0 through install): nothing changes while a scene loads -- the v1.0 path;
//   5. a scene change during a loading (endLoading + beginLoading in one frame) keeps the lift; HighFrameRate not installed: no lift at 30;
//   6. the same loading -- 60 frames that each need one frame (the intro spin's steps) and 5 ms of work -- driven through the real Clock (update, limitFrameRate)
//      and the game loop's per-frame rules (repeated here as Game.cpp and ClientWorld.cpp apply them):
//      the v1.0 path at 30 takes 60 frames of 1/30 s, the improved one 60 frames of 5 ms; the network pump (Game.cpp's
//      0.05 s timer on OriginalPacing), the UI clock (UIManager::Update's pacing hook) and the objects' clock (ClientWorld::update's scheduler milliseconds) keep the
//      v1.0 path's rate per second of real time; a loading of long frames (60 ms of work each) is the same on both paths.
#include "TestHarness.h"

#include "ClientImprovements.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedFoundation.h"
#include "HighFrameRate.h"
#include "LoadingScreenPace.h"
#include "PerThreadData.h"
#include "UIManager.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    // ---- a simulated performance counter (10 MHz) ----------------------------------------------------------------------------------------------------------------
    int64_t g_frequency = 10000000;
    int64_t g_now = 0;
    bool fakeFrequency(int64_t *f) { *f = g_frequency; return true; }
    bool fakeCounter(int64_t *c) { *c = g_now; g_now += 50; return true; }   // 5 us per query (the limiter's spin advances)
    void fakeSleep(unsigned ms) { g_now += g_frequency * ms / 1000; }
    bool fakeWait(double seconds) { g_now += static_cast<int64_t>(seconds * static_cast<double>(g_frequency)); return true; }
    const Clock::Platform kPlatform = { &fakeFrequency, &fakeCounter, &fakeSleep, &fakeWait };
    void advanceSeconds(double seconds) { g_now += static_cast<int64_t>(seconds * static_cast<double>(g_frequency)); }
    double nowSeconds() { return static_cast<double>(g_now) / static_cast<double>(g_frequency); }

    ConfigFile config(const char *text)
    {
        ConfigFile c;
        c.loadString(text, ".", "<w33_05>");
        return c;
    }

    // the application's start-up (ClientMain): HighFrameRate from the configuration, the Clock's limit, the UI clock's pacing hook when emulated
    const UIManager::UpdatePacing s_applicationUiPacing = { &HighFrameRate::beginOriginalPacedUpdate, &HighFrameRate::endOriginalPacedUpdate };
    void startApplication(const char *configuration, float limit)
    {
        LoadingScreenPace::resetForTesting();
        const ConfigFile c = config(configuration);
        HighFrameRate::install(c);
        Clock::setFrameRateLimit(limit);
        HighFrameRate::setEffectiveFrameRateLimit(limit);
        UIManager::SetUpdatePacing(HighFrameRate::isActive() ? &s_applicationUiPacing : nullptr);
        LoadingScreenPace::install(c);
    }

    void frame()
    {
        LoadingScreenPace::frameBegin();
        LoadingScreenPace::frameEnd();
    }

    // ---- 1 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testLoadingLimit()
    {
        std::printf("-- loadingLimit\n");
        CHECK_EQ(LoadingScreenPace::loadingLimit(30.0f, 240), 240.0f);
        CHECK_EQ(LoadingScreenPace::loadingLimit(144.0f, 240), 240.0f);
        CHECK_EQ(LoadingScreenPace::loadingLimit(240.0f, 240), 240.0f);
        CHECK_EQ(LoadingScreenPace::loadingLimit(300.0f, 240), 300.0f);   // never below the configured limit
        CHECK_EQ(LoadingScreenPace::loadingLimit(0.0f, 240), 0.0f);       // none stays none
        CHECK_EQ(LoadingScreenPace::loadingLimit(30.0f, 0), 0.0f);        // fastLoadingScreenFrameRate=0: none while loading
        CHECK_EQ(LoadingScreenPace::loadingLimit(144.0f, 0), 0.0f);
        CHECK_EQ(LoadingScreenPace::loadingLimit(60.0f, 30), 60.0f);      // a loading frame rate below the limit lifts nothing
        CHECK_EQ(LoadingScreenPace::loadingLimit(30.0f, -1), 30.0f);      // the key off (the reader's -1)
        CHECK_EQ(LoadingScreenPace::kDefaultLoadingFrameRate, ClientImprovements::cms_defaultLoadingFrameRate);
    }

    // ---- 2 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testLiftAtThirty()
    {
        std::printf("-- the lift at the original's 30\n");
        startApplication("", 30.0f);
        CHECK(LoadingScreenPace::isFast());
        CHECK_EQ(LoadingScreenPace::getLoadingFrameRate(), 240);
        CHECK(!HighFrameRate::isActive());
        CHECK(UIManager::GetUpdatePacing() == nullptr);
        frame();                                                      // no loading: nothing
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        LoadingScreenPace::beginLoading();
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);                  // the frame that began the loading keeps its state
        CHECK(!LoadingScreenPace::isLifted());
        frame();
        CHECK(LoadingScreenPace::isLifted());
        CHECK(LoadingScreenPace::isPacingSwitched());
        CHECK_EQ(Clock::getFrameRateLimit(), 240.0f);
        CHECK(HighFrameRate::isActive());
        CHECK(UIManager::GetUpdatePacing() != nullptr);
        CHECK(UIManager::GetUpdatePacing()->begin == &HighFrameRate::beginOriginalPacedUpdate);
        frame();
        frame();
        CHECK_EQ(LoadingScreenPace::getNumberOfLifts(), 1);
        LoadingScreenPace::endLoading(4);
        CHECK_EQ(Clock::getFrameRateLimit(), 240.0f);                 // until the next frame
        frame();
        CHECK(!LoadingScreenPace::isLifted());
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK(!HighFrameRate::isActive());
        CHECK(UIManager::GetUpdatePacing() == nullptr);
        const LoadingScreenPace::Statistics &last = LoadingScreenPace::getLastStatistics();
        CHECK(last.fast);
        CHECK_EQ(last.frames, 3);
        CHECK_EQ(last.limit, 240.0f);
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK_EQ(LoadingScreenPace::getNumberOfLifts(), 1);
    }

    // ---- 3 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testOtherLimits()
    {
        std::printf("-- the lift at 144, none, 300; fastLoadingScreenFrameRate=0 / 120\n");
        startApplication("", 144.0f);
        CHECK(HighFrameRate::isActive());
        const UIManager::UpdatePacing *const application = UIManager::GetUpdatePacing();
        CHECK(application == &s_applicationUiPacing);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK(LoadingScreenPace::isLifted());
        CHECK(!LoadingScreenPace::isPacingSwitched());
        CHECK_EQ(Clock::getFrameRateLimit(), 240.0f);
        CHECK(HighFrameRate::isActive());
        CHECK(UIManager::GetUpdatePacing() == application);
        LoadingScreenPace::endLoading(1);
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 144.0f);
        CHECK(HighFrameRate::isActive());
        CHECK(UIManager::GetUpdatePacing() == application);

        for (float limit : { 0.0f, 300.0f })
        {
            startApplication("", limit);
            const bool active = HighFrameRate::isActive();
            LoadingScreenPace::beginLoading();
            frame();
            CHECK(!LoadingScreenPace::isLifted());
            CHECK_EQ(Clock::getFrameRateLimit(), limit);
            CHECK_EQ(HighFrameRate::isActive(), active);
            LoadingScreenPace::endLoading(1);
            frame();
            CHECK_EQ(Clock::getFrameRateLimit(), limit);
            CHECK_EQ(LoadingScreenPace::getNumberOfLifts(), 0);
        }

        startApplication("[ClientImprovements]\nfastLoadingScreenFrameRate=0\n", 30.0f);
        CHECK_EQ(LoadingScreenPace::getLoadingFrameRate(), 0);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 0.0f);
        CHECK(HighFrameRate::isActive());
        LoadingScreenPace::endLoading(1);
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK(!HighFrameRate::isActive());

        startApplication("[ClientImprovements]\nfastLoadingScreenFrameRate=120\n", 144.0f);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK(!LoadingScreenPace::isLifted());                        // 120 is below the configured 144
        CHECK_EQ(Clock::getFrameRateLimit(), 144.0f);
        LoadingScreenPace::endLoading(1);
        frame();
    }

    // ---- 4 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testKeyOff()
    {
        std::printf("-- the key off: the v1.0 path\n");
        const char *const configurations[] = { "[ClientImprovements]\nfastLoadingScreen=0\n", "[ClientImprovements]\nenabled=0\n" };
        for (const char *configuration : configurations)
        {
            startApplication(configuration, 30.0f);
            CHECK(!LoadingScreenPace::isFast());
            LoadingScreenPace::beginLoading();
            for (int i = 0; i < 5; ++i)
            {
                frame();
                CHECK(!LoadingScreenPace::isLifted());
                CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
                CHECK(!HighFrameRate::isActive());
                CHECK(UIManager::GetUpdatePacing() == nullptr);
            }
            LoadingScreenPace::endLoading(5);
            frame();
            CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
            CHECK(!LoadingScreenPace::getLastStatistics().fast);
            CHECK_EQ(LoadingScreenPace::getLastStatistics().frames, 5);   // the measurement runs on both paths
            CHECK_EQ(LoadingScreenPace::getNumberOfLifts(), 0);
        }
        // the key off at 144: nothing either
        startApplication("[ClientImprovements]\nfastLoadingScreen=0\n", 144.0f);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 144.0f);
        LoadingScreenPace::endLoading(1);
        frame();
    }

    // ---- 5 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    void testSceneChangeAndNoPacing()
    {
        std::printf("-- a scene change during the loading; no HighFrameRate\n");
        startApplication("", 30.0f);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 240.0f);
        // ~GroundScene during the loading, then the next scene's init in the same frame
        LoadingScreenPace::endLoading(2);
        LoadingScreenPace::beginLoading();
        frame();
        CHECK(LoadingScreenPace::isLifted());
        CHECK_EQ(Clock::getFrameRateLimit(), 240.0f);
        CHECK(HighFrameRate::isActive());
        CHECK_EQ(LoadingScreenPace::getNumberOfLifts(), 1);           // one lift for both loadings
        LoadingScreenPace::endLoading(3);
        frame();
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK(!HighFrameRate::isActive());

        // without the original's pacing (HighFrameRate removed, as in a host that never installs it) the limit is not lifted at 30
        startApplication("", 30.0f);
        HighFrameRate::remove();
        LoadingScreenPace::beginLoading();
        frame();
        CHECK(!LoadingScreenPace::isLifted());
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK(!HighFrameRate::isActive());
        LoadingScreenPace::endLoading(1);
        frame();
    }

    // ---- 6 ---------------------------------------------------------------------------------------------------------------------------------------------------------
    struct LoadingRun
    {
        double seconds = 0.0;            // real time from the loading's begin to its last frame's end
        double frameSeconds = 0.0;       // the frame times the Clock measured (the time the per-frame systems were given)
        int frames = 0;
        int pumps = 0;
        int uiUpdates = 0;
        int64_t schedulerMs = 0;
        double limiterSeconds = 0.0;
    };

    // `steps` frames of `workSeconds` each, through the real Clock and the per-frame rules of Game::runGameLoopOnce: the network pump (with
    // OriginalPacing), the UI clock's update (UIManager::Update with the installed pacing hook), the objects' scheduler milliseconds (ClientWorld::update)
    LoadingRun runLoading(bool fast, int steps, double workSeconds)
    {
        startApplication(fast ? "" : "[ClientImprovements]\nfastLoadingScreen=0\n", 30.0f);
        Clock::setPlatform(&kPlatform);
        g_now = 50000000;
        Clock::install(true, false);
        Clock::setMinFrameRate(0.0f);
        Clock::setFrameRateLimit(30.0f);
        HighFrameRate::setEffectiveFrameRateLimit(30.0f);
        UIManager::SetUpdatePacing(nullptr);
        Clock::update();
        Clock::limitFrameRate();

        OriginalPacing networkPacing;
        float networkTimer = 0.0f;
        LoadingRun run;
        LoadingScreenPace::beginLoading();
        const double start = nowSeconds();
        for (int i = 0; i < steps; ++i)
        {
            LoadingScreenPace::frameBegin();
            Clock::update();                                                          // Os::update
            const float elapsed = Clock::frameTime();
            run.frameSeconds += elapsed;
            networkTimer += networkPacing.step(elapsed);                              // Game.cpp
            if (networkTimer >= 0.05f)
            {
                networkTimer = 0.0f;
                ++run.pumps;
            }
            const UIManager::UpdatePacing *const ui = UIManager::GetUpdatePacing();   // UIManager::Update
            if (!ui)
                ++run.uiUpdates;
            else if (ui->begin())
            {
                ++run.uiUpdates;
                ui->end(1);
            }
            run.schedulerMs += HighFrameRate::isActive() ? HighFrameRate::stepSchedulerTicks(elapsed) : HighFrameRate::originalSchedulerTicks(elapsed);   // ClientWorld
            advanceSeconds(workSeconds);                                              // the frame's loading work and its draw
            const double beforeLimiter = nowSeconds();
            Clock::limitFrameRate();
            run.limiterSeconds += nowSeconds() - beforeLimiter;
            LoadingScreenPace::frameEnd();
            ++run.frames;
        }
        run.seconds = nowSeconds() - start;
        LoadingScreenPace::endLoading(steps);
        LoadingScreenPace::frameBegin();                                              // the frame after the loading: the configured state again
        CHECK_EQ(Clock::getFrameRateLimit(), 30.0f);
        CHECK(!HighFrameRate::isActive());
        LoadingScreenPace::frameEnd();
        Clock::remove();
        Clock::setPlatform(nullptr);
        return run;
    }

    void testLoadingRhythm()
    {
        std::printf("-- a loading through the real Clock: frames, the network pump, the UI clock, the objects' clock\n");
        // (a) the same loading -- 60 frames of 5 ms of work, each one needed (the intro spin's steps) -- on both paths
        {
            const LoadingRun off = runLoading(false, 60, 0.005);
            const LoadingRun on = runLoading(true, 60, 0.005);
            std::printf("   60 frames of 5 ms: v1.0 %.3f s (limiter %.3f s), improved %.3f s (limiter %.3f s)\n", off.seconds, off.limiterSeconds, on.seconds,
                        on.limiterSeconds);
            CHECK_EQ(off.frames, 60);
            CHECK_EQ(on.frames, 60);
            CHECK(off.seconds > 60 * (1.0 / 30.0) - 0.01);                 // the v1.0 path waits for the 30 frames a second
            CHECK(off.limiterSeconds > 60 * (1.0 / 30.0 - 0.005) - 0.01);
            CHECK(on.seconds < 60 * 0.0053 + 0.01);                       // the improved one is done in the frames' work
            CHECK(on.limiterSeconds < 0.005);
        }
        // (b) the rhythm of the per-frame systems over the same 3 s of real time: 90 frames of the v1.0 path, 600 of the improved one
        {
            const LoadingRun off = runLoading(false, 90, 0.005);
            const LoadingRun on = runLoading(true, 600, 0.005);
            // per second of the time the frames were given (the first frame's time is the frame before the loading's; the last frame's end is not given yet)
            const double offClock = static_cast<double>(off.schedulerMs) / 1000.0 / off.frameSeconds;
            const double onClock = static_cast<double>(on.schedulerMs) / 1000.0 / on.frameSeconds;
            std::printf("   3 s of loading frames: v1.0 %.3f s, %d pumps, %d UI updates, objects' clock %.4f of real time; improved %.3f s, %d pumps, %d UI updates, "
                        "objects' clock %.4f\n", off.seconds, off.pumps, off.uiUpdates, offClock, on.seconds, on.pumps, on.uiUpdates, onClock);
            CHECK(std::fabs(off.frameSeconds - on.frameSeconds) < 0.1);
            CHECK(std::abs(off.pumps - 45) <= 1);                          // the 0.05 s timer: every second frame of 1/30 s, 15 a second
            CHECK(std::abs(on.pumps - off.pumps) <= 2);                    // the same on the improved path's 200 frames a second
            CHECK(std::abs(off.uiUpdates - 90) <= 1);                      // the UI clock once a frame: 30 a second
            CHECK(std::abs(on.uiUpdates - off.uiUpdates) <= 2);
            CHECK(std::fabs(offClock - 0.99) < 0.006);                     // 33 of every 33.33 ms
            CHECK(std::fabs(onClock - offClock) < 0.01);                   // the original's 0.9894
        }
        // (c) a loading of long frames (60 ms of work each, longer than both limits): the same frames, time, pumps and UI updates
        {
            const LoadingRun off = runLoading(false, 60, 0.060);
            const LoadingRun on = runLoading(true, 60, 0.060);
            std::printf("   60 frames of 60 ms: v1.0 %.3f s, %d pumps, %d UI updates, %lld ms; improved %.3f s, %d pumps, %d UI updates, %lld ms\n", off.seconds, off.pumps,
                        off.uiUpdates, static_cast<long long>(off.schedulerMs), on.seconds, on.pumps, on.uiUpdates, static_cast<long long>(on.schedulerMs));
            CHECK(std::fabs(on.seconds - off.seconds) < 0.01);
            // the switch to the original's pacing begins its frames anew: the first frame (the 1/30 s before the loading) is carried, at most one frame of it less
            CHECK(std::abs(on.pumps - off.pumps) <= 1);
            CHECK(std::abs(on.uiUpdates - off.uiUpdates) <= 1);
            CHECK(std::llabs(on.schedulerMs - off.schedulerMs) <= 2);
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    _putenv_s("SWG_FRAME_PROBE", "");
    _putenv_s("SWG_W33_05_FRAME_LOG", "");
    PerThreadData::install();
    ConfigSharedFoundation::Defaults defaults;
    ConfigSharedFoundation::installDefaults(defaults);
    testLoadingLimit();
    testLiftAtThirty();
    testOtherLimits();
    testKeyOff();
    testSceneChangeAndNoPacing();
    testLoadingRhythm();
    LoadingScreenPace::resetForTesting();
    std::printf("w33_05_pace_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
