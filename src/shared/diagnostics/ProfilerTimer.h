// ProfilerTimer.h -- sharedDebug ProfilerTimer: the high resolution clock used by the Profiler (QueryPerformanceCounter or rdtsc).
#ifndef SWG_DIAGNOSTICS_PROFILERTIMER_H
#define SWG_DIAGNOSTICS_PROFILERTIMER_H

#include <cstdint>

class ProfilerTimer
{
public:
    typedef int64_t Type;

    // Replaceable counters (tests).  nullptr members -> the real QueryPerformanceCounter / QueryPerformanceFrequency / rdtsc.
    struct Source
    {
        bool (*queryPerformanceCounter)(int64_t *value);
        bool (*queryPerformanceFrequency)(int64_t *value);
        int64_t (*readTimeStampCounter)();
    };

    static void install();
    static void getTime(Type &time);
    static void getCalibratedTime(Type &time, Type &frequency);

    // reconstruction-only
    static void setSource(const Source *source);
    static bool getUseRdtsc();
    static void setUseRdtsc(bool useRdtsc);
    static Type getQpcFrequency();
};

#endif
