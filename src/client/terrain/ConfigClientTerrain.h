// ConfigClientTerrain::install and the getters
// ConfigClientTerrain.h -- the [ClientTerrain] config section, read once by SetupClientTerrain::install.
//
#ifndef SWG_CLIENT_TERRAIN_CONFIGCLIENTTERRAIN_H
#define SWG_CLIENT_TERRAIN_CONFIGCLIENTTERRAIN_H

class ConfigFile;

class ConfigClientTerrain
{
public:
    static void install(const ConfigFile &config);

    static bool  getUseOcclusion();
    static bool  getUseClientServerProceduralTerrain();
    static float getHighLevelOfDetailThreshold();
    static bool  getTerrainMultiThreaded();
    static bool  getRadialFloraSortFrontToBack();
    static float getThreshold();
    static bool  getShowChunkExtents();
    static bool  getHeightBiasDisabled();
    static int   getHeightBiasMax();
    static float getHeightBiasFactor();
    static bool  getEnableFlora();
    static bool  getPreloadGroups();
    static bool  getUseRealGeometryForOcclusion();
    static bool  getDisableTerrainClouds();
    static float getEnvironmentStartTime();
    static float getEnvironmentNormalizedStartTime();
    static bool  getUseNormalizedTime();
    static bool  getDisableTimeOfDay();
    static bool  getDisableTerrainBlending();
    static bool  getShaderGroupUseFirstChildOnly();
    static bool  getDisableClouds();
    static bool  getEnableLightScaling();
    static bool  getDynamicFarFloraEnabled();
    static bool  getDynamicNearFloraEnabled();
    static bool  getStaticNonCollidableFloraEnabled();
    static float getDynamicNearFloraDistance();
    static float getStaticNonCollidableFloraDistance();
    static int   getMaximumNumberOfChunksAllowed();

    // the two statics behind the config block.  The original registers the local machine option [ClientTerrain] waterDetailLevel (SetupClientTerrain::install
    // does that with getWaterDetailLevelStorage()); its getter, setter and default (0.0f) are the slider of the options window, and nothing else reads
    // the value (the 2005 water draws the same at every detail level).  setWaterDetailReference stores the reference object that GroundScene hands over (the camera, or the player); its getter
    // has no caller in the original.
    static float &getWaterDetailLevelStorage();
    static float getWaterDetailLevel();
    static void  setWaterDetailLevel(float waterDetailLevel);
    static float getDefaultWaterDetailLevel();
    static const void *getWaterDetailReference();
    static void  setWaterDetailReference(const void *reference);

private:
    ConfigClientTerrain();
};

#endif
