// Clock.cpp -- see Clock.h.
#include "Clock.h"
#include "ConfigSharedFoundation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "HighFrameRate.h"
#include "Os.h"
#include "PerThreadData.h"

#include <cfloat>
#include <condition_variable>
#include <ctime>
#include <mutex>
#include <thread>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    bool win32Frequency(int64_t *f)
    {
        LARGE_INTEGER v;
        if (!QueryPerformanceFrequency(&v))
            return false;
        *f = v.QuadPart;
        return true;
    }
    bool win32Counter(int64_t *c)
    {
        LARGE_INTEGER v;
        if (!QueryPerformanceCounter(&v))
            return false;
        *c = v.QuadPart;
        return true;
    }
    void win32Sleep(unsigned ms) { Sleep(ms); }

    // New code, no counterpart in the original: the high resolution waitable timer of the improved frame pacing (Windows 10 1803 and later); created on first
    // use by the thread that limits the frame rate (the main thread)
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
    HANDLE s_waitTimer = nullptr;
    bool s_waitTimerTried = false;

    HANDLE waitTimer()
    {
        if (!s_waitTimerTried)
        {
            s_waitTimerTried = true;
            s_waitTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        }
        return s_waitTimer;
    }

    bool win32WaitSeconds(double seconds)
    {
        const HANDLE timer = waitTimer();
        if (!timer || !(seconds > 0.0))
            return false;
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(seconds * 1e7);   // relative, in 100 ns units
        if (due.QuadPart == 0)
            return false;
        if (!SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, 0))
            return false;
        return WaitForSingleObject(timer, INFINITE) == WAIT_OBJECT_0;
    }

    const Clock::Platform s_win32 = { &win32Frequency, &win32Counter, &win32Sleep, &win32WaitSeconds };
    const Clock::Platform *s_platform = &s_win32;

    struct State
    {
        bool    installed = false;
        bool    usesSleep = false;
        float   frameRateLimit = 0.0f;
        float   frequency = 1.0f;
        float   shadowFrequency = 1.0f;      // updated by the recalibration thread, copied in update
        double  totalTimeMs = 0.0;
        int     startTimeSeconds = 0;
        float   maxFrameTime = FLT_MAX;
        float   frameTime = 0.0f;
        int64_t lastFrameCounter = 0;
        float   invFrameTime = 0.0f;
        bool    stopThread = false;
        int     timeZoneSeconds = 0;
        bool    improvedPacing = false;      // new code: limitFrameRate waits on the high resolution timer
        int     frameTimeOverrides = 0;      // new code: nesting depth of begin/endFrameTimeOverride
        float   savedFrameTime = 0.0f;
        float   savedInvFrameTime = 0.0f;
        std::mutex lock;                     // critical section
        std::condition_variable wake;        // stands in for the semaphore
        std::thread *thread = nullptr;
    };

    State &clockState()
    {
        static State *s = new State;
        return *s;
    }

    int64_t queryCounterOrFatal(const char *message)
    {
        int64_t value = 0;
        if (!s_platform->queryCounter(&value))
        {
            Fatal("%s", message);
            return clockState().lastFrameCounter;   // only reached when the Fatal hook returns
        }
        return value;
    }

    void recalibrationThread()
    {
        State &s = clockState();
        bool done = false;
        while (!done)
        {
            int64_t a = 0, b = 0;
            s_platform->queryCounter(&a);
            {
                std::unique_lock<std::mutex> wait(s.lock);
                // wait up to 1000 ms for the stop request (original: semaphore wait with a 1000 ms timeout)
                s.wake.wait_for(wait, std::chrono::milliseconds(1000), [&s] { return s.stopThread; });
            }
            s_platform->queryCounter(&b);
            const int64_t delta = b - a;
            std::lock_guard<std::mutex> guard(s.lock);
            if (!s.stopThread)
            {
                if (delta != 0)
                    s.shadowFrequency = static_cast<float>(delta);
            }
            else
                done = true;
        }
    }

    // thread-framework entry used for the "Clock" thread created: Os::setThreadName(id, name)
    // PerThreadData::threadInstall, run the body, PerThreadData::threadRemove.
    void recalibrationThreadEntry(bool withPerThreadData)
    {
        Os::setThreadName(GetCurrentThreadId(), "Clock");   // name string
        if (withPerThreadData)
            PerThreadData::threadInstall();
        recalibrationThread();
        if (withPerThreadData)
            PerThreadData::threadRemove();
    }
}

