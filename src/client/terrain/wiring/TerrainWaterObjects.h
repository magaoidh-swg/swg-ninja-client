// TerrainWaterObjects.h -- the water objects of a terrain file: one water primitive per local water table of the generator's boundaries and rivers.
#ifndef SWG_CLIENT_TERRAIN_WIRING_TERRAINWATEROBJECTS_H
#define SWG_CLIENT_TERRAIN_WIRING_TERRAINWATEROBJECTS_H

#include <vector>

class ClientLocalWaterManager;
class ProceduralTerrainAppearanceTemplate;
class TerrainAppearance;
class WaterManager;

namespace TerrainWaterObjects
{
    struct Result
    {
        Result() : polygons(0), rectangles(0), globalRectangles(0), rivers(0), riverQuads(0) {}
        int polygons;           // polygon boundaries with a local water table
        int rectangles;         // rectangle boundaries added to the local manager
        int globalRectangles;   // rectangle boundaries that created a ClientGlobalWaterManager2
        int rivers;             // river affectors with water
        int riverQuads;         // river water quads added to the local manager
    };

    // `waterList` is the list at +0x1c8 (global rectangles are appended), `local` the manager at +0x1cc.
    Result create(const TerrainAppearance &appearance, const ProceduralTerrainAppearanceTemplate &appearanceTemplate, ClientLocalWaterManager &local,
                  std::vector<WaterManager *> &waterList);
}

#endif
