// see ClientTerrainSorter.h
#include "ClientTerrainSorter.h"

#include "SystemVertexBuffer.h"
#include "VertexBufferFormat.h"

namespace
{
    ClientTerrainSorter::Bucket s_buckets[ClientTerrainSorter::NUMBER_OF_BUCKETS];
    ShaderPrimitiveSorter::LightBitSet s_lightBitSet;
}

void ClientTerrainSorter::install()
{
    clear();
}

void ClientTerrainSorter::remove()
{
    clear();
}

void ClientTerrainSorter::clear()
{
    for (int i = 0; i < NUMBER_OF_BUCKETS; ++i)
    {
        for (Bucket::iterator it = s_buckets[i].begin(); it != s_buckets[i].end(); ++it)
            for (size_t n = 0; n < it->second.size(); ++n)
                delete it->second[n];
        s_buckets[i].clear();
    }
}

uint32_t ClientTerrainSorter::makeFormat(int passes)
{
    uint32_t format = (static_cast<uint32_t>(passes) << 8) | 0xd;
    unsigned shift = 0xc;
    for (int i = 0; i < passes; ++i)
    {
        format = (1u << (shift & 0x1f)) | (~(3u << (shift & 0x1f)) & format);
        shift += 2;
    }
    return format;
}

void ClientTerrainSorter::add(const Shader *key, const Primitive *tile)
{
    s_lightBitSet |= ShaderPrimitiveSorter::getLightsAffectingShadersWithoutPrecalculatedVertexLighting();
    const int passes = tile->numberOfPasses;
    if (passes < 0 || passes >= NUMBER_OF_BUCKETS)
        return;

    const uint32_t format = makeFormat(passes);
    VertexBufferFormat vertexFormat;
    vertexFormat.setFlags(format);
    const int tileBytes = SystemVertexBuffer::getDescriptorVertexSize(vertexFormat) * 9;
    const int tileIndices = tile->indexList->count;

    std::vector<Node *> &nodes = s_buckets[passes][reinterpret_cast<uintptr_t>(key)];
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        Node *node = nodes[i];
        if (node->bytes + tileBytes < MAXIMUM_NODE_BYTES)
        {
            node->tiles.push_back(tile);
            node->bytes += tileBytes;
            node->vertexCount += 9;
            node->indexCount += tileIndices;
            return;
        }
    }

    Node *node = new Node;
    node->key = key;
    node->bytes = tileBytes;
    node->format = format;
    node->vertexCount = 9;
    node->indexCount = tileIndices;
    node->tiles.push_back(tile);
    nodes.push_back(node);
}

const ClientTerrainSorter::Bucket &ClientTerrainSorter::getBucket(int passes)
{
    return s_buckets[passes];
}

const ShaderPrimitiveSorter::LightBitSet &ClientTerrainSorter::getLightBitSet() { return s_lightBitSet; }
void ClientTerrainSorter::clearLightBitSet() { s_lightBitSet.reset(); }
