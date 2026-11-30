// SetupSharedFoundation.cpp -- see SetupSharedFoundation.h for the install order.
#include "SetupSharedFoundation.h"
#include "ApplicationVersion.h"
#include "Clock.h"
#include "ConfigSharedFoundation.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Os.h"
#include "PerThreadData.h"
#include "Watcher.h"
#include "ConfigFile.h"

#include <cstdio>
#include <cstring>

namespace
{
    bool s_installed = false;
    bool s_ownsPerThreadData = false;
    bool s_demoMode = false;
    void (*s_crashReportInformationInstall)() = nullptr;   // CrashReportInformation::install, registered by the application
}

void SetupSharedFoundation::setCrashReportInformationInstall(void (*installFunction)())
{
    s_crashReportInformationInstall = installFunction;
}

// one set of defaults per kind of application: console, game, mfc
SetupSharedFoundation::Data::Data(Defaults defaults)
    : createWindow(false), windowName(nullptr), windowNormalIcon(nullptr), windowSmallIcon(nullptr), hInstance(nullptr),
      useWindowHandle(false), processMessagePump(true), windowHandle(nullptr), writeMiniDumps(false), clockUsesSleep(false),
      clockUsesRecalibrationThread(false), commandLine(nullptr), argc(0), argv(nullptr), configFile(nullptr),
      productRegistryKey(nullptr), frameRateLimit(0.0f), demoMode(false), verboseWarnings(false), lostFocusCallback(nullptr)
{
    if (defaults == D_game)
    {
        createWindow = true;
        clockUsesSleep = false;
        clockUsesRecalibrationThread = true;
    }
    // D_console and D_mfc: all zero except processMessagePump == 1 (matches: byte +0x15 = 1)
}

// ApplicationVersion owns the marker blob
const char *SetupSharedFoundation::getApplicationVersion() { return ApplicationVersion::getInternalVersion(); }
const char *SetupSharedFoundation::getApplicationVersionNumber() { return ApplicationVersion::getPublicVersion(); }

bool SetupSharedFoundation::isInstalled() { return s_installed; }

void SetupSharedFoundation::install(const Data &data, const ConfigFile *config)
{
    ConfigFile emptyConfig;
    const ConfigFile &cfg = config ? *config : emptyConfig;

    if (!PerThreadData::isThreadInstalled())
    {
        PerThreadData::install();
        s_ownsPerThreadData = true;
    }

    // data+0x1c (writeMiniDumps) -> : consumed only by the exception handler (src/shared/crashReport ExceptionHandler; ClientMain hands it the flag)

    FoundationDebug::setStrict(cfg.getKeyBool("SharedDebug", "strict", 0, false));

    ConfigSharedFoundation::Defaults defaults;
    defaults.frameRateLimit = data.frameRateLimit;
    defaults.demoMode = data.demoMode;
    defaults.verboseWarnings = data.verboseWarnings;
    ConfigSharedFoundation::install(cfg, defaults);
    s_demoMode = ConfigSharedFoundation::getDemoMode();
    FoundationDebug::setCallStackDepths(ConfigSharedFoundation::getFatalCallStackDepth(),
                                        ConfigSharedFoundation::getWarningCallStackDepth());

    if (ConfigSharedFoundation::getCauseAccessViolation())
        Warning("UNIMPLEMENTED: SharedFoundation causeAccessViolation self-test (original writes to address 0) is not performed");

    MemoryBlockManager::install(ConfigSharedFoundation::getMemoryBlockManagerDebugDumpOnRemove());
    Clock::install(data.clockUsesSleep, data.clockUsesRecalibrationThread);
    if (s_crashReportInformationInstall)
        s_crashReportInformationInstall();                  // CrashReportInformation::install (its exit chain entry)
    PersistentCrcString::install();
    CrcLowerString::install();
    WatchedByList::install();

    // createWindow ? Os::installWindow(hInstance, windowName, icons) : (useWindowHandle ? Os::install(window, pump flag) : Os::install)
    if (data.createWindow)
        Os::installWindow(data.hInstance, data.windowName, data.windowNormalIcon, data.windowSmallIcon);
    else if (data.useWindowHandle)
        Os::installWithWindowHandle(data.windowHandle, data.processMessagePump);
    else
        Os::install();

    char line[256];
    std::snprintf(line, sizeof(line), "%s: %s\n", Os::getShortProgramName(), getApplicationVersion());
    FoundationDebug::appendFatalPreamble(line);

    s_installed = true;
}

void SetupSharedFoundation::remove()
{
    ExitChain::quit();
    if (!s_demoMode && FoundationDebug::getWarningCount() != 0)
        FoundationDebug::reportf(0x23, "%d warnings logged", FoundationDebug::getWarningCount());   // Report::setFlags(0x23)
    if (s_ownsPerThreadData)
    {
        PerThreadData::remove();
        s_ownsPerThreadData = false;
    }
    s_installed = false;
}
