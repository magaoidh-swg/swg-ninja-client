// FastGroundLoad.cpp -- see FastGroundLoad.h.
#include "FastGroundLoad.h"

#include "CachedFileManager.h"
#include "ClientImprovements.h"
#include "CollisionBuckets.h"
#include "FrameStutter.h"
#include "GroundLoadWork.h"
#include "Log.h"
#include "RuntimeProbe.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
    bool s_on = false;

    // ---- the measurement (both paths) ----------------------------------------------------------------------------------------------------------------------------
    bool s_loading = false;
    bool s_profileOpen = false;           // this module opened the profile region of the loading
    bool s_profileTurnedOn = false;       // ... and turned the profiler on for it (SWG_PERF_PROFILE was not set)
    double s_loadingStartMs = 0.0;
    bool s_walkStarted = false;           // this loading started the cache list's walk (improved path)
    int s_frames = 0;

    // the FrameStutter scopes summed over the loading's frames (the loaders' own timers; they nest: a file read inside a template counts in both)
    const char *const kScopes[] = { "appearanceTemplate", "objectTemplate", "shaderTemplate", "texture", "file", "objectCreate", "endBaselines", "snapshotUpdate",
                                    "soundTemplate", "uiActivate" };
    const int kScopeCount = static_cast<int>(sizeof(kScopes) / sizeof(kScopes[0]));
    double s_scopeMs[kScopeCount] = {};
    long long s_scopeCount[kScopeCount] = {};

    CollisionBuckets::BuildStatistics s_bucketsAtStart;
    CachedFileManager::BackgroundWalkStatistics s_walkAtStart;
    GroundLoadWork::Statistics s_workAtStart;

    bool profileRequested()
    {
        const char *const value = std::getenv("SWG_W35_03_PROFILE");
        return value && value[0] == '1';
    }

    void closeProfile()
    {
        if (!s_profileOpen)
            return;
        s_profileOpen = false;
        RuntimeProbe::endProfile();
        if (s_profileTurnedOn)
        {
            s_profileTurnedOn = false;
            RuntimeProbe::setProfiling(false, 0.0);
        }
    }

    void addLastFrame()
    {
        if (!FrameStutter::isInstalled())
            return;
        ++s_frames;
        for (int i = 0; i < kScopeCount; ++i)
        {
            s_scopeMs[i] += FrameStutter::getLastScopeMs(kScopes[i]);
            s_scopeCount[i] += FrameStutter::getLastScopeCount(kScopes[i]);
        }
    }

    void logSummary(double wallMs)
    {
        std::string scopes;
        for (int i = 0; i < kScopeCount; ++i)
        {
            if (s_scopeCount[i] == 0)
                continue;
            char item[96];
            std::snprintf(item, sizeof(item), "%s%s %lldx %.0f", scopes.empty() ? "" : ", ", kScopes[i], s_scopeCount[i], s_scopeMs[i]);
            scopes += item;
        }
        const CollisionBuckets::BuildStatistics buckets = CollisionBuckets::getBuildStatistics();
        const CachedFileManager::BackgroundWalkStatistics walk = CachedFileManager::getBackgroundWalkStatistics();
        const GroundLoadWork::Statistics work = GroundLoadWork::getStatistics();
        Log::write("GroundScene: ground load work: fast=%d wall=%.0f ms frames=%d | scopes (ms): %s | collision buckets: %llu builds in %.0f ms (%llu on the workers in %.0f ms), "
                   "%llu triangle tests | cache list walk: %s, %llu names (%llu cached) in %.0f ms on its thread, the slices waited %.0f ms | workers %d, %llu jobs, %llu items "
                   "(%llu on workers)",
                   s_on ? 1 : 0, wallMs, s_frames, scopes.empty() ? "-" : scopes.c_str(),
                   buckets.builds - s_bucketsAtStart.builds, buckets.milliseconds - s_bucketsAtStart.milliseconds,
                   buckets.parallelBuilds - s_bucketsAtStart.parallelBuilds, buckets.parallelMilliseconds - s_bucketsAtStart.parallelMilliseconds,
                   buckets.triangleTests - s_bucketsAtStart.triangleTests,
                   s_walkStarted ? "started at the scene's set up" : "none", walk.names - s_walkAtStart.names, walk.cached - s_walkAtStart.cached,
                   s_walkStarted ? walk.walkMilliseconds : 0.0, walk.waitMilliseconds - s_walkAtStart.waitMilliseconds,
                   s_on ? GroundLoadWork::getNumberOfWorkers() : 0,
                   work.jobs - s_workAtStart.jobs, work.items - s_workAtStart.items, work.itemsOnWorkers - s_workAtStart.itemsOnWorkers);
    }
}

void FastGroundLoad::install(const ConfigFile &config)
{
    s_on = ClientImprovements::isOn(config, "fastGroundLoad");
    GroundLoadWork::setOn(s_on);
    Log::write("ClientImprovements: fastGroundLoad %s%s", s_on ? "on" : "off",
               s_on ? ": the cache list is walked on a thread of its own from the scene's set up, the collision buckets' triangle tests run on worker threads" : "");
}

void FastGroundLoad::setForTesting(bool on)
{
    s_on = on;
    GroundLoadWork::setOn(on);
}

bool FastGroundLoad::isOn() { return s_on; }

void FastGroundLoad::beginLoading()
{
    closeProfile();                       // a loading the previous scene did not finish
    s_loading = true;
    s_loadingStartMs = RuntimeProbe::wallClockMilliseconds();
    s_frames = 0;
    for (int i = 0; i < kScopeCount; ++i)
    {
        s_scopeMs[i] = 0.0;
        s_scopeCount[i] = 0;
    }
    s_bucketsAtStart = CollisionBuckets::getBuildStatistics();
    s_walkAtStart = CachedFileManager::getBackgroundWalkStatistics();
    s_workAtStart = GroundLoadWork::getStatistics();
    // the improvement: the cache list's walk starts now, on its own thread (CachedFileManager.h); the v1.0 path walks it in the loading's updates
    s_walkStarted = s_on && CachedFileManager::startBackgroundWalk();
}

void FastGroundLoad::frameBegin()
{
    if (s_loading)
        addLastFrame();
}

void FastGroundLoad::noteUpdate(int update)
{
    if (!s_loading || update != 1 || s_profileOpen || !profileRequested())
        return;
    // the first update of the loading: the scene build and Game::setScene (whose own region CuiRuntime profiles with SWG_PERF_PROFILE) are over, so no region is
    // open; a main loop slice of SWG_PERF_PROFILE=1 gives way to this region (RuntimeProbe::beginProfile)
    if (!RuntimeProbe::isProfiling())
    {
        RuntimeProbe::setProfiling(true, 0.0);
        s_profileTurnedOn = true;
    }
    RuntimeProbe::beginProfile("ground scene loading, from its first update to its end");
    s_profileOpen = RuntimeProbe::isProfileOpen();
    if (!s_profileOpen && s_profileTurnedOn)
    {
        s_profileTurnedOn = false;
        RuntimeProbe::setProfiling(false, 0.0);
    }
}

void FastGroundLoad::endLoading()
{
    if (!s_loading)
        return;
    s_loading = false;
    const double wallMs = RuntimeProbe::wallClockMilliseconds() - s_loadingStartMs;   // before the profiler's report (which names its samples' functions)
    closeProfile();
    logSummary(wallMs);
}
