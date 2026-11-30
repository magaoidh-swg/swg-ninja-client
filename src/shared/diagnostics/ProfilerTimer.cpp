// ProfilerTimer.cpp -- see ProfilerTimer.h.
#include "ProfilerTimer.h"

#include "DebugFlags.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>

namespace
{
    ProfilerTimer::Source ms_source = {};

    int64_t  ms_qpc = 0;
    int64_t  ms_rdtsc = 0;
    float    ms_floatQpcFrequency = 0;
    int64_t  ms_qpcFrequency = 0;
    bool     ms_useRdtsc = false;

    int64_t qpc()
    {
        int64_t value = 0;
        if (ms_source.queryPerformanceCounter)
            ms_source.queryPerformanceCounter(&value);
        else
        {
            LARGE_INTEGER li;
            QueryPerformanceCounter(&li);
            value = li.QuadPart;
        }
        return value;
    }
    int64_t qpf()
    {
        int64_t value = 0;
        if (ms_source.queryPerformanceFrequency)
            ms_source.queryPerformanceFrequency(&value);
        else
        {
            LARGE_INTEGER li;
            QueryPerformanceFrequency(&li);
            value = li.QuadPart;
        }
        return value;
    }
    int64_t readTimeStampCounter()
    {
        return ms_source.readTimeStampCounter ? ms_source.readTimeStampCounter() : static_cast<int64_t>(__rdtsc());
    }
}

void ProfilerTimer::install()
{
    ms_qpc = qpc();
    ms_rdtsc = readTimeStampCounter();
    ms_qpcFrequency = qpf();
    ms_floatQpcFrequency = static_cast<float>(ms_qpcFrequency);
    DebugFlags::registerFlag(ms_useRdtsc, "SharedDebug/Profiler", "useRdtsc");
}

void ProfilerTimer::getTime(Type &time)
{
    time = ms_useRdtsc ? readTimeStampCounter() : qpc();
}

void ProfilerTimer::getCalibratedTime(Type &time, Type &frequency)
{
    if (ms_useRdtsc)
    {
        const int64_t nowQpc = qpc();
        const int64_t nowRdtsc = readTimeStampCounter();
        // fild(rdtsc delta); fild(qpc delta); fdiv dword [ms_floatQpcFrequency]; fdivp -> each result rounded to 24 bits, then __ftol
        const float seconds = static_cast<float>(static_cast<double>(nowQpc - ms_qpc) / static_cast<double>(ms_floatQpcFrequency));
        const float cyclesPerSecond = static_cast<float>(static_cast<double>(nowRdtsc - ms_rdtsc) / static_cast<double>(seconds));
        frequency = static_cast<int64_t>(cyclesPerSecond);
        time = nowRdtsc;
        ms_qpc = nowQpc;
        ms_rdtsc = nowRdtsc;
    }
    else
    {
        time = qpc();
        frequency = ms_qpcFrequency;
    }
}

void ProfilerTimer::setSource(const Source *source) { ms_source = source ? *source : Source(); }
bool ProfilerTimer::getUseRdtsc() { return ms_useRdtsc; }
void ProfilerTimer::setUseRdtsc(bool useRdtsc) { ms_useRdtsc = useRdtsc; }
ProfilerTimer::Type ProfilerTimer::getQpcFrequency() { return ms_qpcFrequency; }
