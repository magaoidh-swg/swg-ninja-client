// RuntimeHeapState.cpp -- the state of the Windows heap of the process (RuntimeProbe::readHeapState / logHeapState).  Diagnostics, no original
// counterpart.
//
// Why: scene teardowns of 6 .. 25 s and a shutdown of 201 s were measured when the client ran under a debugger that STARTS the
// process (CreateProcess with DEBUG_ONLY_THIS_PROCESS).  A process created under a debugger gets the Windows debug heap: ntdll adds FLG_HEAP_ENABLE_TAIL_CHECK (0x10),
// FLG_HEAP_ENABLE_FREE_CHECK (0x20) and FLG_HEAP_VALIDATE_PARAMETERS (0x40) to the PEB's NtGlobalFlag unless the environment has _NO_DEBUG_HEAP=1; every heap of the process
// then validates every call, fills / checks the free blocks (the profile's ntdll!RtlCompareMemoryUlong, RtlValidateHeap) and runs without the low fragmentation heap.  The
// same teardown measured 138 ms plain, 16,492 ms under the debugger, and 152 ms under the debugger with _NO_DEBUG_HEAP=1.
//
// readHeapState reads (no heap call): IsDebuggerPresent, the PEB's NtGlobalFlag (x86: fs:[0x30] + 0x68, x64: gs:[0x60] + 0xbc), the variable _NO_DEBUG_HEAP and the process
// heap's HeapCompatibilityInformation (2 = low fragmentation heap; the debug heap cannot have one).
#include "RuntimeProbe.h"

#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>

#include <cstdio>
#include <cstring>

namespace
{
    const uint32_t kDebugHeapFlags = 0x10u | 0x20u | 0x40u;   // FLG_HEAP_ENABLE_TAIL_CHECK | FLG_HEAP_ENABLE_FREE_CHECK | FLG_HEAP_VALIDATE_PARAMETERS

    uint32_t readNtGlobalFlag()
    {
#if defined(_M_IX86)
        const unsigned char *const peb = reinterpret_cast<const unsigned char *>(static_cast<uintptr_t>(__readfsdword(0x30)));
        return peb ? *reinterpret_cast<const uint32_t *>(peb + 0x68) : 0u;
#elif defined(_M_X64)
        const unsigned char *const peb = reinterpret_cast<const unsigned char *>(static_cast<uintptr_t>(__readgsqword(0x60)));
        return peb ? *reinterpret_cast<const uint32_t *>(peb + 0xbc) : 0u;
#else
        return 0u;
#endif
    }
}

RuntimeProbe::HeapState RuntimeProbe::readHeapState()
{
    HeapState state;
    state.debuggerPresent = IsDebuggerPresent() != FALSE;
    state.ntGlobalFlag = readNtGlobalFlag();
    state.debugHeap = (state.ntGlobalFlag & kDebugHeapFlags) != 0;
    char value[16];
    const DWORD length = GetEnvironmentVariableA("_NO_DEBUG_HEAP", value, sizeof(value));
    state.noDebugHeapVariable = length > 0 && length < sizeof(value);
    if (state.noDebugHeapVariable)
        std::memcpy(state.noDebugHeapValue, value, length + 1);
    ULONG compatibility = 0;
    SIZE_T returned = 0;
    if (HeapQueryInformation(GetProcessHeap(), HeapCompatibilityInformation, &compatibility, sizeof(compatibility), &returned))
        state.heapCompatibility = static_cast<int>(compatibility);
    return state;
}

std::string RuntimeProbe::describeHeapState(const HeapState &state)
{
    char text[1024];
    if (state.debugHeap)
        std::snprintf(text, sizeof(text),
                      "the process heap is the Windows DEBUG HEAP (NtGlobalFlag 0x%x: heap tail / free checking, parameter validation; low fragmentation heap %s): a debugger "
                      "started the process without _NO_DEBUG_HEAP=1.  Every allocation and free is validated and filled, so the scene teardowns, the loading and the shutdown take "
                      "many times longer than the original's (measured: a teardown of 891 objects 16,492 ms instead of 138 ms).  Start the client with _NO_DEBUG_HEAP=1 "
                      "set in its environment",
                      state.ntGlobalFlag, state.heapCompatibility == 2 ? "on" : "off");
    else
        std::snprintf(text, sizeof(text), "normal (no debug heap: NtGlobalFlag 0x%x, low fragmentation heap %s); debugger %s, _NO_DEBUG_HEAP %s", state.ntGlobalFlag,
                      state.heapCompatibility == 2 ? "on" : "off", state.debuggerPresent ? "attached" : "none",
                      state.noDebugHeapVariable ? state.noDebugHeapValue : "not set");
    return text;
}

void RuntimeProbe::logHeapState()
{
    Log::write("[perf] process heap: %s", describeHeapState(readHeapState()).c_str());
}
