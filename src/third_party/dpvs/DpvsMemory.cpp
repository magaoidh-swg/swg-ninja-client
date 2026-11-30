// the allocator of dpvs.dll (Memory) and the pointer hash set
// DpvsMemory.cpp
//
#include "DpvsInternal.h"
#include "DpvsReconstruction.h"

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace dpvs
{
    Memory g_memory;
    u32 g_allocations = 0;
    u32 g_releases = 0;

    namespace
    {
        constexpr uptr kWord = sizeof(uptr);           // 4 on x86: the header words of the blocks
        constexpr uptr kTagMask = 3;

        // bsr: the index of the highest set bit (v != 0)
        inline u32 highestBit(u32 v)
        {
#if defined(_MSC_VER)
            unsigned long index = 0;
            _BitScanReverse(&index, v);
            return static_cast<u32>(index);
#else
            return 31u - static_cast<u32>(__builtin_clz(v));
#endif
        }
        // the bins hold the blocks by their ORIGINAL size (x64: the physical size / kMemoryScale)
        inline u32 binIndex(uptr size) { return 31u - highestBit(static_cast<u32>(size / kMemoryScale)); }
        // the original's word (4 bytes): the requests and the rounding are in the original's units, the memory is laid out kMemoryScale times as wide
        constexpr u32 kOriginalWord = 4;
        static_assert(kWord == kOriginalWord * kMemoryScale, "the header words scale with the geometry");
    }

    // a block of the large-block heap: {next block, previous block | tag}; a free block also links into its size bin
    struct MemoryBlock
    {
        MemoryBlock *next;            // +0x00 (the size is next - this)
        uptr previousAndTag;          // +0x04
        MemoryBlock *binPrevious;     // +0x08 (free blocks only: the user data starts here)
        MemoryBlock *binNext;         // +0x0c

        uptr size() const { return reinterpret_cast<const u8 *>(next) - reinterpret_cast<const u8 *>(this); }
        MemoryBlock *previous() const { return reinterpret_cast<MemoryBlock *>(previousAndTag & ~kTagMask); }
        u32 tag() const { return static_cast<u32>(previousAndTag & kTagMask); }
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MemoryBlock) == 0x10, "MemoryBlock");

    // a page of small blocks (allocated as one large block of 0x2024 bytes): 0x2000 / size blocks of {page | 3, next free} from +0x1c
    struct MemoryPage
    {
        MemoryPage *previous;         // +0x00
        MemoryPage *next;             // +0x04
        uptr *freeHead;               // +0x08: the header word of the first free block (its user pointer is freeHead + 1 word)
        i32 sizeClass;                // +0x0c
        i32 used;                     // +0x10
        u32 unused14[2];              // +0x14
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MemoryPage) == 0x1c, "MemoryPage");
    SWG_PORTABLE_LAYOUT(sizeof(MemoryPage) <= 0x1c * kMemoryScale && sizeof(MemoryBlock) == 0x10 * kMemoryScale, "the allocator's records fit the scaled geometry");

    namespace
    {
        // the bin of a free block: unlink (the code every path of inlines)
        void unlinkFromBin(Memory &m, MemoryBlock *b)
        {
            if (b->binPrevious)
                b->binPrevious->binNext = b->binNext;
            else
            {
                const u32 index = binIndex(b->size());
                m.bins[index] = b->binNext;
                if (!m.bins[index])
                    m.binMask &= ~(1u << index);
            }
            if (b->binNext)
                b->binNext->binPrevious = b->binPrevious;
        }
        void insertIntoBin(Memory &m, MemoryBlock *b)
        {
            const u32 index = binIndex(b->size());
            b->binPrevious = nullptr;
            b->binNext = m.bins[index];
            if (m.bins[index])
                m.bins[index]->binPrevious = b;
            m.bins[index] = b;
            m.binMask |= 1u << index;
        }
    }

    // `size` in the original's bytes; x64 lays the blocks out kMemoryScale times as wide, see DpvsInternal.h
    void *Memory::allocate(u32 size)
    {
        for (;;)
        {
            if ((size & 0xfffffff0u) <= 0x110 && static_cast<i32>((size + kOriginalWord + 15) & 0xfffffff0u) / 16 - 1 < 0x11)
            {
                void *p = allocateSmall(static_cast<u32>((size + kOriginalWord + 15) & 0xfffffff0u));
                if (p)
                    return p;
            }
            else
            {
                const u32 originalNeed = static_cast<u32>((size + 2 * kOriginalWord + 15) & 0xfffffff0u);
                const u32 need = originalNeed * kMemoryScale;
                MemoryBlock *best = nullptr;
                i32 bestSize = 0x7fffffff;
                u32 candidates = ((1u << (32u - highestBit(originalNeed))) - 1u) & binMask;
                while (candidates)
                {
                    const u32 index = highestBit(candidates);
                    candidates &= ~(1u << index);
                    for (MemoryBlock *b = bins[index]; b; b = b->binNext)
                    {
                        const i32 s = static_cast<i32>(b->size());
                        if (s >= static_cast<i32>(need) && s < bestSize)
                        {
                            best = b;
                            bestSize = s;
                            if (s < static_cast<i32>(need + 0x10 * kMemoryScale))
                                break;
                        }
                    }
                    if (best)
                        break;
                }
                if (best)
                {
                    const i32 blockSize = static_cast<i32>(best->size());
                    const i32 rest = blockSize - static_cast<i32>(need);
                    if (rest < static_cast<i32>(sizeof(MemoryBlock)))       // 0x10 on x86 (x64: 0x20, the scaled 0x10)
                    {
                        unlinkFromBin(*this, best);
                        usedBytes += static_cast<u32>(best->size() / kMemoryScale);
                        best->previousAndTag = (best->previousAndTag & ~kTagMask) + 1;
                        return reinterpret_cast<u8 *>(best) + 2 * kWord;
                    }
                    // split: the allocated block is the END of the free block, the front stays free (in the bin of its new size)
                    unlinkFromBin(*this, best);
                    MemoryBlock *const following = best->next;
                    MemoryBlock *const taken = reinterpret_cast<MemoryBlock *>(reinterpret_cast<u8 *>(best) + rest);
                    taken->next = following;
                    taken->previousAndTag = reinterpret_cast<uptr>(best) + 1;
                    following->previousAndTag = (following->previousAndTag & kTagMask) + reinterpret_cast<uptr>(taken);
                    best->next = taken;
                    usedBytes += static_cast<u32>(taken->size() / kMemoryScale);
                    insertIntoBin(*this, best);
                    return reinterpret_cast<u8 *>(taken) + 2 * kWord;
                }
            }
            // a new chunk from the services, then the request again
            u32 chunkSize = size + 0x40;
            if (static_cast<i32>(chunkSize) < 0x8110)
                chunkSize = 0x8110;
            if (chunkSize < 0x40)
                chunkSize = 0x40;
            ++g_stats.servicesMemoryCalls;
            u8 *const raw = static_cast<u8 *>(g_services->allocateMemory(chunkSize * kMemoryScale));
            if (!raw)
                return nullptr;
            u8 *const chunk = reinterpret_cast<u8 *>((reinterpret_cast<uptr>(raw) + 15) & ~static_cast<uptr>(15));
            u8 **const chunkWords = reinterpret_cast<u8 **>(chunk);
            MemoryBlock *const start = reinterpret_cast<MemoryBlock *>(chunk + 4 * kWord);
            // the room of the blocks: the original's (chunk size - the alignment - the 16 bytes of the chunk's header, rounded down to 16), scaled
            const uptr available = ((chunkSize - static_cast<uptr>(chunk - raw) - 4 * kOriginalWord) & ~static_cast<uptr>(15)) * kMemoryScale;
            chunkWords[2] = raw;
            reinterpret_cast<uptr *>(chunk)[3] = chunkSize;
            chunkWords[0] = nullptr;
            chunkWords[1] = chunks;
            if (chunks)
                reinterpret_cast<u8 **>(chunks)[0] = chunk;
            chunks = chunk;
            chunkBytes += static_cast<u32>(reinterpret_cast<uptr *>(chunk)[3]);
            MemoryBlock *const end = reinterpret_cast<MemoryBlock *>(reinterpret_cast<u8 *>(start) + available - 2 * kWord);
            MemoryBlock *const free = reinterpret_cast<MemoryBlock *>(reinterpret_cast<u8 *>(start) + 2 * kWord);
            start->next = free;
            start->previousAndTag = 2;
            end->next = nullptr;
            end->previousAndTag = reinterpret_cast<uptr>(free) + 2;
            free->next = end;
            free->previousAndTag = reinterpret_cast<uptr>(start);
            insertIntoBin(*this, free);
        }
    }

    // a block of a small size class (rounded = 16 .. 0x110)
    void *Memory::allocateSmall(u32 rounded)
    {
        const i32 sizeClass = static_cast<i32>(rounded) / 16 - 1;
        if (!pages[sizeClass])
        {
            const i32 count = static_cast<i32>(0x2000u / rounded);
            MemoryPage *const page = static_cast<MemoryPage *>(allocate(0x2008 + 0x1c));      // 0x2024 (the original's page record 0x1c)
            if (!page)
                return nullptr;
            pages[sizeClass] = page;
            page->used = 0;
            page->previous = nullptr;
            page->next = nullptr;
            page->sizeClass = sizeClass;
            const u32 stride = rounded * kMemoryScale;
            u8 *block = reinterpret_cast<u8 *>(page) + 0x1c * kMemoryScale;
            page->freeHead = reinterpret_cast<uptr *>(block);
            for (i32 i = 0; i < count; ++i)
            {
                reinterpret_cast<uptr *>(block)[0] = reinterpret_cast<uptr>(page) + 3;
                reinterpret_cast<uptr *>(block)[1] = i == count - 1 ? 0 : reinterpret_cast<uptr>(block + stride);
                block += stride;
            }
        }
        MemoryPage *const page = pages[sizeClass];
        ++page->used;
        uptr *const user = page->freeHead + 1;
        uptr *const nextFree = reinterpret_cast<uptr *>(*user);
        page->freeHead = nextFree;
        if (!nextFree)
        {
            // the page is full: off the list
            pages[sizeClass] = page->next;
            if (page->next)
                page->next->previous = nullptr;
            page->previous = nullptr;
            page->next = nullptr;
        }
        return user;
    }

    void Memory::release(void *memory)
    {
        if (!memory)
            return;
        u8 *p = static_cast<u8 *>(memory);
        for (;;)
        {
            MemoryBlock *const block = reinterpret_cast<MemoryBlock *>(p - 2 * kWord);
            uptr *const header = reinterpret_cast<uptr *>(p - kWord);
            if ((*header & kTagMask) == 3)
            {
                MemoryPage *const page = reinterpret_cast<MemoryPage *>(*header & ~kTagMask);
                uptr *const oldHead = page->freeHead;
                header[1] = reinterpret_cast<uptr>(oldHead);
                const bool wasFull = oldHead == nullptr;
                page->freeHead = header;
                if (--page->used == 0)
                {
                    // the page is empty: off the list, and the page itself is released (the loop: the same function on the page's block)
                    if (page->previous)
                        page->previous->next = page->next;
                    else
                        pages[page->sizeClass] = page->next;
                    if (page->next)
                        page->next->previous = page->previous;
                    p = reinterpret_cast<u8 *>(page);
                    continue;
                }
                if (wasFull)
                {
                    page->previous = nullptr;
                    page->next = pages[page->sizeClass];
                    if (page->next)
                        page->next->previous = page;
                    pages[page->sizeClass] = page;
                }
                return;
            }
            // a large block: merge with free neighbours, into its bin, and the chunk back to the services when it is all free
            usedBytes += static_cast<u32>((reinterpret_cast<u8 *>(block) - reinterpret_cast<u8 *>(block->next)) / static_cast<std::ptrdiff_t>(kMemoryScale));
            MemoryBlock *const previous = block->previous();
            MemoryBlock *const following = block->next;
            MemoryBlock *const afterFollowing = following->next;
            MemoryBlock *merged;
            if (previous->tag() == 0)
            {
                unlinkFromBin(*this, previous);
                if (following->tag() == 0)
                {
                    unlinkFromBin(*this, following);
                    previous->next = afterFollowing;
                    afterFollowing->previousAndTag = (afterFollowing->previousAndTag & kTagMask) + reinterpret_cast<uptr>(previous);
                }
                else
                {
                    previous->next = following;
                    following->previousAndTag = (following->previousAndTag & kTagMask) + reinterpret_cast<uptr>(previous);
                }
                insertIntoBin(*this, previous);
                merged = previous;
            }
            else
            {
                if (following->tag() == 0)
                {
                    unlinkFromBin(*this, following);
                    block->next = afterFollowing;
                    block->previousAndTag = reinterpret_cast<uptr>(previous);
                    previous->next = block;
                    afterFollowing->previousAndTag = (afterFollowing->previousAndTag & kTagMask) + reinterpret_cast<uptr>(block);
                }
                else
                {
                    block->previousAndTag = reinterpret_cast<uptr>(previous);
                    previous->next = block;
                    following->previousAndTag = (following->previousAndTag & kTagMask) + reinterpret_cast<uptr>(block);
                }
                insertIntoBin(*this, block);
                merged = block;
            }
            const u32 previousTag = merged->previous()->tag();
            if (previousTag == 2 && merged->next->tag() == previousTag)
                releaseChunk(merged);
            return;
        }
    }

    // a chunk whose one block is free goes back to the services
    void Memory::releaseChunk(MemoryBlock *block)
    {
        unlinkFromBin(*this, block);
        u8 *const chunk = reinterpret_cast<u8 *>(block) - 6 * kWord;
        u8 **const words = reinterpret_cast<u8 **>(chunk);
        if (words[0])
            reinterpret_cast<u8 **>(words[0])[1] = words[1];
        else
            chunks = words[1];
        if (words[1])
            reinterpret_cast<u8 **>(words[1])[0] = words[0];
        chunkBytes -= static_cast<u32>(reinterpret_cast<uptr *>(chunk)[3]);
        ++g_stats.servicesMemoryCalls;
        g_services->releaseMemory(words[2]);
    }

    // every chunk back to the services (Library::exit); the chunk list head, the byte counts are left as they are (as in the original)
    void Memory::destroy()
    {
        u8 *chunk = chunks;
        while (chunk)
        {
            ++g_stats.servicesMemoryCalls;
            u8 *const following = reinterpret_cast<u8 **>(chunk)[1];
            g_services->releaseMemory(reinterpret_cast<u8 **>(chunk)[2]);
            chunk = following;
        }
        std::memset(pages, 0, sizeof(pages));
        std::memset(bins, 0, sizeof(bins));
        binMask = 0;
    }

    namespace
    {
        void (*g_allocationProbe)(int operation, u32 size, const void *pointer) = nullptr;
    }

    void *allocate(u32 size)
    {
        ++g_stats.memoryOperations;
        ++g_allocations;
        void *const p = g_memory.allocate(size);
        if (g_allocationProbe)
            g_allocationProbe('A', size, p);
        return p;
    }

    void release(void *memory)
    {
        if (!memory)
            return;
        if (g_allocationProbe)
            g_allocationProbe('R', 0, memory);
        ++g_stats.memoryOperations;
        ++g_releases;
        g_memory.release(memory);
    }

    void destroyMemory() { g_memory.destroy(); }
}

