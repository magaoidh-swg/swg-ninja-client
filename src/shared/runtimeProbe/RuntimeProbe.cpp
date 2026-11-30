// RuntimeProbe.cpp -- see RuntimeProbe.h (reconstruction diagnostics, no original counterpart).
#include "RuntimeProbe.h"

#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef PSAPI_VERSION
#define PSAPI_VERSION 2                     // K32GetProcessMemoryInfo from kernel32: no psapi.lib
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

namespace
{
    struct Counter
    {
        std::string name;
        RuntimeProbe::CounterFunction function;
    };

    struct State
    {
        bool installed = false;
        double interval = 0.0;
        double start = 0.0;
        double lastSample = 0.0;
        uint64_t frames = 0;
        uint32_t framesInInterval = 0;
        double frameSecondsSum = 0.0;
        double frameSecondsMaximum = 0.0;
        bool sampling = false;
        double sliceEnd = 0.0;                   // the end of the open main loop profile slice (0: none)
        std::vector<Counter> counters;
        std::vector<RuntimeProbe::Sample> samples;
        bool asynchronous = false;               // smoothPlay: the interval samples read the process statistics on the probe's thread
    };

    State &state()
    {
        static State s;
        return s;
    }

    double steadySeconds()
    {
        using namespace std::chrono;
        return duration_cast<duration<double> >(steady_clock::now().time_since_epoch()).count();
    }

    double (*s_clock)() = &steadySeconds;
}

double RuntimeProbe::wallClockMilliseconds()
{
    using namespace std::chrono;
    return duration_cast<duration<double, std::milli> >(steady_clock::now().time_since_epoch()).count();
}

namespace
{

    const size_t kMaximumSamples = 4096;

    uint64_t fileSize(const std::string &path)
    {
        if (path.empty())
            return 0;
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data))
            return 0;
        return (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    }

    uint32_t countThreads()
    {
        const DWORD pid = GetCurrentProcessId();
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return 0;
        THREADENTRY32 entry;
        entry.dwSize = sizeof(entry);
        uint32_t count = 0;
        if (Thread32First(snapshot, &entry))
        {
            do
            {
                if (entry.th32OwnerProcessID == pid)
                    ++count;
                entry.dwSize = sizeof(entry);
            } while (Thread32Next(snapshot, &entry));
        }
        CloseHandle(snapshot);
        return count;
    }

    // the largest free region of the user address space (a walk over the regions: a few thousand VirtualQuery calls, once per sample)
    uint64_t largestFreeBlock()
    {
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        const uintptr_t first = reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress);
        const uintptr_t last = reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
        uint64_t largest = 0;
        uintptr_t address = first;
        while (address < last)
        {
            MEMORY_BASIC_INFORMATION region;
            if (VirtualQuery(reinterpret_cast<const void *>(address), &region, sizeof(region)) != sizeof(region))
                break;
            if (region.State == MEM_FREE)
                largest = std::max<uint64_t>(largest, region.RegionSize);
            const uintptr_t next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
            if (next <= address)
                break;
            address = next;
        }
        return largest;
    }

    bool imageIsLargeAddressAware()
    {
        const unsigned char *const base = reinterpret_cast<const unsigned char *>(GetModuleHandleA(nullptr));
        if (!base)
            return false;
        const IMAGE_DOS_HEADER *const dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
            return false;
        const IMAGE_NT_HEADERS *const nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
            return false;
        return (nt->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
    }

    double megabytes(uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); }
}

// ---- [ClientImprovements] smoothPlay: the interval samples' process statistics on a thread of their own --------------------------------------------------------
// readProcessStatistics takes 70 .. 100 ms (the thread snapshot of the whole system ~65 ms, the walk over the address space ~11 ms; tests/w33_04), so a
// synchronous "[perf]" sample (one a minute in the live client) makes one frame that long.  With asynchronous samples the main thread takes the frame statistics and the counters (the game's own state, read where
// it lives) and hands the sample to this thread, which reads the process statistics, writes the "[perf]" line and gives the sample back (getSamples / the next
// endFrame).  sampleNow and checkpoint stay synchronous (tests, the scene change steps).
namespace
{
    struct AsynchronousSampler
    {
        std::mutex mutex;
        std::condition_variable wake;
        std::deque<RuntimeProbe::Sample> pending;
        std::vector<RuntimeProbe::Sample> done;
        std::atomic<bool> haveDone{ false };
        std::atomic<int> busy{ 0 };
        bool started = false;
    };

