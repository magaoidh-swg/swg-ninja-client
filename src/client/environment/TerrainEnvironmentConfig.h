// TerrainEnvironmentConfig.h -- the [ClientTerrain] configuration read by ConfigClientTerrain::install and its accessors.
//
#ifndef SWG_CLIENT_ENVIRONMENT_TERRAINENVIRONMENTCONFIG_H
#define SWG_CLIENT_ENVIRONMENT_TERRAINENVIRONMENTCONFIG_H

class ConfigFile;

namespace TerrainEnvironmentConfig
{
    struct Values
    {
        bool useOcclusion = false;
        bool useClientServerProceduralTerrainAppearanceTemplate = false;
        bool useRealGeometryForOcclusion = false;
        float highLevelOfDetailThreshold = 3.5f;
        bool terrainMultiThreaded = true;
        bool radialFloraSortFrontToBack = false;
        float threshold = 1.0f;
        bool showChunkExtents = false;
        bool heightBiasDisabled = true;
        int heightBiasMax = 0x32;
        float heightBiasFactor = 8.0f;
        bool enableFlora = true;
        bool preloadGroups = true;
        bool disableTerrainClouds = true;
        bool disableTimeOfDay = false;
        float environmentStartTime = 300.0f;
        bool useNormalizedTime = false;
        float environmentNormalizedStartTime = 0.525f;
        bool disableTerrainBlending = false;
        bool shaderGroupUseFirstChildOnly = false;
        bool disableClouds = false;
        bool enableLightScaling = true;
        bool dynamicFarFloraEnabled = true;
        bool dynamicNearFloraEnabled = true;
        bool staticNonCollidableFloraEnabled = true;
        int maximumNumberOfChunksAllowed = 0x2800;
    };

    // the values keep their defaults when `config` is null
    void install(const ConfigFile *config);
    const Values &get();
    void set(const Values &values);          // test hook
}

#endif
