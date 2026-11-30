// RuntimeProfiler.cpp -- the sampling profiler of the run time probe (RuntimeProbe.h; reconstruction diagnostics, no original counterpart).
//
// A region (beginProfile / endProfile) is sampled by a thread of its own about every millisecond: the profiled thread is suspended only for GetThreadContext and a copy
// of the top of its stack (no heap call, no lock while it is stopped), then the copy is walked with dbghelp's StackWalk64 (the frame data of the PDB lets it unwind the
// optimised frames).  endProfile names the return addresses (SymFromAddr) and writes the functions on the stack in the most samples ("incl") and the functions the
// samples were in ("excl") as "[prof]" lines.
#include "RuntimeProbe.h"

#include "DbgHelpLock.h"
#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <mmsystem.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    const size_t kStackCopyBytes = 512 * 1024;   // the walk sees this much of the profiled thread's stack (the main thread has 1 MB)
    const int kMaximumFrames = 96;

    struct ProfilerState
    {
        bool enabled = false;
        double sliceSeconds = 3.0;
        int depth = 0;                           // nested regions: only the outermost one samples
        bool slice = false;                      // the open region is a main loop slice (beginProfileSlice)
        std::string label;
        HANDLE process = nullptr;                // a real handle of this process: the dbghelp session of the profiler (CrashCapture may have its own)
        bool symbols = false;
        HANDLE target = nullptr;
        uintptr_t targetStackBase = 0;
        HANDLE sampler = nullptr;
        std::atomic<bool> stop{false};
        std::vector<std::vector<DWORD64> > stacks;
        unsigned char *stackCopy = nullptr;
        DWORD64 copyBase = 0;
        size_t copySize = 0;
        DWORD started = 0;
        int lastSamples = 0;
        std::vector<RuntimeProbe::ProfileEntry> lastReport;
    };

    ProfilerState &profiler()
    {
        static ProfilerState s;
        return s;
    }

    BOOL CALLBACK readMemory(HANDLE process, DWORD64 base, PVOID buffer, DWORD size, LPDWORD bytesRead)
    {
        ProfilerState &p = profiler();
        // overflow safe: the walk asks for addresses like 0xffffffffffffffff (base + size wraps)
        if (base >= p.copyBase && size <= p.copySize && base - p.copyBase <= p.copySize - size)
        {
            std::memcpy(buffer, p.stackCopy + static_cast<size_t>(base - p.copyBase), size);
            *bytesRead = size;
            return TRUE;
        }
        // the stack outside the copy has changed meanwhile: not read (the walk ends there); code and data of the modules are read in place; nothing beyond 32 bits
        if (base >= p.copyBase && base < p.targetStackBase)
            return FALSE;
#if defined(_M_IX86)
        if (base > 0xffffffffull || size > 0xffffffffull - base)
            return FALSE;
#endif
        SIZE_T got = 0;
        const BOOL ok = ReadProcessMemory(process, reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(base)), buffer, size, &got);
        *bytesRead = static_cast<DWORD>(got);
        return ok;
    }

    DWORD WINAPI samplerThread(LPVOID)
    {
        ProfilerState &p = profiler();
        timeBeginPeriod(1);
        while (!p.stop.load() && !DbgHelpLock::isClosedForCrash())   // a crash report in progress owns dbghelp: no further sample
        {
            Sleep(1);
            CONTEXT context;
            std::memset(&context, 0, sizeof(context));
            context.ContextFlags = CONTEXT_FULL;
            if (SuspendThread(p.target) == static_cast<DWORD>(-1))
                continue;
            bool haveContext = GetThreadContext(p.target, &context) != 0;
            if (haveContext)
            {
#if defined(_M_IX86)
                const uintptr_t sp = context.Esp;
#else
                const uintptr_t sp = static_cast<uintptr_t>(context.Rsp);
#endif
                if (sp < p.targetStackBase)
                {
                    p.copySize = std::min<size_t>(kStackCopyBytes, p.targetStackBase - sp);
                    p.copyBase = sp;
                    std::memcpy(p.stackCopy, reinterpret_cast<const void *>(sp), p.copySize);
                }
                else
                    haveContext = false;
            }
            ResumeThread(p.target);
            if (!haveContext)
                continue;

            STACKFRAME64 frame;
            std::memset(&frame, 0, sizeof(frame));
#if defined(_M_IX86)
            const DWORD machine = IMAGE_FILE_MACHINE_I386;
            frame.AddrPC.Offset = context.Eip;
            frame.AddrFrame.Offset = context.Ebp;
            frame.AddrStack.Offset = context.Esp;
#else
            const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
            frame.AddrPC.Offset = context.Rip;
            frame.AddrFrame.Offset = context.Rbp;
            frame.AddrStack.Offset = context.Rsp;
#endif
            frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
            std::vector<DWORD64> stack;
            stack.reserve(32);
            DbgHelpLock::Guard dbghelp;     // dbghelp is not thread safe; CrashCapture takes the same lock
            if (DbgHelpLock::isClosedForCrash())
                break;
            for (int i = 0; i < kMaximumFrames; ++i)
            {
                if (!StackWalk64(machine, p.process, p.target, &frame, &context, &readMemory, &SymFunctionTableAccess64, &SymGetModuleBase64, nullptr))
                    break;
                if (frame.AddrPC.Offset == 0)
                    break;
                stack.push_back(frame.AddrPC.Offset);
            }
            if (!stack.empty())
                p.stacks.push_back(stack);
        }
        timeEndPeriod(1);
        return 0;
    }

    std::string nameOf(DWORD64 address, std::unordered_map<DWORD64, std::string> &cache)
    {
        const std::unordered_map<DWORD64, std::string>::const_iterator found = cache.find(address);
        if (found != cache.end())
            return found->second;
        ProfilerState &p = profiler();
        std::string name;
        DbgHelpLock::Guard dbghelp;
        unsigned char buffer[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO *const symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
        std::memset(buffer, 0, sizeof(buffer));
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 displacement = 0;
        IMAGEHLP_MODULE64 module;
        std::memset(&module, 0, sizeof(module));
        module.SizeOfStruct = sizeof(module);
        const bool haveModule = SymGetModuleInfo64(p.process, address, &module) != 0;
        if (SymFromAddr(p.process, address, &displacement, symbol))
            name = std::string(haveModule ? module.ModuleName : "?") + "!" + symbol->Name;
        else
        {
            char text[160];
            std::snprintf(text, sizeof(text), "%s+0x%llx", haveModule ? module.ModuleName : "?", haveModule ? static_cast<unsigned long long>(address - module.BaseOfImage)
                                                                                                          : static_cast<unsigned long long>(address));
            name = text;
        }
        cache[address] = name;
        return name;
    }

    bool initialiseSymbols()
    {
        ProfilerState &p = profiler();
        if (p.symbols)
            return true;
        if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &p.process, 0, FALSE, DUPLICATE_SAME_ACCESS))
            return false;
        char exePath[MAX_PATH];
        const DWORD length = GetModuleFileNameA(nullptr, exePath, MAX_PATH);
        std::string directory(exePath, length);
        const size_t slash = directory.find_last_of("\\/");
        if (slash != std::string::npos)
            directory.resize(slash);
        DbgHelpLock::Guard dbghelp;
        SymSetOptions(SymGetOptions() | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
        p.symbols = SymInitialize(p.process, directory.c_str(), TRUE) != 0;
        if (!p.symbols)
            Log::write("[prof] the profiler has no symbols (SymInitialize failed, error %lu)", GetLastError());
        return p.symbols;
    }
}

