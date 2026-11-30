// GameMemoryLimit.h -- the arithmetic of Game's memory limit collection and of Game::preloadAssets' report line.
//
// Game's memory limit collection (`void (bool force)`):
//   bytes = MemoryManager::getCurrentNumberOfBytesAllocated as a signed int; megabytes = bytes / 2^20 rounded toward zero
//   limit = MemoryManager::getLimit; threshold = (limit * 9) / 10, 32 bit wrap-around product, signed division rounded toward zero
//   if (the debug flag garbageCollectNextFrame || force || megabytes > threshold)
//       the flag is cleared and ObjectTemplateList, AppearanceTemplateList, the terrain array pools and LogicalAnimationTableTemplateList collect their garbage
// The "Preloading took [%.2f] seconds and increased memory usage by [%.2f] MB." line of Report::printf:
//   the allocated byte count and the clock are read before and after PreloadedAssetManager::install
//   megabytes = (bytesAfter - bytesBefore) as a signed 32 bit integer * 9.5367431640625e-07f (2^-20), as a double
//   seconds   = (the unsigned 32 bit difference msAfter - msBefore) * 0.001f, as a double
//   Both products round to the x87 precision control (24 bits in the retail client): X87::Rounder::mul.
#ifndef SWG_CLIENT_GAME_CORE_GAMEMEMORYLIMIT_H
#define SWG_CLIENT_GAME_CORE_GAMEMEMORYLIMIT_H

#include "X87Precision.h"

#include <cstdint>

namespace GameMemoryLimit
{
    inline int toMegabytes(int bytesAllocated) { return bytesAllocated / (1 << 20); }

    inline int getCollectionThreshold(int limitMegabytes)
    {
        const int product = static_cast<int>(static_cast<uint32_t>(limitMegabytes) * 9u);
        return product / 10;
    }

    // a signed comparison: no collection while megabytes <= threshold
    inline bool isCollectionDue(int bytesAllocated, int limitMegabytes) { return toMegabytes(bytesAllocated) > getCollectionThreshold(limitMegabytes); }

    inline double getPreloadMegabytes(int bytesBefore, int bytesAfter)
    {
        const X87::Rounder q;
        const int difference = static_cast<int>(static_cast<uint32_t>(bytesAfter) - static_cast<uint32_t>(bytesBefore));
        return q.mul(static_cast<double>(difference), static_cast<double>(9.5367431640625e-07f));
    }
    inline double getPreloadSeconds(uint32_t millisecondsBefore, uint32_t millisecondsAfter)
    {
        const X87::Rounder q;
        const uint32_t difference = millisecondsAfter - millisecondsBefore;
        return q.mul(static_cast<double>(difference), static_cast<double>(0.001f));
    }
}

#endif
