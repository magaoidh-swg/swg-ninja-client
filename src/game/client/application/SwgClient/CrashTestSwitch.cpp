// CrashTestSwitch.cpp -- see CrashTestSwitch.h (test only). The fault functions are separate noinline functions with unmistakable names so that the
// symbolized stack in the log can be checked for them.
#include "CrashTestSwitch.h"

#include "Fatal.h"
#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <stdexcept>

// No optimisation here: real frames, and no tail call (jmp) that would drop the faulting function from the call stack the test looks for.
#pragma optimize("", off)
#pragma warning(disable : 4717)   // crashTestStackOverflow recurses without end on purpose

// External linkage on purpose: the Release link has no per-function debug info, only the public symbols of the PDB, which name the faulting function.
namespace CrashTestSwitch
{
    __declspec(noinline) void crashTestAccessViolation()
    {
        volatile int *volatile pointer = nullptr;
        *pointer = 42;
    }

    __declspec(noinline) int crashTestDivideByZero()
    {
        volatile int zero = 0;
        volatile int one = 1;
        return one / zero;
    }

    __declspec(noinline) int crashTestStackOverflow(int depth)
    {
        volatile char pad[4096];
        pad[0] = static_cast<char>(depth);
        return crashTestStackOverflow(depth + 1) + pad[0];
    }

    __declspec(noinline) void crashTestTerminate() { std::terminate(); }

    __declspec(noinline) void crashTestUncaughtException() { throw std::runtime_error("crash test: uncaught exception out of WinMain"); }

    __declspec(noinline) void crashTestInvalidParameter()
    {
        char *volatile destination = nullptr;
        strcpy_s(destination, 0, "crash test");
    }

    __declspec(noinline) void crashTestPureCall() { _purecall(); }

    __declspec(noinline) void crashTestAbort() { std::abort(); }

    __declspec(noinline) void crashTestFatal() { Fatal("crash test: Fatal() called on purpose"); }

    __declspec(noinline) void crashTestExitProcess() { ExitProcess(127); }

    __declspec(noinline) void crashTestCrtExit() { std::exit(127); }

    struct Kind
    {
        char const *name;
        void (*run)();
    };
    void runDivide() { crashTestDivideByZero(); }
    void runStack() { crashTestStackOverflow(0); }
    Kind const kKinds[] = {
        { "access-violation", &crashTestAccessViolation }, { "divide-by-zero", &runDivide }, { "stack-overflow", &runStack },
        { "terminate", &crashTestTerminate }, { "uncaught-exception", &crashTestUncaughtException }, { "invalid-parameter", &crashTestInvalidParameter },
        { "purecall", &crashTestPureCall }, { "abort", &crashTestAbort }, { "fatal", &crashTestFatal }, { "exit-127", &crashTestExitProcess },
        { "crt-exit-127", &crashTestCrtExit },
    };
}

bool CrashTestSwitch::isKnownKind(std::string const &kind)
{
    for (Kind const &k : kKinds)
        if (kind == k.name)
            return true;
    return false;
}

void CrashTestSwitch::trigger(std::string const &kind)
{
    for (Kind const &k : kKinds)
    {
        if (kind == k.name)
        {
            Log::write("CrashTest: triggering '%s' on purpose (test only)", k.name);
            k.run();
            return;
        }
    }
}

