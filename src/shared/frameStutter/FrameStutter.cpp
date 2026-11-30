// FrameStutter.cpp -- see FrameStutter.h.
#include "FrameStutter.h"

#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    const int kSlots = 64;
    const int kMaxScopesInLine = 14;

    struct Slot
    {
        const char *name = nullptr;
        int depth = 0;
        int count = 0;
        long long ticks = 0;
        long long maxTicks = 0;
        // the values of the frame that ended last (getLastScopeMs / Count)
        int lastCount = 0;
        long long lastTicks = 0;
        // the detail of the longest Scope of the frame (Scope's detail argument), and of the frame that ended last
        std::string maxDetail;
        std::string lastMaxDetail;
    };

    struct State
    {
        bool installed = false;
        DWORD thread = 0;
        double threshold = 0.0;
        double msPerTick = 0.0;
        bool frameOpen = false;
        bool loading = false;
        long long frameBegin = 0;
        long long lastMark = 0;
        long long steps[FrameStutter::S_count] = {};
        long long lastSteps[FrameStutter::S_count] = {};
        Slot slots[kSlots];
        int slotCount = 0;
        long long frameIndex = 0;
        double lastFrameMs = 0.0;
        double lastFrameCpuMs = 0.0;
        // the thread's CPU time: QueryThreadCycleTime counts time stamp counter cycles; their rate is measured against the performance counter since install
        unsigned long long frameCycles = 0;
        unsigned long long installTsc = 0;
        long long installTicks = 0;
        FrameStutter::Totals play;
        FrameStutter::Totals load;
        std::string lastLongLine;
        FrameStutter::LongFrameCallback callback = nullptr;
    };

    State &state()
    {
        static State s;
        return s;
    }

    long long now()
    {
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }

    const char *const kStepNames[FrameStutter::S_count] = { "os", "garbage", "loaderCallbacks", "scheduler", "input", "network", "managers", "beforeScene", "scene", "ui", "audio",
                                                             "textureRenderers", "draw", "present", "templates", "limit", "probe", "outside" };

    bool onMeasuredThread(const State &s) { return s.installed && GetCurrentThreadId() == s.thread; }

    int findSlot(State &s, const char *name)
    {
        for (int i = 0; i < s.slotCount; ++i)
            if (s.slots[i].name == name)
                return i;
        if (s.slotCount >= kSlots)
            return -1;
        s.slots[s.slotCount].name = name;
        return s.slotCount++;
    }

    // the slot of the scope `name` (the same literal, or the same text); null when no scope of that name has run
    const Slot *findSlotByName(const State &s, const char *name)
    {
        for (int i = 0; i < s.slotCount; ++i)
            if (s.slots[i].name == name || (name && s.slots[i].name && std::strcmp(s.slots[i].name, name) == 0))
                return &s.slots[i];
        return nullptr;
    }

    unsigned long long threadCycles()
    {
        ULONG64 cycles = 0;
        QueryThreadCycleTime(GetCurrentThread(), &cycles);
        return cycles;
    }

    // milliseconds of `cycles` time stamp counter cycles (0 until the rate is known: 50 ms after install)
    double cyclesToMs(const State &s, unsigned long long cycles, long long ticksNow)
    {
        const double elapsedMs = static_cast<double>(ticksNow - s.installTicks) * s.msPerTick;
        if (elapsedMs < 50.0)
            return 0.0;
        const double cyclesPerMs = static_cast<double>(__rdtsc() - s.installTsc) / elapsedMs;
        return cyclesPerMs > 0.0 ? static_cast<double>(cycles) / cyclesPerMs : 0.0;
    }

    // the "[stutter]" text of the frame that just ended
    std::string describe(const State &s, double ms, double cpuMs, bool loading)
    {
        char buffer[4096];
        int used = std::snprintf(buffer, sizeof(buffer), "[stutter] frame %lld%s: %.1f ms (cpu %.1f) | steps:", s.frameIndex, loading ? " (loading)" : "", ms, cpuMs);
        for (int i = 0; i < FrameStutter::S_count && used > 0 && used < static_cast<int>(sizeof(buffer)); ++i)
        {
            const double stepMs = static_cast<double>(s.steps[i]) * s.msPerTick;
            if (stepMs >= 0.5)
                used += std::snprintf(buffer + used, sizeof(buffer) - static_cast<size_t>(used), " %s %.1f", kStepNames[i], stepMs);
        }
        // the scopes, the longest first (at most kMaxScopesInLine)
        int order[kSlots];
        int n = 0;
        for (int i = 0; i < s.slotCount; ++i)
            if (s.slots[i].count > 0)
                order[n++] = i;
        std::sort(order, order + n, [&s](int a, int b) { return s.slots[a].ticks > s.slots[b].ticks; });
        if (n > 0 && used > 0 && used < static_cast<int>(sizeof(buffer)))
            used += std::snprintf(buffer + used, sizeof(buffer) - static_cast<size_t>(used), " | scopes:");
        for (int k = 0; k < n && k < kMaxScopesInLine && used > 0 && used < static_cast<int>(sizeof(buffer)); ++k)
        {
            const Slot &slot = s.slots[order[k]];
            if (slot.ticks > 0)
                used += std::snprintf(buffer + used, sizeof(buffer) - static_cast<size_t>(used), " %s %dx %.1f ms (max %.1f%s%.120s)", slot.name, slot.count,
                                      static_cast<double>(slot.ticks) * s.msPerTick, static_cast<double>(slot.maxTicks) * s.msPerTick,
                                      slot.maxDetail.empty() ? "" : " ", slot.maxDetail.c_str());
            else
                used += std::snprintf(buffer + used, sizeof(buffer) - static_cast<size_t>(used), " %s %dx", slot.name, slot.count);
        }
        buffer[sizeof(buffer) - 1] = 0;
        return std::string(buffer);
    }

    void endFrame(State &s, long long end, unsigned long long cyclesNow)
    {
        s.steps[FrameStutter::S_outside] += end - s.lastMark;
        const double ms = static_cast<double>(end - s.frameBegin) * s.msPerTick;
        const double cpuMs = cyclesToMs(s, cyclesNow - s.frameCycles, end);
        s.lastFrameMs = ms;
        s.lastFrameCpuMs = cpuMs;
        FrameStutter::Totals &totals = s.loading ? s.load : s.play;
        ++totals.frames;
        totals.totalMs += ms;
        totals.cpuTotalMs += cpuMs;
        if (ms >= 50.0)
            ++totals.over50;
        if (ms >= 100.0)
            ++totals.over100;
        if (ms >= 250.0)
            ++totals.over250;
        if (cpuMs >= 50.0)
            ++totals.cpuOver50;
        if (cpuMs >= 100.0)
            ++totals.cpuOver100;
        if (cpuMs >= 250.0)
            ++totals.cpuOver250;
        const bool worst = ms > totals.worstMs;
        const bool cpuWorst = cpuMs > totals.cpuWorstMs;
        // a loading screen's frames are long by design (the loading work of a frame): only the ones of 4 times the threshold get a line
        const bool longFrame = s.threshold > 0.0 && ms >= (s.loading ? 4.0 * s.threshold : s.threshold);
        if (worst || cpuWorst || longFrame)
        {
            const std::string line = describe(s, ms, cpuMs, s.loading);
            if (worst)
            {
                totals.worstMs = ms;
                totals.worstFrame = s.frameIndex;
                totals.worstLine = line;
            }
            if (cpuWorst)
            {
                totals.cpuWorstMs = cpuMs;
                totals.cpuWorstFrame = s.frameIndex;
                totals.cpuWorstLine = line;
            }
            if (longFrame)
            {
                Log::write("%s", line.c_str());
                s.lastLongLine = line;
                if (s.callback)
                    s.callback(s.frameBegin, end, ms, cpuMs, s.frameIndex);
            }
        }
        std::memcpy(s.lastSteps, s.steps, sizeof(s.steps));
        for (int i = 0; i < s.slotCount; ++i)
        {
            Slot &slot = s.slots[i];
            slot.lastCount = slot.count;
            slot.lastTicks = slot.ticks;
            slot.lastMaxDetail.swap(slot.maxDetail);
            slot.maxDetail.clear();
            slot.count = 0;
            slot.ticks = 0;
            slot.maxTicks = 0;
        }
        std::memset(s.steps, 0, sizeof(s.steps));
    }
}

