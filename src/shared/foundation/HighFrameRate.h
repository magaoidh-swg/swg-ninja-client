// HighFrameRate.h -- play above the original's 30 frames a second with the original's real-time game behaviour.
//
//
// Configuration (section [ClientImprovements] of the client's ConfigFile, read by install through the shared reader src/shared/clientImprovements):
//   enabled         1 (default) | 0: every improvement off -- the original's code path
//   frameRateLimit  the frame rate limit: absent / negative / not a number = the display's refresh rate, at most 144 (60 when it is not known), for an interactive
//                   run; 0 = no limit; 30 = the original (this improvement off: no emulation, the original's limit); otherwise the value (at most 1000).  A value
//                   given applies to an automated run too (SWG_CLIENT_FRAME_RATE_LIMIT=30 runs a test suite at the original's 30)
//   framePacing     1 (default) | 0: Clock::limitFrameRate waits on a high resolution waitable timer (CREATE_WAITABLE_TIMER_HIGH_RESOLUTION) and spins the
//                   last 0.8 ms instead of the original's Sleep with the UI library's 10 ms timer period
// --frame-rate-limit on the command line overrides frameRateLimit (an automated run without either has no limit).  The original's pacing is
// emulated whenever the improvements are on and the Clock's limit is not the original's 30 (also without a limit).
//
// Test support: SWG_FRAME_PROBE=<file> writes one line per frame (the real frame time, whether a frame of the original's pacing ended and its time, the network
// pump runs, UI clock updates and transforms sent in that frame, the AlterScheduler's milliseconds) for tests/w31_01.
#ifndef SWG_FOUNDATION_HIGHFRAMERATE_H
#define SWG_FOUNDATION_HIGHFRAMERATE_H

#include <cstdint>

class ConfigFile;

class HighFrameRate
{
public:
    static const float kOriginalFrameRate;          // 30.0f: WinMain (ClientFoundationData::kFrameRateLimit)
    static const int kMaximumDefaultFrameRate = 144;
    static const int kUnknownRefreshFrameRate = 60;

    struct Settings
    {
        bool improvementsEnabled = true;   // [ClientImprovements] enabled
        bool frameRateLimitGiven = false;  // frameRateLimit present and not negative
        float frameRateLimit = -1.0f;      // its value
        bool framePacing = true;           // [ClientImprovements] framePacing
    };

    // reads the section (no side effects)
    static Settings readSettings(const ConfigFile &config);
    // the limit of an interactive run from the settings and the display's refresh rate (0 when unknown)
    static float resolveFrameRateLimit(const Settings &settings, int displayRefreshRate);
    // the Clock's limit of a run (ClientMain): --frame-rate-limit decides; then, with the improvements on, a frameRateLimit given in the section (every run, an
    // automated one too); then an automated run has none; then an interactive run gets resolveFrameRateLimit with the improvements on, `winMainLimit` (WinMain's
    // 30) without them -- the original's choice whenever the improvements are off
    static float chooseFrameRateLimit(const Settings &settings, int displayRefreshRate, bool commandLineGiven, float commandLineLimit, bool automated, float winMainLimit);
    // the refresh rate of the primary display (EnumDisplaySettings ENUM_CURRENT_SETTINGS), 0 when it is not known
    static int queryDisplayRefreshRate();

    // ClientMain, after the configuration and before SetupSharedFoundation::install: the settings, the refresh rate, the frame probe (SWG_FRAME_PROBE)
    static void install(const ConfigFile &config);
    static void remove();
    static bool isInstalled();
    static const Settings &getSettings();
    static bool isImprovementsEnabled();
    static int getDisplayRefreshRate();
    // the limit an interactive run gets when the improvements are on (resolveFrameRateLimit of the installed settings)
    static float getConfiguredFrameRateLimit();

    // ClientMain, after Clock::install: the limit the Clock got.  The original's pacing is emulated when the improvements are on and it is not 30; the
    // improved frame pacing is on when the improvements and framePacing are on (Clock::setImprovedFramePacing)
    static void setEffectiveFrameRateLimit(float limit);
    static bool isActive();                     // the original's 30 frames a second are emulated for the per-frame systems
    static bool isFramePacingActive();
    static void setActiveForTesting(bool active);
    static void setFramePacingForTesting(bool improved);   // Clock::setImprovedFramePacing
    static bool isHighResolutionTimerAvailable();          // Clock's waitable timer could be created

