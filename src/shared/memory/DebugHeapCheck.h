// the CRT debug heap checks of the teardown soak
// DebugHeapCheck.h
//
// The original's MemoryManager had its own guard bands and free fill patterns (checked by in debug builds); the reconstruction uses the CRT heap, whose Debug
// version offers the same kind of checks.  This module switches them on for a soak run and reports what they find, so that a use after free, a double delete or a
// damaged block in a scene teardown is caught where it happens instead of crashing (or not) much later:
//   * install(setting): the setting is the value of SWG_DEBUG_HEAP_CHECK -- a number N = _CrtCheckMemory every N heap calls (the frequency field of _CrtSetDbgFlag,
//     1 .. 0xffff; 1 = every call, 0 = none; anything else = 1024) INSIDE the teardowns, or for the whole run when the setting contains "global" (a full replay with
//     N = 4096 everywhere took 11 minutes to reach its first frame instead of 25 seconds: the whole heap is walked every time); plus the CRT report hook: every heap
//     report ("HEAP CORRUPTION DETECTED", "DAMAGE", "memory check error", the debug heap assertions of a double free) is written to the report function with the prefix
//     "[heapcheck] REPORT".  In a Release build (no debug heap) install says so once and returns false.
//   * beginTeardown(what) / endTeardown(what): around a scene teardown.  The blocks freed between them are kept until the process ends (_CRTDBG_DELAY_FREE_MEM_DF:
//     filled with 0xdd and never reused, so a later read of one sees 0xdd and a later write is found by the next check) -- every freed block of the run when the
//     setting contains "delayall" -- and the periodic check runs.  endTeardown runs _CrtCheckMemory and reports "[heapcheck] <what>: heap OK" or "... heap DAMAGED",
//     plus the normal blocks / bytes before and after the teardown.
//   * finish(): a last _CrtCheckMemory and the summary line "[heapcheck] summary: <reports> reports, <failed> failed checks, <checks> checks".
// Nothing here changes what the client does; without install() every function is a no-op.
#ifndef SWG_SHARED_MEMORY_DEBUGHEAPCHECK_H
#define SWG_SHARED_MEMORY_DEBUGHEAPCHECK_H

namespace DebugHeapCheck
{
    typedef void (*Output)(const char *line);

    // the line sink (ClientMain: Log::write); nullptr: stderr
    void setOutput(Output output);

    // setting: SWG_DEBUG_HEAP_CHECK (nullptr / empty: not installed).  True when the debug heap checks are on.
    bool install(const char *setting);
    bool isInstalled();

    void beginTeardown(const char *what);
    bool endTeardown(const char *what);                       // false: the heap check failed or a report arrived during the teardown

    bool checkNow(const char *what);                          // _CrtCheckMemory now (false: damaged)
    void finish();

    int getReportCount();                                     // heap reports seen by the hook
    int getFailedCheckCount();
    int getCheckCount();
}

#endif
