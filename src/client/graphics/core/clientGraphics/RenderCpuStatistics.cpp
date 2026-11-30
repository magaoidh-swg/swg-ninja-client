// RenderCpuStatistics.cpp -- see RenderCpuStatistics.h.
#include "clientGraphics/RenderCpuStatistics.h"

#include "clientGraphics/FastAppearances.h"
#include "clientGraphics/Graphics.h"
#include "GraphicsApi.h"
#include "Log.h"
#include "RenderStatisticsApi.h"
#include "RenderTimingApi.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
    // the breakdown (SWG_W34_02_BREAKDOWN=1): the open parts' child time and the totals per (part, qualifier)
    struct PartTotal
    {
        int64_t inclusive = 0;
        int64_t exclusive = 0;
        int64_t calls = 0;
    };
    std::vector<int64_t> s_partChildTicks;    // one entry per open PartScope: the inclusive ticks of the parts that ended inside it
    std::map<std::pair<const char *, const char *>, PartTotal> s_parts;
    RenderTimingApi::GetRenderTimingsFunction s_getTimings = nullptr;     // the plugin's Recon_GetRenderTimings (RenderTimingApi.h)
    long long s_timingStart[RenderTimingApi::P_count] = {};
    unsigned s_timingCallsStart[RenderTimingApi::P_count] = {};
    bool s_haveTimingStart = false;

    int s_state = -1;                         // -1 = not read yet, 0 = off, 1 = on
    double s_intervalSeconds = 0.0;
    double s_ticksPerSecond = 1.0;

    int s_depth[RenderCpuStatistics::S_count] = {};
    int64_t s_ticks[RenderCpuStatistics::S_count] = {};

    int64_t s_windowStart = 0;
    uint64_t s_frames = 0;
    double s_threadCpuStart = 0.0;
    double s_processCpuStart = 0.0;
    unsigned s_deviceStart[RenderStatisticsApi::C_count] = {};
    bool s_haveDeviceStart = false;
    int s_deviceAnswered = 0;                 // counters the plugin knows (an older or newer plugin may answer fewer or more than C_count)
    int s_timingAnswered = 0;                 // parts the plugin times

    // measurement only: SWG_W33_01_STATS_FRAMES=<n> -- the device counters' totals of every n presented frames, one line per window, by
    // frame number rather than by real time, so two runs of the same frames (the frame lock) can be compared counter for counter
    int s_frameWindow = -1;                   // -1 not read yet, 0 off, n > 0
    uint64_t s_frameNumber = 0;               // frames presented so far (the first one is frame 1)
    unsigned s_frameWindowStart[RenderStatisticsApi::C_count] = {};
    int64_t s_sorterNodes = 0;

    RenderStatisticsApi::GetRenderStatisticsFunction s_getDevice = nullptr;
    RenderStatisticsApi::SetFastRenderingForMeasurementFunction s_setFast = nullptr;
    bool s_lookedForDevice = false;
    bool s_alternate = false;                 // SWG_W33_01_ALTERNATE=1: fastRendering flips at every window (the A/B measurement)
    int s_alternateNext = 0;
    // SWG_W34_02_ALTERNATE=1: the sorter's side of fastAppearances (FastAppearances.h) flips at every window, off first (the level of detail clock is
    // set once at install and stays); the "statistics:" line names the setting and the calls made / left out
    bool s_alternateAppearances = false;
    int s_alternateAppearancesNext = 0;
    FastAppearances::Statistics s_appearancesStart;

    double fileTimeSeconds(const FILETIME &time)
    {
        return static_cast<double>((static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime) * 1e-7;
    }

    double threadCpuSeconds()
    {
        FILETIME created, exited, kernel, user;
        if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user))
            return 0.0;
        return fileTimeSeconds(kernel) + fileTimeSeconds(user);
    }

    double processCpuSeconds()
    {
        FILETIME created, exited, kernel, user;
        if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
            return 0.0;
        return fileTimeSeconds(kernel) + fileTimeSeconds(user);
    }

    // the plugin's Recon_GetRenderStatistics (the module of the Gl_api's slot functions, as SoftwareBlendSkeletalShaderPrimitive::configureGpuSkinning finds it)
    RenderStatisticsApi::GetRenderStatisticsFunction deviceStatistics()
    {
        if (s_lookedForDevice)
            return s_getDevice;
        const Gl_api *const api = Graphics::getApi();
        if (!api || !api->verify)
            return nullptr;
        s_lookedForDevice = true;
        HMODULE module = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(api->verify), &module))
        {
            s_getDevice = reinterpret_cast<RenderStatisticsApi::GetRenderStatisticsFunction>(GetProcAddress(module, SWG_RENDER_STATISTICS_EXPORT));
            s_setFast = reinterpret_cast<RenderStatisticsApi::SetFastRenderingForMeasurementFunction>(GetProcAddress(module, SWG_SET_FAST_RENDERING_FOR_MEASUREMENT_EXPORT));
            s_getTimings = reinterpret_cast<RenderTimingApi::GetRenderTimingsFunction>(GetProcAddress(module, SWG_RENDER_TIMINGS_EXPORT));
        }
        return s_getDevice;
    }

    void startWindow(int64_t now)
    {
        // the A/B measurement: every window runs with the other setting (off first), the shadow of the plugin forgotten at each switch
        if (s_alternate && deviceStatistics() && s_setFast)
        {
            s_setFast(s_alternateNext);
            s_alternateNext = 1 - s_alternateNext;
        }
        if (s_alternateAppearances)
        {
            FastAppearances::setOnForMeasurement(s_alternateAppearancesNext != 0);   // only within the configured key: never overrides fastAppearances=0
            s_alternateAppearancesNext = 1 - s_alternateAppearancesNext;
        }
        s_appearancesStart = FastAppearances::getStatistics();
        s_windowStart = now;
        s_frames = 0;
        for (int i = 0; i < RenderCpuStatistics::S_count; ++i)
            s_ticks[i] = 0;
        s_threadCpuStart = threadCpuSeconds();
        s_processCpuStart = processCpuSeconds();
        s_sorterNodes = 0;
        s_parts.clear();
        int fast = 0;
        s_deviceAnswered = deviceStatistics() ? deviceStatistics()(s_deviceStart, RenderStatisticsApi::C_count, &fast) : 0;
        s_haveDeviceStart = s_deviceAnswered > 0;
        s_timingAnswered = (RenderCpuStatistics::isBreakdownEnabled() && deviceStatistics() && s_getTimings) ? s_getTimings(s_timingStart, s_timingCallsStart, RenderTimingApi::P_count) : 0;
        s_haveTimingStart = s_timingAnswered > 0;
    }

    void writeWindow(int64_t now)
    {
        const double seconds = static_cast<double>(now - s_windowStart) / s_ticksPerSecond;
        const double frames = static_cast<double>(s_frames);
        const double perFrame = 1000.0 / (frames > 0.0 ? frames : 1.0);
        const double threadCpu = threadCpuSeconds() - s_threadCpuStart;
        const double processCpu = processCpuSeconds() - s_processCpuStart;
        double ms[RenderCpuStatistics::S_count];
        for (int i = 0; i < RenderCpuStatistics::S_count; ++i)
            ms[i] = static_cast<double>(s_ticks[i]) / s_ticksPerSecond * perFrame;
        const double other = ms[RenderCpuStatistics::S_worldScene] - ms[RenderCpuStatistics::S_appearanceRender] - ms[RenderCpuStatistics::S_sorterDraw];

        unsigned device[RenderStatisticsApi::C_count] = {};
        int fast = -1;
        const bool haveDevice = s_haveDeviceStart && deviceStatistics()(device, RenderStatisticsApi::C_count, &fast) > 0;
        const int answered = (std::min)(s_deviceAnswered, static_cast<int>(RenderStatisticsApi::C_count));
        std::string made, skipped;
        if (haveDevice)
        {
            char item[96];
            for (int i = 0; i < answered && i < RenderStatisticsApi::gameCounters(); ++i)
            {
                std::snprintf(item, sizeof(item), "%s%s %.1f", RenderStatisticsApi::isSkippedCounter(i) ? (skipped.empty() ? "" : ", ") : (made.empty() ? "" : ", "),
                              RenderStatisticsApi::counterName(i), static_cast<double>(device[i] - s_deviceStart[i]) / (frames > 0.0 ? frames : 1.0));
                (RenderStatisticsApi::isSkippedCounter(i) ? skipped : made) += item;
            }
        }
        Log::write("statistics: %llu frames in %.2f s, fastRendering %d, per frame: frame %.3f ms, main thread cpu %.3f ms, process cpu %.3f ms | world scene "
                   "%.3f ms (appearance render %.3f, sorter draw %.3f, other %.3f), present %.3f ms, graphics api %.3f ms | sorter nodes %.1f | device: %s | skipped: %s",
                   static_cast<unsigned long long>(s_frames), seconds, fast, seconds * perFrame, threadCpu * perFrame, processCpu * perFrame,
                   ms[RenderCpuStatistics::S_worldScene], ms[RenderCpuStatistics::S_appearanceRender], ms[RenderCpuStatistics::S_sorterDraw], other,
                   ms[RenderCpuStatistics::S_present], ms[RenderCpuStatistics::S_graphicsApi], static_cast<double>(s_sorterNodes) / (frames > 0.0 ? frames : 1.0), haveDevice ? made.c_str() : "-",
                   haveDevice ? skipped.c_str() : "-");
        if (haveDevice)
        {
            // the visual upgrades' own work (the scene target's composites, the plugin's own passes and copies), only when there was some
            std::string upgrade;
            bool any = false;
            char item[96];
            for (int i = RenderStatisticsApi::gameCounters(); i < answered; ++i)
            {
                any = any || device[i] != s_deviceStart[i];
                std::snprintf(item, sizeof(item), "%s%s %.2f", upgrade.empty() ? "" : ", ", RenderStatisticsApi::counterName(i),
                              static_cast<double>(device[i] - s_deviceStart[i]) / (frames > 0.0 ? frames : 1.0));
                upgrade += item;
            }
            if (any)
                Log::write("upgrade passes per frame: %s", upgrade.c_str());
        }

        {
            const FastAppearances::Statistics a = FastAppearances::getStatistics();
            const double framesOrOne = frames > 0.0 ? frames : 1.0;
            Log::write("statistics: fastAppearances %d | per frame: setLights made %.1f left out %.1f, setAlphaFadeOpacity made %.1f left out %.1f",
                       FastAppearances::isOn() ? 1 : 0, static_cast<double>(a.lightCallsMade - s_appearancesStart.lightCallsMade) / framesOrOne,
                       static_cast<double>(a.lightCallsSkipped - s_appearancesStart.lightCallsSkipped) / framesOrOne,
                       static_cast<double>(a.alphaFadeCallsMade - s_appearancesStart.alphaFadeCallsMade) / framesOrOne,
                       static_cast<double>(a.alphaFadeCallsSkipped - s_appearancesStart.alphaFadeCallsSkipped) / framesOrOne);
        }

        if (!s_parts.empty())
        {
            std::vector<std::pair<std::pair<const char *, const char *>, PartTotal>> parts(s_parts.begin(), s_parts.end());
            std::sort(parts.begin(), parts.end(), [](const auto &a, const auto &b) { return a.second.exclusive > b.second.exclusive; });
            // one "breakdown:" line per window, continued in "breakdown+:" lines (a log line holds a few kilobytes)
            std::string text;
            bool first = true;
            char item[256];
            const double framesOrOne = frames > 0.0 ? frames : 1.0;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                const char *qualifier = parts[i].first.second;
                if (qualifier && std::strncmp(qualifier, "class ", 6) == 0)
                    qualifier += 6;
                std::snprintf(item, sizeof(item), "%s%s%s%s%s %.3f / %.3f ms x%.1f", text.empty() ? "" : ", ", parts[i].first.first, qualifier ? "[" : "",
                              qualifier ? qualifier : "", qualifier ? "]" : "", static_cast<double>(parts[i].second.exclusive) / s_ticksPerSecond * perFrame,
                              static_cast<double>(parts[i].second.inclusive) / s_ticksPerSecond * perFrame, static_cast<double>(parts[i].second.calls) / framesOrOne);
                text += item;
                if (text.size() > 1500 || i + 1 == parts.size())
                {
                    Log::write("breakdown%s %s", first ? ":" : "+:", text.c_str());
                    first = false;
                    text.clear();
                }
            }
        }

        // the plugin's parts (inclusive), when it times them
        long long timing[RenderTimingApi::P_count] = {};
        unsigned timingCalls[RenderTimingApi::P_count] = {};
        if (s_haveTimingStart && s_getTimings(timing, timingCalls, RenderTimingApi::P_count) > 0)
        {
            std::string text;
            char item[160];
            const double framesOrOne = frames > 0.0 ? frames : 1.0;
            for (int i = 0; i < s_timingAnswered && i < RenderTimingApi::P_count; ++i)
            {
                std::snprintf(item, sizeof(item), "%s%s %.3f ms x%.1f", text.empty() ? "" : ", ", RenderTimingApi::partName(i),
                              static_cast<double>(timing[i] - s_timingStart[i]) / s_ticksPerSecond * perFrame,
                              static_cast<double>(timingCalls[i] - s_timingCallsStart[i]) / framesOrOne);
                text += item;
            }
            Log::write("plugin: %s", text.c_str());
        }
    }
}

