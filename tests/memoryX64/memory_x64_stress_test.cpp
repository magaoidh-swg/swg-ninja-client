// memory_x64_stress_test.cpp -- the block managers and the global operator new on x86 and x64.
//
// Checks behaviour the original has on x86 and the x64 port must keep: every block of a MemoryBlockManager is aligned and does not overlap another,
// a block keeps its contents while its neighbours are written, the allocated counts return to zero (an empty leak report), the shared / private
// pool rules (one BlockData per shared element size, a private pool honouring its maximum), and the replacement operator new returns blocks
// aligned for the architecture and balances the MemoryManager counters.  The allocation patterns are the shapes of a play session: bursts of one
// pool (a terrain load), interleaved alloc / free of several pools (a frame), and a full drain (a world teardown).
#include "MemoryBlockManager.h"
#include "MemoryManager.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

static int s_failures = 0;
static int s_checks = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++s_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++s_failures;                                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                   \
        }                                                                                 \
    } while (0)

namespace
{
#if SWG_LAYOUT_ORIGINAL_ARCH
    const size_t kRequiredAlignment = 4;    // the original: a block starts at a multiple of the element size from an operator new[] result
#else
    const size_t kRequiredAlignment = 16;   // x64: the same as operator new[] / malloc
#endif

    // a small deterministic generator (the same sequence on both architectures)
    struct Lcg
    {
        uint32_t state;
        explicit Lcg(uint32_t seed) : state(seed) {}
        uint32_t next() { state = state * 1664525u + 1013904223u; return state >> 8; }
    };

    struct Block
    {
        unsigned char *p;
        unsigned char tag;
    };

    // x86: elements are packed at the element size (4 at least), so only a multiple-of-4 size gives 4-aligned blocks; x64: always 16
    bool aligned(const void *p, size_t elementSize)
    {
        size_t required = kRequiredAlignment;
#if SWG_LAYOUT_ORIGINAL_ARCH
        required = elementSize % 4 == 0 ? 4 : 1;
#else
        (void)elementSize;
#endif
        return reinterpret_cast<uintptr_t>(p) % required == 0;
    }

    void fill(const Block &b, size_t size) { std::memset(b.p, b.tag, size); }

    bool intact(const Block &b, size_t size)
    {
        for (size_t i = 0; i < size; ++i)
            if (b.p[i] != b.tag)
                return false;
        return true;
    }

    bool noOverlap(std::vector<Block> blocks, size_t size)
    {
        std::sort(blocks.begin(), blocks.end(), [](const Block &a, const Block &b) { return a.p < b.p; });
        for (size_t i = 1; i < blocks.size(); ++i)
            if (blocks[i - 1].p + size > blocks[i].p)
                return false;
        return true;
    }

    // alignment, overlap and contents of `count` blocks of a pool of the given element size, then a drain
    void exercisePool(bool shared, int elementSize, int perBlock, int minBlocks, int count)
    {
        MemoryBlockManager manager("w64b03 stress", shared, elementSize, perBlock, minBlocks, 0);
        const size_t size = static_cast<size_t>(manager.getElementSize());
        CHECK(manager.getElementSize() == (elementSize < 4 ? 4 : elementSize));

        std::vector<Block> blocks;
        for (int i = 0; i < count; ++i)
        {
            Block b;
            b.p = static_cast<unsigned char *>(manager.allocate(false));
            b.tag = static_cast<unsigned char>(i * 7 + 1);
            CHECK(b.p != nullptr);
            if (!b.p)
                return;
            CHECK(aligned(b.p, size));
            fill(b, size);
            blocks.push_back(b);
        }
        CHECK(manager.getAllocatedCount() == count);
        CHECK(noOverlap(blocks, size));
        bool allIntact = true;
        for (size_t i = 0; i < blocks.size(); ++i)
            allIntact = allIntact && intact(blocks[i], size);
        CHECK(allIntact);

        // free every second block, allocate again: the freed elements are reused, nothing live is touched
        std::vector<Block> live;
        for (size_t i = 0; i < blocks.size(); ++i)
        {
            if (i % 2 == 0)
                manager.free(blocks[i].p);
            else
                live.push_back(blocks[i]);
        }
        CHECK(manager.getAllocatedCount() == static_cast<int>(live.size()));
        for (size_t i = 0; i < blocks.size() / 2 + blocks.size() % 2; ++i)
        {
            Block b;
            b.p = static_cast<unsigned char *>(manager.allocate(false));
            b.tag = static_cast<unsigned char>(0xa0 + i);
            CHECK(b.p != nullptr);
            if (!b.p)
                return;
            CHECK(aligned(b.p, size));
            fill(b, size);
            live.push_back(b);
        }
        CHECK(noOverlap(live, size));
        bool liveIntact = true;
        for (size_t i = 0; i < live.size(); ++i)
            liveIntact = liveIntact && intact(live[i], size);
        CHECK(liveIntact);

        for (size_t i = 0; i < live.size(); ++i)
            manager.free(live[i].p);
        CHECK(manager.getAllocatedCount() == 0);
    }
}