void DpvsReconstruction::setAllocationProbe(void (*probe)(int operation, unsigned size, const void *pointer)) { dpvs::g_allocationProbe = probe; }

namespace dpvs
{

    // ---- PointerSet --------------------------------------------------------------------------------------------------------------------------------------------------

    void PointerSet::construct()
    {
        buckets = inlineBuckets;
        capacity = 8;
        entries = inlineEntries;
        freeHead = 0;
        count = 0;
        for (u32 i = 0; i < capacity; ++i)
        {
            buckets[i] = -1;
            entries[i].next = static_cast<i32>(i + 1);
        }
        entries[capacity - 1].next = -1;
    }

    void PointerSet::rehash(u32 newCapacity)
    {
        PointerSetEntry *newEntries;
        i32 *newBuckets;
        if (newCapacity < 8)
        {
            newCapacity = 8;
            newEntries = inlineEntries;
            newBuckets = inlineBuckets;
        }
        else if (newCapacity == 8)
        {
            newEntries = inlineEntries;
            newBuckets = inlineBuckets;
        }
        else
        {
            u32 *const block = static_cast<u32 *>(allocate(newCapacity * originalSize<PointerSetEntry>() + 0x10));
            block[0] = newCapacity;
            newEntries = reinterpret_cast<PointerSetEntry *>(reinterpret_cast<u8 *>(block) + 0x10);
            newBuckets = static_cast<i32 *>(allocate(newCapacity * 4));
        }
        for (u32 i = 0; i < newCapacity; ++i)
            newBuckets[i] = -1;
        u32 n = 0;
        for (u32 b = 0; b < capacity; ++b)
        {
            for (i32 i = buckets[b]; i != -1; i = entries[i].next)
            {
                const uptr v = entries[i].value;
                newEntries[n].value = v;
                const u32 k = hash(v) & (newCapacity - 1);
                newEntries[n].next = newBuckets[k];
                newBuckets[k] = static_cast<i32>(n);
                ++n;
            }
        }
        if (n < newCapacity)
        {
            u32 u = n;
            PointerSetEntry *e = newEntries + n;
            do
            {
                ++u;
                e->next = static_cast<i32>(u);
                ++e;
            } while (u < newCapacity);
        }
        newEntries[newCapacity - 1].next = -1;
        if (buckets != inlineBuckets)
            release(buckets);
        if (entries != inlineEntries && entries)
            release(reinterpret_cast<u8 *>(entries) - 0x10);
        capacity = newCapacity;
        freeHead = static_cast<i32>(n);
        buckets = newBuckets;
        entries = newEntries;
    }

