// InstallTimer.h -- sharedDebug InstallTimer: scoped timer that logs "InstallTimer:  <seconds> <bytes> <description>" for every Setup*::install.
#ifndef SWG_DIAGNOSTICS_INSTALLTIMER_H
#define SWG_DIAGNOSTICS_INSTALLTIMER_H

#include "PerformanceTimer.h"

class ConfigFile;

class InstallTimer
{
public:
    static void checkConfigFile(const ConfigFile *config);
    static void enable();
    static bool isEnabled();
    static void setMemoryUsageSource(unsigned long (*getBytes)());         // stands for (nullptr -> always 0)
    static int  getIndent();
    static void resetIndent();                                             // test isolation

    explicit InstallTimer(char const *description);
    ~InstallTimer();
    void manualExit();

private:
    InstallTimer(InstallTimer const &);
    InstallTimer &operator=(InstallTimer const &);

    char const      *m_description;                    // +0x00
    PerformanceTimer m_performanceTimer;                // +0x08
    unsigned long    m_startingNumberOfBytesAllocated;  // +0x18
};

#endif
