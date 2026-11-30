// ConfigSharedTerrain.cpp -- see ConfigSharedTerrain.h.
#include "ConfigSharedTerrain.h"

#include "ConfigFile.h"

namespace
{
    int s_maximumNumberOfChunksAllowed = 0;     // bss: 0 until install
    bool s_disableGetHeight = false;
    bool s_debugReportInstall = false;
    bool s_debugReportLogPrint = false;
    bool s_disableFloraCaching = false;
    float s_maximumValidHeightInMeters = 0.0f;
}

void ConfigSharedTerrain::install(const ConfigFile &config)
{
    s_maximumNumberOfChunksAllowed = config.getKeyInt("SharedTerrain", "maximumNumberOfChunksAllowed", 0, 0xa000);
    s_disableGetHeight = config.getKeyBool("SharedTerrain", "disableGetHeight", 0, false);
    s_debugReportInstall = config.getKeyBool("SharedTerrain", "debugReportInstall", 0, false);
    s_debugReportLogPrint = config.getKeyBool("SharedTerrain", "debugReportLogPrint", 0, false);
    s_disableFloraCaching = config.getKeyBool("SharedTerrain", "disableFloraCaching", 0, false);
    s_maximumValidHeightInMeters = config.getKeyFloat("SharedTerrain", "maximumValidHeightInMeters", 0, 16000.0f);
}

void ConfigSharedTerrain::resetToDefaults()
{
    s_maximumNumberOfChunksAllowed = 0;
    s_disableGetHeight = false;
    s_debugReportInstall = false;
    s_debugReportLogPrint = false;
    s_disableFloraCaching = false;
    s_maximumValidHeightInMeters = 0.0f;
}

void ConfigSharedTerrain::setDisableGetHeight(bool disable) { s_disableGetHeight = disable; }
void ConfigSharedTerrain::setDisableFloraCaching(bool disable) { s_disableFloraCaching = disable; }
void ConfigSharedTerrain::setMaximumValidHeightInMeters(float meters) { s_maximumValidHeightInMeters = meters; }
void ConfigSharedTerrain::setMaximumNumberOfChunksAllowed(int count) { s_maximumNumberOfChunksAllowed = count; }

int ConfigSharedTerrain::getMaximumNumberOfChunksAllowed() { return s_maximumNumberOfChunksAllowed; }
bool ConfigSharedTerrain::getDisableGetHeight() { return s_disableGetHeight; }
bool ConfigSharedTerrain::getDebugReportInstall() { return s_debugReportInstall; }
bool ConfigSharedTerrain::getDebugReportLogPrint() { return s_debugReportLogPrint; }
bool ConfigSharedTerrain::getDisableFloraCaching() { return s_disableFloraCaching; }
float ConfigSharedTerrain::getMaximumValidHeightInMeters() { return s_maximumValidHeightInMeters; }
