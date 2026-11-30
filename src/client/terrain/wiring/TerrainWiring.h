// TerrainWiring.h -- what makes SwgClient use the reconstructed terrain instead of the core stand-in.
//
#ifndef SWG_CLIENT_TERRAIN_WIRING_TERRAINWIRING_H
#define SWG_CLIENT_TERRAIN_WIRING_TERRAINWIRING_H

#include <string>

class Camera;
class ConfigFile;
class TerrainObject;

namespace TerrainWiring
{
    // after SetupClientTerrain::install (SetupClientGame)
    void install();
    bool isInstalled();

    // GroundScene::setupTerrain: false (and an error text) when the terrain file does not load as a procedural terrain
    TerrainObject *createTerrainObject(const char *terrainFileName, float timeInSeconds, std::string *error);
    void destroyTerrainObject();
    // forces the time of day (a fraction of the cycle) after the scene exists: the world replay's --time-of-day
    void forceTimeOfDay(float fractionOfCycle);

    void addRenderHooks(const Camera *camera);
    void removeRenderHooks();
}

#endif
