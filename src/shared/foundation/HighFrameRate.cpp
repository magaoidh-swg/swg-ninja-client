// HighFrameRate.cpp -- see HighFrameRate.h.  ORIGINAL DESIGN: no function of the original is reconstructed here.
#include "HighFrameRate.h"

#include "ClientImprovements.h"
#include "Clock.h"
#include "ConfigFile.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

const float HighFrameRate::kOriginalFrameRate = 30.0f;
const double OriginalPacing::kFrameSeconds = 1.0 / 30.0 + 0.00002;   // the frame of the original's limiter (WinMain: 30.0f), see HighFrameRate.h

namespace
{
    const int kPendingUiFrames = 4;                  // the frames of the original's pacing the UI clock can owe (see beginOriginalPacedUpdate)

    struct Probe
    {
        std::FILE *file = nullptr;
        bool headerWritten = false;
        int64_t startCounter = 0;
        double frequency = 1.0;
        bool pending = false;          // the line of the frame whose Clock::update ran last (its events are counted until the next update)
        double pendingMs = 0.0;
        float pendingFrameTime = 0.0f;
        bool pendingEnded = false;
        float pendingOriginalTime = 0.0f;
        uint32_t frameEvents[HighFrameRate::E_count] = {};
        int64_t frameSchedulerTicks = 0;   // the AlterScheduler's milliseconds of the frame (noteSchedulerTicks)
        int linesSinceFlush = 0;
    };

    struct State
    {
        bool installed = false;
        HighFrameRate::Settings settings;
        int refreshRate = 0;
        float effectiveLimit = 30.0f;
        bool active = false;
        bool framePacingActive = false;
        // the global frame of the original's pacing
        double carry = 0.0;
        bool ended = false;
        float originalTime = 0.0f;
        uint64_t originalFrames = 0;
        uint64_t realFrames = 0;          // Clock::update calls
        uint64_t uiTriedFrame = ~0ull;    // the real frame the UI clock last updated on (at most once each)
        int uiPending = 0;                // frames of the original's pacing the UI clock has not yet had a notification for
        float uiPendingTime[kPendingUiFrames] = {};
        float uiUpdateTime = 0.0f;        // the time of the last paced UI update that reached a tick ...
        uint64_t uiUpdateFrame = ~0ull;   // ... and the real frame it happened in
        bool frameTimeOverridden = false;
        uint32_t events[HighFrameRate::E_count] = {};
        Probe probe;
        // the AlterScheduler's pacing (stepSchedulerTicks)
        double schedulerCarry = 0.0;            // the OriginalPacing carry of the scheduler's frames (seconds)
        int64_t schedulerBase = 0;              // the milliseconds at the last end of a frame of the original's pacing
        int64_t schedulerGiven = 0;             // the milliseconds handed to the scheduler
    };

    State &frameRateState()
    {
        static State s;
        return s;
    }

    int64_t counterNow()
    {
        LARGE_INTEGER v;
        QueryPerformanceCounter(&v);
        return v.QuadPart;
    }

    void writePending(Probe &p)
    {
        if (!p.file || !p.pending)
            return;
        std::fprintf(p.file, "t=%.3f;dt=%.6f;o=%d;odt=%.6f;net=%u;ui=%u;tx=%u;sch=%lld\n", p.pendingMs, static_cast<double>(p.pendingFrameTime), p.pendingEnded ? 1 : 0,
                     static_cast<double>(p.pendingOriginalTime), p.frameEvents[HighFrameRate::E_networkUpdate], p.frameEvents[HighFrameRate::E_uiUpdate],
                     p.frameEvents[HighFrameRate::E_transformSent], static_cast<long long>(p.frameSchedulerTicks));
        for (int i = 0; i < HighFrameRate::E_count; ++i)
            p.frameEvents[i] = 0;
        p.frameSchedulerTicks = 0;
        p.pending = false;
        if (++p.linesSinceFlush >= 64)
        {
            std::fflush(p.file);
            p.linesSinceFlush = 0;
        }
    }

