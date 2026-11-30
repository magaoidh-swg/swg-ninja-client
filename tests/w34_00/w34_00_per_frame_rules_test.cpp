// w34_00_per_frame_rules_test.cpp -- every paced per-frame rule gives the player, at 60 / 144 / 240 frames a second,
// what the original gives at its 30 over the same real time; at and below 30 frames a second the paced path is the v1.0 code bit for bit; the v1.0 path at 144 is
// the twin that shows what the pacing removes.  The reference is the v1.0 path at the original's 30 (W3400Support.h).  Each rule runs through the real class:
//
//   1 cockpit look  CockpitCamera::alter, the camera lock and the stick: the joystick's look per frame (0.1 / 0.05 * stick^2) times the frame's share of a
//                    frame of the original's pacing: the yaw / pitch at every 50 ms within one frame of the original's pacing of the reference's; the threshold of
//                    the free look (0.001 a frame of the original): a stick the original turns with (0.12) turns, one it ignores (0.09) does not
//   2 zoom keys  the zoom key's repeat (0x5c, one a frame) in the cockpit camera and in FreeChaseCamera::alter: the zoom setting after 0.1 / 0.2 s
//                    within one step of the reference's
//   3 key repeat  InputMap::handleRepeats: a key with a repeat start delay (the auto-repeat of the chat / UI / weapon group keys): the repeats of a 2 s
//                    hold, the first repeat's time within one frame of the original's pacing; a key without the delay (the held state) repeats every frame on
//                    both paths
//   4 mouse look  GroundSceneInput::MouseLookPacing (GroundScene::updateMouseLook) with the smoothing 3.5: the camera's yaw over time for a flick, a
//                    steady movement, a slow movement and a jittery frame time, within one frame of the original's pacing (and two pixels) of the reference's
//   5 refire  ShipObject's refire timers: with the fire key held, the shots of 30 s equal the reference's in number and every
//                    interval is the reference's whole number of the original's frames
#include "W3400Support.h"
#include "TestHarness.h"

