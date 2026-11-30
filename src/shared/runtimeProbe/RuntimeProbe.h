// RuntimeProbe.h -- the run time measurement of the reconstructed client: frame time, process memory / address space / handles / threads and
// registered object counts, sampled at a fixed interval of real time and written to the log as one "[perf]" line per sample.
//
//
// Use:
//   RuntimeProbe::install(seconds)          sampling interval in seconds of real time (0 = off); SwgClient installs it with SWG_PERF_PROBE_SECONDS
//                                           (default 60 in the live client)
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

    // [ClientImprovements] smoothPlay (Game::install sets it): the samples endFrame takes at the interval read the process statistics (readProcessStatistics:
    // 70 .. 100 ms, mostly the system's thread snapshot) on a thread of the probe, which also writes their "[perf]" line; the main thread takes only the frame
    // statistics and the counters.  Off (the default): endFrame calls sampleNow.  sampleNow and checkpoint are synchronous either way.
    static void setAsynchronousSamples(bool asynchronous);
    static bool getAsynchronousSamples();
    // tests: waits until the probe's thread has written every sample handed to it (false after `timeoutSeconds`)
    static bool waitForAsynchronousSamples(double timeoutSeconds);

    static ProcessStatistics readProcessStatistics();
    // the time each part of readProcessStatistics takes ("memory 0.05 ms, address space walk 12.3 ms, thread snapshot 48.1 ms, ...")
    static std::string describeProcessStatisticsCost();
    static std::string format(const Sample &sample);
    static const std::vector<Sample> &getSamples();

    // a "[perf] checkpoint <label>: ..." line with the numbers of right now (the steps of the start, a scene build): the frame statistics are not reset
    static void checkpoint(const char *label);

    // ---- the sampling profiler (SWG_PERF_PROFILE=1; off otherwise) --------------------------------------------------------------------------------------------
    // While a region is open a thread samples the thread that opened it about every millisecond: it suspends it, takes its registers, copies the top of its stack
    // and lets it run again, then walks the copy (dbghelp StackWalk64 with the program's PDB).  endProfile writes the functions that were on the stack in most samples
    // (inclusive) and the ones the samples were in (exclusive) as "[prof]" lines.  With the probe installed and profiling on, the main loop is also profiled for
    // `sliceSeconds` after every "[perf]" sample, so the hot spots of the frames can be compared over a session.
    // sliceSeconds 0: only the explicit regions are profiled (the live client's default: the scene teardowns and builds, the shutdown)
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
    // a window of the open region (QueryPerformanceCounter ticks: a long frame, FrameStutter.h).  endProfile writes, for the longest 24 windows, the functions
    // of the samples taken inside it ("[prof] long frame <label>: ..." lines).  Nothing happens unless a region samples.
    static void noteProfileWindow(const char *label, long long beginTicks, long long endTicks, double milliseconds);
    // the report of the last region: samples taken and the functions by inclusive count (at most `count`)
    static int getLastProfileSamples();
    static std::vector<ProfileEntry> getLastProfile(size_t count);

    // test access: the frame time accumulation without the clock (the next endFrame samples when `seconds` of real time have passed since the last)
    static void setClockForTesting(double (*clock)());

    // Real time in milliseconds (std::chrono::steady_clock) for the stall timings of the scene change, the teardown and the soak test (the one helper
    // GroundScene, GameNetworkBindings and WorldReplay share).  Never the test clock of setClockForTesting.
    static double wallClockMilliseconds();

    // ---- the Windows heap of the process (RuntimeHeapState.cpp) -------------------------------------------------------------------------------------------------
    // A process that a debugger STARTS (CreateProcess with DEBUG_ONLY_THIS_PROCESS) gets the Windows debug heap unless its environment has
    // _NO_DEBUG_HEAP=1: every heap call is validated and every free block filled and checked, which makes
    // a scene teardown and the shutdown many times slower (16.5 s instead of 0.14 s for one teardown).  The client writes one "[perf] process heap:" line at the start (ClientMain).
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

    // ---- where the private bytes of the process are (RuntimeMemoryCensus.cpp) --------------------------------------------------------------------------------
    // The private bytes can grow by hundreds of MB over a long session while the counted heap (MemoryManager, heapKB) stays level: such growth is memory the
    // counting operator new does not see.  The breakdown splits the committed private memory (VirtualQuery) into the heaps of the
    // process (HeapSummary per heap: the CRT heap, the others) and the rest (VirtualAlloc of the graphics runtime / driver, the sound library, thread stacks).
    struct HeapUsage
    {
        uintptr_t handle = 0;
        uint64_t committedBytes = 0;
        uint64_t allocatedBytes = 0;
        uint64_t reservedBytes = 0;
    };
    struct MemoryBreakdown
    {
        uint64_t privateCommittedBytes = 0;  // MEM_PRIVATE + MEM_COMMIT regions
        uint64_t mappedCommittedBytes = 0;   // MEM_MAPPED (file mappings: the TRE archives when mapped, shared sections)
        uint64_t imageCommittedBytes = 0;    // MEM_IMAGE (the executable and the DLLs)
        uint32_t privateRegions = 0;
        uint32_t heaps = 0;
        uint64_t crtHeapCommittedBytes = 0;  // the heap of operator new / malloc (_get_heap_handle)
        uint64_t crtHeapAllocatedBytes = 0;
        uint64_t otherHeapsCommittedBytes = 0;
        uint64_t otherHeapsAllocatedBytes = 0;
        uint64_t nonHeapPrivateBytes = 0;    // privateCommittedBytes - the committed bytes of every heap (never below 0)
        std::vector<HeapUsage> largestHeaps; // the heaps by committed bytes, largest first (at most 8)
    };
    static MemoryBreakdown readMemoryBreakdown();
    static std::string describeMemoryBreakdown(const MemoryBreakdown &breakdown);

    // the committed private allocations (VirtualAlloc reservations, by allocation base) that no heap owns: HeapWalk over every heap marks the segments and the large
    // blocks of the heaps.  Slow (the walk visits every block of every heap under the heap's lock): for the census points of the soak, not for every sample.
    struct PrivateAllocation
    {
        uintptr_t base = 0;
        uint64_t committedBytes = 0;
        uint64_t reservedBytes = 0;          // the whole reservation (committed and reserved regions of the allocation base)
        uint32_t protect = 0;                // the PAGE_* flags of its committed regions, or-ed
        uint32_t firstWords[4] = {};         // the first 16 bytes of its first readable committed region (a hint what the memory holds)
        uintptr_t lastCommittedPage = 0;     // the last committed page (the most recently committed memory of a growing reservation)
        unsigned char lastPageBytes[64] = {};
    };
    static std::vector<PrivateAllocation> readNonHeapAllocations();

    // ---- who commits private memory outside the heaps (RuntimeAllocationTrace.cpp; SWG_W31_05_TRACE=1 in the environment, off otherwise) -----------------------
    // installVirtualAllocTrace redirects kernelbase's import of NtAllocateVirtualMemory to a counter: every VirtualAlloc of every module, by its caller (commits,
    // reservations, bytes); describeVirtualAllocCallers names the callers since its last call (dbghelp, the program's PDB) and starts counting anew.
    static void installVirtualAllocTrace();
    static void describeVirtualAllocCallers(std::vector<std::string> &lines, size_t callers);
};

#endif