int RenderCpuStatistics::breakdownState = -1;

bool RenderCpuStatistics::readBreakdownState()
{
    const char *const value = std::getenv("SWG_W34_02_BREAKDOWN");
    breakdownState = (isEnabled() && value && value[0] == '1' && value[1] == 0) ? 1 : 0;
    return breakdownState == 1;
}

int64_t RenderCpuStatistics::beginPart()
{
    s_partChildTicks.push_back(0);
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return counter.QuadPart != 0 ? counter.QuadPart : 1;
}

void RenderCpuStatistics::endPart(const char *part, const char *qualifier, int64_t started)
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    const int64_t inclusive = counter.QuadPart - started;
    const int64_t children = s_partChildTicks.empty() ? 0 : s_partChildTicks.back();
    if (!s_partChildTicks.empty())
        s_partChildTicks.pop_back();
    if (!s_partChildTicks.empty())
        s_partChildTicks.back() += inclusive;
    PartTotal &total = s_parts[std::make_pair(part, qualifier)];
    total.inclusive += inclusive;
    total.exclusive += inclusive - children;
    ++total.calls;
}

bool RenderCpuStatistics::isEnabled()
{
    if (s_state < 0)
    {
        s_state = 0;
        const char *const value = std::getenv("SWG_W33_01_STATS");
        if (value && *value)
        {
            const double seconds = std::atof(value);
            if (seconds > 0.0)
            {
                s_intervalSeconds = seconds;
                LARGE_INTEGER frequency;
                QueryPerformanceFrequency(&frequency);
                s_ticksPerSecond = static_cast<double>(frequency.QuadPart);
                s_state = 1;
                const char *const alternate = std::getenv("SWG_W33_01_ALTERNATE");
                s_alternate = alternate && alternate[0] == '1' && alternate[1] == 0;
                const char *const alternateAppearances = std::getenv("SWG_W34_02_ALTERNATE");
                s_alternateAppearances = alternateAppearances && alternateAppearances[0] == '1' && alternateAppearances[1] == 0;
            }
        }
    }
    return s_state == 1;
}