    bool PointerSet::contains(uptr v) const
    {
        for (i32 i = buckets[(capacity - 1) & hash(v)]; i != -1; i = entries[i].next)
            if (entries[i].value == v)
                return true;
        return false;
    }

    // used for the sets at Cell +0x1c and Cell +0x90
    void PointerSet::insert(uptr v)
    {
        if (contains(v))
            return;
        if (freeHead == -1)
            rehash(capacity * 2);
        if (contains(v))
            return;
        const u32 k = (capacity - 1) & hash(v);
        const i32 i = freeHead;
        freeHead = entries[i].next;
        entries[i].value = v;
        entries[i].next = buckets[k];
        buckets[k] = i;
        ++count;
    }

    // used for the sets at Cell +0x1c and Cell +0x90
    void PointerSet::remove(uptr v)
    {
        i32 *const head = &buckets[hash(v) & (capacity - 1)];
        i32 i = *head;
        if (i == -1)
            return;
        i32 previous = -1;
        while (entries[i].value != v)
        {
            previous = i;
            i = entries[i].next;
            if (i == -1)
                return;
        }
        if (previous == -1)
            *head = entries[i].next;
        else
            entries[previous].next = entries[i].next;
        entries[i].next = freeHead;
        freeHead = i;
        --count;
        if (capacity > 8 && count * 3 < static_cast<i32>(capacity))
            rehash(capacity >> 1);
    }

    // the walk: every value in bucket order
    i32 PointerSet::copyValues(uptr *out) const
    {
        i32 n = 0;
        for (u32 b = 0; b < capacity; ++b)
            for (i32 i = buckets[b]; i != -1; i = entries[i].next)
                out[n++] = entries[i].value;
        return n;
    }
}
