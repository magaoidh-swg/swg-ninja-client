// the counters and the limit of sharedMemoryManager's MemoryManager
// MemoryManager.h
//
// The original replaces the client's global operator new / delete (operator new -> allocate, operator delete -> free) with its
// own block allocator: system memory reserved in megabyte chunks, a 16 byte header in front of every block {prev, next, flags}, best fit free
// lists, a critical section.  The block allocator is NOT implemented: this client keeps the CRT heap.  What the
// game reads of it is implemented:
//   getLimit                                the limit in megabytes (2047 in the image; WinMain sets it before anything else, ClientMemoryLimit)
//   setLimit (megabytes, hardLimit, preallocate)   sets the limit, the hard limit flag and "limit set"; with preallocate and
//                                           less system memory than the limit reserved the difference is reserved -- not reproduced (no
//                                           block allocator: there is nothing to reserve; logged once)
//   getCurrentNumberOfBytesAllocated        the bytes of the blocks allocated now, headers included
// and the other counters allocate / free keep (no getter in the client; they are exposed here for diagnostics and tests):
//   maximum bytes, current allocations, maximum allocations, bytes allocated in total,
//   allocations in total, frees in total.
// The counters are fed by the replacement operator new / delete of MemoryManagerOperatorNew.cpp (the object library swg_shared_memory_operator_new, linked into
// SwgClient and the tests that check the counters; a program without it keeps all counters at zero).  An allocation counts the size of the block allocate
// takes for it: the request (0 counts as 1) plus the 16 byte header, rounded up to 16 (`add edi, 0x1f; and edi, 0xfffffff0`); a free subtracts the
// same size, computed from the freed block's size (_msize).  The two maxima are signed comparisons (`jle`), as here.
// Deviations (documented, not modelled):
//   * allocate keeps a free block whole when it is at most 0x11 bytes larger than the rounded request (`lea eax, [edi + 0x11]; cmp edx, eax; jle`): such a
//     block counts 16 bytes more there.  Which blocks those are depends on the heap history of the original allocator; this implementation counts the rounded request.
//   * the STLport node allocator of the original carves objects of up to 0x80 bytes out of chunks it takes from operator new, so the original
//     counts the chunks, this implementation (the MSVC STL) every node.
//   * aligned operator new (C++17 align_val_t) and the graphics plugin's allocations (the exe's exported MemoryManager::allocate of DllExportAbi.cpp is malloc) are not
//     counted.
//   * the counters are updated with interlocked operations instead of under the allocator's critical section.
//   * report lists every allocated block with its owner; without the block allocator there is no block list: this implementation reports
//     the counters and logs the missing listing as UNIMPLEMENTED.
#ifndef SWG_SHARED_MEMORY_MEMORYMANAGER_H
#define SWG_SHARED_MEMORY_MEMORYMANAGER_H

#include <cstddef>

class MemoryManager
{
public:
    typedef void (*ReportFunction)(const char *text);

    static int  getLimit();
    static void setLimit(int megabytes, bool hardLimit, bool preallocate);
    static bool isLimitSet();
    static bool isHardLimit();

    static unsigned long getCurrentNumberOfBytesAllocated();
    static unsigned long getMaximumNumberOfBytesAllocated();
    static int           getCurrentNumberOfAllocations();
    static int           getMaximumNumberOfAllocations();
    static unsigned long getTotalNumberOfBytesAllocated();
    static int           getTotalNumberOfAllocations();
    static int           getTotalNumberOfFrees();

    // the size of the block allocate takes for a request of `requestedSize` bytes: (max(requestedSize, 1) + 0x1f) & ~0xf
    static unsigned int getBlockSize(size_t requestedSize);

    // the bookkeeping of allocate / free, called by the replacement operator new / delete (MemoryManagerOperatorNew.cpp)
    static void noteAllocate(size_t requestedSize);
    static void noteFree(size_t requestedSize);
    // true when the program links the replacement operator new of MemoryManagerOperatorNew.cpp (its static initialiser says so; without it the counters stay 0)
    static bool isCounting();
    static void noteCountingInstalled();

    // report(false): through the report function (OutputDebugStringA unless replaced)
    static void report();
    static void setReportFunction(ReportFunction function);

    // tests only: the limit back to the image's initial state (2047, not set, soft); the counters are never reset (blocks allocated before would underflow them)
    static void resetLimitForTesting();

private:
    MemoryManager();
};

#endif
