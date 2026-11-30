// CrashReporterStub.cpp -- stand-in for CrashReporter_r.exe in bugreporting_unit_test.
// It does what the real reporter is expected to do after start-up: parse "-v <event name>", open that named event and signal it, so that
// CrashReporterLauncher::start sees the reporter as started.  Its command line is recorded in "crashreporter_stub_args.txt" in the
// working directory.  The stub then waits (so that the test can TerminateProcess it through CrashReporterLauncher::terminate).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

int main(int argc, char **argv)
{
    FILE *log = std::fopen("crashreporter_stub_args.txt", "wb");
    if (log)
    {
        std::fputs(GetCommandLineA(), log);
        std::fclose(log);
    }
    const char *eventName = 0;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "-v") == 0)
            eventName = argv[i + 1];
    if (eventName)
    {
        HANDLE event = OpenEventA(EVENT_MODIFY_STATE, FALSE, eventName);
        if (event)
        {
            SetEvent(event);
            CloseHandle(event);
        }
    }
    Sleep(60000);
    return 0;
}
