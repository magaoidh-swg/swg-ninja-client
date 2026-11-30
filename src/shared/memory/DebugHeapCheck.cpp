// see DebugHeapCheck.h
#include "DebugHeapCheck.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    std::atomic<DebugHeapCheck::Output> s_output(nullptr);
    std::atomic<bool> s_installed(false);
    std::atomic<int>  s_reports(0);
    std::atomic<int>  s_failedChecks(0);
    std::atomic<int>  s_checks(0);
    bool s_delayAll = false;
    bool s_checkEverywhere = false;                           // the periodic check for the whole run ("global"), else only inside the teardowns
    unsigned long s_frequency = 0;
    int  s_reportsAtTeardownStart = 0;
#ifdef _DEBUG
    _CrtMemState s_teardownStart;
#endif

    void emit(const char *line)
    {
        const DebugHeapCheck::Output output = s_output.load();
        if (output)
            output(line);
        else
        {
            std::fputs(line, stderr);
            std::fputs("\n", stderr);
        }
    }

#ifdef _DEBUG
    // the frequency field of _CrtSetDbgFlag (the upper 16 bits; 1 = _CRTDBG_CHECK_ALWAYS_DF) set or cleared
    void setPeriodicCheck(bool on)
    {
        int flags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) & 0x0000ffff & ~_CRTDBG_CHECK_ALWAYS_DF;
        if (on && s_frequency == 1)
            flags |= _CRTDBG_CHECK_ALWAYS_DF;
        else if (on && s_frequency > 1)
            flags |= static_cast<int>(s_frequency << 16);
        _CrtSetDbgFlag(flags);
    }

    thread_local int t_inHook = 0;

    // _CrtSetReportHook2: called for every CRT debug report (the heap checks report through it).  It must not allocate (the heap lock may be held): the text goes to
    // stderr (ClientMain pipes stderr into the log on its own thread) and the debugger.
    int __cdecl reportHook(int reportType, char *message, int *returnValue)
    {
        if (t_inHook)
            return FALSE;
        ++t_inHook;
        s_reports.fetch_add(1);
        char line[1100];
        const char *kind = reportType == _CRT_WARN ? "WARN" : (reportType == _CRT_ERROR ? "ERROR" : "ASSERT");
        std::snprintf(line, sizeof(line), "[heapcheck] REPORT %s: %s", kind, message ? message : "");
        size_t n = std::strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            line[--n] = 0;
        std::fputs(line, stderr);
        std::fputs("\n", stderr);
        std::fflush(stderr);
        OutputDebugStringA(line);
        OutputDebugStringA("\n");
        if (returnValue)
            *returnValue = 0;                                 // no debugger break
        --t_inHook;
        return TRUE;                                          // handled: no dialog, no second print
    }
#endif
}

void DebugHeapCheck::setOutput(Output output) { s_output = output; }

bool DebugHeapCheck::install(const char *setting)
{
    if (!setting || !*setting || s_installed.load())
        return s_installed.load();
#ifdef _DEBUG
    unsigned long frequency = 1024;
    if (setting[0] >= '0' && setting[0] <= '9')
        frequency = std::strtoul(setting, nullptr, 10);
    if (frequency > 0xffff)
        frequency = 0xffff;
    s_frequency = frequency;
    s_delayAll = std::strstr(setting, "delayall") != nullptr;
    s_checkEverywhere = std::strstr(setting, "global") != nullptr;
    int flags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_ALLOC_MEM_DF;
    if (s_delayAll)
        flags |= _CRTDBG_DELAY_FREE_MEM_DF;
    _CrtSetDbgFlag(flags);
    setPeriodicCheck(s_checkEverywhere);
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, &reportHook);
    s_installed = true;
    char line[240];
    std::snprintf(line, sizeof(line), "[heapcheck] installed: _CrtCheckMemory every %lu heap calls %s, the whole heap at the end of every teardown, freed blocks kept %s",
                  frequency, s_checkEverywhere ? "for the whole run" : "inside the teardowns", s_delayAll ? "for the whole run" : "from each teardown on");
    emit(line);
    return true;
#else
    emit("[heapcheck] not available: this is a Release build (the CRT debug heap exists only in Debug builds)");
    return false;
#endif
}

bool DebugHeapCheck::isInstalled() { return s_installed.load(); }

void DebugHeapCheck::beginTeardown(const char *what)
{
    if (!s_installed.load())
        return;
#ifdef _DEBUG
    _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_DELAY_FREE_MEM_DF);
    setPeriodicCheck(true);
    _CrtMemCheckpoint(&s_teardownStart);
    s_reportsAtTeardownStart = s_reports.load();
    char line[300];
    std::snprintf(line, sizeof(line), "[heapcheck] %s: teardown begins (%Iu bytes in %Iu normal blocks; freed blocks are kept)", what ? what : "?",
                  s_teardownStart.lSizes[_NORMAL_BLOCK], s_teardownStart.lCounts[_NORMAL_BLOCK]);
    emit(line);
#else
    (void)what;
#endif
}

bool DebugHeapCheck::endTeardown(const char *what)
{
    if (!s_installed.load())
        return true;
#ifdef _DEBUG
    const bool ok = checkNow(what);
    _CrtMemState end;
    _CrtMemCheckpoint(&end);
    const int reports = s_reports.load() - s_reportsAtTeardownStart;
    char line[400];
    std::snprintf(line, sizeof(line), "[heapcheck] %s: teardown ended, heap %s, %d reports during the teardown; %Iu normal blocks (%Iu bytes) before, %Iu (%Iu bytes) after",
                  what ? what : "?", ok ? "OK" : "DAMAGED", reports, s_teardownStart.lCounts[_NORMAL_BLOCK], s_teardownStart.lSizes[_NORMAL_BLOCK],
                  end.lCounts[_NORMAL_BLOCK], end.lSizes[_NORMAL_BLOCK]);
    emit(line);
    if (!s_delayAll)
        _CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) & ~_CRTDBG_DELAY_FREE_MEM_DF);
    setPeriodicCheck(s_checkEverywhere);
    return ok && reports == 0;
#else
    (void)what;
    return true;
#endif
}

bool DebugHeapCheck::checkNow(const char *what)
{
    if (!s_installed.load())
        return true;
#ifdef _DEBUG
    s_checks.fetch_add(1);
    const bool ok = _CrtCheckMemory() != FALSE;
    if (!ok)
    {
        s_failedChecks.fetch_add(1);
        char line[300];
        std::snprintf(line, sizeof(line), "[heapcheck] REPORT %s: _CrtCheckMemory failed", what ? what : "?");
        emit(line);
    }
    return ok;
#else
    (void)what;
    return true;
#endif
}

void DebugHeapCheck::finish()
{
    if (!s_installed.load())
        return;
    checkNow("exit");
    char line[200];
    std::snprintf(line, sizeof(line), "[heapcheck] summary: %d reports, %d failed checks, %d checks", s_reports.load(), s_failedChecks.load(), s_checks.load());
    emit(line);
}

int DebugHeapCheck::getReportCount() { return s_reports.load(); }
int DebugHeapCheck::getFailedCheckCount() { return s_failedChecks.load(); }
int DebugHeapCheck::getCheckCount() { return s_checks.load(); }