    void closeProbe()
    {
        Probe &p = frameRateState().probe;
        if (!p.file)
            return;
        writePending(p);
        std::fclose(p.file);
        p.file = nullptr;
    }
}

// ---- configuration ------------------------------------------------------------------------------------------------------------------------------------------------

HighFrameRate::Settings HighFrameRate::readSettings(const ConfigFile &config)
{
    // through the shared reader of the section (src/shared/clientImprovements), as every improvement does
    Settings s;
    s.improvementsEnabled = ClientImprovements::isEnabled(config);
    float limit = -1.0f;
    if (ClientImprovements::getFrameRateLimit(config, limit))
    {
        s.frameRateLimitGiven = true;
        s.frameRateLimit = limit;
    }
    // framePacing alone (its effect needs `enabled` too: setEffectiveFrameRateLimit); with enabled=0 the reader does not look at it
    s.framePacing = !s.improvementsEnabled || ClientImprovements::isOn(config, "framePacing");
    return s;
}

float HighFrameRate::chooseFrameRateLimit(const Settings &settings, int displayRefreshRate, bool commandLineGiven, float commandLineLimit, bool automated,
                                          float winMainLimit)
{
    if (commandLineGiven)
        return commandLineLimit;                                        // --frame-rate-limit <n|0|original> decides, with the improvements on or off
    if (settings.improvementsEnabled && settings.frameRateLimitGiven)
        return resolveFrameRateLimit(settings, displayRefreshRate);     // the key, when given, for every run (an automated one too)
    if (automated)
        return 0.0f;                                                    // an automated run has no limit
    if (settings.improvementsEnabled)
        return resolveFrameRateLimit(settings, displayRefreshRate);     // the display's refresh rate, at most 144
    return winMainLimit;                                                // improvements off: WinMain's 30, untouched
}

float HighFrameRate::resolveFrameRateLimit(const Settings &settings, int displayRefreshRate)
{
    if (!settings.improvementsEnabled)
        return kOriginalFrameRate;
    if (settings.frameRateLimitGiven)
        return settings.frameRateLimit;
    if (displayRefreshRate < 30)
        return static_cast<float>(kUnknownRefreshFrameRate);
    return static_cast<float>(displayRefreshRate > kMaximumDefaultFrameRate ? kMaximumDefaultFrameRate : displayRefreshRate);
}

int HighFrameRate::queryDisplayRefreshRate()
{
    DEVMODEW mode;
    ZeroMemory(&mode, sizeof(mode));
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode))
        return 0;
    // 0 and 1 mean "the hardware's default" (the documentation of DEVMODE dmDisplayFrequency)
    return mode.dmDisplayFrequency > 1 ? static_cast<int>(mode.dmDisplayFrequency) : 0;
}

void HighFrameRate::install(const ConfigFile &config)
{
    State &s = frameRateState();
    closeProbe();
    s.settings = readSettings(config);
    s.refreshRate = queryDisplayRefreshRate();
    s.effectiveLimit = kOriginalFrameRate;
    s.active = false;
    s.framePacingActive = false;
    resetOriginalFrame();
    resetSchedulerTicks();
    for (int i = 0; i < E_count; ++i)
        s.events[i] = 0;
    s.installed = true;

    const char *const probe = std::getenv("SWG_FRAME_PROBE");
    if (probe && probe[0])
    {
        s.probe = Probe();
        s.probe.file = std::fopen(probe, "w");
        if (s.probe.file)
        {
            static char buffer[1 << 16];
            std::setvbuf(s.probe.file, buffer, _IOFBF, sizeof(buffer));
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            s.probe.frequency = static_cast<double>(f.QuadPart);
            s.probe.startCounter = counterNow();
            static bool s_atExit = false;
            if (!s_atExit)
            {
                s_atExit = true;
                std::atexit(&closeProbe);
            }
        }
    }
}

void HighFrameRate::remove()
{
    closeProbe();
    State &s = frameRateState();
    s.installed = false;
    s.active = false;
    s.framePacingActive = false;
    Clock::setImprovedFramePacing(false);
}

