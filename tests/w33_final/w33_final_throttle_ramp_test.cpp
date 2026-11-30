// w33_final_throttle_ramp_test.cpp -- the throttle key opens the ship's throttle at the original's speed whatever the
// frame rate.
//
// PlayerShipController::realAlter runs the throttle key's repeat once per alter: the input map appends one CM_shipThrottleChange (0x403) a frame while
// the key is held, and every one of them grows the repeat acceleration by 0.015 * the alter time (at least 0.002, at most 0.7) and adds it to the throttle.  The
// throttle after a second of the key therefore depends on the number of frames; the original ran at 30 frames a second.  The improved client draws up to 144 and
// paces the per-frame systems to the original's frames (HighFrameRate.h).  The throttle repeat needs the same pacing (at 144 frames a second the v1.0 rule
// opens the throttle in about half the original's time), so it is paced the same way (PlayerShipController m_throttleFrames).
//
// The real PlayerShipController of a real ShipObject (the engine environment of tests/w23_05), driven frame by frame as Game::runGameLoopOnce does: the frame's
// whole milliseconds from the AlterScheduler's rule (improved: HighFrameRate::stepSchedulerTicks; v1.0: the truncation), no alter in a frame without
// one, and in every alter the code realAlter runs for the throttle key (alterThrottleRepeatForTesting: the repeat delay, the key's message, the decay).
//
//   original30   the v1.0 path at the original's 30 frames a second (frames of 1/30 s and 20 microseconds, as the limiter makes them): the reference
//   improved     [ClientImprovements] on at 60 / 120 / 144 / 240 frames a second: the throttle at every time of the run within one frame of the original's
//                pacing of the reference's, the same time to full throttle within one such frame; at 30 and at 20 frames a second the throttle is bit for bit
//                the v1.0 path's at the same rate (every frame is a frame of the original's pacing)
//   v1_144       the v1.0 path at 144: the twin -- the per-alter rule opens the throttle much sooner (what the pacing corrects)
//   release      the key let go after 1 s: the repeat acceleration decays by the alter time (a rule of time): back to 0 within a frame of the reference
#include "W2305Support.h"
#include "TestHarness.h"

