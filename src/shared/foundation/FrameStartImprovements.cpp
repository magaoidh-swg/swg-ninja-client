// FrameStartImprovements.cpp -- see FrameStartImprovements.h.
#include "FrameStartImprovements.h"

#include "ClientImprovements.h"
#include "ConfigFile.h"
#include "Log.h"
#include "Os.h"
#include "X87ControlWordShadow.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <intrin.h>

namespace
{
    FrameStartImprovements::Settings s_settings;
    bool s_installed = false;

    // ---- the statistics (SWG_W34_04_STATS) ---------------------------------------------------------------------------------------------------------------------
    double s_ticksPerMillisecond = 1.0;
    long long s_windowTicks = 0;              // 0: no statistics
    const double kSlowCallMicroseconds = 50.0;

    struct Window
    {
        long long begin = 0;
        unsigned long long tscBegin = 0;      // __rdtsc at the start (the rate of QueryThreadCycleTime's cycles)
        unsigned long long cpuBegin = 0;      // the main thread's CPU time (100 ns)
        int frames = 0;
        long long pumpTicks = 0;
        long long peekTicks = 0, getTicks = 0, dispatchTicks = 0;
        int peeks = 0, gets = 0, dispatches = 0;
        int slowPeeks = 0;
        long long slowPeekTicks = 0;
        int input = 0, timer = 0, paint = 0, other = 0;
        X87ControlWordShadow::Statistics x87Begin = {};
    };
    Window s_window;
    long long s_pumpStart = 0;
    int s_windowIndex = 0;
    long long s_lastSlowPeek = 0;
    unsigned long long s_cyclesPerMillisecond = 0;   // the time stamp counter's rate (QueryThreadCycleTime counts it), measured over the first window

    const Os::WindowApi *s_inner = nullptr;   // the table the statistics wrappers forward to
    Os::WindowApi s_statsApi = {};

    long long now()
    {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return t.QuadPart;
    }

