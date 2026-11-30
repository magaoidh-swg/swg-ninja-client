// ClientLocalWaterManager.cpp -- see ClientLocalWaterManager.h.
#include "ClientLocalWaterManager.h"

#include "Appearance.h"
#include "BoxExtent.h"
#include "Camera.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "LocalWaterMesh.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "StaticVertexBuffer.h"
#include "Transform.h"
#include "X87Precision.h"

namespace
{
    const unsigned TAG_WATR = 0x57415452;
}

class ClientLocalWaterManager::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    // `vertices` / `indices` are copied into the buffers; the index winding is flipped for counter clockwise polygons.
    LocalShaderPrimitive(const Appearance &appearance, const char *shaderTemplateName, float shaderSize, const std::vector<Vector> &vertices,
                         const std::vector<int> &indices, const Vector2d &direction, float velocity)
    : m_appearance(appearance), m_sphere(), m_shader(nullptr), m_usesVertexShader(0x100 < Graphics::getShaderCapability()), m_vertexBuffer(nullptr),
      m_indexBuffer(nullptr), m_shaderSize(shaderSize), m_direction(direction), m_velocity(velocity)
    {
        BoxExtent extent;
        for (size_t i = 0; i < vertices.size(); ++i)
            extent.updateMinAndMax(vertices[i]);
        extent.calculateCenterAndRadius();
        m_sphere = extent.getSphere();

        // the winding test stays in x87 registers (rounded by the precision control, never to float)
        X87::Rounder r;
        bool clockwiseWinding = true;
        if (indices.size() > 2)
        {
            const Vector &v0 = vertices[0], &v1 = vertices[1], &v2 = vertices[2];
            const double a = r(static_cast<double>(v1.z) - v0.z), b = r(static_cast<double>(v1.x) - v0.x);
            const double c = r(static_cast<double>(v0.z) - v2.z), d = r(static_cast<double>(v0.x) - v2.x);
            if (r(r(c * b) - r(d * a)) < 0.0)
                clockwiseWinding = false;
        }

        VertexBufferFormat format;
        format.setPosition();
        if (!m_usesVertexShader)
        {
            format.setNormal();
            format.setNumberOfTextureCoordinateSets(1);
            format.setTextureCoordinateSetDimension(0, 2);
        }
        m_vertexBuffer = new StaticVertexBuffer(format, static_cast<int>(vertices.size()));
        m_vertexBuffer->lock();
        {
            const float inverseShaderSize = (m_shaderSize == 0.0f) ? 1.0f : 1.0f / m_shaderSize;
            VertexBufferReadWriteIterator vertexIterator = m_vertexBuffer->begin();
            const VertexBufferDescriptor &descriptor = *vertexIterator.getDescriptor();
            uint8_t *vertexOut = vertexIterator.rawData();
            for (size_t i = 0; i < vertices.size(); ++i, vertexOut += descriptor.vertexSize)
            {
                float *positionOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetPosition);
                positionOut[0] = vertices[i].x;
                positionOut[1] = vertices[i].y;
                positionOut[2] = vertices[i].z;
                if (!m_usesVertexShader)
                {
                    float *normalOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetNormal);
                    normalOut[0] = Vector::unitY.x;
                    normalOut[1] = Vector::unitY.y;
                    normalOut[2] = Vector::unitY.z;
                    float *textureOut = reinterpret_cast<float *>(vertexOut + descriptor.offsetTextureCoordinateSet[0]);
                    // inverseShaderSize * x is stored to a float temporary first, inverseShaderSize * z stays in the register
                    const float ux = static_cast<float>(r(static_cast<double>(inverseShaderSize) * vertices[i].x));
                    textureOut[0] = static_cast<float>(r(static_cast<double>(ux) - m_sphere.getCenter().x));
                    textureOut[1] = static_cast<float>(r(r(static_cast<double>(inverseShaderSize) * vertices[i].z) - m_sphere.getCenter().z));
                }
            }
        }
        m_vertexBuffer->unlock();

        m_indexBuffer = new StaticIndexBuffer(static_cast<int>(indices.size()));
        m_indexBuffer->lock();
        {
            Index *indexOut = m_indexBuffer->begin();
            for (size_t i = 0; i < indices.size() / 3; ++i)
            {
                indexOut[i * 3 + 0] = static_cast<Index>(indices[i * 3 + 0]);
                indexOut[i * 3 + 1] = static_cast<Index>(indices[i * 3 + (clockwiseWinding ? 1 : 2)]);
                indexOut[i * 3 + 2] = static_cast<Index>(indices[i * 3 + (clockwiseWinding ? 2 : 1)]);
            }
        }
        m_indexBuffer->unlock();
        m_shader = ShaderTemplateList::fetchModifiableShader(shaderTemplateName);
    }
    virtual ~LocalShaderPrimitive()
    {
        m_shader->release();
        delete m_vertexBuffer;
        delete m_indexBuffer;
    }

    const Sphere &getSphere() const { return m_sphere; }

    virtual float alter(float elapsedTime) { return m_shader->alter(elapsedTime); }
    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return m_sphere.getCenter(); }
    virtual float getDepthSquaredSortKey() const { return -getPosition_w().y; }
    virtual int getVertexBufferSortKey() const { return m_vertexBuffer->getSortKey(); }
    virtual void prepareToDraw() const
    {
        Graphics::setObjectToWorldTransformAndScale(m_appearance.getTransform_w(), Vector::xyz111);
        Graphics::setVertexBuffer(*m_vertexBuffer);
        Graphics::setIndexBuffer(*m_indexBuffer);
    }
    virtual void draw() const
    {
        if (m_usesVertexShader)
        {
            Graphics::setVertexShaderUserConstants(0, 1.0f, 0.0f, 1.0f / m_shaderSize, 0.0f);
            Graphics::setVertexShaderUserConstants(1, m_sphere.getCenter().x, m_sphere.getCenter().y, m_sphere.getCenter().z, 0.0f);
            Graphics::setVertexShaderUserConstants(2, 0.0f, 0.0f, 0.0f, 0.0f);
            Graphics::setVertexShaderUserConstants(3, -65536.0f, -65536.0f, -65536.0f, -65536.0f);
            Graphics::setVertexShaderUserConstants(4, 65536.0f, 65536.0f, 65536.0f, 65536.0f);
        }
        const GlCullMode cullMode = Graphics::getCullMode();
        Graphics::setCullMode(GCM_none);
        Graphics::drawIndexedTriangleList();
        Graphics::setCullMode(cullMode);
    }

