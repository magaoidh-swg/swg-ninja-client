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
        std::vector<long long> sampleTicks;      // the QueryPerformanceCounter value of each sample (parallel to stacks)
        struct Window
        {
            std::string label;
            long long begin = 0;
            long long end = 0;
            double milliseconds = 0.0;
        };
        std::vector<Window> windows;             // the long frames of the region (noteProfileWindow; written only by the profiled thread)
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
            LARGE_INTEGER sampledAt;
            QueryPerformanceCounter(&sampledAt);
            bool haveContext = GetThreadContext(p.target, &context) != 0;
            if (haveContext)
            {
                const uintptr_t sp = static_cast<uintptr_t>(context.Rsp);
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
            const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
            frame.AddrPC.Offset = context.Rip;
            frame.AddrFrame.Offset = context.Rbp;
            frame.AddrStack.Offset = context.Rsp;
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
            {
                p.stacks.push_back(stack);
                p.sampleTicks.push_back(sampledAt.QuadPart);
            }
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

    // Measurement only: SWG_PERF_PROFILE_FOCUS=<name>[;<name>...] -- for every name, the samples with a function on the stack whose name contains it (the
    // outermost such frame), and what was above it in those samples: its direct callees, the callees on the stack (inclusive) and the functions the samples were in
    // (exclusive), as "[prof]   focus[<name>] ..." lines.  Unset: nothing is written.
    const std::vector<std::string> &focusNames()
    {
        static std::vector<std::string> names;
        static bool read = false;
        if (!read)
        {
            read = true;
            char buffer[1024];
            const DWORD length = GetEnvironmentVariableA("SWG_PERF_PROFILE_FOCUS", buffer, sizeof(buffer));
            if (length > 0 && length < sizeof(buffer))
            {
                std::string text(buffer, length);
                size_t begin = 0;
                while (begin <= text.size())
                {
                    const size_t end = text.find(';', begin);
                    const std::string name = text.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
                    if (!name.empty())
                        names.push_back(name);
                    if (end == std::string::npos)
                        break;
                    begin = end + 1;
                }
            }
        }
        return names;
    }

    void writeFocusReport(const std::string &focus, const std::vector<std::vector<DWORD64> > &stacks, std::unordered_map<DWORD64, std::string> &names)
    {
        std::map<std::string, std::pair<int, int> > callees;   // inclusive, exclusive
        std::map<std::string, int> direct;
        std::map<std::string, int> callers;                    // the frame below the focus (its caller)
        int samples = 0;
        for (size_t i = 0; i < stacks.size(); ++i)
        {
            const std::vector<DWORD64> &stack = stacks[i];
            size_t at = stack.size();
            for (size_t f = stack.size(); f-- > 0;)
                if (nameOf(stack[f], names).find(focus) != std::string::npos)
                {
                    at = f;
                    break;
                }
            if (at == stack.size())
                continue;
            ++samples;
            ++direct[at == 0 ? std::string("(self)") : nameOf(stack[at - 1], names)];
            // the caller: the first frame below the focus with another name (a recursive or folded frame of the same name is skipped)
            const std::string focusName = nameOf(stack[at], names);
            size_t below = at + 1;
            while (below < stack.size() && nameOf(stack[below], names) == focusName)
                ++below;
            std::string chain = below < stack.size() ? nameOf(stack[below], names) : std::string("(none)");
            for (size_t up = below + 1; up < stack.size() && up < below + 3; ++up)
                chain += " < " + nameOf(stack[up], names);
            ++callers[chain];
            std::set<std::string> seen;
            for (size_t f = 0; f < at; ++f)
            {
                const std::string name = nameOf(stack[f], names);
                if (seen.insert(name).second)
                    ++callees[name].first;
                if (f == 0)
                    ++callees[name].second;
            }
            if (at == 0)
                ++callees["(self)"].second;
        }
        Log::write("[prof] focus %s: %d samples of %d", focus.c_str(), samples, static_cast<int>(stacks.size()));
        if (samples == 0)
            return;
        std::vector<std::pair<int, std::string> > list;
        for (std::map<std::string, int>::const_iterator i = direct.begin(); i != direct.end(); ++i)
            list.push_back(std::make_pair(i->second, i->first));
        std::sort(list.begin(), list.end(), [](const std::pair<int, std::string> &a, const std::pair<int, std::string> &b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        for (size_t i = 0; i < list.size() && i < 30; ++i)
            Log::write("[prof]   focus[%s] child %d %s", focus.c_str(), list[i].first, list[i].second.c_str());
        list.clear();
        for (std::map<std::string, int>::const_iterator i = callers.begin(); i != callers.end(); ++i)
            list.push_back(std::make_pair(i->second, i->first));
        std::sort(list.begin(), list.end(), [](const std::pair<int, std::string> &a, const std::pair<int, std::string> &b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        for (size_t i = 0; i < list.size() && i < 20; ++i)
            Log::write("[prof]   focus[%s] caller %d %s", focus.c_str(), list[i].first, list[i].second.c_str());
        std::vector<RuntimeProbe::ProfileEntry> entries;
        for (std::map<std::string, std::pair<int, int> >::const_iterator i = callees.begin(); i != callees.end(); ++i)
        {
            RuntimeProbe::ProfileEntry entry;
            entry.function = i->first;
            entry.inclusive = i->second.first;
            entry.exclusive = i->second.second;
            entries.push_back(entry);
        }
        std::sort(entries.begin(), entries.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) {
            return a.inclusive != b.inclusive ? a.inclusive > b.inclusive : a.function < b.function;
        });
        for (size_t i = 0; i < entries.size() && i < 60 && entries[i].inclusive > 0; ++i)
            Log::write("[prof]   focus[%s] incl %d %s", focus.c_str(), entries[i].inclusive, entries[i].function.c_str());
        std::sort(entries.begin(), entries.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) {
            return a.exclusive != b.exclusive ? a.exclusive > b.exclusive : a.function < b.function;
        });
        for (size_t i = 0; i < entries.size() && i < 40 && entries[i].exclusive > 0; ++i)
            Log::write("[prof]   focus[%s] excl %d %s", focus.c_str(), entries[i].exclusive, entries[i].function.c_str());
    }

    void writeFocusReports(const std::vector<std::vector<DWORD64> > &stacks, std::unordered_map<DWORD64, std::string> &names)
    {
        const std::vector<std::string> &focus = focusNames();
        for (size_t i = 0; i < focus.size(); ++i)
            writeFocusReport(focus[i], stacks, names);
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
    p.sampleTicks.clear();
    p.sampleTicks.reserve(4096);
    p.windows.clear();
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

    // The long frames of the region, the longest first: the functions of the samples inside each one.  The functions on the stack of nearly every sample
    // of the frame (the main loop's callers) are left out of the inclusive list unless they are the frame's own top: the list starts where the frame's work forks.
    if (!p.windows.empty())
    {
        std::vector<ProfilerState::Window> windows(p.windows);
        std::sort(windows.begin(), windows.end(), [](const ProfilerState::Window &a, const ProfilerState::Window &b) { return a.milliseconds > b.milliseconds; });
        if (windows.size() > 24)
            windows.resize(24);
        for (size_t w = 0; w < windows.size(); ++w)
        {
            std::map<std::string, std::pair<int, int> > frameCounts;
            int samples = 0;
            for (size_t i = 0; i < p.stacks.size() && i < p.sampleTicks.size(); ++i)
            {
                if (p.sampleTicks[i] < windows[w].begin || p.sampleTicks[i] > windows[w].end)
                    continue;
                ++samples;
                std::set<std::string> seen;
                for (size_t f = 0; f < p.stacks[i].size(); ++f)
                {
                    const std::string name = nameOf(p.stacks[i][f], names);
                    if (seen.insert(name).second)
                        ++frameCounts[name].first;
                    if (f == 0)
                        ++frameCounts[name].second;
                }
            }
            Log::write("[prof] long frame %s: %d samples", windows[w].label.c_str(), samples);
            if (samples == 0)
                continue;
            std::vector<RuntimeProbe::ProfileEntry> entries;
            for (std::map<std::string, std::pair<int, int> >::const_iterator i = frameCounts.begin(); i != frameCounts.end(); ++i)
            {
                RuntimeProbe::ProfileEntry entry;
                entry.function = i->first;
                entry.inclusive = i->second.first;
                entry.exclusive = i->second.second;
                entries.push_back(entry);
            }
            std::sort(entries.begin(), entries.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) {
                return a.inclusive != b.inclusive ? a.inclusive > b.inclusive : a.function < b.function;
            });
            size_t listed = 0;
            for (size_t i = 0; i < entries.size() && listed < 28; ++i)
            {
                if (entries[i].inclusive * 100 < samples * 3)
                    break;                                                      // under 3 % of the frame
                Log::write("[prof]   %s incl %5.1f%%  excl %5.1f%%  %s", windows[w].label.c_str(), 100.0 * entries[i].inclusive / samples,
                           100.0 * entries[i].exclusive / samples, entries[i].function.c_str());
                ++listed;
            }
            std::sort(entries.begin(), entries.end(), [](const RuntimeProbe::ProfileEntry &a, const RuntimeProbe::ProfileEntry &b) { return a.exclusive > b.exclusive; });
            for (size_t i = 0; i < entries.size() && i < 6 && entries[i].exclusive > 0; ++i)
                Log::write("[prof]   %s hot  %5.1f%%  %s", windows[w].label.c_str(), 100.0 * entries[i].exclusive / samples, entries[i].function.c_str());
        }
    }
    writeFocusReports(p.stacks, names);
    p.windows.clear();
    p.sampleTicks.clear();
    p.stacks.clear();
}

void RuntimeProbe::noteProfileWindow(const char *label, long long beginTicks, long long endTicks, double milliseconds)
{
    ProfilerState &p = profiler();
    if (!p.enabled || p.depth == 0 || !p.sampler || p.windows.size() >= 4096)
        return;
    ProfilerState::Window window;
    window.label = label ? label : "";
    window.begin = beginTicks;
    window.end = endTicks;
    window.milliseconds = milliseconds;
    p.windows.push_back(window);
}

int RuntimeProbe::getLastProfileSamples() { return profiler().lastSamples; }

std::vector<RuntimeProbe::ProfileEntry> RuntimeProbe::getLastProfile(size_t count)
{
    const std::vector<ProfileEntry> &report = profiler().lastReport;
    return std::vector<ProfileEntry>(report.begin(), report.begin() + static_cast<std::ptrdiff_t>(std::min(count, report.size())));
}
