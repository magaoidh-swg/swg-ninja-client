// CrashCapture.h -- never crash silently: unhandled exceptions, std::terminate, abort(), CRT invalid parameter / pure call and every process exit
// (ExitProcess / TerminateProcess of this process, from any module) leave a readable record in the client log.
#ifndef SWG_CRASHREPORT_CRASHCAPTURE_H
#define SWG_CRASHREPORT_CRASHCAPTURE_H

#include <cstddef>

struct _EXCEPTION_RECORD;

namespace CrashCapture
{
    enum ExitCodes : unsigned long
    {
        kExitTerminate = 0xE0535701ul,          // std::terminate (uncaught C++ exception, noexcept violation, terminate() called)
        kExitPureCall = 0xE0535702ul,           // _purecall
        kExitInvalidParameter = 0xE0535703ul,   // CRT invalid parameter handler
        kExitAbort = 0xE0535704ul               // abort() / raise(SIGABRT)
    };

    struct Options
    {
        char const *logPath;          // the client log; crash lines are appended to it (null: only OutputDebugString and stderr)
        char const *dumpDirectory;    // where the .txt / .mdmp go; null = the directory of logPath, else the current directory
        bool writeMiniDump;           // ExceptionHandler::setWriteMiniDumps (the writeMiniDumps flag of SetupSharedFoundation::Data)
        Options() : logPath(nullptr), dumpDirectory(nullptr), writeMiniDump(true) {}
    };

    // Installs the unhandled exception filter, the std::terminate / purecall / invalid parameter / SIGABRT handlers and the abort behaviour (no CRT
    // abort message box, no Windows error reporting box).  Safe to call again (reinstalls).
    void install(Options const &options);

    // Reinstalls the unhandled exception filter when a library replaced it; logs who replaced it.  Cheap; call after loading plugins.
    void reassertFilter();

    // Patches the import address tables of every loaded module so that ExitProcess and TerminateProcess(this process) log "Process exit: ..." (with the
    // calling module and, for a non zero exit code, the call stack) before they run.  Idempotent: call again after loading more modules.
    // Returns the number of import entries patched by this call.
    int hookProcessExit();

    // Appends "Process exit: <where>, exit code <code>" to the log (WinMain returning, an exit path of the application).
    void noteExit(char const *where, int code);

    // Appends a line to the crash log (the log file given to install, OutputDebugString and stderr); no formatting buffer is shared with a crash in progress.
    void logLine(char const *text);

    // "EXCEPTION_ACCESS_VIOLATION" for 0xC0000005 ... "UNKNOWN" (also the CrashCapture exit codes).
    char const *exceptionName(unsigned long code);

    // One line "Exception 0xC0000005 (EXCEPTION_ACCESS_VIOLATION) at <address>[, writing 0x00000000]" for a record; returns out.
    char *describeException(_EXCEPTION_RECORD const &record, char *out, size_t size);

    // The files the last crash wrote (empty = none) -- for tests and the exit trace.
    char const *getLastTextReport();
    char const *getLastMiniDump();
    // Test seams (tests/w64d_03).  parseMap runs the linker map parser over a text and copies the functions found; unwindWithFallback walks the
    // calling thread's stack with the RtlLookupFunctionEntry / RtlVirtualUnwind walker used when DbgHelp refuses (x64; -1 on x86, which has no such walker).
    namespace Testing
    {
        struct MapFunction
        {
            unsigned long rva;
            char name[96];
        };
        size_t parseMap(char const *text, size_t length, MapFunction *out, size_t maxOut);
        int unwindWithFallback(unsigned long long *pcs, int maxFrames);
    }
}

#endif
