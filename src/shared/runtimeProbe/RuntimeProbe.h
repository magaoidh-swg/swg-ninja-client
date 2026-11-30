// RuntimeProbe.h -- the run time measurement of the reconstructed client: frame time, process memory / address space / handles / threads and
// registered object counts, sampled at a fixed interval of real time and written to the log as one "[perf]" line per sample.
//
//
// Use:
//   RuntimeProbe::install(seconds)          sampling interval in seconds of real time (0 = off); SwgClient installs it with SWG_PERF_PROBE_SECONDS
//                                           (default 60 in the client)
//   RuntimeProbe::addCounter(name, fn)      a count read at every sample (objects in the world, terrain chunks, UI objects ...)
//   RuntimeProbe::endFrame(frameSeconds)    Game::runGameLoopOnce, once per frame (no work unless a sample is due)
//   RuntimeProbe::sampleNow()               a sample right now (tests, the scene change probe)
// Every sample is also kept (at most 4096) for the in-process tests.
#ifndef SWG_SHARED_RUNTIMEPROBE_RUNTIMEPROBE_H
#define SWG_SHARED_RUNTIMEPROBE_RUNTIMEPROBE_H

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

class RuntimeProbe
{
public:
    struct ProcessStatistics
    {
        uint64_t privateBytes = 0;          // PROCESS_MEMORY_COUNTERS_EX::PrivateUsage
        uint64_t workingSetBytes = 0;
        uint64_t peakWorkingSetBytes = 0;
        uint64_t addressSpaceUsedBytes = 0;  // the virtual address space of the process in use (reserved or committed): total - available
        uint64_t addressSpaceTotalBytes = 0; // 2 GB, 3 GB or 4 GB for a 32 bit process (large address aware)
        uint64_t largestFreeBlockBytes = 0;  // the largest free region of the address space (fragmentation: a large allocation fails when it is small)
        uint32_t handles = 0;
        uint32_t threads = 0;
        uint32_t gdiObjects = 0;
        uint32_t userObjects = 0;
        double cpuSeconds = 0.0;             // user + kernel time of the process
        bool largeAddressAware = false;      // IMAGE_FILE_LARGE_ADDRESS_AWARE in the executable's header
    };

    struct Sample
    {
        double seconds = 0.0;                // real time since install
        uint64_t frames = 0;                 // frames since install
        uint32_t framesInInterval = 0;
        double frameMsAverage = 0.0;         // over the frames since the previous sample
        double frameMsMaximum = 0.0;
        ProcessStatistics process;
        uint64_t logBytes = 0;               // the size of the log file
        std::vector<std::pair<std::string, int64_t> > counters;
    };

    typedef std::function<int64_t()> CounterFunction;

    static void install(double intervalSeconds);
    static void remove();
    static bool isInstalled();
    static double getInterval();

    static void addCounter(const std::string &name, const CounterFunction &function);
    static void removeCounter(const std::string &name);
    static void clearCounters();

    static void endFrame(float frameSeconds);
    static Sample sampleNow(bool writeToLog);

    static ProcessStatistics readProcessStatistics();
    static std::string format(const Sample &sample);
    static const std::vector<Sample> &getSamples();

    // a "[perf] checkpoint <label>: ..." line with the numbers of right now (the steps of the start, a scene build): the frame statistics are not reset
    static void checkpoint(const char *label);

    // ---- the sampling profiler (SWG_PERF_PROFILE=1; off otherwise) --------------------------------------------------------------------------------------------
    // While a region is open a thread samples the thread that opened it about every millisecond: it suspends it, takes its registers, copies the top of its stack
    // and lets it run again, then walks the copy (dbghelp StackWalk64 with the program's PDB).  endProfile writes the functions that were on the stack in most samples
    // (inclusive) and the ones the samples were in (exclusive) as "[prof]" lines.  With the probe installed and profiling on, the main loop is also profiled for
    // `sliceSeconds` after every "[perf]" sample, so the hot spots of the frames can be compared over a session.
    // sliceSeconds 0: only the explicit regions are profiled (the client's default: the scene teardowns and builds, the shutdown)
    static void setProfiling(bool enabled, double sliceSeconds = 3.0);
    static bool isProfiling();
    static double getProfileSliceSeconds();
    static void beginProfile(const char *label);
    static void endProfile();
    // a region of the main loop slices: an explicit beginProfile ends (and reports) it first
    static void beginProfileSlice(const char *label);
    static bool isProfileOpen();
    // the open region's sampler thread is running (symbols initialised, thread created)
    static bool isProfileSampling();
    struct ProfileEntry
    {
        std::string function;
        int inclusive = 0;
        int exclusive = 0;
    };
    // the report of the last region: samples taken and the functions by inclusive count (at most `count`)
    static int getLastProfileSamples();
    static std::vector<ProfileEntry> getLastProfile(size_t count);

    // test access: the frame time accumulation without the clock (the next endFrame samples when `seconds` of real time have passed since the last)
    static void setClockForTesting(double (*clock)());

    // real time in milliseconds (std::chrono::steady_clock) for the stall timings of the scene change, the teardown and the soak; one helper instead of
    // the copies GroundScene, GameNetworkBindings and WorldReplay carried.  Never the test clock of setClockForTesting.
    static double wallClockMilliseconds();

    // the Windows heap of the process (RuntimeHeapState.cpp) -
    // A process that a debugger STARTS (CreateProcess with DEBUG_ONLY_THIS_PROCESS) gets the Windows debug heap unless its environment has
    // _NO_DEBUG_HEAP=1: every heap call is validated and every free block filled and checked.  Scene teardowns of 6 .. 25 s and a shutdown of 201 s were measured with that
    // heap (16.5 s instead of 0.14 s for the same teardown).  The client writes one "[perf] process heap:" line at the start (ClientMain).
    struct HeapState
    {
        bool debuggerPresent = false;        // IsDebuggerPresent
        uint32_t ntGlobalFlag = 0;           // the PEB's NtGlobalFlag
        bool debugHeap = false;              // NtGlobalFlag has FLG_HEAP_ENABLE_TAIL_CHECK / FREE_CHECK / VALIDATE_PARAMETERS (0x70)
        bool noDebugHeapVariable = false;    // _NO_DEBUG_HEAP is in the environment
        char noDebugHeapValue[16] = {};
        int heapCompatibility = -1;          // HeapQueryInformation(GetProcessHeap(), HeapCompatibilityInformation): 2 = low fragmentation heap
    };
    static HeapState readHeapState();
    static std::string describeHeapState(const HeapState &state);
    static void logHeapState();
};

#endif
