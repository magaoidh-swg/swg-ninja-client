// ClientTerrainTables.h -- the constant tables of the terrain chunk code (.rdata of the original)
//
//   kTileVertexTable (9 x 16 bytes)  ClientChunk::create: grid offset (dx, dz) of tile vertex k inside the 3 x 3 pole block of a tile
//                                                  and its texture coordinates (u, v); the table of ClientTerrainSorter::PrimitiveNode::prepareToDraw
//                                                  repeats (u, v) with a different second pair that nothing reads
//   kOccluderTriangleTable (8 x 6 ints)  create: the eight triangles of a tile as (x, z) offsets inside the pole block (real-geometry occluder)
//   kIndexLists (9 counts, 9 x 24 int16)  ShaderSet::install: the nine triangle fans of a tile
//   kOrientationUv (4 x 9 x 8 bytes)  ShaderSet::getTextureCoordinates
//   kLodNeighbourPairs (8 ints)  LevelOfDetail::update: the two sides of a node that border the given child (indexed by flags & 3)
//   kChildOrder (4 ints)  quad-tree child visiting order (children are pushed 3,2,1,0 so that 0 is processed first)
//   kTextureTags (9 tags)  TerrainShaderManager::getShader: ALP1 LVL1 NRM1 ALP2 LVL2 NRM2 ALP3 LVL3 NRM3
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINTABLES_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINTABLES_H

#include <cstdint>

namespace ClientTerrainTables
{
    struct TileVertex
    {
        int   dx;
        int   dz;
        float u;
        float v;
    };

    extern const TileVertex kTileVertexTable[9];
    extern const int        kOccluderTriangleTable[8][6];
    extern const int        kIndexListCounts[9];
    extern const int16_t    kIndexListData[9][24];
    extern const float      kOrientationUv[4][9][2];
    extern const int        kLodNeighbourPairs[8];
    extern const int        kChildOrder[4];
    extern const uint32_t   kTextureTags[9];
}

#endif