#include "Game.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    using namespace W3400;

    const double kOriginalFrame = OriginalPacing::kFrameSeconds;
    const double kRates[] = { 60.0, 144.0, 240.0 };

    // ---- 1. the cockpit camera's joystick look ---------------------------------------------------------------------------------------------------------------------
    float yawAt(const std::vector<LookSample> &samples, double t, bool pitch = false)
    {
        float value = 0.0f;
        for (const LookSample &s : samples)
        {
            if (s.time > t + 1e-9)
                break;
            value = pitch ? s.pitch : s.yaw;
        }
        return value;
    }

    bool sameLook(const std::vector<LookSample> &a, const std::vector<LookSample> &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::memcmp(&a[i].yaw, &b[i].yaw, sizeof(float)) != 0 || std::memcmp(&a[i].pitch, &b[i].pitch, sizeof(float)) != 0)
                return false;
        return true;
    }

    void testCockpitLook()
    {
        std::printf("-- 1. the cockpit camera's joystick look (camera lock, stick 0.5 on both axes for 0.5 s)\n");
        const std::vector<LookSample> reference = runCockpitLook(false, 30.0, 0.5f, 0.5);
        CHECK(!reference.empty());
        if (reference.empty())
            return;
        std::printf("   original30   yaw %.4f pitch %.4f after 0.5 s\n", reference.back().yaw, reference.back().pitch);
        CHECK(std::fabs(reference.back().yaw - 0.375f) < 0.002f);           // 15 frames of 0.1 * 0.25
        for (double rate : kRates)
        {
            const std::vector<LookSample> improved = runCockpitLook(true, rate, 0.5f, 0.5);
            bool inside = !improved.empty();
            double worst = 0.0;
            for (double t = 0.05; t < 0.5; t += 0.05)
                for (int axis = 0; axis < 2; ++axis)
                {
                    const bool pitch = axis == 1;
                    const float v = yawAt(improved, t, pitch);
                    const float a = yawAt(reference, t - kOriginalFrame - 1.0 / rate - 1e-6, pitch);
                    const float b = yawAt(reference, t + kOriginalFrame + 1e-6, pitch);
                    if (v < std::min(a, b) - 1e-5f || v > std::max(a, b) + 1e-5f)
                        inside = false;
                    worst = std::fmax(worst, std::fabs(static_cast<double>(v) - yawAt(reference, t, pitch)));
                }
            const float endYaw = improved.empty() ? 0.0f : improved.back().yaw;
            std::printf("   improved %3.0f yaw %.4f pitch %.4f after 0.5 s, the largest difference at the same time %.4f rad\n", rate, endYaw,
                        improved.empty() ? 0.0f : improved.back().pitch, worst);
            CHECK(inside);
            CHECK(std::fabs(endYaw - reference.back().yaw) <= 0.0251f);       // within one frame's step of the original (0.025)
        }
        // at and below the original's rate: the v1.0 arithmetic bit for bit
        for (double rate : { 30.0, 20.0 })
        {
            const std::vector<LookSample> improved = runCockpitLook(true, rate, 0.5f, 0.5);
            const std::vector<LookSample> plain = runCockpitLook(false, rate, 0.5f, 0.5);
            std::printf("   improved %3.0f bit identical to the v1.0 path: %s\n", rate, sameLook(improved, plain) ? "yes" : "NO");
            CHECK(!plain.empty() && sameLook(improved, plain));
        }
        // the twin: the v1.0 rule at 144 turns 4.8 times faster
        const std::vector<LookSample> v1 = runCockpitLook(false, 144.0, 0.5f, 0.5);
        std::printf("   v1_144       yaw %.4f after 0.5 s (%.1f times the original's)\n", v1.empty() ? 0.0f : v1.back().yaw,
                    v1.empty() ? 0.0 : v1.back().yaw / reference.back().yaw);
        CHECK(!v1.empty() && v1.back().yaw > 4.0f * reference.back().yaw);

        // the free look's threshold, 0.001 a frame of the original: the stick 0.12 (0.00144 a frame) turns, 0.09 (0.00081) does not -- also in smaller frames
        for (float stick : { 0.12f, 0.09f })
        {
            const std::vector<LookSample> ref = runCockpitLook(false, 30.0, stick, 0.5);
            const std::vector<LookSample> imp = runCockpitLook(true, 144.0, stick, 0.5);
            const std::vector<LookSample> twin = runCockpitLook(false, 144.0, stick, 0.5);
            const float r0 = ref.empty() ? -1.0f : ref.back().yaw;
            const float i0 = imp.empty() ? -1.0f : imp.back().yaw;
            const float t0 = twin.empty() ? -1.0f : twin.back().yaw;
            std::printf("   stick %.2f: original30 yaw %.5f, improved144 %.5f, v1_144 %.5f\n", stick, r0, i0, t0);
            if (stick > 0.1f)
            {
                CHECK(r0 > 0.0f);
                CHECK(std::fabs(i0 - r0) <= 0.0015f);
            }
            else
            {
                CHECK(r0 == 0.0f);
                CHECK(i0 == 0.0f);
            }
        }

        // a frame without time (share 0) with the camera lock and no movement: the free look changes nothing, as on the v1.0 path -- the targets set by the
        // camera reset (0x5e: the yaw / pitch target 0) survive it (a threshold of 0 would pass the zero movement and set the targets to the current angles)
        for (bool improved : { false, true })
        {
            HighFrameRate::setActiveForTesting(improved);
            {
                CockpitRig rig;
                CHECK(rig.ok);
                if (rig.ok)
                {
                    const float dt = static_cast<float>(frameSeconds(144.0));
                    for (int i = 0; i < 30; ++i)
                        rig.frame(dt, { { SpaceControllerMessage::CM_cameraLock, 1.0f }, { SpaceControllerMessage::CM_yaw, 0.5f },
                                        { SpaceControllerMessage::CM_pitch, 0.5f } });
                    rig.frame(dt, { { SpaceControllerMessage::CM_cameraLock, 1.0f }, { 0x5e, 1.0f } });   // CM_cameraReset
                    const bool turned = rig.camera->getYaw() != 0.0f && rig.camera->getPitch() != 0.0f;
                    const bool resetTargets = rig.camera->getYawTarget() == 0.0f && rig.camera->getPitchTarget() == 0.0f;
                    rig.frame(0.0f, { { SpaceControllerMessage::CM_cameraLock, 1.0f } });
                    const bool kept = rig.camera->getYawTarget() == 0.0f && rig.camera->getPitchTarget() == 0.0f;
                    std::printf("   %s: a frame without time keeps the reset's targets: %s\n", improved ? "improved 144" : "v1_144      ", kept ? "yes" : "NO");
                    CHECK(turned);
                    CHECK(resetTargets);
                    CHECK(kept);
                }
            }
            HighFrameRate::setActiveForTesting(false);
        }
    }

    // ---- 2. the zoom keys -----------------------------------------------------------------------------------------------------------------------------------------------
    void testZoomKeys()
    {
        std::printf("-- 2. the zoom key's repeat (0x5c once a frame): zoom steps of a hold\n");
        for (double hold : { 0.1, 0.2 })
        {
            const int cockpitReference = runCockpitZoomKey(false, 30.0, hold);
            const int chaseReference = runChaseZoomKey(false, 30.0, hold);
            std::printf("   hold %.1f s  original30: cockpit %d, chase %d\n", hold, cockpitReference, chaseReference);
            CHECK(cockpitReference > 0 && chaseReference > 0);
            for (double rate : kRates)
            {
                const int cockpit = runCockpitZoomKey(true, rate, hold);
                const int chase = runChaseZoomKey(true, rate, hold);
                std::printf("   hold %.1f s  improved %3.0f: cockpit %d, chase %d   (v1.0 at %3.0f: cockpit %d, chase %d)\n", hold, rate, cockpit, chase, rate,
                            runCockpitZoomKey(false, rate, hold), runChaseZoomKey(false, rate, hold));
                CHECK(std::abs(cockpit - cockpitReference) <= 1);
                CHECK(std::abs(chase - chaseReference) <= 1);
            }
            for (double rate : { 30.0, 20.0 })
            {
                CHECK_EQ(runCockpitZoomKey(true, rate, hold), runCockpitZoomKey(false, rate, hold));
                CHECK_EQ(runChaseZoomKey(true, rate, hold), runChaseZoomKey(false, rate, hold));
            }
        }
        CHECK(runChaseZoomKey(false, 144.0, 0.1) >= 2 * runChaseZoomKey(false, 30.0, 0.1));   // the twin
    }

    // ---- 3. the input map's auto-repeat ---------------------------------------------------------------------------------------------------------------------------------
    void testKeyRepeat()
    {
        std::printf("-- 3. InputMap::handleRepeats: a key with a repeat start delay held 2 s (the press, then the repeats)\n");
        const std::vector<double> reference = runKeyRepeat(false, 30.0, 30, 501, 2.0);
        CHECK(reference.size() > 2);
        if (reference.size() < 2)
            return;
        std::printf("   original30   %d repeats, the first after %.3f s\n", static_cast<int>(reference.size()) - 1, reference[1]);
        for (double rate : kRates)
        {
            const std::vector<double> improved = runKeyRepeat(true, rate, 30, 501, 2.0);
            const std::vector<double> v1 = runKeyRepeat(false, rate, 30, 501, 2.0);
            const double first = improved.size() > 1 ? improved[1] : -1.0;
            std::printf("   improved %3.0f %d repeats, the first after %.3f s   (v1.0 at %3.0f: %d repeats)\n", rate, static_cast<int>(improved.size()) - 1, first,
                        rate, static_cast<int>(v1.size()) - 1);
            CHECK(std::abs(static_cast<int>(improved.size()) - static_cast<int>(reference.size())) <= 1);
            CHECK(std::fabs(first - reference[1]) <= kOriginalFrame + 1.0 / rate + 1e-6);
            // no two repeats closer than a frame of the original's pacing less a real frame
            bool spaced = true;
            for (size_t i = 2; i < improved.size(); ++i)
                if (improved[i] - improved[i - 1] < kOriginalFrame - 1.0 / rate - 1e-6)
                    spaced = false;
            CHECK(spaced);
            // the held key (no start delay) repeats every frame on both paths
            const std::vector<double> held = runKeyRepeat(true, rate, 31, 503, 1.0);
            const std::vector<double> heldV1 = runKeyRepeat(false, rate, 31, 503, 1.0);
            CHECK_EQ(held.size(), heldV1.size());
            CHECK(held.size() + 2 >= static_cast<size_t>(framesFor(1.0, frameSeconds(rate))));
        }
        for (double rate : { 30.0, 20.0 })
            CHECK(runKeyRepeat(true, rate, 30, 501, 2.0) == runKeyRepeat(false, rate, 30, 501, 2.0));
    }

    // ---- 4. the mouse look ----------------------------------------------------------------------------------------------------------------------------------------------
    struct YawSample { double time; double yaw; };
    struct MouseRun { std::vector<YawSample> samples; std::vector<float> values; double total = 0.0; };

    // `frameTimes` cycles (a jittery run); `paced`: MouseLookPacing (the paced path when HighFrameRate is active); otherwise the original's call
    MouseRun runMouse(bool improved, bool paced, const std::vector<double> &frameTimes, const MouseMotion &motion, double seconds, double smoothing = 3.5)
    {
        MouseRun run;
        HighFrameRate::setActiveForTesting(improved);
        GroundSceneInput::MouseLookPacing pacing;
        float previous[2] = { 0.0f, 0.0f };
        double now = 0.0;
        long long pixelsSent = 0;
        for (size_t i = 0; now < seconds - 1e-9; ++i)
        {
            const double dt = frameTimes[i % frameTimes.size()];
            now += dt;
            const long long pixels = static_cast<long long>(std::floor(motion.pixelsUntil(now) + 1e-9));
            const int dx = static_cast<int>(pixels - pixelsSent);
            pixelsSent = pixels;
            GroundSceneInput::MouseLookOutput output[2];
            const GroundSceneInput::MouseLookInput in = mouseInput(dx, smoothing);
            const int count = paced ? pacing.step(in, static_cast<float>(dt), previous, output) : GroundSceneInput::mouseLook(in, previous, output);
            float value = 0.0f;
            for (int k = 0; k < count; ++k)
                if (output[k].message == 0x5a)
                {
                    value = output[k].value;
                    run.total += value;
                }
            run.values.push_back(value);
            run.samples.push_back(YawSample{ now, run.total });
        }
        HighFrameRate::setActiveForTesting(false);
        return run;
    }

    double mouseYawAt(const MouseRun &r, double t)
    {
        double value = 0.0;
        for (const YawSample &s : r.samples)
        {
            if (s.time > t + 1e-9)
                break;
            value = s.yaw;
        }
        return value;
    }

    void testMouseLook()
    {
        std::printf("-- 4. the mouse look's smoothing (inertia 3.5, a 1920 px viewport): the camera's yaw\n");
        const double pixel = 3.14159274101257 / 1920.0;
        struct Profile { const char *name; MouseMotion motion; double seconds; };
        const Profile profiles[] = { { "flick 300 px in 0.2 s", MouseMotion{ 0.0, 0.2, 1500.0 }, 0.5 },
                                     { "steady 600 px in 1 s", MouseMotion{ 0.0, 1.0, 600.0 }, 1.2 },
                                     { "slow 60 px in 2 s", MouseMotion{ 0.0, 2.0, 30.0 }, 2.2 },
                                     { "late flick 300 px in 0.15 s", MouseMotion{ 0.1, 0.25, 2000.0 }, 0.6 },
                                     { "100 px/s for 1 s", MouseMotion{ 0.0, 1.0, 100.0 }, 1.2 },
                                     { "1000 px/s for 0.5 s", MouseMotion{ 0.0, 0.5, 1000.0 }, 0.7 } };
        const std::vector<double> reference30 = { frameSeconds(30.0) };
        for (const Profile &profile : profiles)
        {
            const MouseRun reference = runMouse(false, false, reference30, profile.motion, profile.seconds);
            std::printf("   %-24s original30 %.4f rad (raw %.4f)\n", profile.name, reference.total, profile.motion.pixelsUntil(profile.seconds) * pixel);
            // the tolerance in amount: 2 % of the movement or two pixels -- the device's whole pixels come in other frames at another frame rate (the reference's
            // steady movements are the noise free case: 20 or 50 whole pixels a frame), and the smoothing blends the uneven ones
            const double tolerance = std::fmax(2.0 * pixel, 0.02 * reference.total);
            for (double rate : kRates)
            {
                const MouseRun improved = runMouse(true, true, { 1.0 / rate }, profile.motion, profile.seconds);
                const MouseRun v1 = runMouse(false, false, { 1.0 / rate }, profile.motion, profile.seconds);
                bool inside = true;
                double worst = 0.0;
                for (double t = 0.05; t < profile.seconds; t += 0.05)
                {
                    const double v = mouseYawAt(improved, t);
                    const double a = mouseYawAt(reference, t - kOriginalFrame - 1.0 / rate - 1e-6);
                    const double b = mouseYawAt(reference, t + kOriginalFrame + 1e-6);
                    if (v < std::min(a, b) - tolerance || v > std::max(a, b) + tolerance)
                        inside = false;
                    worst = std::fmax(worst, std::fmax(std::min(a, b) - v, v - std::max(a, b)));
                }
                std::printf("   %-24s improved %3.0f %.4f rad (%+.1f %%; outside the reference's frame window by %.1f px at most), v1.0 at %3.0f %.4f rad (%+.1f %%)\n",
                            profile.name, rate, improved.total, 100.0 * (improved.total / reference.total - 1.0), std::fmax(0.0, worst / pixel), rate, v1.total,
                            100.0 * (v1.total / reference.total - 1.0));
                CHECK(inside);
                CHECK(std::fabs(improved.total - reference.total) <= tolerance);
            }
            // a jittery frame time (7 / 4 / 12 / 9 ms, 30 % around 8 ms): the same
            const MouseRun jitter = runMouse(true, true, { 0.007, 0.004, 0.012, 0.009 }, profile.motion, profile.seconds);
            std::printf("   %-24s improved, jittery frames %.4f rad (%+.1f %%)\n", profile.name, jitter.total, 100.0 * (jitter.total / reference.total - 1.0));
            CHECK(std::fabs(jitter.total - reference.total) <= tolerance);
            // at and below 30 frames a second the paced path is the original's call bit for bit
            for (double rate : { 30.0, 20.0 })
            {
                const MouseRun improved = runMouse(true, true, { frameSeconds(rate) }, profile.motion, profile.seconds);
                const MouseRun plain = runMouse(false, false, { frameSeconds(rate) }, profile.motion, profile.seconds);
                CHECK(improved.values.size() == plain.values.size() &&
                      std::memcmp(improved.values.data(), plain.values.data(), plain.values.size() * sizeof(float)) == 0);
            }
        }
        // the twin: the v1.0 smoothing at 144 turns the slow movement about a quarter of the original's
        const MouseRun slowReference = runMouse(false, false, reference30, profiles[2].motion, profiles[2].seconds);
        const MouseRun slowV1 = runMouse(false, false, { 1.0 / 144.0 }, profiles[2].motion, profiles[2].seconds);
        std::printf("   v1_144 slow %.4f rad = %.2f of the original's\n", slowV1.total, slowV1.total / slowReference.total);
        CHECK(slowV1.total < 0.5 * slowReference.total);
        // no smoothing (inertia 0): every path gives the raw movement
        const MouseRun none = runMouse(true, true, { 1.0 / 144.0 }, profiles[0].motion, profiles[0].seconds, 0.0);
        CHECK(std::fabs(none.total - profiles[0].motion.pixelsUntil(profiles[0].seconds) * pixel) <= 1e-4);
    }

    // ---- 5. the refire timers ---------------------------------------------------------------------------------------------------------------------------------------------
    // the fire key held `seconds`: the shot times of weapon 0 (the single player ship's disruptor, refire 0.5 s)
    std::vector<double> runRefire(bool improved, double rate, double seconds)
    {
        std::vector<double> shots;
        HighFrameRate::setActiveForTesting(improved);
        HighFrameRate::resetSchedulerTicks();
        Game::setSinglePlayer(true);
        ClientShipObjectTemplate *shipTemplate = nullptr;
        ShipObject *const ship = makeShip(shipTemplate);
        Game::setSinglePlayer(false);
        if (ship)
        {
            CHECK(ship->getWeaponActualRefireRate(ShipChassisSlotType::SCST_weapon_first) == 0.5f);
            const double dt = frameSeconds(rate);
            const int frames = framesFor(seconds, dt);
            double now = 0.0;
            for (int i = 0; i < frames; ++i)
            {
                now += dt;
                const float frameTime = static_cast<float>(dt);
                const int64_t ticks = improved ? HighFrameRate::stepSchedulerTicks(frameTime) : HighFrameRate::originalSchedulerTicks(frameTime);
                if (ticks <= 0)
                    continue;
                if (ship->stepRefireTimerForTesting(0, HighFrameRate::objectTimeForTicks(ticks)))
                {
                    shots.push_back(now);
                    ship->resetRefireTimerForTesting(0);
                }
            }
        }
        delete ship;
        delete shipTemplate;
        HighFrameRate::setActiveForTesting(false);
        return shots;
    }

    void testRefire()
    {
        std::printf("-- 5. the ship's refire timers (refire 0.5 s, the fire key held 30 s)\n");
        const std::vector<double> reference = runRefire(false, 30.0, 30.0);
        CHECK(reference.size() > 10);
        if (reference.size() < 3)
            return;
        const double referenceInterval = reference[2] - reference[1];
        const double referenceFrames = std::floor(referenceInterval / frameSeconds(30.0) + 0.5);
        std::printf("   original30   %d shots, every %.0f frames (%.4f s)\n", static_cast<int>(reference.size()), referenceFrames, referenceInterval);
        for (double rate : { 60.0, 120.0, 144.0, 240.0 })
        {
            const std::vector<double> improved = runRefire(true, rate, 30.0);
            const std::vector<double> v1 = runRefire(false, rate, 30.0);
            bool onGrid = improved.size() > 2;
            for (size_t i = 2; i < improved.size(); ++i)
            {
                const double frames = (improved[i] - improved[i - 1]) / kOriginalFrame;
                if (std::fabs(frames - referenceFrames) > 1.0 / (rate * kOriginalFrame) + 1e-3)   // the shot comes on a real frame: within one of them
                    onGrid = false;
            }
            std::printf("   improved %3.0f %d shots   (v1.0 at %3.0f: %d shots)\n", rate, static_cast<int>(improved.size()), rate, static_cast<int>(v1.size()));
            CHECK(std::abs(static_cast<int>(improved.size()) - static_cast<int>(reference.size())) <= 1);
            CHECK(onGrid);
        }
        for (double rate : { 30.0, 20.0 })
            CHECK(runRefire(true, rate, 30.0) == runRefire(false, rate, 30.0));
    }

    // ---- 0. the share of a frame of the original's pacing -------------------------------------------------------------------------------------------------------------
    void testFrameShare()
    {
        std::printf("-- 0. OriginalFrameShare\n");
        HighFrameRate::setActiveForTesting(false);
        {
            OriginalFrameShare share;
            bool ended = false;
            CHECK(share.step(0.004f, ended) == 1.0f && ended);                 // off: 1, every frame
        }
        HighFrameRate::setActiveForTesting(true);
        for (double rate : { 20.0, 30.0, 45.0, 60.0, 144.0, 240.0, 1000.0 })
        {
            OriginalFrameShare share;
            const double dt = frameSeconds(rate);
            double sum = 0.0;
            int frames = 0;
            int ended = 0;
            bool whole = true;
            for (double now = dt; now <= 60.0 + 1e-9; now += dt)
            {
                bool e = false;
                const float s = share.step(static_cast<float>(dt), e);
                sum += s;
                ++frames;
                ended += e ? 1 : 0;
                if (rate <= 30.0 && s != 1.0f)
                    whole = false;
            }
            const double expected = ended + share.getCarry() / kOriginalFrame;
            std::printf("   %6.0f fps: shares %.4f over 60 s, %d frames of the original's pacing ended\n", rate, sum, ended);
            CHECK(std::fabs(sum - expected) < 1e-3);
            CHECK(whole);
        }
        // a hitch after carried time completes the frame: 10 ms, then 50 ms -> 0.30 + 0.70
        {
            OriginalFrameShare share;
            bool e = false;
            const float a = share.step(0.010f, e);
            CHECK(!e);
            const float b = share.step(0.050f, e);
            CHECK(e);
            CHECK(std::fabs(a + b - 1.0f) < 1e-6f);
        }
        HighFrameRate::setActiveForTesting(false);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    installCrashFilter();
    setUpEnvironment();
    installInputMap();
    testFrameShare();
    testCockpitLook();
    testZoomKeys();
    testKeyRepeat();
    testMouseLook();
    testRefire();
    std::printf("w34_00_per_frame_rules_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
