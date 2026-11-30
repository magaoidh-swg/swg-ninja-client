// CachedFileManager.cpp -- see CachedFileManager.h.
#include "CachedFileManager.h"
#include "Clock.h"
#include "ConfigSharedUtility.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

namespace
{
    const Tag TAG_CACH = TAG_STR("CACH");
    const Tag TAG_0000 = TAG_STR("0000");

    std::string s_cacheFileName;
    char       *s_filenames = 0;
    size_t      s_filenamesLength = 0;
    size_t      s_filenamesCurrentPos = 0;
    CachedFileManager::CacheFileFunction s_cacheFile = 0;
    bool        s_reportedMissingCacheHook = false;

    void removeAtExit() { CachedFileManager::remove(); }

    void cacheFile(const char *fileName)
    {
        if (s_cacheFile)
        {
            s_cacheFile(fileName);
            return;
        }
        if (!s_reportedMissingCacheHook)
        {
            s_reportedMissingCacheHook = true;
            UtilityDiag::unimplemented("CachedFileManager::preloadSomeAssets: TreeFile file cache is not reconstructed; "
                                       "names are consumed but not cached");
        }
    }

    // ---- [ClientImprovements] fastGroundLoad (new code, no original counterpart): the walk of the cache list on a thread of its own ----------
    // (CachedFileManager.h).  The list (s_filenames, s_filenamesLength) is not changed while the thread runs: preloadSomeAssets frees it only after the join,
    // remove() and install() stop and join the thread first.
    std::thread s_walkThread;
    bool s_walkActive = false;                          // main thread: a walk was started and preloadSomeAssets has not taken all of it yet
    std::atomic<bool> s_walkStop{false};
    std::atomic<size_t> s_walkPosition{0};              // the names before it are done
    std::mutex s_walkLock;
    std::condition_variable s_walkChanged;
    bool s_walkDone = false;                            // guarded by s_walkLock
    CachedFileManager::BackgroundWalkStatistics s_walkStatistics;   // guarded by s_walkLock

    // the list and its length are passed in (read by the main thread before the start): the thread never reads s_filenames / s_filenamesLength, which the main
    // thread clears once the position reaches the end
    void walkCacheList(const char *list, size_t length, size_t from)
    {
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        size_t position = from;
        unsigned long long names = 0;
        unsigned long long cached = 0;
        // the v1.0 loop of preloadSomeAssets without its time slice: the same calls, for every name left, in the list's order
        while (position < length && !s_walkStop.load())
        {
            const char *fileName = list + position;
            if (IffSource::exists(fileName))
            {
                cacheFile(fileName);
                ++cached;
            }
            position += std::strlen(fileName) + 1;
            ++names;
            s_walkPosition.store(position);
        }
        std::lock_guard<std::mutex> lock(s_walkLock);
        s_walkDone = true;
        s_walkStatistics.names += names;
        s_walkStatistics.cached += cached;
        s_walkStatistics.walkMilliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        s_walkChanged.notify_all();
    }

    void stopWalk()
    {
        if (!s_walkActive)
            return;
        s_walkStop.store(true);
        if (s_walkThread.joinable())
            s_walkThread.join();
        s_walkStop.store(false);
        s_walkActive = false;
        if (s_filenames)
            s_filenamesCurrentPos = s_walkPosition.load();   // the names the thread did are done (a later slice goes on from there with the v1.0 loop)
    }

    // preloadSomeAssets while a walk runs: the one second slice waits for the thread, then the position is what the thread finished
    void takeWalk()
    {
        const int64_t startTime = Clock::timeMs();
        const std::chrono::steady_clock::time_point waitStart = std::chrono::steady_clock::now();
        bool done = false;
        {
            std::unique_lock<std::mutex> lock(s_walkLock);
            while (!s_walkDone)
            {
                const uint32_t elapsed = static_cast<uint32_t>(Clock::timeMs()) - static_cast<uint32_t>(startTime);
                if (999u < elapsed)
                    break;
                s_walkChanged.wait_for(lock, std::chrono::milliseconds(1000u - elapsed));
            }
            done = s_walkDone;
            s_walkStatistics.waitMilliseconds += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waitStart).count();
            ++s_walkStatistics.takenOver;
        }
        // The slice can end just after the thread did the last name and before it set s_walkDone.  The position is then at the end, so the list
        // is freed below: the thread (past its loop, only its statistics left) is joined first, so that no walk stays marked active over a freed list.
        if (!done && s_walkPosition.load() >= s_filenamesLength)
            done = true;
        if (done)
        {
            if (s_walkThread.joinable())
                s_walkThread.join();
            s_walkActive = false;
        }
        s_filenamesCurrentPos = s_walkPosition.load();
    }
}

