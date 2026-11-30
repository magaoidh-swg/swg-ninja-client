// PerformanceTimer.cpp -- see PerformanceTimer.h.
#include "PerformanceTimer.h"
#include "Fatal.h"
#include "X87Precision.h"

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
    const PerformanceTimer::CounterSource s_win32 = { &win32Frequency, &win32Counter };
    const PerformanceTimer::CounterSource *s_source = &s_win32;
    int64_t s_frequency = 1;
}

void PerformanceTimer::install()
{
    if (!s_source->queryFrequency(&s_frequency))
        Fatal("PerformanceTimer::install QPF failed");
}

void PerformanceTimer::setCounterSource(const CounterSource *source) { s_source = source ? source : &s_win32; }
int64_t PerformanceTimer::getFrequency() { return s_frequency; }

PerformanceTimer::PerformanceTimer() : m_startTime(0), m_stopTime(0) {}
PerformanceTimer::~PerformanceTimer() {}

void PerformanceTimer::start()
{
    s_source->queryCounter(&m_startTime);
}

void PerformanceTimer::resume()
{
    const int64_t elapsed = m_stopTime - m_startTime;
    start();
    m_startTime -= elapsed;
}

void PerformanceTimer::stop()
{
    s_source->queryCounter(&m_stopTime);
}

// x87 long-double division, narrowed to float
float PerformanceTimer::getElapsedTime() const
{
    return static_cast<float>(static_cast<double>(m_stopTime - m_startTime) / static_cast<double>(s_frequency));
}

// the seconds since start without stopping the timer (fild now - start, fild frequency, fdivp; the quotient stays in ST0, rounded once to the
// precision control: 24 bits in the retail client, 53 in the unit tests -- X87::Ext models both)
double PerformanceTimer::getSplitTime() const
{
    int64_t now = 0;
    s_source->queryCounter(&now);
    const X87::Rounder q;
    return (q.e(static_cast<double>(now - m_startTime)) / q.e(static_cast<double>(s_frequency))).v;
}
