// SetupSharedLog.cpp -- see SetupSharedLog.h.
#include "SetupSharedLog.h"

#include "ConfigSharedLog.h"
#include "FileLogObserver.h"
#include "InstallTimer.h"
#include "LogManager.h"
#include "NetLogObserver.h"
#include "Report.h"

namespace
{
    bool ms_installed = false;
    const std::string cms_reportLogChannel("reportLog");
    const std::string cms_reportWarningChannel("warning");
    const std::string cms_reportFatalChannel("fatal");
}

void SetupSharedLog::logReportLog(char const *message)
{
    LogManager::setArgs(cms_reportLogChannel);
    LogManager::log("%s", message);
}

void SetupSharedLog::logReportWarning(char const *message)
{
    LogManager::setArgs(cms_reportWarningChannel);
    LogManager::log("%s", message);
}

void SetupSharedLog::logReportFatal(char const *message)
{
    LogManager::setArgs(cms_reportFatalChannel);
    LogManager::log("%s", message);
}

void SetupSharedLog::install(const ConfigFile *config, std::string const &procId, bool flushOnWrite)
{
    InstallTimer const installTimer("SetupSharedLog::install");

    ms_installed = true;

    ConfigSharedLog::install(config);
    LogManager::install(procId, flushOnWrite);
    FileLogObserver::install();
    NetLogObserver::install();

    if (ConfigSharedLog::getLogReportLogs())
        Report::bindLogCallback(&SetupSharedLog::logReportLog);
    if (ConfigSharedLog::getLogReportWarnings())
        Report::bindWarningCallback(&SetupSharedLog::logReportWarning);
    if (ConfigSharedLog::getLogReportFatals())
        Report::bindFatalCallback(&SetupSharedLog::logReportFatal);
}

bool SetupSharedLog::isInstalled() { return ms_installed; }
