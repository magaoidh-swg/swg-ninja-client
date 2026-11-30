// ConfigSharedFoundation.cpp -- see ConfigSharedFoundation.h (install + getters).
#include "ConfigSharedFoundation.h"
#include "ConfigFile.h"

namespace
{
    struct Values
    {
        // the order and the defaults follow the original's assignments
        bool  noExceptionHandling = false;
        bool  fpuExceptionPrecision = false;
        bool  fpuExceptionUnderflow = false;
        bool  fpuExceptionOverflow = false;
        bool  fpuExceptionZeroDivide = false;
        bool  fpuExceptionDenormal = false;
        bool  fpuExceptionInvalid = false;
        bool  demoMode = false;
        float frameRateLimit = 0.0f;                          // from Defaults, not from the config file
        float minFrameRate = 1.0f;
        bool  useRemoteDebug = false;
        int   defaultRemoteDebugPort = 4445;
        bool  profilerExpandAllBranches = false;
        bool  memoryManagerReportAllocations = true;
        bool  memoryManagerReportOnOutOfMemory = true;
        bool  memoryBlockManagerDebugDumpOnRemove = false;
        int   fatalCallStackDepth = 32;
        int   warningCallStackDepth = -1;
        bool  lookUpCallStackNames = true;
        int   processPriority = 0;
        bool  verboseHardwareLogging = false;
        bool  verboseWarnings = false;
        bool  causeAccessViolation = false;
        float debugReportLongFrameTime = 0.25f;
    };

    Values s_values;
    const char *const kSection = "SharedFoundation";
}

void ConfigSharedFoundation::install(const ConfigFile &c, const Defaults &d)
{
    Values v;
    v.noExceptionHandling = c.getKeyBool(kSection, "noExceptionHandling", 0, false);
    v.fpuExceptionPrecision = c.getKeyBool(kSection, "fpuExceptionPrecision", 0, false);
    v.fpuExceptionUnderflow = c.getKeyBool(kSection, "fpuExceptionUnderflow", 0, false);
    v.fpuExceptionOverflow = c.getKeyBool(kSection, "fpuExceptionOverflow", 0, false);
    v.fpuExceptionZeroDivide = c.getKeyBool(kSection, "fpuExceptionZeroDivide", 0, false);
    v.fpuExceptionDenormal = c.getKeyBool(kSection, "fpuExceptionDenormal", 0, false);
    v.fpuExceptionInvalid = c.getKeyBool(kSection, "fpuExceptionInvalid", 0, false);
    v.demoMode = c.getKeyBool(kSection, "demoMode", 0, d.demoMode);
    v.frameRateLimit = d.frameRateLimit;
    v.minFrameRate = c.getKeyFloat(kSection, "minFrameRate", 0, 1.0f);
    v.useRemoteDebug = c.getKeyBool(kSection, "useRemoteDebug", 0, false);
    v.defaultRemoteDebugPort = c.getKeyInt(kSection, "defaultRemoteDebugPort", 0, 4445);
    v.profilerExpandAllBranches = c.getKeyBool(kSection, "profilerExpandAllBranches", 0, false);
    v.memoryManagerReportAllocations = c.getKeyBool(kSection, "memoryManagerReportAllocations", 0, true);
    v.memoryManagerReportOnOutOfMemory = c.getKeyBool(kSection, "memoryManagerReportOnOutOfMemory", 0, true);
    v.memoryBlockManagerDebugDumpOnRemove = c.getKeyBool(kSection, "memoryBlockManagerDebugDumpOnRemove", 0, false);
    v.fatalCallStackDepth = c.getKeyInt(kSection, "fatalCallStackDepth", 0, 32);
    v.warningCallStackDepth = c.getKeyInt(kSection, "warningCallStackDepth", 0, -1);
    v.lookUpCallStackNames = c.getKeyBool(kSection, "lookUpCallStackNames", 0, true);
    v.processPriority = c.getKeyInt(kSection, "processPriority", 0, 0);
    v.verboseHardwareLogging = c.getKeyBool(kSection, "verboseHardwareLogging", 0, false);
    v.verboseWarnings = c.getKeyBool(kSection, "verboseWarnings", 0, d.verboseWarnings);
    v.causeAccessViolation = c.getKeyBool(kSection, "causeAccessViolation", 0, false);
    v.debugReportLongFrameTime = c.getKeyFloat(kSection, "debugReportLongFrameTime", 0, 0.25f);
    s_values = v;
}

void ConfigSharedFoundation::installDefaults(const Defaults &d)
{
    ConfigFile empty;
    install(empty, d);
}

bool  ConfigSharedFoundation::getNoExceptionHandling() { return s_values.noExceptionHandling; }
bool  ConfigSharedFoundation::getFpuExceptionPrecision() { return s_values.fpuExceptionPrecision; }
bool  ConfigSharedFoundation::getFpuExceptionUnderflow() { return s_values.fpuExceptionUnderflow; }
bool  ConfigSharedFoundation::getFpuExceptionOverflow() { return s_values.fpuExceptionOverflow; }
bool  ConfigSharedFoundation::getFpuExceptionZeroDivide() { return s_values.fpuExceptionZeroDivide; }
bool  ConfigSharedFoundation::getFpuExceptionDenormal() { return s_values.fpuExceptionDenormal; }
bool  ConfigSharedFoundation::getFpuExceptionInvalid() { return s_values.fpuExceptionInvalid; }
bool  ConfigSharedFoundation::getDemoMode() { return s_values.demoMode; }
float ConfigSharedFoundation::getFrameRateLimit() { return s_values.frameRateLimit; }
float ConfigSharedFoundation::getMinFrameRate() { return s_values.minFrameRate; }
bool  ConfigSharedFoundation::getUseRemoteDebug() { return s_values.useRemoteDebug; }
int   ConfigSharedFoundation::getDefaultRemoteDebugPort() { return s_values.defaultRemoteDebugPort; }
bool  ConfigSharedFoundation::getProfilerExpandAllBranches() { return s_values.profilerExpandAllBranches; }
bool  ConfigSharedFoundation::getMemoryManagerReportAllocations() { return s_values.memoryManagerReportAllocations; }
bool  ConfigSharedFoundation::getMemoryManagerReportOnOutOfMemory() { return s_values.memoryManagerReportOnOutOfMemory; }
bool  ConfigSharedFoundation::getMemoryBlockManagerDebugDumpOnRemove() { return s_values.memoryBlockManagerDebugDumpOnRemove; }
int   ConfigSharedFoundation::getFatalCallStackDepth() { return s_values.fatalCallStackDepth; }
int   ConfigSharedFoundation::getWarningCallStackDepth() { return s_values.warningCallStackDepth; }
bool  ConfigSharedFoundation::getLookUpCallStackNames() { return s_values.lookUpCallStackNames; }
int   ConfigSharedFoundation::getProcessPriority() { return s_values.processPriority; }
bool  ConfigSharedFoundation::getVerboseHardwareLogging() { return s_values.verboseHardwareLogging; }
bool  ConfigSharedFoundation::getVerboseWarnings() { return s_values.verboseWarnings; }
void  ConfigSharedFoundation::setVerboseWarnings(bool enable) { s_values.verboseWarnings = enable; }
bool  ConfigSharedFoundation::getCauseAccessViolation() { return s_values.causeAccessViolation; }
float ConfigSharedFoundation::getDebugReportLongFrameTime() { return s_values.debugReportLongFrameTime; }
