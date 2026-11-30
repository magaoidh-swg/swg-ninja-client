// w26_07_runtime_probe_test.cpp -- the "[perf]" run time probe (RuntimeProbe): the sampling interval, the frame time statistics, the counters, the
// process statistics against independent Windows queries, the log line.  The expected values are the inputs fed in and the operating system's own answers.
#include "Log.h"
#include "RuntimeProbe.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    int s_checks = 0;
    int s_failures = 0;

    void check(bool condition, const char *what, int line)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL line %d: %s\n", line, what);
        }
    }
#define CHECK(c) check((c), #c, __LINE__)

    double s_now = 1000.0;
    double fakeClock() { return s_now; }

    bool isNear(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

    void testSampling()
    {
        std::printf("-- the interval, the frame time statistics, the counters\n");
        RuntimeProbe::setClockForTesting(&fakeClock);
        RuntimeProbe::clearCounters();
        int64_t widgets = 10;
        RuntimeProbe::addCounter("widgets", [&widgets]() -> int64_t { return widgets; });
        RuntimeProbe::addCounter("throws", []() -> int64_t { throw 1; });
        s_now = 1000.0;
        RuntimeProbe::install(10.0);
        CHECK(RuntimeProbe::isInstalled());
        CHECK(RuntimeProbe::getInterval() == 10.0);
        CHECK(RuntimeProbe::getSamples().empty());

        // 9.9 s of frames: no sample yet
        for (int i = 0; i < 99; ++i)
        {
            s_now += 0.1;
            RuntimeProbe::endFrame(0.1f);
        }
        CHECK(RuntimeProbe::getSamples().empty());
        // the frame that reaches 10 s samples: 100 frames, mean 0.1 s except one long frame of 0.5 s
        widgets = 25;
        s_now += 0.5;
        RuntimeProbe::endFrame(0.5f);
        CHECK(RuntimeProbe::getSamples().size() == 1);
        if (RuntimeProbe::getSamples().size() == 1)
        {
            const RuntimeProbe::Sample &s = RuntimeProbe::getSamples()[0];
            CHECK(s.framesInInterval == 100);
            CHECK(s.frames == 100);
            CHECK(isNear(s.frameMsAverage, (99 * 100.0 + 500.0) / 100.0, 0.01));
            CHECK(isNear(s.frameMsMaximum, 500.0, 0.01));
            CHECK(isNear(s.seconds, 10.4, 1e-6));
            CHECK(s.counters.size() == 2);
            if (s.counters.size() == 2)
            {
                CHECK(s.counters[0].first == "widgets" && s.counters[0].second == 25);
                CHECK(s.counters[1].first == "throws" && s.counters[1].second == -1);   // a throwing counter reads -1, the probe goes on
            }
            const std::string line = RuntimeProbe::format(s);
            CHECK(line.find("[perf] t=10.4 s frames=100 ") == 0);
            CHECK(line.find("frameMs=104.00 max=500.0") != std::string::npos);
            CHECK(line.find(" widgets=25") != std::string::npos);
            CHECK(line.find(" throws=-1") != std::string::npos);
        }
        // the next interval starts empty: 5 frames of 20 ms in 9 s do not sample, the frame after 10 s does (10.25 s: clear of the rounding of the sums)
        for (int i = 0; i < 5; ++i)
        {
            s_now += 1.8;
            RuntimeProbe::endFrame(0.02f);
        }
        CHECK(RuntimeProbe::getSamples().size() == 1);
        s_now += 1.25;
        RuntimeProbe::endFrame(0.02f);
        CHECK(RuntimeProbe::getSamples().size() == 2);
        if (RuntimeProbe::getSamples().size() == 2)
        {
            const RuntimeProbe::Sample &s = RuntimeProbe::getSamples()[1];
            CHECK(s.framesInInterval == 6 && s.frames == 106);
            CHECK(isNear(s.frameMsAverage, 20.0, 0.01) && isNear(s.frameMsMaximum, 20.0, 0.01));
        }
        // a counter of the same name is replaced, removeCounter takes it out
        RuntimeProbe::addCounter("widgets", []() -> int64_t { return 7; });
        RuntimeProbe::removeCounter("throws");
        const RuntimeProbe::Sample now = RuntimeProbe::sampleNow(false);
        CHECK(now.counters.size() == 1 && now.counters[0].second == 7);
        CHECK(now.framesInInterval == 0);
        // install(0) switches it off: endFrame does nothing
        RuntimeProbe::install(0.0);
        CHECK(!RuntimeProbe::isInstalled());
        s_now += 100.0;
        RuntimeProbe::endFrame(0.1f);
        CHECK(RuntimeProbe::getSamples().empty());
        RuntimeProbe::clearCounters();
        RuntimeProbe::setClockForTesting(nullptr);
    }

    void testProcessStatistics()
    {
        std::printf("-- the process statistics against the operating system's own answers\n");
        // a known amount of private memory: 64 MB committed and touched between two readings
        const RuntimeProbe::ProcessStatistics before = RuntimeProbe::readProcessStatistics();
        const size_t size = 64u * 1024u * 1024u;
        unsigned char *const block = static_cast<unsigned char *>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        CHECK(block != nullptr);
        if (block)
            for (size_t i = 0; i < size; i += 4096)
                block[i] = 1;
        // a known number of handles and a thread more
        std::vector<HANDLE> events;
        for (int i = 0; i < 40; ++i)
            events.push_back(CreateEventA(nullptr, TRUE, FALSE, nullptr));
        HANDLE stop = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        HANDLE thread = CreateThread(nullptr, 0, [](LPVOID parameter) -> DWORD { WaitForSingleObject(static_cast<HANDLE>(parameter), INFINITE); return 0; }, stop, 0, nullptr);
        const RuntimeProbe::ProcessStatistics after = RuntimeProbe::readProcessStatistics();

        CHECK(after.privateBytes >= before.privateBytes + size - 4u * 1024u * 1024u);
        CHECK(after.workingSetBytes >= before.workingSetBytes + size / 2);
        CHECK(after.addressSpaceUsedBytes >= before.addressSpaceUsedBytes + size - 4u * 1024u * 1024u);
        CHECK(after.handles >= before.handles + 40 + 2);
        CHECK(after.threads == before.threads + 1);
        CHECK(after.threads >= 2);

        DWORD handles = 0;
        GetProcessHandleCount(GetCurrentProcess(), &handles);
        CHECK(after.handles <= handles + 4 && after.handles + 4 >= handles);
        MEMORYSTATUSEX status;
        status.dwLength = sizeof(status);
        GlobalMemoryStatusEx(&status);
        CHECK(after.addressSpaceTotalBytes == status.ullTotalVirtual);
        CHECK(after.largestFreeBlockBytes > 0 && after.largestFreeBlockBytes <= after.addressSpaceTotalBytes);
        CHECK(after.cpuSeconds >= 0.0);
#if defined(_M_IX86)
        // a 32 bit test executable is not linked /LARGEADDRESSAWARE: 2 GB of address space and the flag clear; SwgClient sets it (3 / 4 GB)
        CHECK(!after.largeAddressAware);
        CHECK(after.addressSpaceTotalBytes <= 0x80000000ull);
#endif

        SetEvent(stop);
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        CloseHandle(stop);
        for (size_t i = 0; i < events.size(); ++i)
            CloseHandle(events[i]);
        VirtualFree(block, 0, MEM_RELEASE);
        const RuntimeProbe::ProcessStatistics released = RuntimeProbe::readProcessStatistics();
        CHECK(released.handles + 40 <= after.handles);
        CHECK(released.threads + 1 == after.threads);
        CHECK(released.privateBytes + size / 2 <= after.privateBytes);
    }

    void testLogLine()
    {
        std::printf("-- the [perf] line in the log\n");
        char path[MAX_PATH];
        GetTempPathA(MAX_PATH, path);
        const std::string logPath = std::string(path) + "w26_07_runtime_probe_" + std::to_string(GetCurrentProcessId()) + ".log";
        CHECK(Log::install(logPath));
        RuntimeProbe::setClockForTesting(&fakeClock);
        RuntimeProbe::clearCounters();
        RuntimeProbe::addCounter("objects", []() -> int64_t { return 4242; });
        RuntimeProbe::install(5.0);
        s_now += 6.0;
        RuntimeProbe::endFrame(0.016f);
        RuntimeProbe::checkpoint("unit");                           // a checkpoint line, not a sample
        Log::remove();
        FILE *f = std::fopen(logPath.c_str(), "rb");
        std::string text;
        if (f)
        {
            char buffer[4096];
            size_t n;
            while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0)
                text.append(buffer, n);
            std::fclose(f);
        }
        CHECK(text.find("[perf] probe installed: a sample every 5 s") != std::string::npos);
        CHECK(text.find("[perf] t=6.0 s frames=1 ") != std::string::npos);
        CHECK(text.find(" objects=4242") != std::string::npos);
        CHECK(text.find("private=") != std::string::npos && text.find("handles=") != std::string::npos && text.find("threads=") != std::string::npos);
        CHECK(text.find("[perf] checkpoint unit: t=6.0 s frames=1 ") != std::string::npos);
        const std::vector<RuntimeProbe::Sample> &samples = RuntimeProbe::getSamples();
        CHECK(samples.size() == 1 && samples[0].logBytes > 0);
        DeleteFileA(logPath.c_str());
        RuntimeProbe::install(0.0);
        // without the probe a checkpoint writes nothing
        CHECK(Log::install(logPath));
        RuntimeProbe::checkpoint("off");
        Log::remove();
        {
            WIN32_FILE_ATTRIBUTE_DATA data;
            CHECK(GetFileAttributesExA(logPath.c_str(), GetFileExInfoStandard, &data) && data.nFileSizeLow == 0 && data.nFileSizeHigh == 0);
        }
        DeleteFileA(logPath.c_str());
        RuntimeProbe::clearCounters();
        RuntimeProbe::setClockForTesting(nullptr);
    }
}