    unsigned long long mainThreadCpu()
    {
        FILETIME created, exited, kernel, user;
        if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user))
            return 0;
        return ((static_cast<unsigned long long>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime) +
               ((static_cast<unsigned long long>(user.dwHighDateTime) << 32) | user.dwLowDateTime);
    }

    void classify(const void *message)
    {
        const unsigned id = static_cast<const MSG *>(message)->message;
        if ((id >= 0x100 && id <= 0x109) || (id >= 0x200 && id <= 0x20e) || (id >= 0xa0 && id <= 0xad) || id == 0xff)   // keys, mouse, non-client mouse, WM_INPUT
            ++s_window.input;
        else if (id == WM_TIMER || id == 0x118)                                                                          // WM_TIMER, WM_SYSTIMER
            ++s_window.timer;
        else if (id == WM_PAINT)
            ++s_window.paint;
        else
            ++s_window.other;
    }

    int __stdcall statsPeek(void *msg, void *window, unsigned lo, unsigned hi, unsigned remove)
    {
        ULONG64 cycles0 = 0, cycles1 = 0;
        QueryThreadCycleTime(GetCurrentThread(), &cycles0);
        const long long t = now();
        const int result = s_inner->peekMessage(msg, window, lo, hi, remove);
        const long long d = now() - t;
        QueryThreadCycleTime(GetCurrentThread(), &cycles1);
        ++s_window.peeks;
        s_window.peekTicks += d;
        if (static_cast<double>(d) / s_ticksPerMillisecond * 1000.0 > kSlowCallMicroseconds)
        {
            ++s_window.slowPeeks;
            s_window.slowPeekTicks += d;
            // what a slow call was: the thread ran (cycles ~ the wall time: work, a spinning lock) or it waited (a blocked lock, the processor given away)
            Log::write("slow PeekMessage %.2f ms (the thread ran %.2f ms of it), flags %u, result %d, %.0f ms after the previous slow one",
                       static_cast<double>(d) / s_ticksPerMillisecond,
                       s_cyclesPerMillisecond ? static_cast<double>(cycles1 - cycles0) / static_cast<double>(s_cyclesPerMillisecond) : -1.0, remove, result,
                       s_lastSlowPeek ? static_cast<double>(t - s_lastSlowPeek) / s_ticksPerMillisecond : -1.0);
            s_lastSlowPeek = t;
        }
        if (result != 0 && (remove & PM_REMOVE) != 0)
            classify(msg);
        return result;
    }

    int __stdcall statsGet(void *msg, void *window, unsigned lo, unsigned hi)
    {
        const long long t = now();
        const int result = s_inner->getMessage(msg, window, lo, hi);
        s_window.getTicks += now() - t;
        ++s_window.gets;
        if (result > 0)
            classify(msg);
        return result;
    }

    intptr_t __stdcall statsDispatch(const void *msg)
    {
        const long long t = now();
        const intptr_t result = s_inner->dispatchMessage(msg);
        s_window.dispatchTicks += now() - t;
        ++s_window.dispatches;
        return result;
    }

    void beginWindow()
    {
        s_window = Window();
        s_window.begin = now();
        s_window.tscBegin = __rdtsc();
        s_window.cpuBegin = mainThreadCpu();
        s_window.x87Begin = X87ControlWordShadow::getStatistics();
    }

    // the A/B switch (SWG_W34_04_ALTERNATE): off in the even windows, on in the odd ones
    void applyMeasurementState(bool on)
    {
        const FrameStartImprovements::Settings &s = s_settings;
        if (s.alternate == 1 || s.alternate == 2)
            Os::setFastMessagePump(on && s.fastMessagePump);
        if (s.alternate == 1 || s.alternate == 3)
            X87ControlWordShadow::setFastForMeasurement(on && s.fastFpuControl);
    }

    void endWindow()
    {
        const Window &w = s_window;
        const long long end = now();
        if (s_cyclesPerMillisecond == 0 && end > w.begin)
            s_cyclesPerMillisecond = static_cast<unsigned long long>(static_cast<double>(__rdtsc() - w.tscBegin) / (static_cast<double>(end - w.begin) / s_ticksPerMillisecond));
        const double seconds = static_cast<double>(end - w.begin) / s_ticksPerMillisecond / 1000.0;
        const double frames = w.frames > 0 ? static_cast<double>(w.frames) : 1.0;
        const double toMs = 1.0 / s_ticksPerMillisecond;
        const X87ControlWordShadow::Statistics x = X87ControlWordShadow::getStatistics();
        const bool pumpFast = Os::isFastMessagePump();
        const bool fpuFast = X87ControlWordShadow::getMode() == X87ControlWordShadow::M_fast;
        Log::write("statistics: %d frames in %.2f s, fastMessagePump %d, fastFpuControl %d, per frame: frame %.3f ms, main thread cpu %.3f ms, pump %.4f ms "
                   "(peek %.4f ms, get %.4f ms, dispatch %.4f ms), peeks %.3f, gets %.3f, messages %.3f | window: slow peeks %d (%.2f ms), messages input %d timer %d "
                   "paint %d other %d | x87: resyncs %llu, invalidations %llu, sets %llu, skipped %llu, redundant %llu, verified reads %.0f per frame, mismatches %llu, "
                   "stale sets %llu",
                   w.frames, seconds, pumpFast ? 1 : 0, fpuFast ? 1 : 0, seconds * 1000.0 / frames,
                   static_cast<double>(mainThreadCpu() - w.cpuBegin) / 10000.0 / frames, static_cast<double>(w.pumpTicks) * toMs / frames,
                   static_cast<double>(w.peekTicks) * toMs / frames, static_cast<double>(w.getTicks) * toMs / frames, static_cast<double>(w.dispatchTicks) * toMs / frames,
                   w.peeks / frames, w.gets / frames, (w.input + w.timer + w.paint + w.other) / frames, w.slowPeeks, static_cast<double>(w.slowPeekTicks) * toMs,
                   w.input, w.timer, w.paint, w.other, x.resyncs - w.x87Begin.resyncs, x.invalidations - w.x87Begin.invalidations, x.setsMade - w.x87Begin.setsMade,
                   x.setsSkipped - w.x87Begin.setsSkipped, x.setsRedundant - w.x87Begin.setsRedundant,
                   static_cast<double>(x.verifiedReads - w.x87Begin.verifiedReads) / frames, x.mismatches, x.setsStale - w.x87Begin.setsStale);
    }

    double readSeconds(const char *variable)
    {
        const char *const value = std::getenv(variable);
        if (!value || !*value)
            return 0.0;
        const double seconds = std::atof(value);
        return seconds > 0.0 && seconds <= 3600.0 ? seconds : 0.0;
    }
}

FrameStartImprovements::Settings FrameStartImprovements::readSettings(const ConfigFile &config)
{
    Settings s;
    s.improvementsEnabled = ClientImprovements::isEnabled(config);
    s.fastMessagePump = ClientImprovements::isOn(config, "fastMessagePump");
    s.fastFpuControl = ClientImprovements::isOn(config, "fastFpuControl");
    const char *const verify = std::getenv("SWG_W34_04_VERIFY");
    s.verify = verify && verify[0] == '1' && verify[1] == 0;
    s.statisticsSeconds = readSeconds("SWG_W34_04_STATS");
    if (const char *const alternate = std::getenv("SWG_W34_04_ALTERNATE"))
    {
        if (std::strcmp(alternate, "1") == 0 || std::strcmp(alternate, "both") == 0)
            s.alternate = 1;
        else if (std::strcmp(alternate, "pump") == 0)
            s.alternate = 2;
        else if (std::strcmp(alternate, "fpu") == 0)
            s.alternate = 3;
    }
    return s;
}