void CachedFileManager::install(bool allowFileCaching)
{
    stopWalk();   // new code: a walk of a previous list (nothing starts one before a scene)
    if (!allowFileCaching || ConfigSharedUtility::getDisableFileCaching())
        return;

    const char *result = ConfigSharedUtility::getUseCacheFile();
    if (result)
    {
        s_cacheFileName = result;

        Iff iff;
        if (IffSource::open(result, iff, true))
        {
            if (iff.enterForm(TAG_CACH))
            {
                if (iff.enterChunk(TAG_0000))
                {
                    // the entire chunk is filled with NUL terminated strings
                    s_filenamesLength = iff.getChunkLengthLeft();
                    const size_t length = iff.getChunkLengthLeft();
                    s_filenames = new char[length ? length : 1];
                    iff.read_bytes(s_filenames, length);
                    iff.exitChunk();
                }
                iff.exitForm();
            }
        }
    }

    ExitChain::add(&removeAtExit, "CachedFileManagerNamespace::remove");
}

void CachedFileManager::remove()
{
    stopWalk();   // new code: the thread reads the list
    delete[] s_filenames;
    s_filenames = 0;
    s_filenamesCurrentPos = 0;
    s_filenamesLength = 0;
}

bool CachedFileManager::donePreloading()
{
    return !(s_filenames != 0 && s_filenamesCurrentPos < s_filenamesLength);
}

unsigned CachedFileManager::getPercentDone()
{
    if (s_filenamesLength == 0)
        return 100;
    return static_cast<unsigned>(s_filenamesCurrentPos * 100u) / static_cast<unsigned>(s_filenamesLength);
}

void CachedFileManager::preloadSomeAssets()
{
    if (donePreloading())
        return;

    // new code: a walk on its own thread did (or is doing) the names; this slice takes what it finished (CachedFileManager.h)
    if (s_walkActive)
        takeWalk();
    else
    {
        // preloading occurs in one second slices (the elapsed time is compared as an unsigned 32 bit difference)
        const int64_t startTime = Clock::timeMs();
        while (s_filenamesCurrentPos < s_filenamesLength)
        {
            const int64_t now = Clock::timeMs();
            if (999u < static_cast<uint32_t>(static_cast<uint32_t>(now) - static_cast<uint32_t>(startTime)))
                break;

            const char *fileName = s_filenames + s_filenamesCurrentPos;
            if (IffSource::exists(fileName))
                cacheFile(fileName);
            s_filenamesCurrentPos += std::strlen(fileName) + 1;
        }
    }

    if (donePreloading())
    {
        delete[] s_filenames;
        s_filenames = 0;
        s_filenamesCurrentPos = 0;
        s_filenamesLength = 0;
    }
}

void CachedFileManager::setCacheFileFunction(CacheFileFunction function)
{
    s_cacheFile = function;
    s_reportedMissingCacheHook = false;
}

bool CachedFileManager::startBackgroundWalk()
{
    if (s_walkActive || donePreloading())
        return false;
    {
        std::lock_guard<std::mutex> lock(s_walkLock);
        s_walkDone = false;
        ++s_walkStatistics.walks;
    }
    s_walkStop.store(false);
    s_walkPosition.store(s_filenamesCurrentPos);
    const size_t from = s_filenamesCurrentPos;
    const char *const list = s_filenames;
    const size_t length = s_filenamesLength;
    try
    {
        s_walkThread = std::thread([list, length, from]() { walkCacheList(list, length, from); });
    }
    catch (...)
    {
        return false;   // no thread: preloadSomeAssets walks the list itself (the v1.0 code)
    }
    s_walkActive = true;
    return true;
}

bool CachedFileManager::isBackgroundWalkActive() { return s_walkActive; }

CachedFileManager::BackgroundWalkStatistics CachedFileManager::getBackgroundWalkStatistics()
{
    std::lock_guard<std::mutex> lock(s_walkLock);
    return s_walkStatistics;
}
size_t CachedFileManager::getFilenamesLength() { return s_filenamesLength; }
size_t CachedFileManager::getCurrentPosition() { return s_filenamesCurrentPos; }
const std::string &CachedFileManager::getCacheFileName() { return s_cacheFileName; }
