// w22_01_collect_test.cpp -- Game's memory limit collection (Game::garbageCollect) with the real MemoryManager byte counter (the counting operator new is
// linked into this executable), the real limit and the real collectors:
//   * below 9/10 of the limit nothing is collected; above it (or with the debug flag garbageCollectNextFrame, or forced as by the "garbageCollect" chat
//     command) the collection runs and clears the flag;
//   * the collection reaches the terrain array pools: every pooled (unused) Array2d is freed and the pools stay installed -- ClientTerrainArrayPools::remove
//     is that plus the installed flag;
//   * the other three collectors (ObjectTemplateList, AppearanceTemplateList, LogicalAnimationTableTemplateList) run on empty / uninstalled
//     lists without harm (their effect on loaded templates is covered by the tests of those lists).
#include "ClientTerrainArrayPools.h"
#include "Game.h"
#include "MemoryManager.h"

#include <cstdio>
#include <vector>

namespace
{
    int s_failures = 0;
#define CHECK(cond, ...)                                                                                     \
    do                                                                                                       \
    {                                                                                                        \
        if (!(cond))                                                                                         \
        {                                                                                                    \
            ++s_failures;                                                                                    \
            std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond);                                    \
            std::printf(__VA_ARGS__);                                                                        \
            std::printf("\n");                                                                               \
        }                                                                                                    \
    } while (0)
}

int main()
{
    CHECK(MemoryManager::isCounting(), "the counting operator new is not linked");
    std::vector<char> ballast(3u << 20, 1);                   // at least 3 MB counted
    const unsigned long bytes = MemoryManager::getCurrentNumberOfBytesAllocated();
    std::printf("the MemoryManager counts %lu bytes in %d allocations\n", bytes, MemoryManager::getCurrentNumberOfAllocations());
    CHECK(bytes >= (3u << 20), "only %lu bytes counted", bytes);

    // far below the limit: nothing
    MemoryManager::setLimit(100000, false, false);
    int collections = Game::getGarbageCollectionCount();
    Game::garbageCollect(false);
    CHECK(Game::getGarbageCollectionCount() == collections, "collected below the limit");

    // above 9/10 of a 1 MB limit (threshold 0 MB): collected every call
    MemoryManager::setLimit(1, false, false);
    Game::garbageCollect(false);
    CHECK(Game::getGarbageCollectionCount() == collections + 1, "not collected above the limit");
    Game::garbageCollect(false);
    CHECK(Game::getGarbageCollectionCount() == collections + 2, "not collected again above the limit");
    // exactly at the threshold is not above it: limit L with (L * 9) / 10 == the counted megabytes
    const int megabytes = static_cast<int>(MemoryManager::getCurrentNumberOfBytesAllocated() >> 20);
    int limitAtThreshold = (megabytes * 10 + 8) / 9;          // the smallest L with L * 9 / 10 >= megabytes
    while ((limitAtThreshold * 9) / 10 > megabytes)
        --limitAtThreshold;
    while ((limitAtThreshold * 9) / 10 < megabytes)
        ++limitAtThreshold;
    MemoryManager::setLimit(limitAtThreshold, false, false);
    collections = Game::getGarbageCollectionCount();
    if (static_cast<int>(MemoryManager::getCurrentNumberOfBytesAllocated() >> 20) == megabytes)
    {
        Game::garbageCollect(false);
        CHECK(Game::getGarbageCollectionCount() == collections, "collected at the threshold (%d MB, limit %d)", megabytes, limitAtThreshold);
    }

    // the debug flag and the forced collection
    MemoryManager::setLimit(100000, false, false);
    collections = Game::getGarbageCollectionCount();
    Game::setGarbageCollectNextFrame(true);
    Game::garbageCollect(false);
    CHECK(Game::getGarbageCollectionCount() == collections + 1 && !Game::getGarbageCollectNextFrame(), "the garbageCollectNextFrame flag did not collect once");
    Game::garbageCollect(false);
    CHECK(Game::getGarbageCollectionCount() == collections + 1, "the flag stayed set");
    Game::garbageCollect(true);
    CHECK(Game::getGarbageCollectionCount() == collections + 2, "the forced collection did not run");

    // the terrain array pools: pooled arrays freed, the pools still installed
    ClientTerrainArrayPools::install(false);
    std::vector<swg::terrain::Array2d<uint8_t> *> arrays;
    ClientTerrainArrayPools::lock();
    for (int i = 0; i < 6; ++i)
        arrays.push_back(ClientTerrainArrayPools::acquire<uint8_t>(ClientTerrainArrayPools::PK_byte, 33, 33));
    ClientTerrainArrayPools::unlock();
    const unsigned long withArrays = MemoryManager::getCurrentNumberOfBytesAllocated();
    for (size_t i = 0; i < arrays.size(); ++i)
        ClientTerrainArrayPools::release<uint8_t>(ClientTerrainArrayPools::PK_byte, arrays[i]);
    CHECK(ClientTerrainArrayPools::getPooledCount(ClientTerrainArrayPools::PK_byte) == 6, "%d pooled arrays", ClientTerrainArrayPools::getPooledCount(ClientTerrainArrayPools::PK_byte));
    Game::garbageCollect(true);
    CHECK(ClientTerrainArrayPools::getPooledCount(ClientTerrainArrayPools::PK_byte) == 0, "%d arrays still pooled after the collection",
          ClientTerrainArrayPools::getPooledCount(ClientTerrainArrayPools::PK_byte));
    CHECK(ClientTerrainArrayPools::isInstalled(), "the collection uninstalled the pools");
    // six arrays of 33 * 33 bytes (blocks of 1120 bytes) and their 12 byte headers (32) went back; the pool vector's buffer (allocated after `withArrays`) stays
    CHECK(withArrays - MemoryManager::getCurrentNumberOfBytesAllocated() >= 6u * 1120u, "the pooled arrays' memory was not freed (%lu -> %lu)", withArrays,
          MemoryManager::getCurrentNumberOfBytesAllocated());
    ClientTerrainArrayPools::remove();
    CHECK(!ClientTerrainArrayPools::isInstalled(), "remove left the pools installed");

    std::printf("%d garbage collections\n%s\n", Game::getGarbageCollectionCount(), s_failures ? "FAILED" : "PASSED");
    return s_failures ? 1 : 0;
}
