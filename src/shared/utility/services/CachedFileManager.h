// CachedFileManager.h -- incremental pre-loading of the asset names listed in a "CACH" cache-list file.
#ifndef SWG_UTILITY_SERVICES_CACHEDFILEMANAGER_H
#define SWG_UTILITY_SERVICES_CACHEDFILEMANAGER_H

#include <cstddef>
#include <string>

class CachedFileManager
{
public:
    typedef void (*CacheFileFunction)(const char *fileName);

    static void install(bool allowFileCaching);
    static void remove();

    static void preloadSomeAssets();
    static bool donePreloading();
    static unsigned getPercentDone();

    // stands in for TreeFile::cacheFile; nullptr restores the UNIMPLEMENTED default
    static void setCacheFileFunction(CacheFileFunction function);

    // test/diagnostic access to the globals
    static size_t getFilenamesLength();
    static size_t getCurrentPosition();
    static const std::string &getCacheFileName();

    // ---- [ClientImprovements] fastGroundLoad (new code, no original counterpart) -------------------------------------------------------------------------------
    // The walk of the cache list on a thread of its own: GroundScene::init starts it when the key is on, so the walk runs while the scene is built and during
    // the audio fade wait of the scene change (the main thread sleeps there).  The thread makes the v1.0 calls of preloadSomeAssets for every name left, in the
    // list's order -- TreeFile::exists through IffSource, then the cache function (TreeFile::cacheFile) for the names that exist -- with nothing else between.
    // preloadSomeAssets then takes the names the thread has done instead of doing them: within its one second slice it waits for the thread, moves
    // the position to what it finished, and frees the list once everything is done, as before.  Only the main thread moves the position, so
    // donePreloading / getPercentDone (the loading page's stage and percent) read what they read on the v1.0 path, just sooner.  remove() stops and joins the
    // thread first.  Without a started walk (the key off, enabled=0, a program that never starts one) every function is the v1.0 code.
    // Returns true when a walk was started (false: nothing is left to walk, or one is running already).
    static bool startBackgroundWalk();
    static bool isBackgroundWalkActive();           // started and not yet taken over by preloadSomeAssets
    struct BackgroundWalkStatistics
    {
        unsigned long long walks = 0;               // walks started
        unsigned long long names = 0;               // names the thread did
        unsigned long long cached = 0;              // ... that existed (handed to the cache function)
        double walkMilliseconds = 0.0;              // the thread's time for its last walk
        double waitMilliseconds = 0.0;              // preloadSomeAssets' time waiting for the thread (every call)
        unsigned long long takenOver = 0;           // preloadSomeAssets calls that took the thread's work
    };
    static BackgroundWalkStatistics getBackgroundWalkStatistics();
};

#endif
