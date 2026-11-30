// the arithmetic of Game's memory limit collection and of Game::preloadAssets' report line
// GameMemoryLimit.h
//
//
// Game's memory limit collection (`void (bool force)`):
//   bytes = MemoryManager::getCurrentNumberOfBytesAllocated as a signed int; megabytes = bytes / 2^20 rounded toward zero
//       (cdq; and edx, 0xfffff; add eax, edx; sar esi, 0x14)
//   limit = MemoryManager::getLimit; threshold = (limit * 9) / 10, 32 bit wrap-around product, signed division rounded toward zero
//       (lea ecx, [eax + eax*8]; mov eax, 0x66666667; imul ecx; sar edx, 2; shr eax, 0x1f; add edx, eax)
//   if (the debug flag garbageCollectNextFrame || force || megabytes > threshold (cmp esi, edx; jle skip))
//       { the flag = 0; ObjectTemplateList; AppearanceTemplateList; the terrain array pools; LogicalAnimationTableTemplateList }
// the "Preloading took [%.2f] seconds and increased memory usage by [%.2f] MB." line of Report::printf:
//   bytesBefore = the byte counter; msBefore = the clock; PreloadedAssetManager::install; msAfter = the clock; bytesAfter = the byte counter
//   megabytes = fild dword (bytesAfter - bytesBefore) * fmul dword 9.5367431640625e-07f -> fstp qword
//   seconds  = fild qword (the unsigned 32 bit difference msAfter - msBefore, high dword 0) * fmul dword 0.001f -> fstp qword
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

    // cmp esi, edx; jle (no collection)
    inline bool isCollectionDue(int bytesAllocated, int limitMegabytes) { return toMegabytes(bytesAllocated) > getCollectionThreshold(limitMegabytes); }

    inline double getPreloadMegabytes(int bytesBefore, int bytesAfter)
    {
        const X87::Rounder q;
        const int difference = static_cast<int>(static_cast<uint32_t>(bytesAfter) - static_cast<uint32_t>(bytesBefore));   // sub edi, ebx
        return q.mul(static_cast<double>(difference), static_cast<double>(9.5367431640625e-07f));
    }
    inline double getPreloadSeconds(uint32_t millisecondsBefore, uint32_t millisecondsAfter)
    {
        const X87::Rounder q;
        const uint32_t difference = millisecondsAfter - millisecondsBefore;                                                 // sub esi, edi
        return q.mul(static_cast<double>(difference), static_cast<double>(0.001f));
    }
}

#endif
