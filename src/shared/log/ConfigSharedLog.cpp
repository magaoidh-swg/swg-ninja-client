// ConfigSharedLog.cpp -- see ConfigSharedLog.h.
#include "ConfigSharedLog.h"

#include "DiagnosticsConfig.h"

#include <string>
#include <vector>

namespace
{
    int ms_logNetQueueSize = 0;
    int ms_logNetReconnectTimeMs = 0;
    bool ms_logReportLogs = false;
    bool ms_logReportWarnings = false;
    bool ms_logReportFatals = false;
    bool ms_logStderr = false;
    std::vector<std::string> ms_logTargets;  // 84 / 88 (the ConfigFile owns the strings in the original)
    const ConfigFile *ms_config = nullptr;
}

void ConfigSharedLog::install(const ConfigFile *config)
{
    ms_config = config;
    ms_logNetQueueSize = DiagnosticsConfig::getKeyInt(config, "SharedLog", "logNetQueueSize", 2000);
    ms_logNetReconnectTimeMs = DiagnosticsConfig::getKeyInt(config, "SharedLog", "logNetReconnectTimeMs", 10000);
    ms_logReportLogs = DiagnosticsConfig::getKeyBool(config, "SharedLog", "logReportLogs", false);
    ms_logReportWarnings = DiagnosticsConfig::getKeyBool(config, "SharedLog", "logReportWarnings", true);
    ms_logReportFatals = DiagnosticsConfig::getKeyBool(config, "SharedLog", "logReportFatals", true);
    ms_logStderr = DiagnosticsConfig::getKeyBool(config, "SharedLog", "logStderr", false);

    int index = 0;
    std::string result;
    while (DiagnosticsConfig::getKeyString(config, "SharedLog", "logTarget", index++, result))
        ms_logTargets.push_back(result);
}

int ConfigSharedLog::getLogNetQueueSize() { return ms_logNetQueueSize; }
int ConfigSharedLog::getLogNetReconnectTimeMs() { return ms_logNetReconnectTimeMs; }
bool ConfigSharedLog::getLogReportLogs() { return ms_logReportLogs; }
bool ConfigSharedLog::getLogReportWarnings() { return ms_logReportWarnings; }
bool ConfigSharedLog::getLogReportFatals() { return ms_logReportFatals; }
bool ConfigSharedLog::getLogStderr() { return ms_logStderr; }
int ConfigSharedLog::getNumberOfLogTargets() { return static_cast<int>(ms_logTargets.size()); }
char const *ConfigSharedLog::getLogTarget(int index)
{
    return (index >= 0 && index < getNumberOfLogTargets()) ? ms_logTargets[static_cast<size_t>(index)].c_str() : nullptr;
}

const ConfigFile *ConfigSharedLog::getConfigFile() { return ms_config; }

void ConfigSharedLog::reset()
{
    ms_logNetQueueSize = 0;
    ms_logNetReconnectTimeMs = 0;
    ms_logReportLogs = ms_logReportWarnings = ms_logReportFatals = ms_logStderr = false;
    ms_logTargets.clear();
    ms_config = nullptr;
}
