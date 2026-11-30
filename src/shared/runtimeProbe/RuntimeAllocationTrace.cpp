// RuntimeAllocationTrace.cpp -- who commits private memory outside the heaps (RuntimeProbe::installVirtualAllocTrace / describeVirtualAllocCallers).
// Reconstruction diagnostics, no original counterpart.
//
// Why: the private bytes outside the heaps can grow (32 MB reservations that keep committing pages) while the client stands still and every counted
// population stays flat.  This trace answers whether user mode code commits that memory: kernelbase's own import of
// ntdll!NtAllocateVirtualMemory is redirected to a counter, so every VirtualAlloc / VirtualAllocEx of every module passes it (also the ones a module resolved with
// GetProcAddress), counted by the first return address outside kernelbase / kernel32 / ntdll that the frame pointer chain reaches.  Memory the heaps take inside
// ntdll and memory the kernel maps for the display driver does not pass it: reservations that grow while the trace counts no commits point
// at the driver.
// SWG_W31_05_TRACE=1 switches it on (read once); without it install does nothing.
#include "RuntimeProbe.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    bool traceEnabled()
    {
        static const bool enabled = []() -> bool
        {
            const char *const value = std::getenv("SWG_W31_05_TRACE");
            return value && *value && *value != '0';
        }();
        return enabled;
    }

    // ---- the callers (a fixed table: no allocation inside the hook) ----
    SRWLOCK s_callerLock = SRWLOCK_INIT;
    struct Caller
    {
        void *address;
        uint64_t calls;
        uint64_t commitBytes;
        uint64_t reserveBytes;
    };
    const size_t kCallerSlots = 1024;
    Caller s_callers[kCallerSlots];

    void recordCaller(void *address, SIZE_T size, DWORD type)
    {
        AcquireSRWLockExclusive(&s_callerLock);
        size_t slot = (reinterpret_cast<uintptr_t>(address) >> 2) % kCallerSlots;
        for (size_t probe = 0; probe < kCallerSlots; ++probe, slot = (slot + 1) % kCallerSlots)
        {
            Caller &c = s_callers[slot];
            if (c.address == address || c.address == nullptr)
            {
                c.address = address;
                ++c.calls;
                if (type & MEM_COMMIT)
                    c.commitBytes += size;
                if (type & MEM_RESERVE)
                    c.reserveBytes += size;
                break;
            }
        }
        ReleaseSRWLockExclusive(&s_callerLock);
    }

    // ---- kernelbase's import of ntdll!NtAllocateVirtualMemory ----
    typedef LONG(NTAPI *NtAllocateFunction)(HANDLE, PVOID *, ULONG_PTR, PSIZE_T, ULONG, ULONG);
    NtAllocateFunction s_realNtAllocate = nullptr;
    bool s_installTried = false;
    uintptr_t s_systemRanges[3][2] = {};
    bool s_symbols = false;
    bool s_symbolsTried = false;

    bool isSystemAddress(uintptr_t a)
    {
        for (int i = 0; i < 3; ++i)
            if (a >= s_systemRanges[i][0] && a < s_systemRanges[i][1])
                return true;
        return false;
    }

    LONG NTAPI tracedNtAllocate(HANDLE process, PVOID *base, ULONG_PTR zeroBits, PSIZE_T size, ULONG type, ULONG protect)
    {
        const SIZE_T requested = size ? *size : 0;
        const LONG status = s_realNtAllocate(process, base, zeroBits, size, type, protect);
        if (status >= 0 && process == GetCurrentProcess())
        {
            void *frames[16];
            const USHORT depth = CaptureStackBackTrace(1, 16, frames, nullptr);
            void *caller = nullptr;
            for (USHORT f = 0; f < depth && !caller; ++f)
                if (!isSystemAddress(reinterpret_cast<uintptr_t>(frames[f])))
                    caller = frames[f];
            recordCaller(caller ? caller : _ReturnAddress(), size ? *size : requested, type);
        }
        return status;
    }

    void moduleRange(HMODULE module, uintptr_t range[2])
    {
        if (!module)
            return;
        const unsigned char *const base = reinterpret_cast<const unsigned char *>(module);
        const IMAGE_NT_HEADERS *const nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        range[0] = reinterpret_cast<uintptr_t>(base);
        range[1] = range[0] + nt->OptionalHeader.SizeOfImage;
    }

    // the import entries of `module` that hold `target` get `hook`
    int patchImport(HMODULE module, const void *target, const void *hook)
    {
        const unsigned char *const base = reinterpret_cast<const unsigned char *>(module);
        const IMAGE_NT_HEADERS *const nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const IMAGE_DATA_DIRECTORY &directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (directory.VirtualAddress == 0)
            return 0;
        int patched = 0;
        for (const IMAGE_IMPORT_DESCRIPTOR *d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + directory.VirtualAddress); d->Name != 0; ++d)
            for (IMAGE_THUNK_DATA *thunk = reinterpret_cast<IMAGE_THUNK_DATA *>(const_cast<unsigned char *>(base) + d->FirstThunk); thunk->u1.Function != 0; ++thunk)
                if (reinterpret_cast<const void *>(static_cast<uintptr_t>(thunk->u1.Function)) == target)
                {
                    DWORD old = 0;
                    if (VirtualProtect(&thunk->u1.Function, sizeof(thunk->u1.Function), PAGE_READWRITE, &old))
                    {
                        thunk->u1.Function = static_cast<decltype(thunk->u1.Function)>(reinterpret_cast<uintptr_t>(hook));
                        VirtualProtect(&thunk->u1.Function, sizeof(thunk->u1.Function), old, &old);
                        ++patched;
                    }
                }
        return patched;
    }

    std::string nameOf(void *address)
    {
        char text[400];
        const DWORD64 a = reinterpret_cast<DWORD64>(address);
        HMODULE module = nullptr;
        char path[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(address), &module) && module)
            GetModuleFileNameA(module, path, sizeof(path));
        const char *const slash = std::strrchr(path, '\\');
        const char *const moduleName = slash ? slash + 1 : path;
        if (s_symbols)
        {
            char buffer[sizeof(SYMBOL_INFO) + 256];
            SYMBOL_INFO *const symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
            std::memset(buffer, 0, sizeof(buffer));
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 displacement = 0;
            if (SymFromAddr(GetCurrentProcess(), a, &displacement, symbol))
            {
                std::snprintf(text, sizeof(text), "%s!%s+0x%llx", moduleName, symbol->Name, static_cast<unsigned long long>(displacement));
                return text;
            }
        }
        std::snprintf(text, sizeof(text), "%s+0x%llx", moduleName, static_cast<unsigned long long>(a - reinterpret_cast<DWORD64>(module)));
        return text;
    }
}

