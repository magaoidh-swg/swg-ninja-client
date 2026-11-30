// CachedFileManager.cpp -- see CachedFileManager.h.
#include "CachedFileManager.h"
#include "Clock.h"
#include "ConfigSharedUtility.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <cstring>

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
}

void CachedFileManager::install(bool allowFileCaching)
{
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

    if (donePreloading())
    {
        delete[] s_filenames;
        s_filenames = 0;
        s_filenamesCurrentPos = 0;
        s_filenamesLength = 0;
    }
}

void CachedFileManager::setCacheFileFunction(CacheFileFunction function) { s_cacheFile = function; s_reportedMissingCacheHook = false; }
size_t CachedFileManager::getFilenamesLength() { return s_filenamesLength; }
size_t CachedFileManager::getCurrentPosition() { return s_filenamesCurrentPos; }
const std::string &CachedFileManager::getCacheFileName() { return s_cacheFileName; }
