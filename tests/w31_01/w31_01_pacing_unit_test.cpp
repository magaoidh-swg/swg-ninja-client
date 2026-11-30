// w31_01_pacing_unit_test.cpp -- the pieces of the high frame rate improvement that need no client: the [ClientImprovements] keys,
// the frames of the original's 30 frames a second pacing (OriginalPacing, HighFrameRate::onClockUpdate through the real Clock::update), the UI clock's pacing
// hooks with the frame time override, the per-frame smoothing factor, the improved frame limiter of Clock::limitFrameRate against the original one on
// a simulated counter, and the frame probe.  The expectations come from the original's arithmetic (WinMain's 30 frames a second, the limiter's target
// of frequency / limit ticks, its Sleep while more than 2 ms are left) and from the rule documented in HighFrameRate.h, never from the implementation's output.
#include "TestHarness.h"

#include "Clock.h"
#include "ConfigFile.h"
#include "ConfigSharedFoundation.h"
#include "HighFrameRate.h"
#include "PerThreadData.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    const double kFrame = OriginalPacing::kFrameSeconds;   // 1/30 s + 20 us (HighFrameRate.h)

    // ---- a simulated performance counter (10 MHz) --------------------------------------------------------------------------------------------------------------
    int64_t g_frequency = 10000000;
    int64_t g_now = 0;
    int64_t g_stepPerQuery = 0;          // the counter advances this much per query (the spin's cost)
    int64_t g_wakeLateness = 0;          // a wait ends this much after the time asked for
    std::vector<unsigned> g_sleeps;
    std::vector<double> g_waits;

    bool fakeFrequency(int64_t *f) { *f = g_frequency; return true; }
    bool fakeCounter(int64_t *c) { *c = g_now; g_now += g_stepPerQuery; return true; }
    void fakeSleep(unsigned ms) { g_sleeps.push_back(ms); g_now += g_frequency * ms / 1000; }
    bool fakeWait(double seconds) { g_waits.push_back(seconds); g_now += static_cast<int64_t>(seconds * static_cast<double>(g_frequency)) + g_wakeLateness; return true; }
    const Clock::Platform kWithTimer = { &fakeFrequency, &fakeCounter, &fakeSleep, &fakeWait };
    const Clock::Platform kWithoutTimer = { &fakeFrequency, &fakeCounter, &fakeSleep, nullptr };

    void advanceSeconds(double seconds) { g_now += static_cast<int64_t>(seconds * static_cast<double>(g_frequency)); }

    ConfigFile config(const char *text)
    {
        ConfigFile c;
        c.loadString(text, ".", "<test>");
        return c;
    }

    // ---- 1. the keys ---------------------------------------------------------------------------------------------------------------------------------------------
    void testSettings()
    {
        std::printf("-- [ClientImprovements] enabled / frameRateLimit / framePacing\n");
        HighFrameRate::Settings s = HighFrameRate::readSettings(config(""));
        CHECK(s.improvementsEnabled);                 // on by default on this branch
        CHECK(!s.frameRateLimitGiven);
        CHECK(s.framePacing);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nenabled=0\n"));
        CHECK(!s.improvementsEnabled);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=120\nframePacing=0\n"));
        CHECK(s.frameRateLimitGiven && s.frameRateLimit == 120.0f);
        CHECK(!s.framePacing);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=auto\n"));
        CHECK(!s.frameRateLimitGiven);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=-1\n"));
        CHECK(!s.frameRateLimitGiven);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=0\n"));
        CHECK(s.frameRateLimitGiven && s.frameRateLimit == 0.0f);   // no limit
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=5000\n"));
        CHECK(s.frameRateLimitGiven && s.frameRateLimit == 1000.0f);
        // not a number: the default (atof would have made it 0, an unlimited client)
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=fast\n"));
        CHECK(!s.frameRateLimitGiven);
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=90.5\n"));
        CHECK(s.frameRateLimitGiven && s.frameRateLimit == 90.5f);

        HighFrameRate::Settings d;
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 165), 144.0f);   // the display's refresh rate, at most 144
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 144), 144.0f);
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 75), 75.0f);
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 60), 60.0f);
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 0), 60.0f);      // not known
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 24), 60.0f);
        d.frameRateLimitGiven = true;
        d.frameRateLimit = 90.0f;
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 165), 90.0f);
        d.improvementsEnabled = false;
        CHECK_EQ(HighFrameRate::resolveFrameRateLimit(d, 165), 30.0f);    // off: WinMain's 30

        // the keys come through the shared reader; with enabled=0 frameRateLimit is not read
        s = HighFrameRate::readSettings(config("[ClientImprovements]\nenabled=0\nframeRateLimit=120\nframePacing=0\n"));
        CHECK(!s.improvementsEnabled);
        CHECK(!s.frameRateLimitGiven);
        // the Clock's limit of a run (ClientMain): --frame-rate-limit, then a frameRateLimit given (every run, an automated one too), then an automated run's
        // none, then the interactive default; with the improvements off the v1.0 choice (WinMain's 30 interactive, none automated, --frame-rate-limit)
        {
            const float winMain = 30.0f;
            HighFrameRate::Settings on;
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(on, 165, false, 0.0f, false, winMain), 144.0f);
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(on, 75, false, 0.0f, false, winMain), 75.0f);
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(on, 165, false, 0.0f, true, winMain), 0.0f);      // automated: none, as before
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(on, 165, true, 120.0f, true, winMain), 120.0f);   // --frame-rate-limit decides
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(on, 165, true, 30.0f, false, winMain), 30.0f);
            HighFrameRate::Settings given = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=30\n"));
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(given, 165, false, 0.0f, true, winMain), 30.0f);    // frameRateLimit=30: an automated run at 30 too
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(given, 165, false, 0.0f, false, winMain), 30.0f);
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(given, 165, true, 8.0f, true, winMain), 8.0f);      // the command line still decides
            given = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=0\n"));
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(given, 165, false, 0.0f, false, winMain), 0.0f);    // 0: no limit
            given = HighFrameRate::readSettings(config("[ClientImprovements]\nframeRateLimit=auto\n"));
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(given, 165, false, 0.0f, true, winMain), 0.0f);     // auto = not given: an automated run has none
            const HighFrameRate::Settings off = HighFrameRate::readSettings(config("[ClientImprovements]\nenabled=0\nframeRateLimit=120\n"));
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(off, 165, false, 0.0f, false, winMain), 30.0f);    // v1.0: WinMain's
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(off, 165, false, 0.0f, true, winMain), 0.0f);      // v1.0 automated: none
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(off, 165, true, 60.0f, true, winMain), 60.0f);
            HighFrameRate::Settings offGiven = off;     // a hand-made one: the key is ignored while the improvements are off
            offGiven.frameRateLimitGiven = true;
            offGiven.frameRateLimit = 120.0f;
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(offGiven, 165, false, 0.0f, true, winMain), 0.0f);
            CHECK_EQ(HighFrameRate::chooseFrameRateLimit(offGiven, 165, false, 0.0f, false, winMain), 30.0f);
        }

        // the emulation is on when the improvements are on and the limit is not the original's 30; the improved limiter follows framePacing
        HighFrameRate::install(config(""));
        HighFrameRate::setEffectiveFrameRateLimit(120.0f);
        CHECK(HighFrameRate::isActive());
        CHECK(HighFrameRate::isFramePacingActive());
        CHECK(Clock::isImprovedFramePacing());
        HighFrameRate::setEffectiveFrameRateLimit(0.0f);
        CHECK(HighFrameRate::isActive());                 // no limit at all: still above 30
        HighFrameRate::setEffectiveFrameRateLimit(30.0f);
        CHECK(!HighFrameRate::isActive());                // --frame-rate-limit original / frameRateLimit=30
        CHECK(HighFrameRate::isFramePacingActive());
        HighFrameRate::install(config("[ClientImprovements]\nenabled=0\nframeRateLimit=144\n"));
        HighFrameRate::setEffectiveFrameRateLimit(144.0f);
        CHECK(!HighFrameRate::isImprovementsEnabled());
        CHECK(!HighFrameRate::isActive());                // enabled=0 turns every part off
        CHECK(!HighFrameRate::isFramePacingActive());
        CHECK(!Clock::isImprovedFramePacing());
        CHECK_EQ(HighFrameRate::getConfiguredFrameRateLimit(), 30.0f);
        HighFrameRate::install(config("[ClientImprovements]\nframePacing=0\n"));
        HighFrameRate::setEffectiveFrameRateLimit(144.0f);
        CHECK(HighFrameRate::isActive());
        CHECK(!HighFrameRate::isFramePacingActive());
        HighFrameRate::remove();
        CHECK(!HighFrameRate::isActive());
    }

    // ---- 2. the frames of the original's pacing --------------------------------------------------------------------------------------------------------------------
    struct PacingRun
    {
        int frames = 0;
        int ended = 0;
        double realSeconds = 0.0;
        double pacedSeconds = 0.0;
        double carry = 0.0;
        bool allOnGrid = true;        // every original frame of a short frame is exactly 1/30 s
    };

    PacingRun pace(double rate, double seconds, double jitter)
    {
        PacingRun r;
        double carry = 0.0;
        uint32_t lcg = 777;
        const int count = static_cast<int>(rate * seconds);
        for (int i = 0; i < count; ++i)
        {
            lcg = lcg * 1103515245u + 12345u;
            const double u = static_cast<double>((lcg >> 16) & 0x7fff) / 32767.0 - 0.5;
            const float dt = static_cast<float>((1.0 / rate) * (1.0 + jitter * u));
            bool ended = false;
            const float t = OriginalPacing::advance(carry, dt, ended);
            ++r.frames;
            r.realSeconds += dt;
            r.pacedSeconds += t;
            if (ended)
            {
                ++r.ended;
                if (static_cast<double>(dt) < kFrame && t != static_cast<float>(kFrame))
                    r.allOnGrid = false;
            }
            else if (t != 0.0f)
                r.allOnGrid = false;
        }
        r.carry = carry;
        return r;
    }

    void testOriginalPacing()
    {
        std::printf("-- OriginalPacing: the frames the original's 30 frames a second limiter makes of a stream of frame times\n");
        const double rates[] = { 45.0, 60.0, 90.0, 120.0, 144.0, 240.0, 1000.0 };
        for (const double rate : rates)
        {
            const PacingRun r = pace(rate, 20.0, 0.2);   // 20 s, frame times +-10 %
            const double perSecond = r.ended / r.realSeconds;
            std::printf("  %6.0f frames a second: %d frames -> %d original frames in %.3f s (%.2f a second); paced time %.6f s + carry %.6f s\n", rate, r.frames,
                        r.ended, r.realSeconds, perSecond, r.pacedSeconds, r.carry);
            CHECK(std::fabs(perSecond - 1.0 / kFrame) <= 0.05);                       // 29.98 a second whatever the frame rate
            CHECK(std::fabs(r.pacedSeconds + r.carry - r.realSeconds) < 1e-4);         // no time is lost or made up
            CHECK(r.allOnGrid);                                                         // each one exactly 1/30 s + 20 us
            CHECK(r.carry < kFrame);
        }
        {
            // at the original's own rate every frame is one original frame (the limiter's frames are at least 1/30 s long)
            const PacingRun r = pace(29.9, 10.0, 0.0);
            CHECK_EQ(r.ended, r.frames);
        }
        {
            // a frame of exactly 1/30 s is just short of the original's (the limiter's frames are longer): it is carried
            double c = 0.0;
            bool e = false;
            CHECK_EQ(OriginalPacing::advance(c, static_cast<float>(1.0 / 30.0), e), 0.0f);
            CHECK(!e);
            // a hitch is one frame, as the original would draw it: 0.3 s after 10 ms of carried time gives one original frame of 0.31 s
            double carry = 0.0;
            bool ended = false;
            CHECK_EQ(OriginalPacing::advance(carry, 0.010f, ended), 0.0f);
            CHECK(!ended);
            const float t = OriginalPacing::advance(carry, 0.3f, ended);
            CHECK(ended);
            CHECK(std::fabs(t - 0.31f) < 1e-6f);
            CHECK_EQ(carry, 0.0);
            // a frame without time moves nothing
            CHECK_EQ(OriginalPacing::advance(carry, 0.0f, ended), 0.0f);
            CHECK(!ended);
        }
        {
            // inactive (the v1.0 path): step() is the frame time itself, bit for bit, and keeps no state
            HighFrameRate::setActiveForTesting(false);
            OriginalPacing p;
            const float values[] = { 0.0f, 0.0083333f, 0.0333334f, 0.25f, 1.0e-7f };
            for (const float v : values)
                CHECK(p.step(v) == v);
            CHECK_EQ(p.getCarry(), 0.0);
            HighFrameRate::setActiveForTesting(true);
            CHECK_EQ(p.step(0.008f), 0.0f);
            CHECK(p.getCarry() > 0.0);
            HighFrameRate::setActiveForTesting(false);
        }
    }

    // ---- 3. Clock::update feeds the global frame; the UI clock's pacing hooks and the frame time override --------------------------------------------------------
    void testClockAndUiPacing()
    {
        std::printf("-- Clock::update -> HighFrameRate::onClockUpdate; beginOriginalPacedUpdate / endOriginalPacedUpdate\n");
        Clock::setPlatform(&kWithTimer);
        g_now = 1000000;
        g_stepPerQuery = 0;
        Clock::install(true, false);
        Clock::setMinFrameRate(0.0f);

        // v1.0 path: every frame is an original frame, the UI pacing answers true every time (it is not installed then anyway)
        HighFrameRate::setActiveForTesting(false);
        advanceSeconds(1.0 / 120.0);
        Clock::update();
        CHECK(HighFrameRate::originalFrameEnded());
        CHECK_EQ(HighFrameRate::originalFrameTime(), Clock::frameTime());

        // improved: 120 frames a second -> an original frame every fourth frame (now and then the fifth), the UI updates on exactly those, once each
        HighFrameRate::setActiveForTesting(true);
        int ended = 0, uiUpdates = 0, doubleUpdates = 0, overrideMismatches = 0, restoreMismatches = 0;
        for (int i = 0; i < 1200; ++i)   // 10 s
        {
            advanceSeconds(1.0 / 120.0);
            Clock::update();
            const float real = Clock::frameTime();
            if (HighFrameRate::originalFrameEnded())
                ++ended;
            if (HighFrameRate::beginOriginalPacedUpdate())
            {
                ++uiUpdates;
                if (Clock::frameTime() != HighFrameRate::originalFrameTime() || std::fabs(Clock::invFrameTime() * Clock::frameTime() - 1.0f) > 1e-5f)
                    ++overrideMismatches;
                HighFrameRate::endOriginalPacedUpdate(2);
                if (HighFrameRate::beginOriginalPacedUpdate())   // a second update in the same frame is refused
                {
                    ++doubleUpdates;
                    HighFrameRate::endOriginalPacedUpdate(2);
                }
            }
            if (Clock::frameTime() != real)
                ++restoreMismatches;
        }
        std::printf("  120 frames a second for 10 s: %d original frames, %d UI updates (%d twice in a frame), override mismatches %d, restore mismatches %d\n", ended,
                    uiUpdates, doubleUpdates, overrideMismatches, restoreMismatches);
        CHECK(ended >= 299 && ended <= 301);
        CHECK_EQ(uiUpdates, ended);
        CHECK_EQ(doubleUpdates, 0);
        CHECK_EQ(overrideMismatches, 0);
        CHECK_EQ(restoreMismatches, 0);

        // an update that reached no UI clock tick keeps the frame of the original's pacing for the next real frame, with its time
        int guard = 0;
        do
        {
            advanceSeconds(1.0 / 120.0);
            Clock::update();
        } while (!HighFrameRate::originalFrameEnded() && ++guard < 10);
        const float owed = HighFrameRate::originalFrameTime();
        CHECK_EQ(HighFrameRate::getPendingUiFrames(), 1);
        CHECK(HighFrameRate::beginOriginalPacedUpdate());
        HighFrameRate::endOriginalPacedUpdate(0);
        CHECK_EQ(HighFrameRate::getPendingUiFrames(), 1);
        advanceSeconds(1.0 / 120.0);
        Clock::update();
        CHECK(!HighFrameRate::originalFrameEnded());
        CHECK(HighFrameRate::beginOriginalPacedUpdate());
        CHECK_EQ(Clock::frameTime(), owed);
        HighFrameRate::endOriginalPacedUpdate(1);
        CHECK_EQ(HighFrameRate::getPendingUiFrames(), 0);
        CHECK(!HighFrameRate::beginOriginalPacedUpdate());

        // nested overrides restore the real frame time only at the outermost end
        advanceSeconds(0.01);
        Clock::update();
        const float real = Clock::frameTime();
        Clock::beginFrameTimeOverride(0.5f);
        Clock::beginFrameTimeOverride(0.25f);
        CHECK_EQ(Clock::frameTime(), 0.25f);
        Clock::endFrameTimeOverride();
        CHECK(Clock::frameTime() != real);
        Clock::endFrameTimeOverride();
        CHECK_EQ(Clock::frameTime(), real);
        Clock::endFrameTimeOverride();   // unbalanced: ignored
        CHECK_EQ(Clock::frameTime(), real);
        HighFrameRate::setActiveForTesting(false);
        Clock::remove();
        Clock::setPlatform(nullptr);
    }

    // ---- 4. the per-frame smoothing factor ---------------------------------------------------------------------------------------------------------------------------
    void testPerFrameFactor()
    {
        std::printf("-- HighFrameRate::perFrameFactor\n");
        HighFrameRate::setActiveForTesting(false);
        CHECK_EQ(HighFrameRate::perFrameFactor(0.1f, 1.0f / 144.0f), 0.1f);   // v1.0: the factor as it is
        CHECK_EQ(HighFrameRate::perFrameFactor(0.25f, 0.5f), 0.25f);
        HighFrameRate::setActiveForTesting(true);
        const float factors[] = { 0.05f, 0.1f, 0.25f, 0.5376f, 0.9f };
        for (const float k : factors)
        {
            CHECK(std::fabs(HighFrameRate::perFrameFactor(k, static_cast<float>(1.0 / 30.0)) - k) < 2e-6f);   // a frame of 1/30 s: the factor
            // four frames at 120 a second take the same share of the distance as one at 30
            const double k120 = HighFrameRate::perFrameFactor(k, 1.0f / 120.0f);
            CHECK(std::fabs(std::pow(1.0 - k120, 4.0) - (1.0 - k)) < 1e-5);
            const double k144 = HighFrameRate::perFrameFactor(k, 1.0f / 144.0f);
            CHECK(std::fabs(std::pow(1.0 - k144, 4.8) - (1.0 - k)) < 1e-5);
        }
        CHECK_EQ(HighFrameRate::perFrameFactor(1.0f, 1.0f / 120.0f), 1.0f);   // a snap stays a snap
        CHECK_EQ(HighFrameRate::perFrameFactor(2.5f, 1.0f / 120.0f), 2.5f);   // no decay of the same rate: as the original
        CHECK_EQ(HighFrameRate::perFrameFactor(-0.1f, 1.0f / 120.0f), -0.1f);
        CHECK_EQ(HighFrameRate::perFrameFactor(0.25f, 0.0f), 0.0f);           // no time, no step
        // an overshooting factor below 2 decays its magnitude at the same rate
        const double k = HighFrameRate::perFrameFactor(1.5f, 1.0f / 120.0f);
        CHECK(std::fabs(std::pow(1.0 - k, 4.0) - 0.5) < 1e-5);
        HighFrameRate::setActiveForTesting(false);
    }

    // ---- 5. the frame limiter on the simulated counter ---------------------------------------------------------------------------------------------------------------
    void testLimiter()
    {
        std::printf("-- Clock::limitFrameRate: the original's Sleep loop and the improved waitable timer + spin\n");
        Clock::setPlatform(&kWithTimer);
        g_now = 5000000;
        g_stepPerQuery = 1000;   // 0.1 ms per counter query
        g_wakeLateness = 2000;   // a wait ends 0.2 ms late
        Clock::install(true, false);
        Clock::setFrameRateLimit(120.0f);
        const int64_t target = static_cast<int64_t>(static_cast<double>(static_cast<float>(g_frequency)) / 120.0);

        // the original's path (framePacing off): 3 ms of work, then Sleep((target - elapsed) / freq * 1000 truncated) while that is more than 2 ms, then the spin
        Clock::setImprovedFramePacing(false);
        Clock::update();
        int64_t start = g_now;   // update queried the counter once (it advanced 0.1 ms after)
        start -= g_stepPerQuery;
        advanceSeconds(0.003);
        g_sleeps.clear();
        g_waits.clear();
        Clock::limitFrameRate();
        std::printf("  original: sleeps %u call(s) (first %u ms), waits %u, frame %.3f ms (target %.3f ms)\n", static_cast<unsigned>(g_sleeps.size()),
                    g_sleeps.empty() ? 0u : g_sleeps[0], static_cast<unsigned>(g_waits.size()), static_cast<double>(g_now - start) * 1000.0 / g_frequency,
                    static_cast<double>(target) * 1000.0 / g_frequency);
        CHECK(!g_sleeps.empty() && g_sleeps[0] == 5u);   // 8.333 - 3.0 - 0.1 = 5.23 ms -> Sleep(5)
        CHECK(g_waits.empty());
        CHECK(g_now - start >= target);

        // the improved path: one wait until 0.8 ms before the end, then the spin; the frame ends within a query of the target
        Clock::setImprovedFramePacing(true);
        Clock::update();
        start = g_now - g_stepPerQuery;
        advanceSeconds(0.003);
        g_sleeps.clear();
        g_waits.clear();
        Clock::limitFrameRate();
        const double frameMs = static_cast<double>(g_now - start) * 1000.0 / g_frequency;
        std::printf("  improved: sleeps %u, waits %u (first %.3f ms), frame %.3f ms (target %.3f ms)\n", static_cast<unsigned>(g_sleeps.size()),
                    static_cast<unsigned>(g_waits.size()), g_waits.empty() ? 0.0 : g_waits[0] * 1000.0, frameMs, static_cast<double>(target) * 1000.0 / g_frequency);
        CHECK(g_sleeps.empty());
        CHECK_EQ(g_waits.size(), static_cast<size_t>(1));
        CHECK(!g_waits.empty() && std::fabs(g_waits[0] - (static_cast<double>(target) / g_frequency - 0.0031 - 0.0008)) < 1e-6);
        CHECK(g_now - start >= target);
        CHECK(g_now - start <= target + 2 * g_stepPerQuery);

        // the improved path without a timer (an older Windows): the original's loop
        Clock::setPlatform(&kWithoutTimer);
        CHECK(!Clock::isHighResolutionTimerAvailable());
        Clock::update();
        advanceSeconds(0.003);
        g_sleeps.clear();
        g_waits.clear();
        Clock::limitFrameRate();
        CHECK(!g_sleeps.empty() && g_sleeps[0] == 5u);
        CHECK(g_waits.empty());

        // no limit: no wait at all
        Clock::setPlatform(&kWithTimer);
        Clock::setFrameRateLimit(0.0f);
        Clock::update();
        const int64_t before = g_now;
        Clock::limitFrameRate();
        CHECK_EQ(g_now, before);
        Clock::setImprovedFramePacing(false);
        g_stepPerQuery = 0;
        g_wakeLateness = 0;
        Clock::remove();
        Clock::setPlatform(nullptr);
    }

    // ---- 6. the frame probe ------------------------------------------------------------------------------------------------------------------------------------------
    void testProbe()
    {
        std::printf("-- SWG_FRAME_PROBE\n");
        char directory[MAX_PATH];
        GetTempPathA(MAX_PATH, directory);
        const std::string path = std::string(directory) + "w31_01_pacing_unit_test_probe.txt";
        _putenv_s("SWG_FRAME_PROBE", path.c_str());
        HighFrameRate::install(config("[ClientImprovements]\nframeRateLimit=120\n"));
        HighFrameRate::setEffectiveFrameRateLimit(120.0f);
        CHECK(HighFrameRate::isProbing());
        const uint32_t networkBefore = HighFrameRate::getEventCount(HighFrameRate::E_networkUpdate);
        for (int i = 0; i < 10; ++i)
        {
            HighFrameRate::onClockUpdate(1.0f / 120.0f);
            if (i == 3)
                HighFrameRate::noteEvent(HighFrameRate::E_networkUpdate);
            if (i == 5)
                HighFrameRate::noteEvent(HighFrameRate::E_transformSent);
        }
        CHECK_EQ(HighFrameRate::getEventCount(HighFrameRate::E_networkUpdate), networkBefore + 1);
        HighFrameRate::remove();
        _putenv_s("SWG_FRAME_PROBE", "");
        CHECK(!HighFrameRate::isProbing());
        std::vector<std::string> lines;
        if (std::FILE *f = std::fopen(path.c_str(), "r"))
        {
            char line[512];
            while (std::fgets(line, sizeof(line), f))
                lines.push_back(line);
            std::fclose(f);
        }
        std::remove(path.c_str());
        CHECK_EQ(lines.size(), static_cast<size_t>(11));   // the header and 10 frames (the last written at remove)
        if (lines.size() == 11)
        {
            CHECK(lines[0].find("probe=w31_01;enabled=1;active=1;limit=120.000") == 0);
            int originals = 0;
            for (size_t i = 1; i < lines.size(); ++i)
                if (lines[i].find(";o=1;") != std::string::npos)
                    ++originals;
            CHECK_EQ(originals, 2);                                              // 10 frames of 1/120 s: two of the original's (the fifth and the ninth)
            CHECK(lines[4].find(";net=1;") != std::string::npos);                // the event belongs to the frame it happened in (the fourth)
            CHECK(lines[6].find(";tx=1") != std::string::npos);
            CHECK(lines[1].find(";net=0;ui=0;tx=0") != std::string::npos);
        }
    }

    // 7. the AlterScheduler's milliseconds
    // The original's scheduler advances by the frame time truncated to whole milliseconds once a frame: the expectation is that arithmetic applied to
    // the original's frames (the limiter's 1/30 s + 20 us, OriginalPacing::kFrameSeconds), written out here, not the implementation's output.
    struct SchedulerRun
    {
        int64_t ticks = 0;            // the scheduler's milliseconds
        double seconds = 0.0;         // the real time
        int frames = 0;
        int framesWithoutTick = 0;    // frames that alter no object
        int64_t originalTicks = 0;    // HighFrameRate::getSchedulerOriginalTicks at the end
        double timerTime = 0.0;       // what an OriginalSchedulerFrames gave (the DataTransform timers)
        int timerFrames = 0;          // its steps with `ended`
        bool monotonic = true;
    };

    SchedulerRun runScheduler(double rate, double seconds, bool improved, double jitter)
    {
        SchedulerRun r;
        HighFrameRate::setActiveForTesting(improved);
        HighFrameRate::resetSchedulerTicks();
        OriginalSchedulerFrames timer;
        uint32_t lcg = 4242;
        const int frames = static_cast<int>(seconds * rate);
        for (int i = 0; i < frames; ++i)
        {
            lcg = lcg * 1664525u + 1013904223u;
            const double unit = static_cast<double>(lcg >> 8) / 16777216.0;
            const float dt = static_cast<float>((1.0 / rate) * (1.0 + jitter * (2.0 * unit - 1.0)));
            const int64_t ticks = improved ? HighFrameRate::stepSchedulerTicks(dt) : HighFrameRate::originalSchedulerTicks(dt);
            if (ticks < 0)
                r.monotonic = false;
            r.ticks += ticks;
            r.seconds += static_cast<double>(dt);
            ++r.frames;
            if (ticks == 0)
            {
                ++r.framesWithoutTick;
                continue;                    // ClientWorld::update calls no scheduler: no object, no timer this frame
            }
            bool ended = false;
            r.timerTime += static_cast<double>(timer.step(HighFrameRate::objectTimeForTicks(ticks), ended));
            if (ended)
                ++r.timerFrames;
        }
        r.originalTicks = HighFrameRate::getSchedulerOriginalTicks();
        HighFrameRate::setActiveForTesting(false);
        return r;
    }

    void testScheduler()
    {
        std::printf("-- W32: the AlterScheduler's milliseconds\n");
        // the original at its 30 frames a second: frames of 1/30 s + 20 us, 33 whole milliseconds each
        const double originalRate = 1.0 / kFrame;
        const SchedulerRun original = runScheduler(originalRate, 60.0, false, 0.0);
        const double originalShare = static_cast<double>(original.ticks) / 1000.0 / original.seconds;
        std::printf("   v1.0 at %.2f: %.4f of real time (%lld ms in %.3f s)\n", originalRate, originalShare, static_cast<long long>(original.ticks), original.seconds);
        CHECK(std::fabs(originalShare - 33.0 / (kFrame * 1000.0)) < 1e-4);   // 33 of 33.353 ms: 0.9894

        const double rates[] = { 45.0, 60.0, 90.0, 120.0, 144.0, 165.0, 240.0, 500.0, 1000.0 };
        for (const double rate : rates)
        {
            const SchedulerRun v1 = runScheduler(rate, 60.0, false, 0.0);
            const SchedulerRun improved = runScheduler(rate, 60.0, true, 0.0);
            const SchedulerRun jittered = runScheduler(rate, 60.0, true, 0.3);
            const double v1Share = static_cast<double>(v1.ticks) / 1000.0 / v1.seconds;
            const double share = static_cast<double>(improved.ticks) / 1000.0 / improved.seconds;
            const double jitterShare = static_cast<double>(jittered.ticks) / 1000.0 / jittered.seconds;
            std::printf("   %6.0f frames a second: v1.0 %.4f of real time, improved %.4f (jittered %.4f), frames without a millisecond %d / %d, timer %.4f s a second "
                        "in %.2f steps a second\n",
                        rate, v1Share, share, jitterShare, improved.framesWithoutTick, improved.frames, improved.timerTime / improved.seconds,
                        improved.timerFrames / improved.seconds);
            // the original's share of real time, whatever the frame rate (the ticks of the frames of the original's pacing; at most a frame's worth behind)
            CHECK(std::fabs(share - originalShare) < 0.002);
            CHECK(std::fabs(jitterShare - originalShare) < 0.002);
            CHECK(improved.monotonic && jittered.monotonic);
            // every millisecond handed out belongs to a frame of the original's pacing (the ones of the last, unfinished frame are less than 34)
            CHECK(improved.ticks >= improved.originalTicks && improved.ticks - improved.originalTicks < 34);
            // the DataTransform timers get 0.033 s of the original's alter time per frame of the original's pacing, 29.98 of them a second
            CHECK(std::fabs(improved.timerTime / improved.seconds - static_cast<double>(HighFrameRate::objectTimeForTicks(33)) / kFrame) < 0.002);
            CHECK(std::fabs(improved.timerFrames / improved.seconds - 1.0 / kFrame) < 0.05);
            // up to 500 frames a second every frame brings at least one millisecond (every drawn frame alters the objects)
            if (rate <= 500.0)
                CHECK_EQ(improved.framesWithoutTick, 0);
            // the v1.0 path loses the fraction of every frame: 8 of 8.33 ms at 120, 6 of 6.94 at 144
            if (rate == 120.0)
                CHECK(std::fabs(v1Share - 0.96) < 0.001);
            if (rate == 144.0)
                CHECK(std::fabs(v1Share - 6.0 * 144.0 / 1000.0) < 0.001);
        }

        // a hitch is one frame of the original's pacing of its own length: its whole milliseconds, as the original's scheduler gives a long frame
        HighFrameRate::setActiveForTesting(true);
        HighFrameRate::resetSchedulerTicks();
        int64_t total = 0;
        for (int i = 0; i < 10; ++i)
            total += HighFrameRate::stepSchedulerTicks(1.0f / 120.0f);    // 83.3 ms: two frames of the original's pacing (33 + 33) and 16.6 ms carried
        CHECK_EQ(total, 66 + 16);
        CHECK_EQ(HighFrameRate::getSchedulerOriginalTicks(), 66);
        total += HighFrameRate::stepSchedulerTicks(0.25f);                  // the carried 16.6 ms + 250 ms: one frame of 266 ms
        CHECK_EQ(HighFrameRate::getSchedulerOriginalTicks(), 66 + HighFrameRate::originalSchedulerTicks(static_cast<float>(10.0 / 120.0 - 2.0 * kFrame + 0.25)));
        CHECK_EQ(total, HighFrameRate::getSchedulerOriginalTicks());
        HighFrameRate::setActiveForTesting(false);

        // schedulerTimeForTicks: the scheduler turns it into exactly the ticks, and it is the frame's own time when that already gives them
        uint32_t lcg = 99;
        bool exact = true, ownTime = true, nearFrameTime = true;
        for (int i = 0; i < 20000; ++i)
        {
            lcg = lcg * 1664525u + 1013904223u;
            const float frameTime = static_cast<float>(static_cast<double>(lcg >> 8) / 16777216.0 * 0.05);
            const int64_t own = HighFrameRate::originalSchedulerTicks(frameTime);
            const int64_t ticks = own + static_cast<int64_t>(lcg % 3) - 1 > 0 ? own + static_cast<int64_t>(lcg % 3) - 1 : 1;
            const float t = HighFrameRate::schedulerTimeForTicks(ticks, frameTime);
            if (HighFrameRate::originalSchedulerTicks(t) != ticks)
                exact = false;
            if (ticks == own && t != frameTime)
                ownTime = false;
            if (std::fabs(static_cast<double>(t) - static_cast<double>(frameTime)) > 0.001 + 1e-6 + std::fabs(static_cast<double>(ticks - own)) * 0.001)
                nearFrameTime = false;
        }
        CHECK(exact);
        CHECK(ownTime);
        CHECK(nearFrameTime);
        CHECK_EQ(HighFrameRate::objectTimeForTicks(33), static_cast<float>(33.0 * static_cast<double>(0.001f)));
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    _putenv_s("SWG_FRAME_PROBE", "");
    PerThreadData::install();
    ConfigSharedFoundation::Defaults defaults;
    ConfigSharedFoundation::installDefaults(defaults);
    testSettings();
    testOriginalPacing();
    testClockAndUiPacing();
    testPerFrameFactor();
    testLimiter();
    testProbe();
    testScheduler();
    std::printf("w31_01_pacing_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