// the function the profiler test keeps busy (external linkage: its name is in the PDB's public symbols; not inlined)
extern "C" __declspec(noinline) double w26_07_profiledBusyLoop(DWORD milliseconds)
{
    const DWORD start = GetTickCount();
    volatile double sum = 0.0;
    while (GetTickCount() - start < milliseconds)
        for (int i = 1; i < 20000; ++i)
            sum = sum + 1.0 / i;
    return sum;
}

namespace
{
    void testProfiler()
    {
        std::printf("-- the sampling profiler: a region spent in one function\n");
        // off: begin / end do nothing
        RuntimeProbe::setProfiling(false, 0.0);
        RuntimeProbe::beginProfile("off");
        CHECK(!RuntimeProbe::isProfileOpen());
        RuntimeProbe::endProfile();

        RuntimeProbe::setProfiling(true, 0.0);
        CHECK(RuntimeProbe::isProfiling() && RuntimeProbe::getProfileSliceSeconds() == 0.0);
        RuntimeProbe::beginProfile("busy");
        CHECK(RuntimeProbe::isProfileOpen());
        RuntimeProbe::beginProfile("nested");                    // nested regions: only the outermost samples and reports
        const double result = w26_07_profiledBusyLoop(400);
        RuntimeProbe::endProfile();
        CHECK(RuntimeProbe::isProfileOpen());
        RuntimeProbe::endProfile();
        CHECK(!RuntimeProbe::isProfileOpen());
        CHECK(result > 0.0);
        const int samples = RuntimeProbe::getLastProfileSamples();
        std::printf("   %d samples\n", samples);
        CHECK(samples >= 40);                                     // about one per millisecond requested; a loaded machine gives fewer
        const std::vector<RuntimeProbe::ProfileEntry> report = RuntimeProbe::getLastProfile(50);
        int busy = 0;
        for (size_t i = 0; i < report.size(); ++i)
            if (report[i].function.find("w26_07_profiledBusyLoop") != std::string::npos)
                busy = report[i].inclusive;
        std::printf("   w26_07_profiledBusyLoop in %d samples\n", busy);
        CHECK(samples > 0 && busy * 10 >= samples * 7);           // the thread was in the loop for the whole region
        RuntimeProbe::setProfiling(false, 0.0);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testSampling();
    testProcessStatistics();
    testLogLine();
    testProfiler();
    std::printf("%d checks, %d failures\n", s_checks, s_failures);
    return s_failures ? 1 : 0;
}
