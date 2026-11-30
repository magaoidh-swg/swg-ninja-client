// ConfigClientTerrain::install and the getters (see ConfigClientTerrain.h)
#include "ConfigClientTerrain.h"
#include "ConfigFile.h"

namespace
{
    // statics at (zero-initialised in the exe's .bss; every flag is written by install)
    bool  s_useOcclusion;
    bool  s_useClientServerProceduralTerrain;
    bool  s_useRealGeometryForOcclusion;
    float s_highLevelOfDetailThreshold;
    bool  s_terrainMultiThreaded;
    bool  s_radialFloraSortFrontToBack;
    float s_threshold;
    bool  s_showChunkExtents;
    bool  s_heightBiasDisabled;
    int   s_heightBiasMax;
    float s_heightBiasFactor;
    bool  s_enableFlora;
    bool  s_preloadGroups;
    bool  s_disableTerrainClouds;
    bool  s_disableTimeOfDay;
    float s_environmentStartTime;
    bool  s_useNormalizedTime;
    float s_environmentNormalizedStartTime;
    bool  s_disableTerrainBlending;
    bool  s_shaderGroupUseFirstChildOnly;
    bool  s_disableClouds;
    bool  s_enableLightScaling;
    bool  s_dynamicFarFloraEnabled;
    bool  s_dynamicNearFloraEnabled;
    bool  s_staticNonCollidableFloraEnabled;
    int   s_maximumNumberOfChunksAllowed;
    float s_waterDetailLevel;                        // [ClientTerrain] waterDetailLevel, a local machine option
    const void *s_waterDetailReference;

    const char *const cs_clientTerrain = "ClientTerrain";
}

// the reads are independent of each other; they are kept in the order of the original.
void ConfigClientTerrain::install(const ConfigFile &config)
{
    s_useOcclusion = config.getKeyBool(cs_clientTerrain, "useOcclusion", 0, false);
    s_useClientServerProceduralTerrain = config.getKeyBool(cs_clientTerrain, "useClientServerProceduralTerrainAppearanceTemplate", 0, false);
    s_useRealGeometryForOcclusion = config.getKeyBool(cs_clientTerrain, "useRealGeometryForOcclusion", 0, false);
    s_highLevelOfDetailThreshold = config.getKeyFloat(cs_clientTerrain, "highLevelOfDetailThreshold", 0, 3.5f);
    s_terrainMultiThreaded = config.getKeyBool(cs_clientTerrain, "terrainMultiThreaded", 0, true);
    s_radialFloraSortFrontToBack = config.getKeyBool(cs_clientTerrain, "radialFloraSortFrontToBack", 0, false);
    s_threshold = config.getKeyFloat(cs_clientTerrain, "threshold", 0, 1.0f);
    s_showChunkExtents = config.getKeyBool(cs_clientTerrain, "showChunkExtents", 0, false);
    s_heightBiasDisabled = config.getKeyBool(cs_clientTerrain, "heightBiasDisabled", 0, true);
    s_heightBiasMax = config.getKeyInt(cs_clientTerrain, "heightBiasMax", 0, 0x32);
    s_heightBiasFactor = config.getKeyFloat(cs_clientTerrain, "heightBiasFactor", 0, 8.0f);
    s_enableFlora = config.getKeyBool(cs_clientTerrain, "enableFlora", 0, true);
    s_preloadGroups = config.getKeyBool(cs_clientTerrain, "preloadGroups", 0, true);
    s_disableTerrainClouds = config.getKeyBool(cs_clientTerrain, "disableTerrainClouds", 0, true);
    s_disableTimeOfDay = config.getKeyBool(cs_clientTerrain, "disableTimeOfDay", 0, false);
    s_environmentStartTime = config.getKeyFloat(cs_clientTerrain, "environmentStartTime", 0, 300.0f);
    s_useNormalizedTime = config.getKeyBool(cs_clientTerrain, "useNormalizedTime", 0, false);
    s_environmentNormalizedStartTime = config.getKeyFloat(cs_clientTerrain, "environmentNormalizedStartTime", 0, 0.525f);
    s_disableTerrainBlending = config.getKeyBool(cs_clientTerrain, "disableTerrainBlending", 0, false);
    s_shaderGroupUseFirstChildOnly = config.getKeyBool(cs_clientTerrain, "shaderGroupUseFirstChildOnly", 0, false);
    s_disableClouds = config.getKeyBool(cs_clientTerrain, "disableClouds", 0, false);
    s_enableLightScaling = config.getKeyBool(cs_clientTerrain, "enableLightScaling", 0, true);
    s_dynamicFarFloraEnabled = config.getKeyBool(cs_clientTerrain, "dynamicFarFloraEnabled", 0, true);
    s_dynamicNearFloraEnabled = config.getKeyBool(cs_clientTerrain, "dynamicNearFloraEnabled", 0, true);
    s_staticNonCollidableFloraEnabled = config.getKeyBool(cs_clientTerrain, "staticNonCollidableFloraEnabled", 0, true);
    s_maximumNumberOfChunksAllowed = config.getKeyInt(cs_clientTerrain, "maximumNumberOfChunksAllowed", 0, 0x2800);
}