private:
    const Appearance   &m_appearance;
    Sphere              m_sphere;
    Shader             *m_shader;
    bool                m_usesVertexShader;
    StaticVertexBuffer *m_vertexBuffer;
    StaticIndexBuffer  *m_indexBuffer;
    float               m_shaderSize;
    Vector2d            m_direction;
    float               m_velocity;
};

ClientLocalWaterManager::ClientLocalWaterManager(const Appearance &appearance)
: WaterManager(), m_appearance(appearance), m_localShaderPrimitiveList(new std::vector<LocalShaderPrimitive *>)
{
}

ClientLocalWaterManager::~ClientLocalWaterManager()
{
    for (size_t i = 0; i < m_localShaderPrimitiveList->size(); ++i)
        delete (*m_localShaderPrimitiveList)[i];
    delete m_localShaderPrimitiveList;
}

void ClientLocalWaterManager::alter(float elapsedTime)
{
    for (size_t i = 0; i < m_localShaderPrimitiveList->size(); ++i)
        (*m_localShaderPrimitiveList)[i]->alter(elapsedTime);
}

void ClientLocalWaterManager::draw() const
{
    for (size_t i = 0; i < m_localShaderPrimitiveList->size(); ++i)
    {
        LocalShaderPrimitive *primitive = (*m_localShaderPrimitiveList)[i];
        if (ShaderPrimitiveSorter::getCurrentCamera().testVisibility_w(primitive->getSphere()))
            ShaderPrimitiveSorter::add(*primitive, ShaderPrimitiveSorter::getPhase(TAG_WATR));
    }
}

void ClientLocalWaterManager::addWater(const char *, const char *shaderTemplateName, float shaderSize, const std::vector<Vector> &vertices,
                                       const Vector2d &direction, float velocity)
{
    static const int quadIndices[6] = { 0, 1, 2, 0, 2, 3 };
    const std::vector<int> indices(quadIndices, quadIndices + 6);
    m_localShaderPrimitiveList->push_back(new LocalShaderPrimitive(m_appearance, shaderTemplateName, shaderSize, vertices, indices, direction, velocity));
}

void ClientLocalWaterManager::addWater(const char *, const char *shaderTemplateName, float shaderSize, const std::vector<Vector2d> &pointList, float height,
                                       const Vector2d &direction, float velocity)
{
    if (!shaderTemplateName)
        return;
    std::vector<Vector> vertices;
    std::vector<int> indices;
    if (!LocalWaterMesh::polygonToMesh(pointList, height, Graphics::getShaderCapability(), vertices, indices))
        return;
    m_localShaderPrimitiveList->push_back(new LocalShaderPrimitive(m_appearance, shaderTemplateName, shaderSize, vertices, indices, direction, velocity));
}
