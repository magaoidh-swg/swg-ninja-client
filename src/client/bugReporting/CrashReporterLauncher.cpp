// CrashReporterLauncher.cpp -- see CrashReporterLauncher.h.
#include "CrashReporterLauncher.h"

#include "ClientBugReporting.h"
#include "Fatal.h"
#include "Os.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{
    DWORD ms_processId;
}

unsigned long CrashReporterLauncher::getProcessId() { return ms_processId; }

std::string CrashReporterLauncher::buildEventName(unsigned long processId)
{
    char buffer[0x104];
    _snprintf_s(buffer, sizeof(buffer), _TRUNCATE, "%s_%d", Os::getShortProgramName(), static_cast<int>(processId));
    return buffer;
}

std::string CrashReporterLauncher::buildCommandLine(const char *eventName, unsigned long processId)
{
    char buffer[0x104];
    _snprintf_s(buffer, sizeof(buffer), _TRUNCATE, "%s -e %s -i %d -v %s -s %s -p %s -t %s -f %s", ClientBugReporting::getCrashReporterExeName(),
                Os::getShortProgramName(), static_cast<int>(processId), eventName, ClientBugReporting::getSmtpServer(), ClientBugReporting::getSmtpPort(),
                ClientBugReporting::getEmailAddress(), ClientBugReporting::getFromEmailAddress());
    return buffer;
}

bool CrashReporterLauncher::start()
{
    bool result = false;
    if (ms_processId != 0)
        Fatal("CrashReporter already started");

    std::string const eventName = buildEventName(GetCurrentProcessId());
    HANDLE const event = CreateEventA(0, TRUE, FALSE, eventName.c_str());
    if (!event)
    {
        Fatal("startCrashReporter CreateEvent failed");
        return result;
    }

    PROCESS_INFORMATION processInfo;
    processInfo.hProcess = 0;
    processInfo.hThread = 0;
    processInfo.dwProcessId = 0;
    processInfo.dwThreadId = 0;
    STARTUPINFOA startupInfo;
    std::memset(&startupInfo, 0, sizeof(startupInfo));
    startupInfo.cb = 0x44;

    char commandLine[0x104];
    std::string const command = buildCommandLine(eventName.c_str(), GetCurrentProcessId());
    std::strncpy(commandLine, command.c_str(), sizeof(commandLine) - 1);
    commandLine[sizeof(commandLine) - 1] = 0;

    if (CreateProcessA(0, commandLine, 0, 0, FALSE, 0x08000000, 0, 0, &startupInfo, &processInfo))
    {
        if (WaitForSingleObject(event, 10000) == WAIT_OBJECT_0)
        {
            ms_processId = processInfo.dwProcessId;
            CloseHandle(processInfo.hThread);
            CloseHandle(processInfo.hProcess);
            SetErrorMode(SEM_NOGPFAULTERRORBOX);
            result = true;
            CloseHandle(event);
            return result;
        }
        Warning("startCrashReporter: exe did not start properly");
        CloseHandle(event);
        return result;
    }
    Warning("startCrashReporter: exe not found [%s]", ClientBugReporting::getCrashReporterExeName());
    CloseHandle(event);
    return result;
}

void CrashReporterLauncher::terminate(unsigned exitCode)
{
    if (ms_processId != 0)
    {
        HANDLE const process = OpenProcess(PROCESS_TERMINATE, FALSE, ms_processId);
        if (process)
        {
            TerminateProcess(process, exitCode);
            CloseHandle(process);
        }
        ms_processId = 0;
        SetErrorMode(0);
    }
}
