// ConfigSharedTerrain.h -- the [SharedTerrain] section of the client configuration.
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_CONFIGSHAREDTERRAIN_H
#define SWG_SHARED_TERRAIN_APPEARANCE_CONFIGSHAREDTERRAIN_H

class ConfigFile;

class ConfigSharedTerrain
{
public:
    static void install(const ConfigFile &config);
    static void resetToDefaults();                   // the values a freshly started process has before install (test support)
    // test support: the settings are read-only in the original (written once by install); the tests flip single values
    static void setDisableGetHeight(bool disable);
    static void setDisableFloraCaching(bool disable);
    static void setMaximumValidHeightInMeters(float meters);
    static void setMaximumNumberOfChunksAllowed(int count);

    static int getMaximumNumberOfChunksAllowed();
    static bool getDisableGetHeight();
    static bool getDebugReportInstall();
    static bool getDebugReportLogPrint();
    static bool getDisableFloraCaching();
    static float getMaximumValidHeightInMeters();
};

#endif
