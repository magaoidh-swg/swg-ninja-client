// ConfigSharedCollision.cpp -- see ConfigSharedCollision.h.
#include "ConfigSharedCollision.h"

#include "ConfigFile.h"

float ConfigSharedCollision::ms_wallEpsilon = 0.01f;
float ConfigSharedCollision::ms_areaEpsilon = 1.0e-06f;
float ConfigSharedCollision::ms_hopHeight = 0.3f;
float ConfigSharedCollision::ms_terrainLosMinDistance = 4.0f;
float ConfigSharedCollision::ms_terrainLosMaxDistance = 64.0f;
bool ConfigSharedCollision::ms_buildBoxTrees = false;
bool ConfigSharedCollision::ms_shoveEnabled = true;
bool ConfigSharedCollision::ms_enableMountRadii = false;

void ConfigSharedCollision::install(const ConfigFile &config)
{
    ms_wallEpsilon = config.getKeyFloat("SharedCollision", "wallEpsilon", 0, ms_wallEpsilon);
    ms_areaEpsilon = config.getKeyFloat("SharedCollision", "areaEpsilon", 0, ms_areaEpsilon);
    ms_hopHeight = config.getKeyFloat("SharedCollision", "hopHeight", 0, ms_hopHeight);
    ms_terrainLosMinDistance = config.getKeyFloat("SharedCollision", "terrainLOSMinDistance", 0, ms_terrainLosMinDistance);
    ms_terrainLosMaxDistance = config.getKeyFloat("SharedCollision", "terrainLOSMaxDistance", 0, ms_terrainLosMaxDistance);
    // UNIMPLEMENTED: DebugFlags::registerFlag for ignoreTerrainLos / generateTerrainLos (no DebugFlags registry in the reconstruction)
}