const Clock::Platform &Clock::getWin32Platform() { return s_win32; }
void Clock::setPlatform(const Platform *platform) { s_platform = platform ? platform : &s_win32; }

void Clock::install(bool usesSleep, bool usesRecalibrationThread)
{
    State &s = clockState();
    s.usesSleep = usesSleep;
    ExitChain::add(&Clock::remove, "Clock::remove", 0, false);

    int64_t freq = 0;
    if (!s_platform->queryFrequency(&freq))
        Fatal("Clock::install QPF failed");
    s.lastFrameCounter = 0;
    int64_t counter = 0;
    if (!s_platform->queryCounter(&counter))
        Fatal("Clock::install QPC failed");
    s.lastFrameCounter = counter;

    s.frequency = static_cast<float>(freq);
    s.shadowFrequency = s.frequency;

    if (ConfigSharedFoundation::getFrameRateLimit() != 0.0f)
        setFrameRateLimit(ConfigSharedFoundation::getFrameRateLimit());
    setMinFrameRate(ConfigSharedFoundation::getMinFrameRate());

    // `time_t t = 0; localtime(&t);` (is the CRT localtime, which runs __tzset as a side effect)
    // then (the CRT's _timezone, seconds west of UTC) is stored and negated when it is < 43200, 12 hours (SIGNED compare, jge at
    // -- so UTC-5 gives -18000 and UTC+1 gives +3600. The localtime call matters: without a prior tzset the CRT still
    // reports its built-in default (28800, PST).
    {
        time_t t = 0;
        (void)localtime(&t);
    }
    long tz = 0;
    _get_timezone(&tz);
    s.timeZoneSeconds = static_cast<int>(tz);
    if (s.timeZoneSeconds < 43200)
        s.timeZoneSeconds = -s.timeZoneSeconds;

    // fild last; fdiv frequency; fmul 1000.0f; fstp qword
    s.totalTimeMs = static_cast<double>(s.lastFrameCounter) / static_cast<double>(s.frequency) * 1000.0;
    s.startTimeSeconds = static_cast<int>(timeSeconds());
    s.installed = true;

    if (usesRecalibrationThread)
    {
        s.stopThread = false;
        s.thread = new std::thread(&recalibrationThreadEntry, PerThreadData::isThreadInstalled());
        // The original's thread->setPriority(4) is SetThreadPriority(handle, 15), i.e.
        // THREAD_PRIORITY_TIME_CRITICAL, so the 1000 ms calibration window is not stretched by scheduling.
        SetThreadPriority(static_cast<HANDLE>(s.thread->native_handle()), THREAD_PRIORITY_TIME_CRITICAL);
    }
}

void Clock::remove()
{
    State &s = clockState();
    if (s.thread)
    {
        {
            std::lock_guard<std::mutex> guard(s.lock);
            s.stopThread = true;
        }
        s.wake.notify_all();
        s.thread->join();
        delete s.thread;
        s.thread = nullptr;
    }
    s.installed = false;
}

bool Clock::isInstalled() { return clockState().installed; }

void Clock::update()
{
    State &s = clockState();
    const int64_t now = queryCounterOrFatal("Clock::update QPC failed");
    const int64_t delta = now - s.lastFrameCounter;
    const float dt = static_cast<float>(static_cast<double>(delta) / static_cast<double>(s.frequency));
    // the x87 stack keeps the UNROUNDED quotient for the multiply (fst dword stores a rounded copy only)
    s.totalTimeMs = static_cast<double>(delta) / static_cast<double>(s.frequency) * 1000.0 + s.totalTimeMs;
    {
        std::lock_guard<std::mutex> guard(s.lock);
        s.frequency = s.shadowFrequency;
    }
    if (!Os::isFrameTimeFrozen())
    {
        s.frameTime = dt;
        if (s.maxFrameTime < dt)
            s.frameTime = s.maxFrameTime;
        s.invFrameTime = 1.0f / s.frameTime;
    }
    s.lastFrameCounter = now;
    // new code: the frames of the original's 30 frames a second pacing (nothing changes here unless [ClientImprovements] asks for it)
    HighFrameRate::onClockUpdate(s.frameTime);
}

float Clock::frameTime() { return clockState().frameTime; }
float Clock::invFrameTime() { return clockState().invFrameTime; }

void Clock::setFrameRateLimit(float framesPerSecond) { clockState().frameRateLimit = framesPerSecond; }
float Clock::getFrameRateLimit() { return clockState().frameRateLimit; }

