// ConfigSharedLog.h -- [SharedLog] configuration values.
#ifndef SWG_LOG_CONFIGSHAREDLOG_H
#define SWG_LOG_CONFIGSHAREDLOG_H

class ConfigFile;

class ConfigSharedLog
{
public:
    static void install(const ConfigFile *config);

    static int         getLogNetQueueSize();
    static int         getLogNetReconnectTimeMs();
    static bool        getLogReportLogs();
    static bool        getLogReportWarnings();
    static bool        getLogReportFatals();
    static bool        getLogStderr();
    static int         getNumberOfLogTargets();
    static char const *getLogTarget(int index);          // nullptr when out of range

    // reconstruction-only
    static const ConfigFile *getConfigFile();            // the ConfigFile handed to install (LogManager::registerObserverType rereads "logTarget<n>" through it)
    static void reset();                                 // back to the pre-install state (test isolation)
};

#endif
