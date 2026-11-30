// w22_01_memory_unit_test.cpp -- behaviour of the memory pieces, with the expected values worked out by hand from the original's arithmetic:
//   * the counting operator new / delete (swg_shared_memory_operator_new, linked into this executable): a request of n bytes counts the block allocate takes
//     for it -- n (0 counts as 1) plus the 16 byte header, rounded up to 16 -- and its free takes exactly that away again, also from several threads at once;
//   * MemoryManager setLimit / getLimit and report (the counters, the missing block listing as UNIMPLEMENTED);
//   * ClientMemoryLimit (WinMain: SWGCLIENT_MEMORY_SIZE_MB, the physical memory);
//   * GameMemoryLimit (Game's threshold with its 32 bit wrap-around, the preload report numbers at 53 and 24 bits of x87 precision);
//   * DebugHeapCheck: in a Debug build it finds a write after free and a buffer overrun (the detectors of the teardown soak); in Release it says it is not available.
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86)
#include "ClientMemoryLimit.h"
#include "DebugHeapCheck.h"
#include "GameMemoryLimit.h"
#include "MemoryManager.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <float.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int s_failures = 0;
    int s_checks = 0;
#define CHECK(cond, ...)                                                                                     \
    do                                                                                                       \
    {                                                                                                        \
        ++s_checks;                                                                                          \
        if (!(cond))                                                                                         \
        {                                                                                                    \
            ++s_failures;                                                                                    \
            std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond);                                    \
            std::printf(__VA_ARGS__);                                                                        \
            std::printf("\n");                                                                               \
        }                                                                                                    \
    } while (0)

    void *volatile s_sink;

    struct Snapshot
    {
        unsigned long bytes, totalBytes;
        int allocations, totalAllocations, frees;
    };
    Snapshot snapshot()
    {
        Snapshot s = { MemoryManager::getCurrentNumberOfBytesAllocated(), MemoryManager::getTotalNumberOfBytesAllocated(), MemoryManager::getCurrentNumberOfAllocations(),
                       MemoryManager::getTotalNumberOfAllocations(), MemoryManager::getTotalNumberOfFrees() };
        return s;
    }

    void testOperatorNew()
    {
        CHECK(MemoryManager::isCounting(), "the replacement operator new has not counted anything");
        // request -> block: 16 byte header + the request (0 -> 1), rounded up to 16
        const struct { size_t request; unsigned long block; } cases[] = {
            { 0, 32 }, { 1, 32 }, { 15, 32 }, { 16, 32 }, { 17, 48 }, { 31, 48 }, { 32, 48 }, { 33, 64 }, { 100, 128 }, { 128, 144 }, { 4096, 4112 }, { 4097, 4128 },
            { 1000000, 1000016 }, { 1000001, 1000032 },
        };
        for (const auto &c : cases)
        {
            CHECK(MemoryManager::getBlockSize(c.request) == c.block, "getBlockSize(%u) = %u, expected %lu", static_cast<unsigned>(c.request),
                  MemoryManager::getBlockSize(c.request), c.block);
            const Snapshot a = snapshot();
            char *const p = new char[c.request];
            s_sink = p;
            const Snapshot b = snapshot();
            delete[] p;
            const Snapshot d = snapshot();
            CHECK(b.bytes - a.bytes == c.block, "new char[%u] counted %lu bytes, expected %lu", static_cast<unsigned>(c.request), b.bytes - a.bytes, c.block);
            CHECK(b.allocations == a.allocations + 1 && b.totalAllocations == a.totalAllocations + 1 && b.totalBytes - a.totalBytes == c.block,
                  "new char[%u]: allocations %d -> %d, total %d -> %d", static_cast<unsigned>(c.request), a.allocations, b.allocations, a.totalAllocations, b.totalAllocations);
            CHECK(d.bytes == a.bytes && d.allocations == a.allocations && d.frees == b.frees + 1 && d.totalBytes == b.totalBytes,
                  "delete[] of %u bytes: bytes %lu -> %lu, frees %d -> %d", static_cast<unsigned>(c.request), b.bytes, d.bytes, b.frees, d.frees);
        }
        // scalar new / delete, nothrow, sized delete
        {
            const Snapshot a = snapshot();
            int *const i = new int(7);
            s_sink = i;
            double *const d = new (std::nothrow) double[3];
            s_sink = d;
            void *const raw = ::operator new(40);
            s_sink = raw;
            const Snapshot b = snapshot();
            CHECK(b.bytes - a.bytes == 32 + 48 + 64, "int + double[3] + 40 bytes counted %lu, expected 144", b.bytes - a.bytes);
            delete i;
            delete[] d;
            ::operator delete(raw, 40);
            const Snapshot c = snapshot();
            CHECK(c.bytes == a.bytes && c.allocations == a.allocations && c.frees == a.frees + 3, "after the frees: %lu bytes (was %lu), %d frees (was %d)", c.bytes, a.bytes,
                  c.frees, a.frees);
            const Snapshot e = snapshot();
            delete static_cast<int *>(nullptr);                    // NULL is not freed
            CHECK(snapshot().frees == e.frees, "deleting NULL counted a free");
        }
        // a container: every node / buffer is counted and everything goes away again
        {
            const Snapshot a = snapshot();
            {
                std::vector<std::string> strings;
                for (int i = 0; i < 1000; ++i)
                    strings.push_back(std::string(static_cast<size_t>(i % 70) + 20, 'x'));
                CHECK(snapshot().bytes > a.bytes + 1000 * 32, "the strings were not counted");
            }
            CHECK(snapshot().bytes == a.bytes && snapshot().allocations == a.allocations, "a vector of strings left %ld bytes in %d allocations",
                  static_cast<long>(snapshot().bytes - a.bytes), snapshot().allocations - a.allocations);
        }
        // several threads at once (the original counts under its allocator lock, this implementation with interlocked operations)
        {
            const Snapshot a = snapshot();
            {
            std::vector<std::thread> threads;
            for (int t = 0; t < 6; ++t)
                threads.emplace_back([t]() {
                    uint32_t x = 0x9e3779b9u * static_cast<uint32_t>(t + 1);
                    std::vector<char *> live;
                    for (int i = 0; i < 200000; ++i)
                    {
                        x ^= x << 13;
                        x ^= x >> 17;
                        x ^= x << 5;
                        if (live.size() < 64 || (x & 1))
                            live.push_back(new char[x % 300]);
                        else
                        {
                            delete[] live.back();
                            live.pop_back();
                        }
                    }
                    for (char *p : live)
                        delete[] p;
                });
            for (auto &t : threads)
                t.join();
            }                                                     // the thread vector's buffer goes too
            const Snapshot b = snapshot();
            CHECK(b.bytes == a.bytes && b.allocations == a.allocations, "after 1.2 million threaded allocations: %ld bytes, %d allocations left",
                  static_cast<long>(b.bytes - a.bytes), b.allocations - a.allocations);
            CHECK(b.totalAllocations - a.totalAllocations == b.frees - a.frees, "%d allocations, %d frees", b.totalAllocations - a.totalAllocations, b.frees - a.frees);
            CHECK(MemoryManager::getMaximumNumberOfBytesAllocated() >= b.bytes && MemoryManager::getMaximumNumberOfAllocations() >= b.allocations, "maxima below the current values");
        }
    }

    std::string s_reported;
    void captureReport(const char *text) { s_reported += text ? text : ""; }

    void testLimitAndReport()
    {
        MemoryManager::resetLimitForTesting();
        CHECK(MemoryManager::getLimit() == 2047 && !MemoryManager::isLimitSet() && !MemoryManager::isHardLimit(), "initial limit %d", MemoryManager::getLimit());
        MemoryManager::setLimit(750, false, false);
        CHECK(MemoryManager::getLimit() == 750 && MemoryManager::isLimitSet() && !MemoryManager::isHardLimit(), "setLimit(750, soft)");
        MemoryManager::setLimit(300, true, false);
        CHECK(MemoryManager::getLimit() == 300 && MemoryManager::isHardLimit(), "setLimit(300, hard)");
        MemoryManager::setLimit(500, false, true);            // preallocate: nothing to reserve in this implementation (logged once), the limit is set
        CHECK(MemoryManager::getLimit() == 500 && !MemoryManager::isHardLimit(), "setLimit(500, soft, preallocate)");
        MemoryManager::setReportFunction(&captureReport);
        MemoryManager::report();
        MemoryManager::setReportFunction(nullptr);
        CHECK(s_reported.find("bytes in") != std::string::npos && s_reported.find("limit 500 MB") != std::string::npos, "report: %s", s_reported.c_str());
        CHECK(s_reported.find("UNIMPLEMENTED") != std::string::npos, "the missing block listing is not reported as UNIMPLEMENTED");
        MemoryManager::resetLimitForTesting();
    }

    void testClientMemoryLimit()
    {
        int megabytes = -1;
        CHECK(ClientMemoryLimit::parseEnvironmentValue("750", 3, megabytes) && megabytes == 750, "\"750\" -> %d", megabytes);
        CHECK(ClientMemoryLimit::parseEnvironmentValue("007", 3, megabytes) && megabytes == 7, "\"007\" -> %d", megabytes);
        CHECK(ClientMemoryLimit::parseEnvironmentValue("0", 1, megabytes) && megabytes == 0, "\"0\" -> %d", megabytes);
        CHECK(ClientMemoryLimit::parseEnvironmentValue("4294967296", 10, megabytes) && megabytes == 0, "\"4294967296\" wraps to %d", megabytes);
        CHECK(ClientMemoryLimit::parseEnvironmentValue("4294967295", 10, megabytes) && megabytes == -1, "\"4294967295\" -> %d", megabytes);
        CHECK(!ClientMemoryLimit::parseEnvironmentValue("", 0, megabytes), "an empty variable is not a limit");
        CHECK(!ClientMemoryLimit::parseEnvironmentValue("12a", 3, megabytes), "\"12a\" is not a limit");
        CHECK(!ClientMemoryLimit::parseEnvironmentValue("-5", 2, megabytes), "\"-5\" is not a limit");
        CHECK(!ClientMemoryLimit::parseEnvironmentValue(" 5", 2, megabytes), "\" 5\" is not a limit");
        CHECK(!ClientMemoryLimit::parseEnvironmentValue("5", 0x20, megabytes), "a length of 0x20 (buffer too small) is not a limit");
        // 3/4 of the physical memory in MB, clamped to 250 .. 750
        const struct { uint32_t total; int limit; } physical[] = {
            { 0, 250 }, { 0x14d55557u, 250 },  /* (0x14d55557 >> 2) * 3 = 262143999 -> 249 -> 250 */ { 0x14d55558u, 250 }, { 512u << 20, 384 }, { 999u << 20, 749 },
            { 1000u << 20, 750 }, { 1049974103u, 750 }, { 1049974104u, 750 }, { 0x7fffffffu, 750 }, { 0xffffffffu, 750 }, { 400u << 20, 300 },
        };
        for (const auto &p : physical)
            CHECK(ClientMemoryLimit::selectFromPhysicalMemory(p.total) == p.limit, "dwTotalPhys 0x%08x -> %d, expected %d", p.total,
                  ClientMemoryLimit::selectFromPhysicalMemory(p.total), p.limit);
        // the real calls
        MemoryManager::resetLimitForTesting();
        SetEnvironmentVariableA("SWGCLIENT_MEMORY_SIZE_MB", "600");
        CHECK(ClientMemoryLimit::installFromEnvironment() && MemoryManager::getLimit() == 600 && MemoryManager::isLimitSet(), "SWGCLIENT_MEMORY_SIZE_MB=600 -> %d",
              MemoryManager::getLimit());
        SetEnvironmentVariableA("SWGCLIENT_MEMORY_SIZE_MB", "lots");
        MemoryManager::resetLimitForTesting();
        CHECK(!ClientMemoryLimit::installFromEnvironment() && MemoryManager::getLimit() == 2047 && !MemoryManager::isLimitSet(), "an invalid variable changed the limit");
        SetEnvironmentVariableA("SWGCLIENT_MEMORY_SIZE_MB", nullptr);
        ClientMemoryLimit::install();
        MEMORYSTATUS status = {};
        status.dwLength = sizeof(status);
        GlobalMemoryStatus(&status);
        CHECK(MemoryManager::getLimit() == ClientMemoryLimit::selectFromPhysicalMemory(static_cast<uint32_t>(status.dwTotalPhys)) && MemoryManager::getLimit() >= 250 &&
                  MemoryManager::getLimit() <= 750, "install() without the variable: %d", MemoryManager::getLimit());
        MemoryManager::resetLimitForTesting();
    }

    uint64_t bits(double v) { uint64_t u; std::memcpy(&u, &v, 8); return u; }

    void testGameMemoryLimit()
    {
        CHECK(GameMemoryLimit::getCollectionThreshold(750) == 675, "threshold(750) = %d", GameMemoryLimit::getCollectionThreshold(750));
        CHECK(GameMemoryLimit::getCollectionThreshold(10) == 9 && GameMemoryLimit::getCollectionThreshold(1) == 0 && GameMemoryLimit::getCollectionThreshold(-10) == -9,
              "small thresholds");
        // lea ecx, [eax + eax*8] wraps: (2^31 - 1) * 9 = 0x4_7FFF_FFF7 -> 0x7FFFFFF7 = 2147483639 -> 214748363; 0x20000000 * 9 -> 0x20000000; 0x1c71c71d * 9 -> 5
        CHECK(GameMemoryLimit::getCollectionThreshold(0x7fffffff) == 214748363, "threshold(INT_MAX) = %d", GameMemoryLimit::getCollectionThreshold(0x7fffffff));
        CHECK(GameMemoryLimit::getCollectionThreshold(0x20000000) == 53687091, "threshold(0x20000000) = %d", GameMemoryLimit::getCollectionThreshold(0x20000000));
        CHECK(GameMemoryLimit::getCollectionThreshold(0x1c71c71d) == 0, "threshold(0x1c71c71d) = %d", GameMemoryLimit::getCollectionThreshold(0x1c71c71d));
        CHECK(GameMemoryLimit::isCollectionDue(676 << 20, 750), "676 MB of 750 is due");
        CHECK(!GameMemoryLimit::isCollectionDue((675 << 20) + 1048575, 750), "675.99 MB of 750 is not due (whole megabytes, strictly above)");
        CHECK(GameMemoryLimit::toMegabytes(-1048577) == -1 && GameMemoryLimit::toMegabytes(-1) == 0, "the megabytes round toward zero");
        CHECK(!GameMemoryLimit::isCollectionDue(-1, 0), "-1 byte of 0 MB");
        CHECK(GameMemoryLimit::isCollectionDue(5 << 20, -10), "5 MB of -10 MB (threshold -9)");
        // the preload line: 2^-20 * the byte difference, 0.001f * the unsigned millisecond difference, rounded to the precision control
        unsigned int cw = 0;
        swgTestControlfp(&cw, _PC_53, _MCW_PC);
        CHECK(GameMemoryLimit::getPreloadMegabytes(0, 3 << 20) == 3.0 && GameMemoryLimit::getPreloadMegabytes(100, 100 + (5 << 19)) == 2.5, "whole / half megabytes");
        CHECK(GameMemoryLimit::getPreloadMegabytes(1048576, 0) == -1.0, "a smaller count after the preload is negative");
        CHECK(GameMemoryLimit::getPreloadMegabytes(0, 16777217) == 16777217.0 / 1048576.0, "PC_53 keeps 25 bits");
        const double seconds53 = 3590.0 * static_cast<double>(0.001f);
        CHECK(bits(GameMemoryLimit::getPreloadSeconds(1000, 4590)) == bits(seconds53), "3590 ms at PC_53: %.17g", GameMemoryLimit::getPreloadSeconds(1000, 4590));
        CHECK(GameMemoryLimit::getPreloadSeconds(10, 5) == 4294967291.0 * static_cast<double>(0.001f), "the millisecond difference is unsigned");
        swgTestControlfp(&cw, _PC_24, _MCW_PC);
        const double megabytes24 = GameMemoryLimit::getPreloadMegabytes(0, 16777217);
        const double seconds24 = GameMemoryLimit::getPreloadSeconds(1000, 4590);
        swgTestControlfp(&cw, _PC_53, _MCW_PC);
        CHECK(megabytes24 == 16.0, "PC_24 rounds 16777217 to 24 bits: %.17g", megabytes24);
        CHECK(bits(seconds24) == bits(static_cast<double>(static_cast<float>(seconds53))), "3590 ms at PC_24: %.17g", seconds24);
    }

    std::vector<std::string> s_heapLines;
    void captureHeapLine(const char *line) { s_heapLines.push_back(line); }
    bool anyLine(const char *text)
    {
        for (const std::string &line : s_heapLines)
            if (line.find(text) != std::string::npos)
                return true;
        return false;
    }

    void testDebugHeapCheck()
    {
        DebugHeapCheck::setOutput(&captureHeapLine);
#ifdef _DEBUG
        CHECK(DebugHeapCheck::install("0"), "install in a Debug build");
        CHECK(anyLine("[heapcheck] installed"), "no install line");
        // a clean teardown
        DebugHeapCheck::beginTeardown("clean");
        {
            std::vector<int> v(1000, 3);
            s_sink = v.data();
        }
        CHECK(DebugHeapCheck::endTeardown("clean"), "a clean teardown failed");
        CHECK(anyLine("clean: teardown ended, heap OK, 0 reports"), "no OK line for the clean teardown");
        const int reportsBefore = DebugHeapCheck::getReportCount();
        // a write after free inside a teardown (the freed block is kept and filled with 0xdd): the check at its end finds it
        DebugHeapCheck::beginTeardown("write after free");
        volatile unsigned char *const freed = static_cast<unsigned char *>(std::malloc(64));
        std::free(const_cast<unsigned char *>(freed));
        const unsigned char fill = freed[10];
        freed[10] = 0x42;
        CHECK(!DebugHeapCheck::endTeardown("write after free"), "the write after free was not found");
        freed[10] = fill;                                       // the fill pattern back: the heap is consistent again
        CHECK(fill == 0xdd, "the freed block is not filled with 0xdd (%02x)", fill);
        CHECK(anyLine("write after free: teardown ended, heap DAMAGED"), "no DAMAGED line");
        // a buffer overrun into the no man's land after a block
        volatile unsigned char *const block = static_cast<unsigned char *>(std::malloc(32));
        const unsigned char guard = block[32];
        block[32] = 0;
        CHECK(!DebugHeapCheck::checkNow("overrun"), "the overrun was not found");
        block[32] = guard;
        std::free(const_cast<unsigned char *>(block));
        CHECK(DebugHeapCheck::checkNow("repaired"), "the heap is still damaged after the repair");
        CHECK(DebugHeapCheck::getReportCount() > reportsBefore, "the CRT reports did not reach the hook");
        CHECK(DebugHeapCheck::getFailedCheckCount() == 2, "%d failed checks, expected 2", DebugHeapCheck::getFailedCheckCount());
        DebugHeapCheck::finish();
        CHECK(anyLine("[heapcheck] summary:"), "no summary line");
#else
        CHECK(!DebugHeapCheck::install("4096"), "a Release build has no debug heap");
        CHECK(anyLine("not available"), "the Release build did not say so");
        DebugHeapCheck::beginTeardown("release");
        CHECK(DebugHeapCheck::endTeardown("release"), "the teardown hooks are no-ops when not installed");
#endif
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testOperatorNew();
    testLimitAndReport();
    testClientMemoryLimit();
    testGameMemoryLimit();
    testDebugHeapCheck();
    std::printf("%d checks, %d failures\n%s\n", s_checks, s_failures, s_failures ? "FAILED" : "PASSED");
    return s_failures ? 1 : 0;
}