    std::atomic<bool> s_asynchronousSamplerUsed{ false };   // a sample was handed to the probe's thread (the v1.0 path never touches the sampler)

    // never destroyed: the thread waits on it until the process ends
    AsynchronousSampler &asynchronousSampler()
    {
        static AsynchronousSampler *const sampler = new AsynchronousSampler;
        return *sampler;
    }


    void asynchronousSamplerLoop()
    {
        AsynchronousSampler &a = asynchronousSampler();
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        for (;;)
        {
            RuntimeProbe::Sample sample;
            {
                std::unique_lock<std::mutex> lock(a.mutex);
                a.wake.wait(lock, [&a]() { return !a.pending.empty(); });
                sample = a.pending.front();
                a.pending.pop_front();
            }
            sample.process = RuntimeProbe::readProcessStatistics();
            sample.logBytes = fileSize(Log::path());
            Log::write("%s", RuntimeProbe::format(sample).c_str());
            {
                std::lock_guard<std::mutex> lock(a.mutex);
                a.done.push_back(sample);
                a.haveDone = true;
            }
            --a.busy;
        }
    }

    void postAsynchronousSample(const RuntimeProbe::Sample &sample)
    {
        AsynchronousSampler &a = asynchronousSampler();
        std::lock_guard<std::mutex> lock(a.mutex);
        if (!a.started)
        {
            std::thread(&asynchronousSamplerLoop).detach();
            a.started = true;
        }
        s_asynchronousSamplerUsed = true;
        ++a.busy;
        a.pending.push_back(sample);
        a.wake.notify_one();
    }
}

void RuntimeProbe::setAsynchronousSamples(bool asynchronous) { state().asynchronous = asynchronous; }
bool RuntimeProbe::getAsynchronousSamples() { return state().asynchronous; }

bool RuntimeProbe::waitForAsynchronousSamples(double timeoutSeconds)
{
    const double until = wallClockMilliseconds() + 1000.0 * timeoutSeconds;
    while (s_asynchronousSamplerUsed.load() && asynchronousSampler().busy.load() > 0)
    {
        if (wallClockMilliseconds() > until)
            return false;
        Sleep(1);
    }
    return true;
}

void RuntimeProbe::install(double intervalSeconds)
{
    State &s = state();
    s.installed = intervalSeconds > 0.0;
    s.interval = intervalSeconds;
    s.start = s_clock();
    s.lastSample = s.start;
    s.frames = 0;
    s.framesInInterval = 0;
    s.frameSecondsSum = 0.0;
    s.frameSecondsMaximum = 0.0;
    s.samples.clear();
    if (s.installed)
    {
        const ProcessStatistics p = readProcessStatistics();
        Log::write("[perf] probe installed: a sample every %.0f s; large address aware %s, address space %.0f MB", intervalSeconds, p.largeAddressAware ? "yes" : "no",
                   megabytes(p.addressSpaceTotalBytes));
    }
}

void RuntimeProbe::remove()
{
    State &s = state();
    s.installed = false;
    s.counters.clear();
}

bool RuntimeProbe::isInstalled() { return state().installed; }
double RuntimeProbe::getInterval() { return state().interval; }

void RuntimeProbe::addCounter(const std::string &name, const CounterFunction &function)
{
    State &s = state();
    for (size_t i = 0; i < s.counters.size(); ++i)
        if (s.counters[i].name == name)
        {
            s.counters[i].function = function;
            return;
        }
    Counter counter;
    counter.name = name;
    counter.function = function;
    s.counters.push_back(counter);
}

void RuntimeProbe::removeCounter(const std::string &name)
{
    State &s = state();
    s.counters.erase(std::remove_if(s.counters.begin(), s.counters.end(), [&name](const Counter &c) { return c.name == name; }), s.counters.end());
}

void RuntimeProbe::clearCounters() { state().counters.clear(); }

