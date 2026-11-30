// BatchShadowStatistics.cpp -- see BatchShadowStatistics.h (new code, measurement only; ORIGINAL DESIGN).
#include "clientGraphics/BatchShadowStatistics.h"

#include "Log.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    int     s_state = -1;                        // -1 not read yet, 0 off, 1 on
    double  s_intervalSeconds = 1.0;
    double  s_ticksPerSecond = 1.0;
    bool    s_alternate = false;
    int     s_phase = -1;                        // the alternation of this window (-1 none)
    int     s_nextPhase = 0;
    int     s_configuredBatch = -1;
    int     s_configuredShadows = -1;

    int64_t  s_windowStart = 0;
    uint64_t s_frames = 0;
    int64_t  s_ticks[BatchShadowStatistics::T_count] = {};
    uint64_t s_counters[BatchShadowStatistics::C_count] = {};
    double   s_threadCpuStart = 0.0;

    const char *const cs_counterNames[BatchShadowStatistics::C_count] = {
        "appearances", "gpu appearances", "gpu draws", "gpu primitives", "gpu vertices", "cpu primitives", "cpu vertices", "group builds", "fallbacks",
        "primitives", "same direction", "near faces", "all faces", "edges rebuilt", "uncached", "face tests", "animating kept"};

    double fileTimeSeconds(const FILETIME &t)
    {
        ULARGE_INTEGER v;
        v.LowPart = t.dwLowDateTime;
        v.HighPart = t.dwHighDateTime;
        return static_cast<double>(v.QuadPart) * 1e-7;
    }

    double threadCpuSeconds()
    {
        FILETIME creation, exit, kernel, user;
        if (!GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user))
            return 0.0;
        return fileTimeSeconds(kernel) + fileTimeSeconds(user);
    }

    void startWindow(int64_t now)
    {
        if (s_alternate)
        {
            s_phase = s_nextPhase;
            s_nextPhase = 1 - s_nextPhase;
        }
        s_windowStart = now;
        s_frames = 0;
        for (int i = 0; i < BatchShadowStatistics::T_count; ++i)
            s_ticks[i] = 0;
        for (int i = 0; i < BatchShadowStatistics::C_count; ++i)
            s_counters[i] = 0;
        s_threadCpuStart = threadCpuSeconds();
    }

    void writeWindow(int64_t now)
    {
        const double seconds = static_cast<double>(now - s_windowStart) / s_ticksPerSecond;
        const double frames = s_frames > 0 ? static_cast<double>(s_frames) : 1.0;
        const double perFrame = 1000.0 / frames;
        const double threadCpu = threadCpuSeconds() - s_threadCpuStart;
        double ms[BatchShadowStatistics::T_count];
        for (int i = 0; i < BatchShadowStatistics::T_count; ++i)
            ms[i] = static_cast<double>(s_ticks[i]) / s_ticksPerSecond * perFrame;
        std::string batch, shadows;
        char item[96];
        for (int i = 0; i < BatchShadowStatistics::C_count; ++i)
        {
            std::string &text = i < BatchShadowStatistics::C_shadowPrimitives ? batch : shadows;
            std::snprintf(item, sizeof(item), "%s%s %.1f", text.empty() ? "" : ", ", cs_counterNames[i], static_cast<double>(s_counters[i]) / frames);
            text += item;
        }
        // the switches of this window: the alternation decides when it runs, else the configuration
        const int batchState = s_phase >= 0 ? (s_configuredBatch > 0 ? s_phase : 0) : s_configuredBatch;
        const int shadowState = s_phase >= 0 ? (s_configuredShadows > 0 ? s_phase : 0) : s_configuredShadows;
        Log::write("statistics: %llu frames in %.2f s, gpuBatchSkinning %d, cachedShadowVolumes %d, per frame: frame %.3f ms, main thread cpu %.3f ms | "
                   "batch queue %.3f ms, batch draw %.3f ms, shadow extrude %.3f ms, shadow add %.3f ms | batch: %s | shadows: %s",
                   static_cast<unsigned long long>(s_frames), seconds, batchState, shadowState, seconds * perFrame, threadCpu * perFrame,
                   ms[BatchShadowStatistics::T_batchQueue], ms[BatchShadowStatistics::T_batchDraw], ms[BatchShadowStatistics::T_shadowExtrude],
                   ms[BatchShadowStatistics::T_shadowAdd], batch.c_str(), shadows.c_str());
    }
}

bool BatchShadowStatistics::isEnabled()
{
    if (s_state < 0)
    {
        s_state = 0;
        const char *const value = std::getenv("SWG_W34_03_STATS");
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
                const char *const alternate = std::getenv("SWG_W34_03_ALTERNATE");
                s_alternate = alternate && alternate[0] == '1' && alternate[1] == 0;
                s_phase = s_alternate ? 0 : -1;          // off until the first window starts
                s_nextPhase = 0;
            }
        }
    }
    return s_state == 1;
}

int64_t BatchShadowStatistics::now()
{
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return counter.QuadPart;
}

void BatchShadowStatistics::addTime(Timer timer, int64_t started)
{
    if (s_state == 1 && started != 0)
        s_ticks[timer] += now() - started;
}

void BatchShadowStatistics::add(Counter counter, unsigned n)
{
    if (s_state == 1)
        s_counters[counter] += n;
}

int BatchShadowStatistics::alternatePhase()
{
    return isEnabled() ? s_phase : -1;
}

void BatchShadowStatistics::setConfigured(int gpuBatchSkinning, int cachedShadowVolumes)
{
    if (gpuBatchSkinning >= 0)
        s_configuredBatch = gpuBatchSkinning;
    if (cachedShadowVolumes >= 0)
        s_configuredShadows = cachedShadowVolumes;
}

void BatchShadowStatistics::endFrame()
{
    if (!isEnabled())
        return;
    const int64_t counter = now();
    if (s_windowStart == 0)
    {
        startWindow(counter);
        return;
    }
    ++s_frames;
    if (static_cast<double>(counter - s_windowStart) / s_ticksPerSecond >= s_intervalSeconds)
    {
        writeWindow(counter);
        startWindow(counter);
    }
}
