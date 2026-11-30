// ClientTerrainSorter::add and the node bookkeeping
// ClientTerrainSorter.h
//
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINSORTER_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINSORTER_H

#include "ClientTerrainShaderSet.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cstdint>
#include <map>
#include <vector>

class ClientTerrainSorter
{
public:
    typedef ClientProceduralTerrainAppearance::ShaderSet::Primitive Primitive;

    struct Node                                          // ClientTerrainSorter::PrimitiveNode (data members)
    {
        const Shader *key;                               // +0x18
        int           bytes;                             // +0x04  vertex bytes of the tiles so far (9 * vertex size per tile)
        uint32_t      format;                            // +0x08  VertexBufferFormat flags
        int           vertexCount;                       // +0x0c
        int           indexCount;                        // +0x10
        std::vector<const Primitive *> tiles;            // +0x14
    };

    static const int NUMBER_OF_BUCKETS = 5;
    static const int MAXIMUM_NODE_BYTES = 0x40000;

    typedef std::map<uintptr_t, std::vector<Node *> > Bucket;

    static void install();                               // the part that creates the empty buckets
    static void remove();                                // destroys every node
    static void clear();                                 // the per frame reset: destroys the nodes, keeps the buckets

    // the vertex format of a node whose tiles have `passes` passes
    static uint32_t makeFormat(int passes);

    // `passes` outside 0 .. 4 is ignored (the original indexes its bucket vector without a check).
    static void add(const Shader *key, const Primitive *tile);

    static const Bucket &getBucket(int passes);

    // the lights that affected the shaders when the tiles of the frame were added (add ORs in ShaderPrimitiveSorter's lights without precalculated vertex lighting
    // the terrain sorter flush hands it to ShaderPrimitiveSorter::add, the exit callback clears it
    static const ShaderPrimitiveSorter::LightBitSet &getLightBitSet();
    static void clearLightBitSet();
};

#endif
