// SetupSharedDebug.cpp -- see SetupSharedDebug.h.
#include "SetupSharedDebug.h"

#include "CallStackCollector.h"
#include "PerformanceTimer.h"
#include "Profiler.h"
#include "ProfilerTimer.h"

void SetupSharedDebug::install()
{
    Profiler::install();
    ProfilerTimer::install();
    PerformanceTimer::install();
    CallStackCollector::install();
}
