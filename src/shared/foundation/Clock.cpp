// Clock.cpp -- see Clock.h.
#include "Clock.h"
#include "ConfigSharedFoundation.h"
#include "ExitChain.h"
#include "Fatal.h"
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

    const Clock::Platform s_win32 = { &win32Frequency, &win32Counter, &win32Sleep };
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
        std::mutex lock;                     // critical section
        std::condition_variable wake;        // stands in for the semaphore
        std::thread *thread = nullptr;
    };

    State &st()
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
            return st().lastFrameCounter;   // only reached when the Fatal hook returns
        }
        return value;
    }

    void recalibrationThread()
    {
        State &s = st();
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
    State &s = st();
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
    // then (the CRT's _timezone, seconds west of UTC) is stored and negated when it is < 0xa8c0 (SIGNED compare, jge at
    // -- so UTC-5 gives -18000 and UTC+1 gives +3600. The localtime call matters: without a prior tzset the CRT still
    // reports its built-in default (28800, PST).
    {
        time_t t = 0;
        (void)localtime(&t);
    }
    long tz = 0;
    _get_timezone(&tz);
    s.timeZoneSeconds = static_cast<int>(tz);
    if (s.timeZoneSeconds < 0xa8c0)
        s.timeZoneSeconds = -s.timeZoneSeconds;

    // fild last; fdiv frequency; fmul 1000.0f; fstp qword
    s.totalTimeMs = static_cast<double>(s.lastFrameCounter) / static_cast<double>(s.frequency) * 1000.0;
    s.startTimeSeconds = static_cast<int>(timeSeconds());
    s.installed = true;

    if (usesRecalibrationThread)
    {
        s.stopThread = false;
        s.thread = new std::thread(&recalibrationThreadEntry, PerThreadData::isThreadInstalled());
        // The original calls thread->setPriority(4) -> SetThreadPriority(handle, table[4] == 15 ==
        // THREAD_PRIORITY_TIME_CRITICAL), so the 1000 ms calibration window is not stretched by scheduling.
        SetThreadPriority(static_cast<HANDLE>(s.thread->native_handle()), THREAD_PRIORITY_TIME_CRITICAL);
    }
}

void Clock::remove()
{
    State &s = st();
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

bool Clock::isInstalled() { return st().installed; }

void Clock::update()
{
    State &s = st();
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
}

float Clock::frameTime() { return st().frameTime; }
float Clock::invFrameTime() { return st().invFrameTime; }

void Clock::setFrameRateLimit(float framesPerSecond) { st().frameRateLimit = framesPerSecond; }
float Clock::getFrameRateLimit() { return st().frameRateLimit; }

void Clock::setMinFrameRate(float framesPerSecond)
{
    st().maxFrameTime = framesPerSecond == 0.0f ? FLT_MAX : 1.0f / framesPerSecond;
}
float Clock::getMaxFrameTime() { return st().maxFrameTime; }

void Clock::limitFrameRate()
{
    State &s = st();
    if (s.frameRateLimit == 0.0f)
        return;
    const int64_t target = static_cast<int64_t>(static_cast<double>(s.frequency) / static_cast<double>(s.frameRateLimit));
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
    State &s = st();
    int64_t now = 0;
    s_platform->queryCounter(&now);
    return static_cast<int64_t>(static_cast<double>(now - s.lastFrameCounter) / static_cast<double>(s.frequency) * 1000.0 + s.totalTimeMs);
}

int64_t Clock::timeSeconds()
{
    State &s = st();
    int64_t now = 0;
    s_platform->queryCounter(&now);
    return static_cast<int64_t>(static_cast<double>(now - s.lastFrameCounter) / static_cast<double>(s.frequency) + s.totalTimeMs * 0.001);
}

int64_t Clock::lastFrameTimeMs() { return static_cast<int64_t>(st().totalTimeMs); }

int Clock::getTimeZoneSeconds() { return st().timeZoneSeconds; }

float Clock::getFrequency() { return st().frequency; }
int Clock::getStartTimeSeconds() { return st().startTimeSeconds; }