#include "HighFrameRate.h"
#include "PlayerShipController.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    using namespace W2305;

    struct Sample
    {
        double time;          // real time at the end of the frame
        float throttle;
        float acceleration;
    };

    struct Run
    {
        std::vector<Sample> samples;
        double fullAt = -1.0;           // the first time the throttle is 1
        double settledAt = -1.0;        // after the release: the first time the repeat acceleration is 0 again
    };

    // `holdSeconds` of the key (one CM_shipThrottleChange a frame), then `releaseSeconds` without it
    Run run(bool improved, double dt, double holdSeconds, double releaseSeconds)
    {
        Run result;
        HighFrameRate::setActiveForTesting(improved);
        HighFrameRate::resetSchedulerTicks();
        ClientShipObjectTemplate *shipTemplate = nullptr;
        ShipObject *const ship = makeShip(shipTemplate);
        CHECK(ship != nullptr);
        if (!ship)
            return result;
        PlayerShipController *const controller = new PlayerShipController(ship);
        ship->setController(controller);
        double now = 0.0;
        const int frames = static_cast<int>(std::ceil((holdSeconds + releaseSeconds) / dt - 1e-9));
        for (int i = 0; i < frames; ++i)
        {
            now += dt;
            const bool held = now <= holdSeconds + 1e-9;
            const float frameTime = static_cast<float>(dt);
            const int64_t ticks = improved ? HighFrameRate::stepSchedulerTicks(frameTime) : HighFrameRate::originalSchedulerTicks(frameTime);
            if (ticks <= 0)
                continue;
            controller->alterThrottleRepeatForTesting(HighFrameRate::objectTimeForTicks(ticks), held ? 1 : 0, 1.0f);
            Sample s = { now, controller->getThrottlePosition(), controller->getThrottleAcceleration() };
            result.samples.push_back(s);
            if (result.fullAt < 0.0 && s.throttle >= 1.0f)
                result.fullAt = now;
            if (!held && result.settledAt < 0.0 && s.acceleration == 0.0f)
                result.settledAt = now;
        }
        delete ship;                     // deletes the controller
        delete shipTemplate;
        HighFrameRate::setActiveForTesting(false);
        return result;
    }

    // the throttle of a run at real time t (the last frame that ended at or before t)
    float throttleAt(const Run &r, double t)
    {
        float value = 0.0f;
        for (const Sample &s : r.samples)
        {
            if (s.time > t + 1e-9)
                break;
            value = s.throttle;
        }
        return value;
    }

    bool sameBits(const Run &a, const Run &b)
    {
        if (a.samples.size() != b.samples.size())
            return false;
        for (size_t i = 0; i < a.samples.size(); ++i)
            if (std::memcmp(&a.samples[i].throttle, &b.samples[i].throttle, sizeof(float)) != 0 ||
                std::memcmp(&a.samples[i].acceleration, &b.samples[i].acceleration, sizeof(float)) != 0)
                return false;
        return true;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpObjectEnvironment();

    const double originalFrame = OriginalPacing::kFrameSeconds;
    const Run reference = run(false, originalFrame, 3.0, 2.0);
    std::printf("original30   full throttle after %.3f s, the repeat acceleration back to 0 %.3f s after the release\n", reference.fullAt,
                reference.settledAt - 3.0);
    CHECK(reference.fullAt > 1.0 && reference.fullAt < 3.0);         // the key opens the throttle in about two seconds at 30
    CHECK(reference.settledAt > 3.0);

    // the paced path at higher rates: the original's ramp, within one frame of the original's pacing
    const double rates[] = { 60.0, 120.0, 144.0, 240.0 };
    for (double rate : rates)
    {
        const Run improved = run(true, 1.0 / rate, 3.0, 2.0);
        double worst = 0.0;
        bool inside = true;
        for (double t = 0.1; t < 3.0; t += 0.05)
        {
            const float v = throttleAt(improved, t);
            // the reference one of its frames earlier and later (and the improved run's own last frame: it ends up to 1/rate before t)
            const float low = throttleAt(reference, t - originalFrame - 1.0 / rate - 1e-6);
            const float high = throttleAt(reference, t + originalFrame + 1e-6);
            if (v < low || v > high)
                inside = false;
            worst = std::fmax(worst, std::fabs(static_cast<double>(v) - throttleAt(reference, t)));
        }
        std::printf("improved %3.0f full throttle after %.3f s (reference %.3f), the largest difference at the same time %.4f, released: 0 after %.3f s\n", rate,
                    improved.fullAt, reference.fullAt, worst, improved.settledAt - 3.0);
        CHECK(inside);
        CHECK(std::fabs(improved.fullAt - reference.fullAt) <= originalFrame + 1.0 / rate + 1e-6);
        CHECK(std::fabs(improved.settledAt - reference.settledAt) <= originalFrame + 1.0 / rate + 1e-6);
    }

    // at and below the original's rate every frame is a frame of the original's pacing: the v1.0 arithmetic, bit for bit
    for (double rate : { 30.0, 20.0 })
    {
        // (30: frames a little longer than the pacing's 1/30 s + 20 us in float, as the original's limiter makes them; a float frame time just below it is a
        // short frame for the pacing, which then ends the original's frames one frame later)
        const double dt = rate == 30.0 ? originalFrame + 1.0e-5 : 1.0 / rate;
        const Run improved = run(true, dt, 3.0, 2.0);
        const Run plain = run(false, dt, 3.0, 2.0);
        std::printf("improved %3.0f bit identical to the v1.0 path at %.0f: %s (full throttle after %.3f s)\n", rate, rate, sameBits(improved, plain) ? "yes" : "NO",
                    improved.fullAt);
        CHECK(sameBits(improved, plain));
    }

    // the twin: the v1.0 rule at 144 frames a second
    const Run v1 = run(false, 1.0 / 144.0, 3.0, 2.0);
    std::printf("v1_144       full throttle after %.3f s (reference %.3f)\n", v1.fullAt, reference.fullAt);
    CHECK(v1.fullAt > 0.0 && v1.fullAt < 0.75 * reference.fullAt);

    std::printf("w33_final_throttle_ramp_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