void RuntimeProbe::endFrame(float frameSeconds)
{
    State &s = state();
    if (!s.installed || s.sampling)
        return;
    ++s.frames;
    ++s.framesInInterval;
    s.frameSecondsSum += frameSeconds;
    if (frameSeconds > s.frameSecondsMaximum)
        s.frameSecondsMaximum = frameSeconds;
    const double now = s_clock();
    if (s.sliceEnd > 0.0 && now >= s.sliceEnd)
    {
        s.sliceEnd = 0.0;
        if (isProfileOpen())
            endProfile();
    }
    // the samples the probe's thread finished (asynchronous samples only)
    if (s.asynchronous && asynchronousSampler().haveDone.load())
        (void)getSamples();
    if (now - s.lastSample >= s.interval)
    {
        Sample sample;
        if (!s.asynchronous)
            sample = sampleNow(true);
        else
        {
            // smoothPlay: the frame statistics and the counters here, the process statistics and the line on the probe's thread (see above)
            sample.seconds = now - s.start;
            sample.frames = s.frames;
            sample.framesInInterval = s.framesInInterval;
            sample.frameMsAverage = s.framesInInterval ? 1000.0 * s.frameSecondsSum / s.framesInInterval : 0.0;
            sample.frameMsMaximum = 1000.0 * s.frameSecondsMaximum;
            for (size_t i = 0; i < s.counters.size(); ++i)
            {
                int64_t value = -1;
                if (s.counters[i].function)
                {
                    try
                    {
                        value = s.counters[i].function();
                    }
                    catch (...)
                    {
                        value = -1;
                    }
                }
                sample.counters.push_back(std::make_pair(s.counters[i].name, value));
            }
            s.lastSample = now;
            s.framesInInterval = 0;
            s.frameSecondsSum = 0.0;
            s.frameSecondsMaximum = 0.0;
            postAsynchronousSample(sample);
        }
        // SWG_PERF_PROFILE: the frames after every sample are profiled for a few seconds
        if (isProfiling() && getProfileSliceSeconds() > 0.0 && !isProfileOpen())
        {
            char label[96];
            std::snprintf(label, sizeof(label), "main loop at t=%.0f s", sample.seconds);
            beginProfileSlice(label);
            if (isProfileOpen())
                s.sliceEnd = now + getProfileSliceSeconds();
        }
    }
}

void RuntimeProbe::checkpoint(const char *label)
{
    State &s = state();
    if (!s.installed)
        return;                                  // SWG_PERF_PROBE_SECONDS=0 (or no probe): no lines
    Sample sample;
    sample.seconds = s_clock() - s.start;
    sample.frames = s.frames;
    sample.process = readProcessStatistics();
    sample.logBytes = fileSize(Log::path());
    for (size_t i = 0; i < s.counters.size(); ++i)
    {
        int64_t value = -1;
        try
        {
            value = s.counters[i].function ? s.counters[i].function() : -1;
        }
        catch (...)
        {
            value = -1;
        }
        sample.counters.push_back(std::make_pair(s.counters[i].name, value));
    }
    std::string line = format(sample);
    line.replace(0, 6, std::string("[perf] checkpoint ") + (label ? label : "") + ":");
    Log::write("%s", line.c_str());
}

RuntimeProbe::Sample RuntimeProbe::sampleNow(bool writeToLog)
{
    State &s = state();
    Sample sample;
    s.sampling = true;
    const double now = s_clock();
    sample.seconds = now - s.start;
    sample.frames = s.frames;
    sample.framesInInterval = s.framesInInterval;
    sample.frameMsAverage = s.framesInInterval ? 1000.0 * s.frameSecondsSum / s.framesInInterval : 0.0;
    sample.frameMsMaximum = 1000.0 * s.frameSecondsMaximum;
    sample.process = readProcessStatistics();
    sample.logBytes = fileSize(Log::path());
    for (size_t i = 0; i < s.counters.size(); ++i)
    {
        int64_t value = -1;
        if (s.counters[i].function)
        {
            try
            {
                value = s.counters[i].function();
            }
            catch (...)
            {
                value = -1;
            }
        }
        sample.counters.push_back(std::make_pair(s.counters[i].name, value));
    }
    s.lastSample = now;
    s.framesInInterval = 0;
    s.frameSecondsSum = 0.0;
    s.frameSecondsMaximum = 0.0;
    if (s.samples.size() < kMaximumSamples)
        s.samples.push_back(sample);
    s.sampling = false;
    if (writeToLog)
        Log::write("%s", format(sample).c_str());
    return sample;
}