void Clock::setMinFrameRate(float framesPerSecond)
{
    clockState().maxFrameTime = framesPerSecond == 0.0f ? FLT_MAX : 1.0f / framesPerSecond;
}
float Clock::getMaxFrameTime() { return clockState().maxFrameTime; }

namespace
{
    // ORIGINAL DESIGN (no counterpart in the original): the improved limiter.  The same target as the original (frequency / limit ticks after the last update), but the
    // wait is a high resolution waitable timer until kSpinSeconds before the target, then a spin on the counter: no 10 ms timer tick to overshoot, no early
    // wake-up to burn the whole frame.  Without the timer (an older Windows, a test platform without waitSeconds) it is the original's loop.
    const double kSpinSeconds = 0.0008;

    bool limitImproved(const State &s, int64_t target)
    {
        if (!s_platform->waitSeconds)
            return false;
        for (;;)
        {
            int64_t now = 0;
            if (!s_platform->queryCounter(&now))
            {
                Fatal("Clock::limitFrameRate QPC failed");
                return true;
            }
            const int64_t elapsed = now - s.lastFrameCounter;
            if (elapsed >= target)
                return true;
            const double remaining = static_cast<double>(target - elapsed) / static_cast<double>(s.frequency);
            if (remaining > kSpinSeconds + 0.0002)
            {
                if (!s_platform->waitSeconds(remaining - kSpinSeconds))
                    return false;   // the timer failed: the original's loop finishes the frame
            }
            else
                YieldProcessor();
        }
    }
}

void Clock::limitFrameRate()
{
    State &s = clockState();
    if (s.frameRateLimit == 0.0f)
        return;
    const int64_t target = static_cast<int64_t>(static_cast<double>(s.frequency) / static_cast<double>(s.frameRateLimit));
    if (s.improvedPacing && limitImproved(s, target))   // new code: [ClientImprovements] framePacing
        return;
    for (;;)
    {
        int64_t now = 0;
        if (!s_platform->queryCounter(&now))
        {
            Fatal("Clock::limitFrameRate QPC failed");
            return;   // only reached when the Fatal hook returns
        }
        const int64_t elapsed = now - s.lastFrameCounter;
        if (elapsed >= target)
            break;
        if (s.usesSleep)
        {
            const unsigned ms = static_cast<unsigned>(static_cast<int64_t>(
                static_cast<double>(target - elapsed) / static_cast<double>(s.frequency) * 1000.0));
            if (ms > 2)
                s_platform->sleepMs(ms);
        }
    }
}

int64_t Clock::timeMs()
{
    State &s = clockState();
    int64_t now = 0;
    s_platform->queryCounter(&now);
    return static_cast<int64_t>(static_cast<double>(now - s.lastFrameCounter) / static_cast<double>(s.frequency) * 1000.0 + s.totalTimeMs);
}

int64_t Clock::timeSeconds()
{
    State &s = clockState();
    int64_t now = 0;
    s_platform->queryCounter(&now);
    return static_cast<int64_t>(static_cast<double>(now - s.lastFrameCounter) / static_cast<double>(s.frequency) + s.totalTimeMs * 0.001);
}

int64_t Clock::lastFrameTimeMs() { return static_cast<int64_t>(clockState().totalTimeMs); }

int Clock::getTimeZoneSeconds() { return clockState().timeZoneSeconds; }

float Clock::getFrequency() { return clockState().frequency; }

// ---- improved frame pacing (new code; no counterpart in the original) ------------------------------------------------------------------------------------------------
void Clock::setImprovedFramePacing(bool improved) { clockState().improvedPacing = improved; }
bool Clock::isImprovedFramePacing() { return clockState().improvedPacing; }
bool Clock::isHighResolutionTimerAvailable() { return s_platform->waitSeconds != nullptr && (s_platform != &s_win32 || waitTimer() != nullptr); }

void Clock::beginFrameTimeOverride(float frameTime)
{
    State &s = clockState();
    if (s.frameTimeOverrides++ == 0)
    {
        s.savedFrameTime = s.frameTime;
        s.savedInvFrameTime = s.invFrameTime;
    }
    s.frameTime = frameTime;
    s.invFrameTime = frameTime != 0.0f ? 1.0f / frameTime : s.savedInvFrameTime;
}

void Clock::endFrameTimeOverride()
{
    State &s = clockState();
    if (s.frameTimeOverrides == 0)
        return;
    if (--s.frameTimeOverrides == 0)
    {
        s.frameTime = s.savedFrameTime;
        s.invFrameTime = s.savedInvFrameTime;
    }
}
int Clock::getStartTimeSeconds() { return clockState().startTimeSeconds; }