void RuntimeProbe::installVirtualAllocTrace()
{
    if (!traceEnabled() || s_installTried)
        return;
    s_installTried = true;
    const HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
    const HMODULE kernelBase = GetModuleHandleA("kernelbase.dll");
    const HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    if (!kernelBase || !ntdll)
        return;
    moduleRange(kernelBase, s_systemRanges[0]);
    moduleRange(kernel32, s_systemRanges[1]);
    moduleRange(ntdll, s_systemRanges[2]);
    void *const ntAllocate = reinterpret_cast<void *>(GetProcAddress(ntdll, "NtAllocateVirtualMemory"));
    if (!ntAllocate)
        return;
    s_realNtAllocate = reinterpret_cast<NtAllocateFunction>(ntAllocate);
    if (patchImport(kernelBase, ntAllocate, reinterpret_cast<const void *>(&tracedNtAllocate)) == 0)
        s_realNtAllocate = nullptr;
}

void RuntimeProbe::describeVirtualAllocCallers(std::vector<std::string> &lines, size_t callers)
{
    if (!traceEnabled() || !s_realNtAllocate)
        return;
    if (!s_symbolsTried)
    {
        s_symbolsTried = true;
        char exePath[MAX_PATH];
        const DWORD length = GetModuleFileNameA(nullptr, exePath, sizeof(exePath));
        std::string directory(exePath, length);
        const size_t slash = directory.find_last_of("\\/");
        if (slash != std::string::npos)
            directory.resize(slash);
        SymSetOptions(SymGetOptions() | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        s_symbols = SymInitialize(GetCurrentProcess(), directory.c_str(), TRUE) != 0;
    }
    Caller copy[kCallerSlots];
    size_t count = 0;
    AcquireSRWLockExclusive(&s_callerLock);
    for (size_t i = 0; i < kCallerSlots; ++i)
        if (s_callers[i].address)
            copy[count++] = s_callers[i];
    std::memset(s_callers, 0, sizeof(s_callers));
    ReleaseSRWLockExclusive(&s_callerLock);
    std::sort(copy, copy + count, [](const Caller &a, const Caller &b) { return a.commitBytes > b.commitBytes; });
    char head[96];
    std::snprintf(head, sizeof(head), "VirtualAlloc: %u callers since the last report", static_cast<unsigned>(count));
    lines.push_back(head);
    for (size_t i = 0; i < count && i < callers; ++i)
    {
        char item[160];
        std::snprintf(item, sizeof(item), "  %llu calls, commit %.1f MB, reserve %.1f MB from ", static_cast<unsigned long long>(copy[i].calls),
                      static_cast<double>(copy[i].commitBytes) / (1024.0 * 1024.0), static_cast<double>(copy[i].reserveBytes) / (1024.0 * 1024.0));
        lines.push_back(item + nameOf(copy[i].address));
    }
}