bool HighFrameRate::isInstalled() { return frameRateState().installed; }
const HighFrameRate::Settings &HighFrameRate::getSettings() { return frameRateState().settings; }
bool HighFrameRate::isImprovementsEnabled() { return frameRateState().installed && frameRateState().settings.improvementsEnabled; }
int HighFrameRate::getDisplayRefreshRate() { return frameRateState().refreshRate; }
float HighFrameRate::getConfiguredFrameRateLimit() { return resolveFrameRateLimit(frameRateState().settings, frameRateState().refreshRate); }

void HighFrameRate::setEffectiveFrameRateLimit(float limit)
{
    State &s = frameRateState();
    s.effectiveLimit = limit;
    const bool enabled = s.installed && s.settings.improvementsEnabled;
    s.active = enabled && limit != kOriginalFrameRate;
    s.framePacingActive = enabled && s.settings.framePacing;
    Clock::setImprovedFramePacing(s.framePacingActive);
    resetOriginalFrame();
}

bool HighFrameRate::isActive() { return frameRateState().active; }
bool HighFrameRate::isFramePacingActive() { return frameRateState().framePacingActive; }

void HighFrameRate::setActiveForTesting(bool active)
{
    frameRateState().active = active;
    resetOriginalFrame();
}

void HighFrameRate::setFramePacingForTesting(bool improved)
{
    frameRateState().framePacingActive = improved;
    Clock::setImprovedFramePacing(improved);
}

bool HighFrameRate::isHighResolutionTimerAvailable() { return Clock::isHighResolutionTimerAvailable(); }

// ---- the global frame of the original's pacing --------------------------------------------------------------------------------------------------------------------

void HighFrameRate::onClockUpdate(float frameTime)
{
    State &s = frameRateState();
    ++s.realFrames;
    if (s.active)
    {
        s.originalTime = OriginalPacing::advance(s.carry, frameTime, s.ended);
        if (s.ended)
        {
            ++s.originalFrames;
            if (s.uiPending < kPendingUiFrames)
                s.uiPendingTime[s.uiPending++] = s.originalTime;
            else
                s.uiPendingTime[kPendingUiFrames - 1] += s.originalTime;   // more owed than kept: the last one becomes a longer frame
        }
    }
    else
    {
        // emulation off: every frame is a frame of the original's pacing (nothing reads this but the probe)
        s.ended = true;
        s.originalTime = frameTime;
        ++s.originalFrames;
    }

    Probe &p = s.probe;
    if (p.file)
    {
        if (!p.headerWritten)
        {
            std::fprintf(p.file, "probe=w31_01;enabled=%d;active=%d;limit=%.3f;pacing=%d;refresh=%d;highResolutionTimer=%d\n", s.settings.improvementsEnabled ? 1 : 0,
                         s.active ? 1 : 0, static_cast<double>(s.effectiveLimit), s.framePacingActive ? 1 : 0, s.refreshRate, Clock::isHighResolutionTimerAvailable() ? 1 : 0);
            p.headerWritten = true;
        }
        writePending(p);
        p.pending = true;
        p.pendingMs = static_cast<double>(counterNow() - p.startCounter) * 1000.0 / p.frequency;
        p.pendingFrameTime = frameTime;
        p.pendingEnded = s.ended;
        p.pendingOriginalTime = s.originalTime;
    }
}

bool HighFrameRate::originalFrameEnded() { return frameRateState().ended; }
float HighFrameRate::originalFrameTime() { return frameRateState().ended ? frameRateState().originalTime : 0.0f; }
uint64_t HighFrameRate::getOriginalFrameCount() { return frameRateState().originalFrames; }

void HighFrameRate::resetOriginalFrame()
{
    State &s = frameRateState();
    s.carry = 0.0;
    s.ended = false;
    s.originalTime = 0.0f;
    s.uiTriedFrame = ~0ull;
    s.uiPending = 0;
    s.uiUpdateFrame = ~0ull;
}

// ---- the UI clock -------------------------------------------------------------------------------------------------------------------------------------------------