void RuntimeProbe::setProfiling(bool enabled, double sliceSeconds)
{
    ProfilerState &p = profiler();
    p.enabled = enabled;
    p.sliceSeconds = sliceSeconds;
}

bool RuntimeProbe::isProfiling() { return profiler().enabled; }
double RuntimeProbe::getProfileSliceSeconds() { return profiler().sliceSeconds; }

void RuntimeProbe::beginProfileSlice(const char *label)
{
    ProfilerState &p = profiler();
    if (!p.enabled || p.depth > 0)
        return;
    beginProfile(label);
    p.slice = p.depth > 0;
}

bool RuntimeProbe::isProfileOpen() { return profiler().depth > 0; }
bool RuntimeProbe::isProfileSampling() { return profiler().depth > 0 && profiler().sampler != nullptr; }

void RuntimeProbe::beginProfile(const char *label)
{
    ProfilerState &p = profiler();
    if (!p.enabled)
        return;
    if (p.slice && p.depth == 1)
    {
        p.slice = false;
        endProfile();                            // a main loop slice gives way to the explicit region (its report is written first)
    }
    if (p.depth++ > 0)
        return;
    if (!initialiseSymbols())
        return;
    p.label = label ? label : "";
    p.stacks.clear();
    p.stacks.reserve(4096);
    if (!p.stackCopy)
        p.stackCopy = new unsigned char[kStackCopyBytes];
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &p.target, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
                         FALSE, 0))
    {
        p.target = nullptr;
        return;
    }
    const NT_TIB *const tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    p.targetStackBase = reinterpret_cast<uintptr_t>(tib->StackBase);
    p.copyBase = 0;
    p.copySize = 0;
    p.stop = false;
    p.started = GetTickCount();
    p.sampler = CreateThread(nullptr, 0, &samplerThread, nullptr, 0, nullptr);
    if (p.sampler)
        SetThreadPriority(p.sampler, THREAD_PRIORITY_HIGHEST);
}