bool  ConfigClientTerrain::getUseOcclusion() { return s_useOcclusion; }
bool  ConfigClientTerrain::getUseClientServerProceduralTerrain() { return s_useClientServerProceduralTerrain; }
float ConfigClientTerrain::getHighLevelOfDetailThreshold() { return s_highLevelOfDetailThreshold; }
bool  ConfigClientTerrain::getTerrainMultiThreaded() { return s_terrainMultiThreaded; }
bool  ConfigClientTerrain::getRadialFloraSortFrontToBack() { return s_radialFloraSortFrontToBack; }
float ConfigClientTerrain::getThreshold() { return s_threshold; }
bool  ConfigClientTerrain::getShowChunkExtents() { return s_showChunkExtents; }
bool  ConfigClientTerrain::getHeightBiasDisabled() { return s_heightBiasDisabled; }
int   ConfigClientTerrain::getHeightBiasMax() { return s_heightBiasMax; }
float ConfigClientTerrain::getHeightBiasFactor() { return s_heightBiasFactor; }
bool  ConfigClientTerrain::getEnableFlora() { return s_enableFlora; }
bool  ConfigClientTerrain::getPreloadGroups() { return s_preloadGroups; }
bool  ConfigClientTerrain::getUseRealGeometryForOcclusion() { return s_useRealGeometryForOcclusion; }
bool  ConfigClientTerrain::getDisableTerrainClouds() { return s_disableTerrainClouds; }
float ConfigClientTerrain::getEnvironmentStartTime() { return s_environmentStartTime; }
float ConfigClientTerrain::getEnvironmentNormalizedStartTime() { return s_environmentNormalizedStartTime; }
bool  ConfigClientTerrain::getUseNormalizedTime() { return s_useNormalizedTime; }
bool  ConfigClientTerrain::getDisableTimeOfDay() { return s_disableTimeOfDay; }
bool  ConfigClientTerrain::getDisableTerrainBlending() { return s_disableTerrainBlending; }
bool  ConfigClientTerrain::getShaderGroupUseFirstChildOnly() { return s_shaderGroupUseFirstChildOnly; }
bool  ConfigClientTerrain::getDisableClouds() { return s_disableClouds; }
bool  ConfigClientTerrain::getEnableLightScaling() { return s_enableLightScaling; }
bool  ConfigClientTerrain::getDynamicFarFloraEnabled() { return s_dynamicFarFloraEnabled; }
bool  ConfigClientTerrain::getDynamicNearFloraEnabled() { return s_dynamicNearFloraEnabled; }
bool  ConfigClientTerrain::getStaticNonCollidableFloraEnabled() { return s_staticNonCollidableFloraEnabled; }
float ConfigClientTerrain::getDynamicNearFloraDistance() { return 32.0f; }
float ConfigClientTerrain::getStaticNonCollidableFloraDistance() { return 64.0f; }
int   ConfigClientTerrain::getMaximumNumberOfChunksAllowed() { return s_maximumNumberOfChunksAllowed; }
float &ConfigClientTerrain::getWaterDetailLevelStorage() { return s_waterDetailLevel; }
float ConfigClientTerrain::getWaterDetailLevel() { return s_waterDetailLevel; }
void  ConfigClientTerrain::setWaterDetailLevel(float waterDetailLevel) { s_waterDetailLevel = waterDetailLevel; }
float ConfigClientTerrain::getDefaultWaterDetailLevel() { return 0.0f; }
const void *ConfigClientTerrain::getWaterDetailReference() { return s_waterDetailReference; }
void  ConfigClientTerrain::setWaterDetailReference(const void *reference) { s_waterDetailReference = reference; }