bool HighFrameRate::beginOriginalPacedUpdate()
{
    State &s = frameRateState();
    if (!s.active)
        return true;
    if (s.uiPending == 0 || s.uiTriedFrame == s.realFrames)
        return false;
    s.uiTriedFrame = s.realFrames;
    Clock::beginFrameTimeOverride(s.uiPendingTime[0]);
    s.frameTimeOverridden = true;
    return true;
}

void HighFrameRate::endOriginalPacedUpdate(uint32_t ticksApplied)
{
    State &s = frameRateState();
    if (s.frameTimeOverridden)
    {
        Clock::endFrameTimeOverride();
        s.frameTimeOverridden = false;
    }
    if (ticksApplied == 0 || s.uiPending == 0)
        return;   // the update reached no UI clock tick: the frame of the original's pacing waits for the next real frame
    s.uiUpdateTime = s.uiPendingTime[0];         // the time the UI clock's listeners saw in this real frame (getUiUpdateTime)
    s.uiUpdateFrame = s.realFrames;
    for (int i = 1; i < s.uiPending; ++i)
        s.uiPendingTime[i - 1] = s.uiPendingTime[i];
    --s.uiPending;
    noteEvent(E_uiUpdate);
}

int HighFrameRate::getPendingUiFrames() { return frameRateState().uiPending; }

bool HighFrameRate::getUiUpdateTime(float &time)
{
    const State &s = frameRateState();
    if (!s.active || s.uiUpdateFrame != s.realFrames)
        return false;
    time = s.uiUpdateTime;
    return true;
}

// ---- the probe -----------------------------------------------------------------------------------------------------------------------------------------------------

void HighFrameRate::noteEvent(Event event)
{
    if (event < 0 || event >= E_count)
        return;
    State &s = frameRateState();
    ++s.events[event];
    if (s.probe.file)
        ++s.probe.frameEvents[event];
}

void HighFrameRate::noteSchedulerTicks(int64_t ticks)
{
    Probe &p = frameRateState().probe;
    if (p.file)
        p.frameSchedulerTicks += ticks;
}

bool HighFrameRate::isProbing() { return frameRateState().probe.file != nullptr; }
uint32_t HighFrameRate::getEventCount(Event event) { return (event >= 0 && event < E_count) ? frameRateState().events[event] : 0u; }

// ---- per-frame smoothing -----------------------------------------------------------------------------------------------------------------------------------------

float HighFrameRate::perFrameFactor(float factor, float frameTime)
{
    if (!frameRateState().active)
        return factor;
    if (!(factor >= 0.0f) || factor >= 2.0f)
        return factor;                       // no decay of the same rate exists (a diverging or negative factor): as the original
    if (!(frameTime > 0.0f))
        return 0.0f;                         // a frame without time does not move
    const double frames = static_cast<double>(frameTime) * static_cast<double>(kOriginalFrameRate);
    const double remaining = std::pow(std::fabs(1.0 - static_cast<double>(factor)), frames);
    return static_cast<float>(1.0 - remaining);
}

// ---- the AlterScheduler's milliseconds -------------------------------------------------------------------------------------------------------------------------

int64_t HighFrameRate::originalSchedulerTicks(float frameTime)
{
    // fld (the float elapsed time), fmul by the float 1000.0 kept in an x87 register (the product of two floats is exact in a double), __ftol2
    return static_cast<int64_t>(static_cast<double>(frameTime) * 1000.0);
}

float HighFrameRate::objectTimeForTicks(int64_t ticks)
{
    // the tick difference (exact) times the float seconds per tick (1.0f / 1000.0f), rounded once to a float when it is stored
    return static_cast<float>(static_cast<double>(ticks) * static_cast<double>(1.0f / 1000.0f));
}

int64_t HighFrameRate::stepSchedulerTicks(float frameTime)
{
    State &s = frameRateState();
    bool ended = false;
    const float original = OriginalPacing::advance(s.schedulerCarry, frameTime, ended);
    if (ended)
        s.schedulerBase += originalSchedulerTicks(original);       // the whole milliseconds the original's scheduler gives that frame
    // inside a frame of the original's pacing the milliseconds follow the time (the carry is less than a frame: the target never goes back, see the doc)
    const int64_t target = s.schedulerBase + static_cast<int64_t>(s.schedulerCarry * 1000.0);
    const int64_t ticks = target > s.schedulerGiven ? target - s.schedulerGiven : 0;
    s.schedulerGiven += ticks;
    return ticks;
}

