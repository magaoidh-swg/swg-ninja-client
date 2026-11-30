// PerformanceTimer.h -- QueryPerformanceCounter stopwatch.
#ifndef SWG_DEBUG_PERFORMANCETIMER_H
#define SWG_DEBUG_PERFORMANCETIMER_H

#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PerformanceTimer
{
public:
    struct CounterSource
    {
        bool (*queryFrequency)(int64_t *frequency);
        bool (*queryCounter)(int64_t *counter);
    };

    static void install();
    static void setCounterSource(const CounterSource *source);   // nullptr -> Win32
    static int64_t getFrequency();

    PerformanceTimer();
    ~PerformanceTimer();

    void start();
    void resume();
    void stop();
    float getElapsedTime() const;
    double getSplitTime() const;

private:
    int64_t m_startTime;
    int64_t m_stopTime;
};

SWG_ORIGINAL_LAYOUT(sizeof(PerformanceTimer) == 0x10, "PerformanceTimer is 0x10 bytes (the plugin allocates 0x10)");

#endif
