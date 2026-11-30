// RuntimeMemoryCensus.cpp -- where the private bytes of the process are (RuntimeProbe::readMemoryBreakdown).  Reconstruction diagnostics, no original
// counterpart.
//
// Why: the private bytes can grow by hundreds of MB over a long session while the counting operator new (MemoryManager, the probe's heapKB)
// sees almost none of it, so the growth is memory it does not count: the committed pages of the heaps beyond the bytes in use (fragmentation), the
// heaps of other modules, or VirtualAlloc regions (the graphics runtime and driver, the sound library).  The breakdown tells these apart:
//   * VirtualQuery over the whole address space: the committed MEM_PRIVATE / MEM_MAPPED / MEM_IMAGE bytes;
//   * HeapSummary for every heap of GetProcessHeaps: committed, allocated (in use) and reserved bytes; the CRT heap (_get_heap_handle) on its own;
//   * the private bytes not committed by any heap (the VirtualAlloc regions of the other modules, thread stacks).
// HeapSummary takes the heap's lock and walks the heap's blocks: ~130 ms for an x86 CRT heap of 2.4 million live blocks, so the
// "[perf]" counters built on it are opt-in (SWG_PERF_MEMORY_BREAKDOWN=1, Game.cpp).
#include "RuntimeProbe.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <malloc.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

namespace
{
    double megabytes(uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); }

    void readAddressSpace(RuntimeProbe::MemoryBreakdown &out)
    {
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        const uintptr_t first = reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress);
        const uintptr_t last = reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
        MEMORY_BASIC_INFORMATION region;
        for (uintptr_t address = first; address < last;)
        {
            if (VirtualQuery(reinterpret_cast<const void *>(address), &region, sizeof(region)) != sizeof(region))
                break;
            if (region.State == MEM_COMMIT)
            {
                if (region.Type == MEM_PRIVATE)
                {
                    out.privateCommittedBytes += region.RegionSize;
                    ++out.privateRegions;
                }
                else if (region.Type == MEM_MAPPED)
                    out.mappedCommittedBytes += region.RegionSize;
                else if (region.Type == MEM_IMAGE)
                    out.imageCommittedBytes += region.RegionSize;
            }
            const uintptr_t next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
            if (next <= address)
                break;
            address = next;
        }
    }
}

RuntimeProbe::MemoryBreakdown RuntimeProbe::readMemoryBreakdown()
{
    MemoryBreakdown out;
    readAddressSpace(out);

    HANDLE heaps[256];
    const DWORD count = GetProcessHeaps(static_cast<DWORD>(sizeof(heaps) / sizeof(heaps[0])), heaps);
    const DWORD used = std::min<DWORD>(count, static_cast<DWORD>(sizeof(heaps) / sizeof(heaps[0])));
    const HANDLE crt = reinterpret_cast<HANDLE>(_get_heap_handle());
    uint64_t heapCommitted = 0;
    std::vector<HeapUsage> all;
    for (DWORD i = 0; i < used; ++i)
    {
        HEAP_SUMMARY summary;
        summary.cb = sizeof(summary);
        if (!HeapSummary(heaps[i], 0, &summary))
            continue;
        ++out.heaps;
        HeapUsage usage;
        usage.handle = reinterpret_cast<uintptr_t>(heaps[i]);
        usage.committedBytes = summary.cbCommitted;
        usage.allocatedBytes = summary.cbAllocated;
        usage.reservedBytes = summary.cbReserved;
        all.push_back(usage);
        heapCommitted += summary.cbCommitted;
        if (heaps[i] == crt)
        {
            out.crtHeapCommittedBytes = summary.cbCommitted;
            out.crtHeapAllocatedBytes = summary.cbAllocated;
        }
        else
        {
            out.otherHeapsCommittedBytes += summary.cbCommitted;
            out.otherHeapsAllocatedBytes += summary.cbAllocated;
        }
    }
    out.nonHeapPrivateBytes = out.privateCommittedBytes > heapCommitted ? out.privateCommittedBytes - heapCommitted : 0;
    std::sort(all.begin(), all.end(), [](const HeapUsage &a, const HeapUsage &b) { return a.committedBytes > b.committedBytes; });
    if (all.size() > 8)
        all.resize(8);
    out.largestHeaps = all;
    return out;
}