static void testElementSizes()
{
    // the literal sizes of the original's allocation sites, the odd sizes, and the sizes around the alignment
    static const int sizes[] = { 1, 3, 4, 5, 8, 12, 14, 16, 0x18, 0x1c, 0x20, 0x24, 0x28, 0x2c, 0x30, 0x34, 0x38, 0x44, 0x4c, 0x5c, 0x60, 0x6c, 0x70, 0x78,
                                 0x80, 0xa0, 0xa8, 0xb0, 0x148, 255, 257, 1000 };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        exercisePool(false, sizes[i], 16, 1, 150);
        exercisePool(false, sizes[i], 0x40, 0, 130);
        exercisePool(true, sizes[i], 0, 0, 200);
    }
}

static void testSharedPools()
{
    const int before = MemoryBlockManager::getSharedBlockDataCount();
    {
        MemoryBlockManager a("a", true, 0x34, 0, 0, 0);
        MemoryBlockManager b("b", true, 0x34, 0, 0, 0);
        MemoryBlockManager c("c", true, 0x30, 0, 0, 0);
        CHECK(MemoryBlockManager::getSharedBlockDataCount() == before + 2);
        void *x = a.allocate(false);
        void *y = b.allocate(false);
        CHECK(x != y);                 // two managers of one shared pool never hand out one block twice
        a.free(x);
        b.free(y);
        void *z = c.allocate(false);
        CHECK(z != nullptr);
        c.free(z);
    }
    CHECK(MemoryBlockManager::getSharedBlockDataCount() == before);   // the shared data go with the last manager
}

static void testMaximum()
{
    MemoryBlockManager m("w64b03 maximum", false, 24, 8, 1, 2);   // two blocks of eight
    std::vector<void *> blocks;
    for (;;)
    {
        void *p = m.allocate(false);
        if (!p)
            break;
        blocks.push_back(p);
        if (blocks.size() > 64)
            break;
    }
    CHECK(blocks.size() == 16);
    CHECK(m.isFull());
    for (size_t i = 0; i < blocks.size(); ++i)
        m.free(blocks[i]);
    CHECK(!m.isFull());
    CHECK(m.getAllocatedCount() == 0);
}