const char *FrameStutter::getStepName(int step) { return step >= 0 && step < S_count ? kStepNames[step] : ""; }

void FrameStutter::install(double thresholdMs)
{
    State &s = state();
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    s.msPerTick = frequency.QuadPart > 0 ? 1000.0 / static_cast<double>(frequency.QuadPart) : 0.0;
    s.thread = GetCurrentThreadId();
    s.threshold = thresholdMs > 0.0 ? thresholdMs : 0.0;
    s.installTicks = now();
    s.installTsc = __rdtsc();
    s.frameOpen = false;
    s.frameIndex = 0;
    s.play = Totals();
    s.load = Totals();
    s.installed = true;
}

void FrameStutter::remove()
{
    State &s = state();
    s.installed = false;
    s.frameOpen = false;
    s.callback = nullptr;
}

bool FrameStutter::isInstalled() { return state().installed; }
void FrameStutter::setThreshold(double thresholdMs) { state().threshold = thresholdMs > 0.0 ? thresholdMs : 0.0; }
double FrameStutter::getThreshold() { return state().threshold; }

void FrameStutter::beginFrame(bool loading)
{
    State &s = state();
    if (!onMeasuredThread(s))
        return;
    const long long t = now();
    const unsigned long long cycles = threadCycles();
    if (s.frameOpen)
        endFrame(s, t, cycles);
    ++s.frameIndex;
    s.frameBegin = t;
    s.frameCycles = cycles;
    s.lastMark = t;
    s.loading = loading;
    s.frameOpen = true;
}

