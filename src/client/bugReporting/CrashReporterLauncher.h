// CrashReporterLauncher.h -- starts the external CrashReporter_r.exe watchdog and stops it again.
#ifndef SWG_CLIENT_BUGREPORTING_CRASHREPORTERLAUNCHER_H
#define SWG_CLIENT_BUGREPORTING_CRASHREPORTERLAUNCHER_H

#include <string>

class CrashReporterLauncher
{
public:
    static bool start();
    static void terminate(unsigned exitCode);
    static unsigned long getProcessId();
    static std::string buildCommandLine(const char *eventName, unsigned long processId);   // the sprintf
    static std::string buildEventName(unsigned long processId);  // the first sprintf
};

#endif
