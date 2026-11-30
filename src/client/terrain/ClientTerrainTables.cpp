// see ClientTerrainTables.h
#include "ClientTerrainTables.h"

namespace ClientTerrainTables
{
    // {dx, dz, u, v} per vertex: 0 centre, 1 west, 2 south-west corner ... (a fan around vertex 0)
    const TileVertex kTileVertexTable[9] =
    {
        { 1, 1, 0.5f, 0.5f },
        { 0, 1, 0.0f, 0.5f },
        { 0, 2, 0.0f, 0.0f },
        { 1, 2, 0.5f, 0.0f },
        { 2, 2, 1.0f, 0.0f },
        { 2, 1, 1.0f, 0.5f },
        { 2, 0, 1.0f, 1.0f },
        { 1, 0, 0.5f, 1.0f },
        { 0, 0, 0.0f, 1.0f },
    };

    // per triangle x0 z0 x1 z1 x2 z2
    const int kOccluderTriangleTable[8][6] =
    {
        { 1, 1, 0, 2, 1, 2 },
        { 1, 1, 1, 2, 2, 2 },
        { 1, 1, 2, 2, 2, 1 },
        { 1, 1, 2, 1, 2, 0 },
        { 1, 1, 2, 0, 1, 0 },
        { 1, 1, 1, 0, 0, 0 },
        { 1, 1, 0, 0, 0, 1 },
        { 1, 1, 0, 1, 0, 2 },
    };

    const int kIndexListCounts[9] = { 24, 21, 18, 21, 18, 21, 18, 21, 18 };

    // 48 bytes per list, unused tail zero
    const int16_t kIndexListData[9][24] =
    {
        { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 1 },
        { 0, 1, 2, 0, 2, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 1 },
        { 0, 2, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 2 },
        { 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 7, 0, 7, 8, 0, 8, 2 },
        { 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 8, 0, 8, 2 },
        { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 8, 0, 8, 1 },
        { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 6, 0, 6, 8, 0, 8, 1 },
        { 0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 6, 0, 6, 7, 0, 7, 8, 0, 8, 1 },
        { 0, 1, 2, 0, 2, 4, 0, 4, 6, 0, 6, 7, 0, 7, 8, 0, 8, 1 },
    };

    // texture coordinate set per orientation (the four ways the blend mask is rotated onto the tile)
    const float kOrientationUv[4][9][2] =
    {
        { {0.5f, 0.5f}, {0.0f, 0.5f}, {0.0f, 0.0f}, {0.5f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.5f}, {1.0f, 1.0f}, {0.5f, 1.0f}, {0.0f, 1.0f} },
        { {0.5f, 0.5f}, {0.5f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.5f}, {1.0f, 1.0f}, {0.5f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.5f}, {0.0f, 0.0f} },
        { {0.5f, 0.5f}, {1.0f, 0.5f}, {1.0f, 1.0f}, {0.5f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.5f}, {0.0f, 0.0f}, {0.5f, 0.0f}, {1.0f, 0.0f} },
        { {0.5f, 0.5f}, {0.5f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.5f}, {0.0f, 0.0f}, {0.5f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.5f}, {1.0f, 1.0f} },
    };

    const int kLodNeighbourPairs[8] = { 0, 3, 0, 1, 2, 1, 2, 3 };
    const int kChildOrder[4] = { 0, 1, 2, 3 };
    const uint32_t kTextureTags[9] =
    {
        0x414c5031u, 0x4c564c31u, 0x4e524d31u,      // 'ALP1' 'LVL1' 'NRM1'
        0x414c5032u, 0x4c564c32u, 0x4e524d32u,      // 'ALP2' 'LVL2' 'NRM2'
        0x414c5033u, 0x4c564c33u, 0x4e524d33u,      // 'ALP3' 'LVL3' 'NRM3'
    };
}