void FrameStutter::mark(Step step)
{
    State &s = state();
    if (!s.frameOpen || step < 0 || step >= S_count || !onMeasuredThread(s))
        return;
    const long long t = now();
    s.steps[step] += t - s.lastMark;
    s.lastMark = t;
}

const FrameStutter::Totals &FrameStutter::getPlayTotals() { return state().play; }
const FrameStutter::Totals &FrameStutter::getLoadingTotals() { return state().load; }

void FrameStutter::resetTotals()
{
    State &s = state();
    s.play = Totals();
    s.load = Totals();
}

long long FrameStutter::getFrameIndex() { return state().frameIndex; }
double FrameStutter::getLastFrameMs() { return state().lastFrameMs; }
double FrameStutter::getLastFrameCpuMs() { return state().lastFrameCpuMs; }

double FrameStutter::getLastStepMs(int step)
{
    const State &s = state();
    return step >= 0 && step < S_count ? static_cast<double>(s.lastSteps[step]) * s.msPerTick : 0.0;
}

double FrameStutter::getLastScopeMs(const char *name)
{
    const State &s = state();
    const Slot *const slot = findSlotByName(s, name);
    return slot ? static_cast<double>(slot->lastTicks) * s.msPerTick : 0.0;
}

int FrameStutter::getLastScopeCount(const char *name)
{
    const Slot *const slot = findSlotByName(state(), name);
    return slot ? slot->lastCount : 0;
}

const std::string &FrameStutter::getLastScopeDetail(const char *name)
{
    static const std::string s_none;
    const Slot *const slot = findSlotByName(state(), name);
    return slot ? slot->lastMaxDetail : s_none;
}

const std::string &FrameStutter::getLastLongLine() { return state().lastLongLine; }
void FrameStutter::setLongFrameCallback(LongFrameCallback callback) { state().callback = callback; }

FrameStutter::Scope::Scope(const char *name, const char *detail) : m_slot(-1), m_start(0), m_detail(detail)
{
    State &s = state();
    if (!onMeasuredThread(s))
        return;
    m_slot = findSlot(s, name);
    if (m_slot < 0)
        return;
    Slot &slot = s.slots[m_slot];
    if (slot.depth++ == 0)
    {
        ++slot.count;
        m_start = now();
    }
}

FrameStutter::Scope::~Scope()
{
    if (m_slot < 0)
        return;
    State &s = state();
    Slot &slot = s.slots[m_slot];
    if (--slot.depth == 0 && m_start != 0)
    {
        const long long elapsed = now() - m_start;
        slot.ticks += elapsed;
        if (elapsed > slot.maxTicks)
        {
            slot.maxTicks = elapsed;
            if (m_detail)
                slot.maxDetail.assign(m_detail);
            else
                slot.maxDetail.clear();
        }
    }
}

void FrameStutter::count(const char *name, int amount)
{
    State &s = state();
    if (!onMeasuredThread(s))
        return;
    const int index = findSlot(s, name);
    if (index >= 0)
        s.slots[index].count += amount;
}
