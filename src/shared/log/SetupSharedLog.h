// SetupSharedLog.h -- sharedLog installation.
#ifndef SWG_LOG_SETUPSHAREDLOG_H
#define SWG_LOG_SETUPSHAREDLOG_H

#include <string>

class ConfigFile;

class SetupSharedLog
{
public:
    static void install(const ConfigFile *config, std::string const &procId, bool flushOnWrite = true);
    static bool isInstalled();

    // the report callbacks bound by install (exposed for tests)
    static void logReportLog(char const *message);
    static void logReportWarning(char const *message);
    static void logReportFatal(char const *message);
};

#endif