std::vector<RuntimeProbe::PrivateAllocation> RuntimeProbe::readNonHeapAllocations()
{
    // the allocation bases the heaps own: their segments (PROCESS_HEAP_REGION entries) and their large blocks (a busy block outside the segment of the walk)
    std::set<uintptr_t> heapBases;
    HANDLE heaps[256];
    const DWORD count = GetProcessHeaps(static_cast<DWORD>(sizeof(heaps) / sizeof(heaps[0])), heaps);
    const DWORD used = std::min<DWORD>(count, static_cast<DWORD>(sizeof(heaps) / sizeof(heaps[0])));
    for (DWORD i = 0; i < used; ++i)
    {
        if (!HeapLock(heaps[i]))
            continue;
        PROCESS_HEAP_ENTRY entry;
        entry.lpData = nullptr;
        uintptr_t rangeBegin = 0, rangeEnd = 0;
        while (HeapWalk(heaps[i], &entry))
        {
            const uintptr_t data = reinterpret_cast<uintptr_t>(entry.lpData);
            if ((entry.wFlags & PROCESS_HEAP_REGION) != 0 || data < rangeBegin || data >= rangeEnd)
            {
                MEMORY_BASIC_INFORMATION region;
                if (VirtualQuery(entry.lpData, &region, sizeof(region)) == sizeof(region))
                {
                    const uintptr_t base = reinterpret_cast<uintptr_t>(region.AllocationBase);
                    heapBases.insert(base);
                    rangeBegin = base;
                    rangeEnd = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
                }
            }
        }
        HeapUnlock(heaps[i]);
    }

    std::map<uintptr_t, PrivateAllocation> allocations;
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const uintptr_t last = reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
    MEMORY_BASIC_INFORMATION region;
    for (uintptr_t address = reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress); address < last;)
    {
        if (VirtualQuery(reinterpret_cast<const void *>(address), &region, sizeof(region)) != sizeof(region))
            break;
        const uintptr_t base = reinterpret_cast<uintptr_t>(region.AllocationBase);
        if (region.State != MEM_FREE && region.Type == MEM_PRIVATE && heapBases.find(base) == heapBases.end())
        {
            PrivateAllocation &a = allocations[base];
            a.base = base;
            a.reservedBytes += region.RegionSize;
            if (region.State == MEM_COMMIT)
            {
                const DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE;
                const bool canRead = (region.Protect & readable) != 0 && (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
                if (a.committedBytes == 0 && canRead)
                    std::memcpy(a.firstWords, region.BaseAddress, sizeof(a.firstWords));
                if (canRead && region.RegionSize >= 4096)
                {
                    a.lastCommittedPage = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize - 4096;
                    std::memcpy(a.lastPageBytes, reinterpret_cast<const void *>(a.lastCommittedPage), sizeof(a.lastPageBytes));
                }
                a.committedBytes += region.RegionSize;
                a.protect |= region.Protect;
            }
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
        if (next <= address)
            break;
        address = next;
    }
    std::vector<PrivateAllocation> out;
    out.reserve(allocations.size());
    for (std::map<uintptr_t, PrivateAllocation>::const_iterator it = allocations.begin(); it != allocations.end(); ++it)
        if (it->second.committedBytes > 0)
            out.push_back(it->second);
    return out;
}

std::string RuntimeProbe::describeMemoryBreakdown(const MemoryBreakdown &b)
{
    char line[768];
    std::snprintf(line, sizeof(line),
                  "privateCommitted=%.1f MB (%u regions) mapped=%.1f MB image=%.1f MB | crtHeap committed=%.1f MB allocated=%.1f MB | %u other heaps committed=%.1f MB "
                  "allocated=%.1f MB | nonHeapPrivate=%.1f MB",
                  megabytes(b.privateCommittedBytes), b.privateRegions, megabytes(b.mappedCommittedBytes), megabytes(b.imageCommittedBytes),
                  megabytes(b.crtHeapCommittedBytes), megabytes(b.crtHeapAllocatedBytes), b.heaps > 0 ? b.heaps - 1 : 0, megabytes(b.otherHeapsCommittedBytes),
                  megabytes(b.otherHeapsAllocatedBytes), megabytes(b.nonHeapPrivateBytes));
    std::string text(line);
    text += " | heaps:";
    for (size_t i = 0; i < b.largestHeaps.size(); ++i)
    {
        char item[96];
        std::snprintf(item, sizeof(item), " %08llx=%.1f/%.1f MB", static_cast<unsigned long long>(b.largestHeaps[i].handle), megabytes(b.largestHeaps[i].committedBytes),
                      megabytes(b.largestHeaps[i].allocatedBytes));
        text += item;
    }
    return text;
}
