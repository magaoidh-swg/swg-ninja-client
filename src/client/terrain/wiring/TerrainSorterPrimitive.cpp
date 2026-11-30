// see TerrainSorterPrimitive.h
#include "TerrainSorterPrimitive.h"

#include "ClientTerrainSorterNode.h"
#include "Shader.h"
#include "StaticShader.h"
#include "Transform.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/VertexBufferFormat.h"

#include <vector>

namespace
{
    std::vector<TerrainSorterPrimitive *> s_frame;       // the primitives handed to the sorter this frame
    DynamicIndexBuffer *s_indexBuffer = nullptr;         // created by ClientTerrainSorter::install
    int s_lastNodes = 0, s_lastTiles = 0;
}

TerrainSorterPrimitive::TerrainSorterPrimitive(const ClientTerrainSorter::Node &node) : ShaderPrimitive(), m_node(node) {}
TerrainSorterPrimitive::~TerrainSorterPrimitive() {}

const StaticShader &TerrainSorterPrimitive::prepareToView() const { return m_node.key->prepareToView(); }

const Vector TerrainSorterPrimitive::getPosition_w() const { return Vector::zero; }

// fld dword: 0.0f in the image
float TerrainSorterPrimitive::getDepthSquaredSortKey() const { return 0.0f; }

int TerrainSorterPrimitive::getVertexBufferSortKey() const { return 0; }

void TerrainSorterPrimitive::prepareToDraw() const
{
    if (!s_indexBuffer)
        s_indexBuffer = new DynamicIndexBuffer;

    VertexBufferFormat format;
    format.setFlags(m_node.format);                                                     // node +0x08
    DynamicVertexBuffer vertexBuffer(format);
    vertexBuffer.lock(m_node.vertexCount);
    s_indexBuffer->lock(m_node.indexCount);

    VertexBufferWriteIterator first = vertexBuffer.begin();
    ClientTerrainSorterNode::fillBuffers(m_node.tiles, vertexBuffer.getVertexDescriptor(), vertexBuffer.getNumberOfTextureCoordinateSets(), first.rawData(),
                                         reinterpret_cast<int16_t *>(s_indexBuffer->begin()));
    vertexBuffer.unlock();
    s_indexBuffer->unlock();

    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);   // the terrain object's appearance transform (the terrain object sits at the origin)
    Graphics::setVertexBuffer(vertexBuffer);
    Graphics::setIndexBuffer(*s_indexBuffer);
}

void TerrainSorterPrimitive::draw() const { Graphics::drawIndexedTriangleList(); }

TerrainSorterPrimitive::FlushResult TerrainSorterPrimitive::flush()
{
    FlushResult result = { 0, 0 };
    for (int passes = 0; passes < ClientTerrainSorter::NUMBER_OF_BUCKETS; ++passes)
    {
        const ClientTerrainSorter::Bucket &bucket = ClientTerrainSorter::getBucket(passes);
        for (ClientTerrainSorter::Bucket::const_iterator it = bucket.begin(); it != bucket.end(); ++it)
            for (size_t n = 0; n < it->second.size(); ++n)
            {
                TerrainSorterPrimitive *primitive = new TerrainSorterPrimitive(*it->second[n]);
                s_frame.push_back(primitive);
                ShaderPrimitiveSorter::add(*primitive, ClientTerrainSorter::getLightBitSet());
                ++result.nodes;
                result.tiles += static_cast<int>(it->second[n]->tiles.size());
            }
    }
    s_lastNodes = result.nodes;
    s_lastTiles = result.tiles;
    return result;
}

void TerrainSorterPrimitive::clear()
{
    for (size_t i = 0; i < s_frame.size(); ++i)
        delete s_frame[i];
    s_frame.clear();
    ClientTerrainSorter::clear();
    ClientTerrainSorter::clearLightBitSet();
}

int TerrainSorterPrimitive::getLastFlushNodes() { return s_lastNodes; }
int TerrainSorterPrimitive::getLastFlushTiles() { return s_lastTiles; }