    // ---- the global frame of the original's pacing (Clock::update feeds it with every frame time) --------------------------------------------------------------
    static void onClockUpdate(float frameTime);
    static bool originalFrameEnded();           // a frame of the original's pacing ended with this frame
    static float originalFrameTime();           // its length (0 when none ended)
    static uint64_t getOriginalFrameCount();
    static void resetOriginalFrame();           // tests

    // ---- the UI clock (UIManager::SetUpdatePacing): the UI updates once per frame of the original's pacing, and while it does Clock::frameTime is the time of
    // that frame (the 3D viewers alter their objects with it).  A frame of the original's pacing waits for the UI until an update reaches a UI clock
    // tick (the emulated frames end on real frames, so two of them can come one short real frame apart where the original's never do): end(ticks) with no tick
    // keeps it for the next real frame, so every one of them gives exactly one UI clock notification ------------------------------------------------------------------
    static bool beginOriginalPacedUpdate();
    static void endOriginalPacedUpdate(uint32_t ticksApplied);
    static int getPendingUiFrames();             // tests
    // Test support (CuiFadeProbe): true when the UI clock updated in this real frame on the paced path, with the time its listeners saw (the frame of the
    // original's pacing it caught up with, which can be one that ended in an earlier real frame)
    static bool getUiUpdateTime(float &time);

    // ---- the frame probe (SWG_FRAME_PROBE) --------------------------------------------------------------------------------------------------------------------------
    enum Event
    {
        E_networkUpdate,     // Game::runGameLoopOnce ran GameNetwork::update
        E_uiUpdate,          // the UI clock updated (beginOriginalPacedUpdate answered true)
        E_transformSent,     // the player or the pilot sent a transform
        E_count
    };
    static void noteEvent(Event event);
    // the milliseconds the AlterScheduler advanced in this frame (ClientWorld::update; the probe's column sch -- the objects' clock against the real time)
    static void noteSchedulerTicks(int64_t ticks);
    static bool isProbing();
    static uint32_t getEventCount(Event event);   // since install (tests)

    // ---- per-frame smoothing (FreeChaseCamera): the factor `factor` the original applies once per frame at 30 frames a second, for a frame of `frameTime`
    // seconds: 1 - (1 - factor)^(frameTime * 30) for 0 <= factor < 2 (|1 - factor| for an overshooting factor), the factor itself otherwise or when inactive
    static float perFrameFactor(float factor, float frameTime);

    // ---- the AlterScheduler's milliseconds ----------------------------------------------------------------------------------------------------------------------
    // The original's AlterScheduler advances its clock -- the one every object's alter time comes from (alterSingleObject: the ticks since the
    // object's last alter * 0.001f) -- by the frame time truncated to whole milliseconds, once a frame (incrementSchedulerTimerByElapsedTime, __ftol2
    // a frame without a whole millisecond is bumped to one).  At the original's 30 frames a second that is 33 of every 33.35 ms (98.9 % of real time); at 120
    // frames a second 8 of 8.33 ms (96 %), at 144 6 of 6.94 ms (86 %): above 30 the objects -- the player's walk, the animations, the DataTransform timers --
    // run slower in real time, and above 1000 the bump makes them run faster.  On the paced path ClientWorld::update hands the scheduler the milliseconds the
    // frames of the original's pacing give: each one its whole milliseconds (33 for 1/30 s + 20 us; a longer one its own), following the time inside it so the
    // objects still move every drawn frame.  A frame that brings no whole millisecond alters no object (the original's bump would add one).
    static int64_t stepSchedulerTicks(float frameTime);
    // the float nearest `frameTime` that the scheduler turns into exactly `ticks` milliseconds (the exact product with 1000, truncated): `frameTime`
    // itself when it already does.  AlterScheduler::getTimeSinceLastFrame (DoorObject::alter) reads that float, so it stays the frame's time
    static float schedulerTimeForTicks(int64_t ticks, float frameTime);
    // the milliseconds of the frames of the original's pacing that ended in the scheduler's pacing so far (OriginalSchedulerFrames)
    static int64_t getSchedulerOriginalTicks();
    static void resetSchedulerTicks();          // ClientWorld::install: a new world starts the scheduler's pacing again
    // what the original's scheduler gives a frame of `frameTime` (without the bump): the original's arithmetic, for tests
    static int64_t originalSchedulerTicks(float frameTime);
    // an object's alter time for `ticks` milliseconds, as alterSingleObject computes it: (float)(ticks * (double)0.001f)
    static float objectTimeForTicks(int64_t ticks);
};

