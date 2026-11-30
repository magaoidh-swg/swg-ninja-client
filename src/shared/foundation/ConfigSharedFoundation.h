// ConfigSharedFoundation.h -- [SharedFoundation] configuration values.
#ifndef SWG_FOUNDATION_CONFIGSHAREDFOUNDATION_H
#define SWG_FOUNDATION_CONFIGSHAREDFOUNDATION_H

class ConfigFile;

class ConfigSharedFoundation
{
public:
    struct Defaults
    {
        Defaults() : frameRateLimit(0.0f), demoMode(false), verboseWarnings(false) {}
        float frameRateLimit;    // Setup Data +0x34
        bool  demoMode;          // Setup Data +0x38
        bool  verboseWarnings;   // Setup Data +0x39
    };

    static void install(const ConfigFile &config, const Defaults &defaults);
    static void installDefaults(const Defaults &defaults);                      // same state as install() with an empty ConfigFile

    static bool  getNoExceptionHandling();
    static bool  getFpuExceptionPrecision();
    static bool  getFpuExceptionUnderflow();
    static bool  getFpuExceptionOverflow();
    static bool  getFpuExceptionZeroDivide();
    static bool  getFpuExceptionDenormal();
    static bool  getFpuExceptionInvalid();
    static bool  getDemoMode();
    static float getFrameRateLimit();
    static float getMinFrameRate();
    static bool  getUseRemoteDebug();
    static int   getDefaultRemoteDebugPort();
    static bool  getProfilerExpandAllBranches();
    static bool  getMemoryManagerReportAllocations();
    static bool  getMemoryManagerReportOnOutOfMemory();
    static bool  getMemoryBlockManagerDebugDumpOnRemove();
    static int   getFatalCallStackDepth();
    static int   getWarningCallStackDepth();
    static bool  getLookUpCallStackNames();
    static int   getProcessPriority();
    static bool  getVerboseHardwareLogging();
    static bool  getVerboseWarnings();
    static void  setVerboseWarnings(bool enable);
    static bool  getCauseAccessViolation();
    static float getDebugReportLongFrameTime();
};

#endif