RuntimeProbe::ProcessStatistics RuntimeProbe::readProcessStatistics()
{
    ProcessStatistics p;
    HANDLE process = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX memory;
    std::memset(&memory, 0, sizeof(memory));
    memory.cb = sizeof(memory);
    if (GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memory), sizeof(memory)))
    {
        p.privateBytes = memory.PrivateUsage;
        p.workingSetBytes = memory.WorkingSetSize;
        p.peakWorkingSetBytes = memory.PeakWorkingSetSize;
    }
    MEMORYSTATUSEX status;
    std::memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status))
    {
        p.addressSpaceTotalBytes = status.ullTotalVirtual;
        p.addressSpaceUsedBytes = status.ullTotalVirtual - status.ullAvailVirtual;
    }
    p.largestFreeBlockBytes = largestFreeBlock();
    DWORD handles = 0;
    if (GetProcessHandleCount(process, &handles))
        p.handles = handles;
    p.threads = countThreads();
    p.gdiObjects = GetGuiResources(process, GR_GDIOBJECTS);
    p.userObjects = GetGuiResources(process, GR_USEROBJECTS);
    FILETIME creation, exitTime, kernel, user;
    if (GetProcessTimes(process, &creation, &exitTime, &kernel, &user))
    {
        const uint64_t k = (static_cast<uint64_t>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime;
        const uint64_t u = (static_cast<uint64_t>(user.dwHighDateTime) << 32) | user.dwLowDateTime;
        p.cpuSeconds = static_cast<double>(k + u) / 1.0e7;
    }
    p.largeAddressAware = imageIsLargeAddressAware();
    return p;
}

// What each part of readProcessStatistics costs (milliseconds of real time on the calling thread)
std::string RuntimeProbe::describeProcessStatisticsCost()
{
    const double t0 = wallClockMilliseconds();
    HANDLE process = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX memory;
    std::memset(&memory, 0, sizeof(memory));
    memory.cb = sizeof(memory);
    GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memory), sizeof(memory));
    MEMORYSTATUSEX status;
    std::memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    const double t1 = wallClockMilliseconds();
    (void)largestFreeBlock();
    const double t2 = wallClockMilliseconds();
    (void)countThreads();
    const double t3 = wallClockMilliseconds();
    DWORD handles = 0;
    GetProcessHandleCount(process, &handles);
    (void)GetGuiResources(process, GR_GDIOBJECTS);
    (void)GetGuiResources(process, GR_USEROBJECTS);
    FILETIME creation, exitTime, kernel, user;
    GetProcessTimes(process, &creation, &exitTime, &kernel, &user);
    (void)imageIsLargeAddressAware();
    const double t4 = wallClockMilliseconds();
    char text[256];
    std::snprintf(text, sizeof(text), "memory %.2f ms, address space walk %.2f ms, thread snapshot %.2f ms, handles / GDI / times %.2f ms", t1 - t0, t2 - t1, t3 - t2,
                  t4 - t3);
    return text;
}

std::string RuntimeProbe::format(const Sample &sample)
{
    char head[640];
    std::snprintf(head, sizeof(head),
                  "[perf] t=%.1f s frames=%llu fps=%.1f frameMs=%.2f max=%.1f | private=%.1f MB ws=%.1f MB vsize=%.1f/%.0f MB freeBlock=%.1f MB handles=%u threads=%u "
                  "gdi=%u user=%u cpu=%.1f s log=%.1f KB |",
                  sample.seconds, static_cast<unsigned long long>(sample.frames),
                  sample.frameMsAverage > 0.0 ? 1000.0 / sample.frameMsAverage : 0.0, sample.frameMsAverage, sample.frameMsMaximum,
                  megabytes(sample.process.privateBytes), megabytes(sample.process.workingSetBytes), megabytes(sample.process.addressSpaceUsedBytes),
                  megabytes(sample.process.addressSpaceTotalBytes), megabytes(sample.process.largestFreeBlockBytes), sample.process.handles, sample.process.threads,
                  sample.process.gdiObjects, sample.process.userObjects, sample.process.cpuSeconds, static_cast<double>(sample.logBytes) / 1024.0);
    std::string line(head);
    for (size_t i = 0; i < sample.counters.size(); ++i)
    {
        char item[160];
        std::snprintf(item, sizeof(item), " %s=%lld", sample.counters[i].first.c_str(), static_cast<long long>(sample.counters[i].second));
        line += item;
    }
    return line;
}

const std::vector<RuntimeProbe::Sample> &RuntimeProbe::getSamples()
{
    State &s = state();
    // the asynchronous samples the probe's thread finished join the list here (the thread never touches it)
    AsynchronousSampler *const a = s_asynchronousSamplerUsed.load() ? &asynchronousSampler() : nullptr;
    if (a && a->haveDone.load())
    {
        std::lock_guard<std::mutex> lock(a->mutex);
        for (size_t i = 0; i < a->done.size(); ++i)
            if (s.samples.size() < kMaximumSamples)
                s.samples.push_back(a->done[i]);
        a->done.clear();
        a->haveDone = false;
    }
    return s.samples;
}

void RuntimeProbe::setClockForTesting(double (*clock)()) { s_clock = clock ? clock : &steadySeconds; }
