// InstallTimer.cpp -- see InstallTimer.h.
#include "InstallTimer.h"

#include "DiagnosticsConfig.h"
#include "Report.h"

#include <cstddef>

namespace
{
    bool ms_enabled = false;
    int  ms_indent = 1;
    unsigned long (*ms_getBytes)() = nullptr;

    unsigned long bytesAllocated() { return ms_getBytes ? ms_getBytes() : 0ul; }
}

void InstallTimer::checkConfigFile(const ConfigFile *config)
{
    ms_enabled = DiagnosticsConfig::getKeyBool(config, "SharedDebug/InstallTimer", "enabled", false);
}

void InstallTimer::enable() { ms_enabled = true; }
bool InstallTimer::isEnabled() { return ms_enabled; }
void InstallTimer::setMemoryUsageSource(unsigned long (*getBytes)()) { ms_getBytes = getBytes; }
int  InstallTimer::getIndent() { return ms_indent; }
void InstallTimer::resetIndent() { ms_indent = 1; }

InstallTimer::InstallTimer(char const *description)
: m_description(description), m_performanceTimer(), m_startingNumberOfBytesAllocated(bytesAllocated())
{
    m_performanceTimer.start();
    ++ms_indent;
}

InstallTimer::~InstallTimer()
{
    manualExit();
}

void InstallTimer::manualExit()
{
    if (m_description)
    {
        m_performanceTimer.stop();
        const unsigned long endingNumberOfBytesAllocated = bytesAllocated();
        --ms_indent;
        if (ms_enabled)
        {
            Report::setFlags(Report::RF_print | Report::RF_log);
            Report::printf("InstallTimer:%*c%6.4f %d %s\n", ms_indent * 2, ' ', static_cast<double>(m_performanceTimer.getElapsedTime()),
                           static_cast<int>(endingNumberOfBytesAllocated - m_startingNumberOfBytesAllocated), m_description);
        }
        m_description = nullptr;
    }
}