// An object's per-frame timers (the DataTransform timers of PlayerCreatureController and PlayerShipController, which are cleared
// when they fire, so their period is a whole number of the object's frames).  step(time) answers the time the original's frames would have given the timers
// since the last step: the whole milliseconds of every frame of the original's pacing that ended in the scheduler since then (33 ms each, as the original's
// alter time of a 1/30 s frame: the 0.2 s timer fires every 7 of them, 0.231 s), with `ended` set when at least one did; with the emulation off `time` itself,
// `ended` set.  The first step only takes the scheduler's count (0, not ended).
class OriginalSchedulerFrames
{
public:
    OriginalSchedulerFrames() : m_last(-1) {}
    float step(float time, bool &ended);
    void reset() { m_last = -1; }

private:
    int64_t m_last;
};

// One consumer's view of the original's frames: step(frameTime) answers the time of the original frame that ended with this frame (0 when none did), or
// frameTime itself when the emulation is off.  The rule is the limiter's: a frame at least 1/30 s long is one original frame (with
// whatever time was left over before it); shorter frames add up, and every 1/30 s of them is one original frame of exactly 1/30 s (the rest is carried, so
// the original frames come at 30 a second on average whatever the frame rate).
class OriginalPacing
{
public:
    // the length of a frame of the original's pacing: the limiter's 1/30 s plus 20 microseconds.  The original's frames are never shorter than 1/30 s (the limiter
    // spins until the counter reaches frequency / 30 ticks, then the loop runs its message pump before the next Clock::update; a running client measures 29.7
    // frames a second at the cap).  With frames of exactly 1/30 s the float timers of the game would reach an interval of N thirtieths of a second after N or
    // N + 1 frames depending on rounding; 20 microseconds more (far above the rounding of a float sum over 300 frames, far below the live overshoot) makes it N,
    // as in the original.  29.98 frames a second.
    static const double kFrameSeconds;
    OriginalPacing() : m_carry(0.0) {}
    float step(float frameTime);
    void reset() { m_carry = 0.0; }
    double getCarry() const { return m_carry; }
    // the rule itself (no activity check): `ended` is set when an original frame ended
    static float advance(double &carry, float frameTime, bool &ended);

private:
    double m_carry;
};

// New code, no counterpart in the original: a step the original makes once per frame at its 30 frames a second -- an amount added per frame
// without the frame time (the cockpit camera's joystick look), or a whole frame's input run through a per-frame rule (the mouse look's smoothing)
// -- spread over the real frames.  step(frameTime) answers the share of a frame of the original's pacing this frame is, by OriginalPacing's rule: a frame at least
// as long as the original's with no time carried before it is exactly 1 (so at and below 30 frames a second every frame is 1, the original's arithmetic); a shorter frame
// is its time over the original frame's (1/30 s + 20 us); a long frame after carried time completes that frame (1 - carry / frame).  The shares of a run add up
// to the frames of the original's pacing that ended plus the part of the current one, so an amount times the share adds up to the original's per-frame amount
// times its frames over the same real time.  `ended` is set when a frame of the original's pacing ended with this frame.  With the emulation off: 1, ended.
class OriginalFrameShare
{
public:
    OriginalFrameShare() : m_carry(0.0) {}
    float step(float frameTime, bool &ended);
    void reset() { m_carry = 0.0; }
    // the part of the current frame of the original's pacing already elapsed, in seconds (OriginalPacing's carry)
    double getCarry() const { return m_carry; }
    // the rule itself (no activity check): the share of a frame of `frameTime` seconds when `carry` seconds of the current frame of the original's pacing elapsed
    // before it; `carry` and `ended` as OriginalPacing::advance
    static double advance(double &carry, float frameTime, bool &ended);

private:
    double m_carry;
};

#endif
