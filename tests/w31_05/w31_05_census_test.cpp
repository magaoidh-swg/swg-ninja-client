// w31_05_census_test.cpp -- the measurement tools against the operating system's own answers and a UI tree built by hand.
//
//   * RuntimeProbe::readMemoryBreakdown (src/shared/runtimeProbe/RuntimeMemoryCensus.cpp): 64 MB committed with VirtualAlloc raise the private bytes outside the heaps
//     by those 64 MB (and not the CRT heap); 48 MB of 1 KB malloc blocks raise the CRT heap's allocated bytes by at least 48 MB (and not the bytes outside the heaps);
//     everything returns when it is freed;
//   * RuntimeProbe::readNonHeapAllocations: the VirtualAlloc block is listed with its base, its committed bytes and its reservation; the allocation bases of the malloc
//     blocks are not (the heap walk marks them);
//   * UIBaseObject::GetLiveObjectCensus with SWG_UI_CENSUS=1 (src/client/ui/UIBaseObject.cpp): the objects of a root page's tree, the objects of a detached subtree,
//     the groups named after the pages below the root, and nothing left in the registry once every object is destroyed.
#include "RuntimeProbe.h"
#include "UIBaseObject.h"
#include "UIPage.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const char *what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what);
        }
    }

    double megabytes(uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); }

    const RuntimeProbe::PrivateAllocation *findAllocation(const std::vector<RuntimeProbe::PrivateAllocation> &list, uintptr_t base)
    {
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].base == base)
                return &list[i];
        return nullptr;
    }

    uintptr_t allocationBaseOf(const void *p)
    {
        MEMORY_BASIC_INFORMATION region;
        return VirtualQuery(p, &region, sizeof(region)) == sizeof(region) ? reinterpret_cast<uintptr_t>(region.AllocationBase) : 0;
    }

    void testMemoryBreakdown()
    {
        const uint64_t kBlock = 64ull << 20;
        const RuntimeProbe::MemoryBreakdown before = RuntimeProbe::readMemoryBreakdown();
        check(before.privateCommittedBytes > 0 && before.heaps >= 1 && before.crtHeapCommittedBytes > 0, "the breakdown reads the address space and the CRT heap");
        check(before.privateCommittedBytes >= before.crtHeapCommittedBytes, "the private bytes include the CRT heap's committed bytes");

        // 64 MB of VirtualAlloc, every page touched
        unsigned char *const block = static_cast<unsigned char *>(VirtualAlloc(nullptr, static_cast<SIZE_T>(kBlock), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        check(block != nullptr, "VirtualAlloc of 64 MB");
        if (!block)
            return;
        for (uint64_t i = 0; i < kBlock; i += 4096)
            block[i] = static_cast<unsigned char>(i >> 12);
        const RuntimeProbe::MemoryBreakdown withBlock = RuntimeProbe::readMemoryBreakdown();
        const double nonHeapGrowth = megabytes(withBlock.nonHeapPrivateBytes) - megabytes(before.nonHeapPrivateBytes);
        const double crtGrowth = megabytes(withBlock.crtHeapCommittedBytes) - megabytes(before.crtHeapCommittedBytes);
        std::printf("VirtualAlloc 64 MB: outside the heaps %+.1f MB, CRT heap committed %+.1f MB\n", nonHeapGrowth, crtGrowth);
        check(nonHeapGrowth > 63.5 && nonHeapGrowth < 66.0, "64 MB of VirtualAlloc are 64 MB more outside the heaps");
        check(crtGrowth > -2.0 && crtGrowth < 2.0, "64 MB of VirtualAlloc leave the CRT heap's committed bytes alone");

        const std::vector<RuntimeProbe::PrivateAllocation> allocations = RuntimeProbe::readNonHeapAllocations();
        const RuntimeProbe::PrivateAllocation *const found = findAllocation(allocations, reinterpret_cast<uintptr_t>(block));
        check(found != nullptr, "readNonHeapAllocations lists the VirtualAlloc block");
        if (found)
        {
            check(found->committedBytes == kBlock && found->reservedBytes == kBlock, "its committed bytes and its reservation are 64 MB");
            check((found->protect & PAGE_READWRITE) != 0, "its protection is PAGE_READWRITE");
            check(found->firstWords[0] == 0x03020100u || found->firstWords[0] == 0u, "its first bytes are read");
            check(found->lastCommittedPage == reinterpret_cast<uintptr_t>(block) + kBlock - 4096, "its last committed page");
            check(found->lastPageBytes[0] == static_cast<unsigned char>((kBlock - 4096) >> 12), "the bytes of its last committed page");
        }

        // 48 MB of 1 KB malloc blocks
        std::vector<void *> blocks;
        for (int i = 0; i < 48 * 1024; ++i)
        {
            void *const p = std::malloc(1024);
            if (p)
                static_cast<unsigned char *>(p)[0] = 1;
            blocks.push_back(p);
        }
        const RuntimeProbe::MemoryBreakdown withMalloc = RuntimeProbe::readMemoryBreakdown();
        const double allocatedGrowth = megabytes(withMalloc.crtHeapAllocatedBytes) - megabytes(withBlock.crtHeapAllocatedBytes);
        const double nonHeapAfterMalloc = megabytes(withMalloc.nonHeapPrivateBytes) - megabytes(withBlock.nonHeapPrivateBytes);
        std::printf("malloc 48 MB in 1 KB blocks: CRT heap allocated %+.1f MB, outside the heaps %+.1f MB\n", allocatedGrowth, nonHeapAfterMalloc);
        check(allocatedGrowth >= 48.0 && allocatedGrowth < 56.0, "48 MB of malloc are at least 48 MB more allocated in the CRT heap");
        check(nonHeapAfterMalloc > -2.0 && nonHeapAfterMalloc < 2.0, "48 MB of malloc are not counted outside the heaps");
        const std::vector<RuntimeProbe::PrivateAllocation> afterMalloc = RuntimeProbe::readNonHeapAllocations();
        int listed = 0;
        for (size_t i = 0; i < blocks.size(); i += 1024)
            if (blocks[i] && findAllocation(afterMalloc, allocationBaseOf(blocks[i])))
                ++listed;
        check(listed == 0, "no allocation base of a malloc block is listed outside the heaps");
        for (size_t i = 0; i < blocks.size(); ++i)
            std::free(blocks[i]);

        VirtualFree(block, 0, MEM_RELEASE);
        const RuntimeProbe::MemoryBreakdown after = RuntimeProbe::readMemoryBreakdown();
        const double nonHeapBack = megabytes(after.nonHeapPrivateBytes) - megabytes(before.nonHeapPrivateBytes);
        std::printf("after the frees: outside the heaps %+.1f MB of the start\n", nonHeapBack);
        check(nonHeapBack < 2.0, "the 64 MB are gone again once released");
        check(!findAllocation(RuntimeProbe::readNonHeapAllocations(), reinterpret_cast<uintptr_t>(block)), "the released block is no longer listed");
        check(!RuntimeProbe::describeMemoryBreakdown(after).empty(), "the breakdown is described");
    }

    void testUiCensus()
    {
        check(UIBaseObject::IsLiveObjectRegistryEnabled(), "SWG_UI_CENSUS=1 enables the registry");
        const long liveBefore = UIBaseObject::GetLiveObjectCount();

        // root -> a, b, c; a -> a1, a2; a detached page d -> d1
        UIPage *const root = new UIPage;
        root->SetName("root");
        root->Attach(nullptr);
        UIPage *const a = new UIPage;
        a->SetName("a");
        UIPage *const b = new UIPage;
        b->SetName("b");
        UIPage *const c = new UIPage;
        c->SetName("c");
        root->AddChild(a);
        root->AddChild(b);
        root->AddChild(c);
        UIPage *const a1 = new UIPage;
        a1->SetName("a1");
        UIPage *const a2 = new UIPage;
        a2->SetName("a2");
        a->AddChild(a1);
        a->AddChild(a2);
        UIPage *const d = new UIPage;
        d->SetName("d");
        d->Attach(nullptr);
        UIPage *const d1 = new UIPage;
        d1->SetName("d1");
        d->AddChild(d1);

        UIBaseObject::LiveObjectCensus census;
        UIBaseObject::GetLiveObjectCensus(root, census, 100);
        std::printf("UI census: %ld registered, %ld in the tree, %ld detached in %ld subtrees, %u groups\n", census.registered, census.inTree, census.detached,
                    census.detachedTops, static_cast<unsigned>(census.groups.size()));
        check(UIBaseObject::GetLiveObjectCount() - liveBefore == 8, "eight pages alive");
        check(census.registered == UIBaseObject::GetLiveObjectCount(), "the registry holds every live object");
        check(census.inTree == 6, "six objects in the root's tree (the root, a, b, c, a1, a2)");
        check(census.detached == 2 && census.detachedTops == 1, "two detached objects in one subtree (d, d1)");
        long groupA = 0, groupA1 = 0, detachedGroup = 0;
        for (size_t i = 0; i < census.groups.size(); ++i)
        {
            if (census.groups[i].first == "/a")
                groupA = census.groups[i].second;
            else if (census.groups[i].first == "/a/a1")
                groupA1 = census.groups[i].second;
            else if (census.groups[i].first.find("detached ") == 0 && census.groups[i].first.find("'d'") != std::string::npos)
                detachedGroup += census.groups[i].second;
        }
        check(groupA == 1 && groupA1 == 1, "the groups are named after the pages below the root");
        check(detachedGroup == 2, "the detached subtree is one group family named after its top page");

        root->Detach(nullptr);                 // the root and its tree
        d->Detach(nullptr);
        UIBaseObject::GetLiveObjectCensus(root, census, 100);
        check(UIBaseObject::GetLiveObjectCount() == liveBefore, "every page destroyed");
        check(census.registered == liveBefore, "the registry is empty again");
    }
}

int main()
{
    testMemoryBreakdown();
    testUiCensus();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    if (s_failures)
        return 1;
    std::printf("PASS\n");
    return 0;
}
