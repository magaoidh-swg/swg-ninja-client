// RuntimeProbeCounters.h -- the counts of the client's "[perf]" run time probe (reconstruction diagnostics, see RuntimeProbeCounters.cpp).
#ifndef SWG_SWGCLIENT_RUNTIMEPROBECOUNTERS_H
#define SWG_SWGCLIENT_RUNTIMEPROBECOUNTERS_H

namespace RuntimeProbeCounters
{
    // registers the counts and installs the probe with SWG_PERF_PROBE_SECONDS (default 60 s, 0 = off).  The sampling profiler (SWG_PERF_PROFILE) is off in every run
    // unless asked for: SWG_PERF_PROFILE=r profiles the scene teardowns / builds and the shutdown, SWG_PERF_PROFILE=1 those and a 3 s slice of the main loop after
    // every sample.  `automatedRun` does not change the default (kept for the callers)
    void install(bool automatedRun);
}

#endif
