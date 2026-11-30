// see MemoryManager.h
#include "MemoryManager.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <cstdio>

namespace
{
    // 0x7ff (2047) in the image's data section; hard limit; limit set
    const int kInitialLimit = 2047;
    std::atomic<int>  s_limitMegabytes(kInitialLimit);
    std::atomic<bool> s_hardLimit(false);
    std::atomic<bool> s_limitSet(false);
    std::atomic<bool> s_preallocateReported(false);

    // allocate / free bookkeeping (signed 32 bit values in the original: the maxima are signed comparisons)
    std::atomic<long> s_currentBytes(0);
    std::atomic<long> s_maximumBytes(0);
    std::atomic<long> s_currentAllocations(0);
    std::atomic<long> s_maximumAllocations(0);
    std::atomic<long> s_totalBytes(0);
    std::atomic<long> s_totalAllocations(0);
    std::atomic<long> s_totalFrees(0);
    std::atomic<bool> s_counting(false);

    // the default report function: OutputDebugStringA(text)
    void __cdecl outputDebugString(const char *text) { OutputDebugStringA(text); }
    std::atomic<MemoryManager::ReportFunction> s_reportFunction(&outputDebugString);

    void raiseMaximum(std::atomic<long> &maximum, long value)
    {
        long seen = maximum.load(std::memory_order_relaxed);
        while (value > seen && !maximum.compare_exchange_weak(seen, value, std::memory_order_relaxed))
        {
        }
    }

    void reportLine(const char *text)
    {
        const MemoryManager::ReportFunction function = s_reportFunction.load();
        if (function)
            function(text);
    }
}

int MemoryManager::getLimit() { return s_limitMegabytes.load(); }

void MemoryManager::setLimit(int megabytes, bool hardLimit, bool preallocate)
{
    s_hardLimit = hardLimit;
    s_limitSet = true;
    s_limitMegabytes = megabytes;
    // With preallocate set and less system memory reserved than the limit the original reserves the difference: the system
    // memory of the block allocator, which this implementation does not have (the CRT heap grows on demand).  The client never asks for it
    // (its callers pass false).
    if (preallocate && !s_preallocateReported.exchange(true))
        std::fprintf(stderr, "UNIMPLEMENTED: MemoryManager::setLimit: preallocating %d MB -- the reconstruction has no block allocator to reserve "
                             "system memory for\n", megabytes);
}

bool MemoryManager::isLimitSet() { return s_limitSet.load(); }
bool MemoryManager::isHardLimit() { return s_hardLimit.load(); }

unsigned long MemoryManager::getCurrentNumberOfBytesAllocated() { return static_cast<unsigned long>(s_currentBytes.load()); }
unsigned long MemoryManager::getMaximumNumberOfBytesAllocated() { return static_cast<unsigned long>(s_maximumBytes.load()); }
int MemoryManager::getCurrentNumberOfAllocations() { return static_cast<int>(s_currentAllocations.load()); }
int MemoryManager::getMaximumNumberOfAllocations() { return static_cast<int>(s_maximumAllocations.load()); }
unsigned long MemoryManager::getTotalNumberOfBytesAllocated() { return static_cast<unsigned long>(s_totalBytes.load()); }
int MemoryManager::getTotalNumberOfAllocations() { return static_cast<int>(s_totalAllocations.load()); }
int MemoryManager::getTotalNumberOfFrees() { return static_cast<int>(s_totalFrees.load()); }

// a request of 0 counts as 1; the 16 byte header is added and the sum rounded up to a multiple of 16
unsigned int MemoryManager::getBlockSize(size_t requestedSize)
{
    unsigned int size = static_cast<unsigned int>(requestedSize);
    if (size == 0)
        size = 1;
    return (size + 0x1fu) & 0xfffffff0u;
}

// allocate: total bytes += block, ++total allocations, current bytes += block, ++current allocations, the two maxima
void MemoryManager::noteAllocate(size_t requestedSize)
{
    const long block = static_cast<long>(getBlockSize(requestedSize));
    s_totalBytes.fetch_add(block, std::memory_order_relaxed);
    s_totalAllocations.fetch_add(1, std::memory_order_relaxed);
    const long bytes = s_currentBytes.fetch_add(block, std::memory_order_relaxed) + block;
    const long allocations = s_currentAllocations.fetch_add(1, std::memory_order_relaxed) + 1;
    raiseMaximum(s_maximumAllocations, allocations);
    raiseMaximum(s_maximumBytes, bytes);
}

// free: ++total frees, --current allocations, current bytes -= block
void MemoryManager::noteFree(size_t requestedSize)
{
    const long block = static_cast<long>(getBlockSize(requestedSize));
    s_totalFrees.fetch_add(1, std::memory_order_relaxed);
    s_currentAllocations.fetch_sub(1, std::memory_order_relaxed);
    s_currentBytes.fetch_sub(block, std::memory_order_relaxed);
}

bool MemoryManager::isCounting() { return s_counting.load(std::memory_order_relaxed); }
void MemoryManager::noteCountingInstalled() { s_counting.store(true, std::memory_order_relaxed); }

// under the allocator lock every allocated block of every system memory chunk is reported by ("%s(%d) : %08X memory %s, %d
// bytes" with the owner's file and line from the call stack lookup, or "unknown(0x%08X) : %08X memory %s, %d bytes").  The reconstruction
// has no block list: the counters are reported instead, and the block listing is UNIMPLEMENTED.
void MemoryManager::report()
{
    char line[256];
    std::snprintf(line, sizeof(line), "MemoryManager: %lu bytes in %d allocations now (maximum %lu bytes / %d allocations; %lu bytes in %d allocations, %d frees in total); "
                                      "limit %d MB (%s, %s)\n",
                  getCurrentNumberOfBytesAllocated(), getCurrentNumberOfAllocations(), getMaximumNumberOfBytesAllocated(), getMaximumNumberOfAllocations(),
                  getTotalNumberOfBytesAllocated(), getTotalNumberOfAllocations(), getTotalNumberOfFrees(), getLimit(), isLimitSet() ? "set" : "not set",
                  isHardLimit() ? "hard" : "soft");
    reportLine(line);
    reportLine("UNIMPLEMENTED: MemoryManager::report: the per-block listing needs the original block allocator (not reconstructed)\n");
}

void MemoryManager::setReportFunction(ReportFunction function) { s_reportFunction = function ? function : &outputDebugString; }

void MemoryManager::resetLimitForTesting()
{
    s_limitMegabytes = kInitialLimit;
    s_hardLimit = false;
    s_limitSet = false;
}