float HighFrameRate::schedulerTimeForTicks(int64_t ticks, float frameTime)
{
    if (originalSchedulerTicks(frameTime) == ticks)
        return frameTime;
    // the float nearest frameTime inside the millisecond: the low end when frameTime is below it, the high end when above
    const bool below = originalSchedulerTicks(frameTime) < ticks;
    float t = static_cast<float>((below ? static_cast<double>(ticks) : static_cast<double>(ticks + 1)) / 1000.0);
    for (int i = 0; i < 16 && originalSchedulerTicks(t) != ticks; ++i)
        t = std::nextafter(t, below ? 1.0e9f : 0.0f);
    if (originalSchedulerTicks(t) != ticks)
        t = static_cast<float>((static_cast<double>(ticks) + 0.5) / 1000.0);   // never reached for the values a frame has; the middle of the millisecond
    return t;
}

int64_t HighFrameRate::getSchedulerOriginalTicks() { return frameRateState().schedulerBase; }

void HighFrameRate::resetSchedulerTicks()
{
    State &s = frameRateState();
    s.schedulerCarry = 0.0;
    s.schedulerBase = 0;
    s.schedulerGiven = 0;
}

float OriginalSchedulerFrames::step(float time, bool &ended)
{
    if (!HighFrameRate::isActive())
    {
        ended = true;
        return time;
    }
    const int64_t total = HighFrameRate::getSchedulerOriginalTicks();
    if (m_last < 0 || total < m_last)
        m_last = total;                      // the first step, or a new world (ClientWorld::install reset the scheduler's pacing)
    const int64_t delta = total - m_last;
    m_last = total;
    ended = delta > 0;
    return delta > 0 ? HighFrameRate::objectTimeForTicks(delta) : 0.0f;
}

// ---- OriginalPacing -------------------------------------------------------------------------------------------------------------------------------------------------

float OriginalPacing::advance(double &carry, float frameTime, bool &ended)
{
    ended = false;
    if (!(frameTime > 0.0f))
        return 0.0f;
    const double time = static_cast<double>(frameTime);
    if (time >= kFrameSeconds)
    {
        // a frame at least as long as the limiter's: the original would have drawn it as one frame (with the time left over before it)
        const double total = carry + time;
        carry = 0.0;
        ended = true;
        return static_cast<float>(total);
    }
    carry += time;
    if (carry >= kFrameSeconds)
    {
        carry -= kFrameSeconds;
        ended = true;
        return static_cast<float>(kFrameSeconds);
    }
    return 0.0f;
}

float OriginalPacing::step(float frameTime)
{
    if (!HighFrameRate::isActive())
        return frameTime;
    bool ended = false;
    return advance(m_carry, frameTime, ended);
}

// ---- OriginalFrameShare -------------------------------------------------------------------------------------------------------------------------------------------------

// the share of a frame of the original's pacing (HighFrameRate.h).  The progress through the original's frames is (frames ended) + carry / frame; a frame's share is
// the growth of that progress: a short frame dt / frame (also when it ends one: the carry after it is the rest), a long frame 1 - carry / frame (it ends the current
// frame with the time carried before it, and nothing is carried after it).  A long frame with nothing carried is exactly 1.0
double OriginalFrameShare::advance(double &carry, float frameTime, bool &ended)
{
    const double before = carry;
    static_cast<void>(OriginalPacing::advance(carry, frameTime, ended));
    if (ended)
        return 1.0 - before / OriginalPacing::kFrameSeconds + carry / OriginalPacing::kFrameSeconds;
    return (carry - before) / OriginalPacing::kFrameSeconds;
}

float OriginalFrameShare::step(float frameTime, bool &ended)
{
    if (!HighFrameRate::isActive())
    {
        ended = true;
        return 1.0f;
    }
    return static_cast<float>(advance(m_carry, frameTime, ended));
}
