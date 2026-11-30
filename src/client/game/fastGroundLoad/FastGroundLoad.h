// FastGroundLoad.h -- makes the work of a ground scene's loading itself cost less time ([ClientImprovements] fastGroundLoad), and measures where that work
// goes (both paths, log only).
//
// Why.  With the file system on worker threads and the loading frames not paced by the frame rate limit, a ground scene's loading is bound by its own work on
// the main thread.  The largest parts of it are in the first update of a first load: the cache list of CachedFileManager::preloadSomeAssets (64,515
// names, an exists and a cacheFile each) and the space preload list's appearance templates (most of their time is CollisionBuckets::build:
// every face of a collision mesh tested against every bucket of its grid), while the main thread sleeps in the audio fade wait of the scene change
// just before.
//
// The improvement ([ClientImprovements] fastGroundLoad, default 1, with enabled=1; read by Game::install):
//   * the cache list is walked on a thread of its own from the scene's set up (CachedFileManager::startBackgroundWalk): the same exists / cacheFile calls in the
//     list's order, done while the scene is built and the fade wait sleeps; the loading's preload slice takes what the thread finished
//   * CollisionBuckets::build's triangle tests run on worker threads (GroundLoadWork, src/shared/groundLoadWork) for the meshes that need many of them: each
//     bucket gets the same indices in the same order (CollisionBuckets.h).
// Every template, appearance, object and resource is still made by the same code in the same order on the main thread.  With the key off, or enabled=0, nothing
// of the improvement runs: every function of the loading is the v1.0 code (the measurement below only reads the clock and, when asked for, runs the profiler).
//
// The measurement (both paths):
//   * at the end of each loading one line sums its work up: "GroundScene: ground load work: fast=<0|1> wall=W ms frames=F | scopes (ms): <the
//     FrameStutter scopes of the loading's frames, count and time> | collision buckets: ... | cache list walk: ... | workers ..." (the frame that ends the
//     loading is not complete when the line is written: its scopes are not in it);
//   * SWG_W35_03_PROFILE=1: the sampling profiler (RuntimeProbe) samples the main thread from the first update of a ground scene's loading to its end
//     ("[prof] ground scene loading ..." lines; SWG_PERF_PROFILE_FOCUS names functions to break down).  It suspends the main thread about every
//     millisecond: a diagnostic, never on in a normal run.
#ifndef SWG_CLIENT_GAME_FASTGROUNDLOAD_FASTGROUNDLOAD_H
#define SWG_CLIENT_GAME_FASTGROUNDLOAD_FASTGROUNDLOAD_H

class ConfigFile;

class FastGroundLoad
{
public:
    // ---- the key ------------------------------------------------------------------------------------------------------------------------------------------------
    // Game::install: [ClientImprovements] fastGroundLoad (enabled && the key, both default 1, ClientImprovements::isOn); logs the outcome
    static void install(const ConfigFile &config);
    static void setForTesting(bool on);
    static bool isOn();

    // ---- the loading of a ground scene (GroundScene) -------------------------------------------------------------------------------------------------------------
    static void beginLoading();              // GroundScene::init (improved: starts the cache list's walk)
    static void frameBegin();                // the top of Game::runGameLoopOnce (after FrameStutter::beginFrame: the frame that ended is complete)
    static void noteUpdate(int update);      // the scene's Update branch while it loads (update counts from 1)
    static void endLoading();                // the end of the loading or the scene's destruction while it loads

private:
    FastGroundLoad();
};

#endif