void RuntimeProbe::endProfile()
{
    ProfilerState &p = profiler();
    if (!p.enabled || p.depth == 0)
        return;
    if (--p.depth > 0)
        return;
    p.slice = false;
    if (!p.sampler)
    {
        if (p.target)
            CloseHandle(p.target);
        p.target = nullptr;
        return;
    }
    p.stop = true;
    WaitForSingleObject(p.sampler, INFINITE);
    CloseHandle(p.sampler);
    p.sampler = nullptr;
    CloseHandle(p.target);
    p.target = nullptr;
    const DWORD elapsed = GetTickCount() - p.started;

    // inclusive: every function once per sample; exclusive: the function of the sample's first frame
    std::unordered_map<DWORD64, std::string> names;
    std::map<std::string, std::pair<int, int> > counts;
    for (size_t i = 0; i < p.stacks.size(); ++i)
    {
        const std::vector<DWORD64> &stack = p.stacks[i];
        std::set<std::string> seen;
        for (size_t f = 0; f < stack.size(); ++f)
        {
            const std::string name = nameOf(stack[f], names);
            if (seen.insert(name).second)
                ++counts[name].first;
            if (f == 0)
                ++counts[name].second;
        }
    }
    p.lastSamples = static_cast<int>(p.stacks.size());
    p.lastReport.clear();
    for (std::map<std::string, std::pair<int, int> >::const_iterator i = counts.begin(); i != counts.end(); ++i)
    {
        RuntimeProbe::ProfileEntry entry;
        entry.function = i->first;
        entry.inclusive = i->second.first;
        entry.exclusive = i->second.second;
        p.lastReport.push_back(entry);
    }
    std::sort(p.lastReport.begin(), p.lastReport.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) {
        return a.inclusive != b.inclusive ? a.inclusive > b.inclusive : a.function < b.function;
    });
    const double total = p.lastSamples > 0 ? static_cast<double>(p.lastSamples) : 1.0;
    Log::write("[prof] %s: %d samples in %lu ms", p.label.c_str(), p.lastSamples, static_cast<unsigned long>(elapsed));
    const size_t shown = std::min<size_t>(p.lastReport.size(), 40);
    for (size_t i = 0; i < shown; ++i)
        Log::write("[prof]   incl %5.1f%%  excl %5.1f%%  %s", 100.0 * p.lastReport[i].inclusive / total, 100.0 * p.lastReport[i].exclusive / total,
                   p.lastReport[i].function.c_str());
    std::vector<RuntimeProbe::ProfileEntry> byExclusive(p.lastReport);
    std::sort(byExclusive.begin(), byExclusive.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) { return a.exclusive > b.exclusive; });
    for (size_t i = 0; i < byExclusive.size() && i < 15 && byExclusive[i].exclusive > 0; ++i)
        Log::write("[prof]   hot  %5.1f%%  %s", 100.0 * byExclusive[i].exclusive / total, byExclusive[i].function.c_str());
    p.stacks.clear();
}

int RuntimeProbe::getLastProfileSamples() { return profiler().lastSamples; }

std::vector<RuntimeProbe::ProfileEntry> RuntimeProbe::getLastProfile(size_t count)
{
    const std::vector<ProfileEntry> &report = profiler().lastReport;
    return std::vector<ProfileEntry>(report.begin(), report.begin() + static_cast<std::ptrdiff_t>(std::min(count, report.size())));
}