// the shapes of a play session: several pools at once, random alloc / free in bursts, then a full drain
static void testReplayPatterns()
{
    struct PoolSpec { const char *name; bool shared; int size; };
    static const PoolSpec specs[] = {
        { "burst A", true, 0x34 }, { "burst B", true, 0xa0 }, { "burst C", false, 0x24 }, { "burst D", false, 0x148 }, { "burst E", true, 0x10 },
    };
    const size_t poolCount = sizeof(specs) / sizeof(specs[0]);
    std::vector<std::unique_ptr<MemoryBlockManager> > pools;
    for (size_t i = 0; i < poolCount; ++i)
        pools.emplace_back(new MemoryBlockManager(specs[i].name, specs[i].shared, specs[i].size, 0x40, 1, 0));

    std::vector<std::vector<Block> > live(poolCount);
    Lcg rng(0x5eed1234u);
    for (int step = 0; step < 60000; ++step)
    {
        const size_t pool = rng.next() % poolCount;
        const size_t size = static_cast<size_t>(pools[pool]->getElementSize());
        const bool allocate = live[pool].empty() || (rng.next() % 100) < 58;
        if (allocate)
        {
            Block b;
            b.p = static_cast<unsigned char *>(pools[pool]->allocate(false));
            b.tag = static_cast<unsigned char>(rng.next());
            CHECK(b.p != nullptr);
            if (!b.p)
                return;
            CHECK(aligned(b.p, size));
            fill(b, size);
            live[pool].push_back(b);
        }
        else
        {
            const size_t at = rng.next() % live[pool].size();
            CHECK(intact(live[pool][at], size));
            pools[pool]->free(live[pool][at].p);
            live[pool][at] = live[pool].back();
            live[pool].pop_back();
        }
    }
    for (size_t i = 0; i < poolCount; ++i)
    {
        CHECK(pools[i]->getAllocatedCount() == 0 || !live[i].empty());
        const size_t size = static_cast<size_t>(pools[i]->getElementSize());
        CHECK(noOverlap(live[i], size));
        bool ok = true;
        for (size_t k = 0; k < live[i].size(); ++k)
            ok = ok && intact(live[i][k], size);
        CHECK(ok);
        for (size_t k = 0; k < live[i].size(); ++k)
            pools[i]->free(live[i][k].p);
        CHECK(pools[i]->getAllocatedCount() == 0);   // the leak report: nothing left
    }
}

static void testElementSizeHelper()
{
    struct Sample { void *a; int b; };
    const int value = memoryBlockElementSize<Sample>(0x44);
#if SWG_LAYOUT_ORIGINAL_ARCH
    CHECK(value == 0x44);                                     // x86 keeps the original's literal
#else
    CHECK(value == static_cast<int>(sizeof(Sample)));         // x64 sizes the pool for the object
#endif
    // never smaller than the object on either architecture (an x86 Debug object larger than the original's literal gets a pool that holds it)
    struct Large { double d[8]; void *p; };
    CHECK(memoryBlockElementSize<Large>(0x10) == static_cast<int>(sizeof(Large)));
    CHECK(memoryBlockElementSize<Large>(static_cast<int>(sizeof(Large))) == static_cast<int>(sizeof(Large)));
}

// the replacement global operator new (linked from MemoryManagerOperatorNew.cpp): aligned blocks, balanced counters
static void testOperatorNew()
{
    CHECK(MemoryManager::isCounting());
#if SWG_LAYOUT_ORIGINAL_ARCH
    const size_t operatorAlignment = 8;
#else
    const size_t operatorAlignment = 16;
#endif
    Lcg rng(77);
    std::vector<char *> blocks;
    blocks.reserve(4000);
    const int baselineAllocations = MemoryManager::getCurrentNumberOfAllocations();
    const unsigned long baselineBytes = MemoryManager::getCurrentNumberOfBytesAllocated();
    for (int i = 0; i < 4000; ++i)
    {
        const size_t size = 1 + rng.next() % 600;
        char *p = new char[size];
        CHECK(reinterpret_cast<uintptr_t>(p) % operatorAlignment == 0);
        std::memset(p, i, size);
        blocks.push_back(p);
    }
    CHECK(MemoryManager::getCurrentNumberOfAllocations() >= baselineAllocations + 4000);
    for (size_t i = 0; i < blocks.size(); ++i)
        delete[] blocks[i];
    CHECK(MemoryManager::getCurrentNumberOfAllocations() == baselineAllocations);
    CHECK(MemoryManager::getCurrentNumberOfBytesAllocated() == baselineBytes);
    CHECK(MemoryManager::getBlockSize(0) == 32u);
    CHECK(MemoryManager::getBlockSize(1) == 32u);
    CHECK(MemoryManager::getBlockSize(16) == 32u);
    CHECK(MemoryManager::getBlockSize(17) == 48u);
}

int main()
{
    testElementSizeHelper();
    testElementSizes();
    testSharedPools();
    testMaximum();
    testReplayPatterns();
    testOperatorNew();
    std::printf("memory_x64_stress_test: %d checks, %d failures (%s)\n", s_checks, s_failures,
#if SWG_LAYOUT_ORIGINAL_ARCH
                "x86"
#else
                "x64"
#endif
    );
    return s_failures ? 1 : 0;
}
