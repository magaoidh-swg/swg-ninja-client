// see ClientTerrainSorterNode.h
#include "ClientTerrainSorterNode.h"

#include "ClientTerrainTables.h"

#include <cstring>

int ClientTerrainSorterNode::getNumberOfIndices(const std::vector<const Primitive *> &tiles)
{
    int count = 0;
    for (size_t i = 0; i < tiles.size(); ++i)
        count += tiles[i]->indexList->count;
    return count;
}

void ClientTerrainSorterNode::fillBuffers(const std::vector<const Primitive *> &tiles, const VertexBufferDescriptor &descriptor, int numberOfTextureCoordinateSets,
                                          uint8_t *vertexData, int16_t *indexData)
{
    // number of orientation based texture coordinate sets after set 0 (the original: n != 1 && n - 1 >= 0 -> n - 1 passes)
    const int additionalSets = numberOfTextureCoordinateSets > 1 ? numberOfTextureCoordinateSets - 1 : 0;
    uint8_t *vertex = vertexData;
    int16_t *index = indexData;
    int16_t base = 0;

    for (size_t t = 0; t < tiles.size(); ++t)
    {
        const Primitive *tile = tiles[t];
        const float scale = tile->textureScale;                  // +0x10c
        for (int k = 0; k < 9; ++k)
        {
            if (descriptor.offsetPosition >= 0)
                std::memcpy(vertex + descriptor.offsetPosition, &tile->vertex[k], sizeof(float) * 3);
            if (descriptor.offsetNormal >= 0)
                std::memcpy(vertex + descriptor.offsetNormal, &tile->normal[k], sizeof(float) * 3);
            if (descriptor.offsetColor0 >= 0)
            {
                const uint32_t argb = tile->colour[k].getArgb();
                std::memcpy(vertex + descriptor.offsetColor0, &argb, sizeof(argb));
            }
            if (descriptor.offsetTextureCoordinateSet[0] >= 0)
            {
                const float u = scale * ClientTerrainTables::kTileVertexTable[k].u;
                const float v = scale * ClientTerrainTables::kTileVertexTable[k].v;
                std::memcpy(vertex + descriptor.offsetTextureCoordinateSet[0], &u, sizeof(float));
                std::memcpy(vertex + descriptor.offsetTextureCoordinateSet[0] + 4, &v, sizeof(float));
            }
            for (int set = 0; set < additionalSets && set + 1 < VertexBufferDescriptor::MAX_TEXTURE_COORDINATE_SETS; ++set)
            {
                if (descriptor.offsetTextureCoordinateSet[set + 1] < 0)
                    continue;
                float u = 0.0f, v = 0.0f;
                ClientProceduralTerrainAppearance::ShaderSet::getTextureCoordinates(tile->orientation[set], k, u, v);
                std::memcpy(vertex + descriptor.offsetTextureCoordinateSet[set + 1], &u, sizeof(float));
                std::memcpy(vertex + descriptor.offsetTextureCoordinateSet[set + 1] + 4, &v, sizeof(float));
            }
            vertex += descriptor.vertexSize;
        }
        for (int i = 0; i < tile->indexList->count; ++i)
            *index++ = static_cast<int16_t>(tile->indexList->indices[i] + base);
        base = static_cast<int16_t>(base + 9);
    }
}
