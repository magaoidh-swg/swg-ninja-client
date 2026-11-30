// ClientTerrainSorter::PrimitiveNode::prepareToDraw
// ClientTerrainSorterNode.h
//
#ifndef SWG_CLIENT_TERRAIN_CLIENTTERRAINSORTERNODE_H
#define SWG_CLIENT_TERRAIN_CLIENTTERRAINSORTERNODE_H

#include "ClientTerrainShaderSet.h"
#include "VertexBufferDescriptor.h"

#include <cstdint>
#include <vector>

class ClientTerrainSorterNode
{
public:
    typedef ClientProceduralTerrainAppearance::ShaderSet::Primitive Primitive;

    // the buffer writing part.  `numberOfTextureCoordinateSets`: (vertex format flags >> 8) & 0xf (the format's texture coordinate set count).
    // vertexData must hold 9 * tiles.size() * descriptor.vertexSize bytes, indexData the sum of the tiles' index counts.
    static void fillBuffers(const std::vector<const Primitive *> &tiles, const VertexBufferDescriptor &descriptor, int numberOfTextureCoordinateSets,
                            uint8_t *vertexData, int16_t *indexData);

    static int getNumberOfVertices(const std::vector<const Primitive *> &tiles) { return static_cast<int>(tiles.size()) * 9; }
    static int getNumberOfIndices(const std::vector<const Primitive *> &tiles);
};

#endif
