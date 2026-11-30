// TerrainEnvironmentConfig.cpp -- see TerrainEnvironmentConfig.h.
#include "TerrainEnvironmentConfig.h"

#include "ConfigFile.h"

namespace
{
    TerrainEnvironmentConfig::Values s_values;
    const char *const kSection = "ClientTerrain";
}

namespace TerrainEnvironmentConfig
{
    void install(const ConfigFile *config)
    {
        Values v;
        if (config)
        {
            v.useOcclusion = config->getKeyBool(kSection, "useOcclusion", 0, false);
            v.useClientServerProceduralTerrainAppearanceTemplate = config->getKeyBool(kSection, "useClientServerProceduralTerrainAppearanceTemplate", 0, false);
            v.useRealGeometryForOcclusion = config->getKeyBool(kSection, "useRealGeometryForOcclusion", 0, false);
            v.highLevelOfDetailThreshold = config->getKeyFloat(kSection, "highLevelOfDetailThreshold", 0, 3.5f);
            v.terrainMultiThreaded = config->getKeyBool(kSection, "terrainMultiThreaded", 0, true);
            v.radialFloraSortFrontToBack = config->getKeyBool(kSection, "radialFloraSortFrontToBack", 0, false);
            v.threshold = config->getKeyFloat(kSection, "threshold", 0, 1.0f);
            v.showChunkExtents = config->getKeyBool(kSection, "showChunkExtents", 0, false);
            v.heightBiasDisabled = config->getKeyBool(kSection, "heightBiasDisabled", 0, true);
            v.heightBiasMax = config->getKeyInt(kSection, "heightBiasMax", 0, 0x32);
            v.heightBiasFactor = config->getKeyFloat(kSection, "heightBiasFactor", 0, 8.0f);
            v.enableFlora = config->getKeyBool(kSection, "enableFlora", 0, true);
            v.preloadGroups = config->getKeyBool(kSection, "preloadGroups", 0, true);
            v.disableTerrainClouds = config->getKeyBool(kSection, "disableTerrainClouds", 0, true);
            v.disableTimeOfDay = config->getKeyBool(kSection, "disableTimeOfDay", 0, false);
            v.environmentStartTime = config->getKeyFloat(kSection, "environmentStartTime", 0, 300.0f);
            v.useNormalizedTime = config->getKeyBool(kSection, "useNormalizedTime", 0, false);
            v.environmentNormalizedStartTime = config->getKeyFloat(kSection, "environmentNormalizedStartTime", 0, 0.525f);
            v.disableTerrainBlending = config->getKeyBool(kSection, "disableTerrainBlending", 0, false);
            v.shaderGroupUseFirstChildOnly = config->getKeyBool(kSection, "shaderGroupUseFirstChildOnly", 0, false);
            v.disableClouds = config->getKeyBool(kSection, "disableClouds", 0, false);
            v.enableLightScaling = config->getKeyBool(kSection, "enableLightScaling", 0, true);
            v.dynamicFarFloraEnabled = config->getKeyBool(kSection, "dynamicFarFloraEnabled", 0, true);
            v.dynamicNearFloraEnabled = config->getKeyBool(kSection, "dynamicNearFloraEnabled", 0, true);
            v.staticNonCollidableFloraEnabled = config->getKeyBool(kSection, "staticNonCollidableFloraEnabled", 0, true);
            v.maximumNumberOfChunksAllowed = config->getKeyInt(kSection, "maximumNumberOfChunksAllowed", 0, 0x2800);
        }
        s_values = v;
    }

    const Values &get() { return s_values; }
    void set(const Values &values) { s_values = values; }
}