int64_t RenderCpuStatistics::begin(Section section)
{
    if (s_depth[section]++ != 0)
        return 0;
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return counter.QuadPart;
}

void RenderCpuStatistics::end(Section section, int64_t started)
{
    if (--s_depth[section] != 0 || started == 0)
        return;
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    s_ticks[section] += counter.QuadPart - started;
}

void RenderCpuStatistics::addSorterNodes(int nodes)
{
    if (isEnabled())
        s_sorterNodes += nodes;
}

namespace
{
    // SWG_W33_01_STATS_FRAMES=<n>: after every n-th presented frame, the totals of the device counters over the last n frames (frames 1 .. n, n + 1 .. 2 n, ...)
    void frameIndexedStatistics()
    {
        if (s_frameWindow < 0)
        {
            const char *const value = std::getenv("SWG_W33_01_STATS_FRAMES");
            const int n = value ? std::atoi(value) : 0;
            s_frameWindow = n > 0 ? n : 0;
        }
        if (s_frameWindow == 0)
            return;
        ++s_frameNumber;
        if (s_frameNumber % static_cast<uint64_t>(s_frameWindow) != 0)
            return;
        unsigned device[RenderStatisticsApi::C_count] = {};
        int fast = -1;
        const int answered = deviceStatistics() ? (std::min)(deviceStatistics()(device, RenderStatisticsApi::C_count, &fast), static_cast<int>(RenderStatisticsApi::C_count)) : 0;
        std::string text;
        char item[96];
        for (int i = 0; i < answered; ++i)
        {
            std::snprintf(item, sizeof(item), "%s%s%s %u", text.empty() ? "" : ", ", RenderStatisticsApi::isSkippedCounter(i) ? "skipped " : "",
                          RenderStatisticsApi::counterName(i), device[i] - s_frameWindowStart[i]);
            text += item;
            s_frameWindowStart[i] = device[i];
        }
        Log::write("frames %llu..%llu: %s", static_cast<unsigned long long>(s_frameNumber - static_cast<uint64_t>(s_frameWindow) + 1),
                   static_cast<unsigned long long>(s_frameNumber), answered > 0 ? text.c_str() : "no device counters");
    }
}

void RenderCpuStatistics::endFrame()
{
    if (s_frameWindow != 0)
        frameIndexedStatistics();          // one test of an int when unset
    if (!isEnabled())
        return;
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    if (s_windowStart == 0)
    {
        startWindow(counter.QuadPart);
        return;
    }
    ++s_frames;
    if (static_cast<double>(counter.QuadPart - s_windowStart) / s_ticksPerSecond >= s_intervalSeconds)
    {
        writeWindow(counter.QuadPart);
        startWindow(counter.QuadPart);
    }
}