void FrameStartImprovements::install(const Settings &settings)
{
    s_settings = settings;
    // the A/B windows need the statistics windows; verify mode does not alternate
    if (s_settings.alternate != 0 && s_settings.statisticsSeconds <= 0.0)
        s_settings.statisticsSeconds = 1.0;
    if (s_settings.verify)
        s_settings.alternate = 0;
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    s_ticksPerMillisecond = static_cast<double>(frequency.QuadPart) / 1000.0;

    Os::setFastMessagePump(s_settings.fastMessagePump);
    X87ControlWordShadow::install(!s_settings.fastFpuControl ? X87ControlWordShadow::M_off
                                                             : (s_settings.verify ? X87ControlWordShadow::M_verify : X87ControlWordShadow::M_fast));

    s_windowTicks = 0;
    if (s_settings.statisticsSeconds > 0.0)
    {
        s_windowTicks = static_cast<long long>(s_settings.statisticsSeconds * 1000.0 * s_ticksPerMillisecond);
        s_inner = &Os::getDefaultWindowApi();
        s_statsApi = *s_inner;
        s_statsApi.peekMessage = &statsPeek;
        s_statsApi.getMessage = &statsGet;
        s_statsApi.dispatchMessage = &statsDispatch;
        Os::setWindowApi(&s_statsApi);
        s_windowIndex = 0;
        if (s_settings.alternate != 0)
            applyMeasurementState(false);
        beginWindow();
    }
    s_installed = true;
}

void FrameStartImprovements::remove()
{
    if (!s_installed)
        return;
    if (s_windowTicks != 0)
        Os::setWindowApi(nullptr);
    s_windowTicks = 0;
    Os::setFastMessagePump(false);
    X87ControlWordShadow::remove();
    s_installed = false;
}

const FrameStartImprovements::Settings &FrameStartImprovements::getSettings() { return s_settings; }
bool FrameStartImprovements::isInstalled() { return s_installed; }

std::string FrameStartImprovements::describe()
{
    char text[512];
    const bool fpuFallback = s_installed && s_settings.fastFpuControl && X87ControlWordShadow::getMode() == X87ControlWordShadow::M_off && s_settings.alternate == 0;
    std::snprintf(text, sizeof(text), "fastMessagePump %s, fastFpuControl %s%s%s%s%s", s_settings.fastMessagePump ? "on" : "off", s_settings.fastFpuControl ? "on" : "off",
                  fpuFallback ? " (NOT available: no DLL load notification -- hardware reads)" : "",
                  s_settings.verify && s_settings.fastFpuControl ? "; verify mode (SWG_W34_04_VERIFY: the shadow is checked at every read, not used)" : "",
                  s_settings.alternate != 0 ? (s_settings.alternate == 1 ? "; A/B windows: both" : (s_settings.alternate == 2 ? "; A/B windows: the pump" : "; A/B windows: the x87 shadow")) : "",
                  s_windowTicks != 0 ? "; statistics on" : "");
    return text;
}

void FrameStartImprovements::frameBegin()
{
    X87ControlWordShadow::resync();   // nothing unless the shadow is on (fast or verify)
    if (s_windowTicks == 0)
        return;
    const long long t = now();
    if (t - s_window.begin >= s_windowTicks && s_window.frames > 0)
    {
        endWindow();
        ++s_windowIndex;
        if (s_settings.alternate != 0)
            applyMeasurementState((s_windowIndex & 1) != 0);
        beginWindow();
    }
    ++s_window.frames;
    s_pumpStart = now();
}

void FrameStartImprovements::afterPump()
{
    X87ControlWordShadow::resync();
    if (s_windowTicks != 0)
        s_window.pumpTicks += now() - s_pumpStart;
}

std::string FrameStartImprovements::verifySummary()
{
    if (!s_installed || !s_settings.verify || !s_settings.fastFpuControl)
        return std::string();
    const X87ControlWordShadow::Statistics x = X87ControlWordShadow::getStatistics();
    char text[640];
    int length = std::snprintf(text, sizeof(text), "x87 shadow: %llu hardware reads of the main thread compared, %llu mismatches, %llu resyncs, %llu DLL invalidations, "
                               "%llu sets (%llu would have been left out); frames %d",
                               x.verifiedReads, x.mismatches, x.resyncs, x.invalidations, x.setsMade, x.setsRedundant, Os::getNumberOfUpdates());
    for (unsigned i = 0; i < x.mismatchSites && length > 0 && length < static_cast<int>(sizeof(text)) - 24; ++i)
        length += std::snprintf(text + length, sizeof(text) - static_cast<size_t>(length), "%s0x%08lx", i == 0 ? "; mismatch sites " : " ",
                                static_cast<unsigned long>(reinterpret_cast<uintptr_t>(x.mismatchSite[i])));
    // sets that found the shadow stale (an untold change the hardware read caught; the set was made)
    if (length > 0 && length < static_cast<int>(sizeof(text)) - 40)
        std::snprintf(text + length, sizeof(text) - static_cast<size_t>(length), "; stale sets %llu", x.setsStale);
    return text;
}
