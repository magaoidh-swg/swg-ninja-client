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
};

#endif
