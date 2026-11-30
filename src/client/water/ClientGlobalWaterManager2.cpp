// ClientGlobalWaterManager2.cpp -- see ClientGlobalWaterManager2.h.
#include "ClientGlobalWaterManager2.h"

#include "Appearance.h"
#include "Camera.h"
#include "ExitChain.h"
#include "GlobalWaterMesh.h"
#include "Graphics.h"
#include "IndexBuffers.h"
#include "Object.h"
#include "Shader.h"
#include "ShaderPrimitive.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "StaticVertexBuffer.h"
#include "DynamicVertexBuffer.h"
#include "Transform.h"
#include "X87Precision.h"

#include <vector>

namespace
{
    const unsigned TAG_WATR = 0x57415452;

    VertexBufferFormat makeFormat(bool usesVertexShader)
    {
        VertexBufferFormat format;
        format.setPosition();
        if (!usesVertexShader)
        {
            format.setNormal();
            format.setNumberOfTextureCoordinateSets(1);
            format.setTextureCoordinateSetDimension(0, 2);
        }
        return format;
    }

    GlobalWaterMesh::CameraView viewOf(const Camera &camera)
    {
        const Vector p = camera.getPosition_w();
        GlobalWaterMesh::CameraView v;
        v.positionX = p.x;
        v.positionZ = p.z;
        v.farPlane = camera.getFarPlane();
        v.frustumVertices_w = camera.getFrustumVertices_w();
        v.frustum_w = &camera.getWorldFrustumVolume();
        return v;
    }
}

// ======================================================================
// LocalShaderPrimitive
// ======================================================================

class ClientGlobalWaterManager2::LocalShaderPrimitive : public ShaderPrimitive
{
public:
    LocalShaderPrimitive(const Appearance &appearance, float mapWidthInMeters, const char *shaderTemplateName, float shaderSize, float height,
                         const Rectangle2d *clipRegion)
    : m_appearance(appearance), m_mapWidthInMeters(mapWidthInMeters), m_shader(ShaderTemplateList::fetchModifiableShader(shaderTemplateName)),
      m_usesVertexShader(0x100 < Graphics::getShaderCapability()), m_usesClipRegion(clipRegion != nullptr), m_isEmpty(true), m_shaderSize(shaderSize),
      m_height(height), m_heightDelta(clipRegion ? 0.0f : 0.03f),
      m_clipRegion(clipRegion ? *clipRegion : Rectangle2d(mapWidthInMeters * -2.0f, mapWidthInMeters * -2.0f, mapWidthInMeters + mapWidthInMeters, mapWidthInMeters + mapWidthInMeters)),
      m_time(0.0)
    {
        reset();
    }
    virtual ~LocalShaderPrimitive() { m_shader->release(); }

    virtual float alter(float elapsedTime)
    {
        X87::Rounder r;
        m_time = r(static_cast<double>(elapsedTime) + m_time);
        m_shader->alter(elapsedTime);
        return WaterConstants::kAlterNextFrame;
    }
    virtual const StaticShader &prepareToView() const { return m_shader->prepareToView(); }
    virtual const Vector getPosition_w() const { return Vector::zero; }
    virtual float getDepthSquaredSortKey() const { return -m_height; }
    virtual int getVertexBufferSortKey() const { return 0; }

    bool isPotentiallyVisible() const
    {
        return GlobalWaterMesh::isPotentiallyVisible(ShaderPrimitiveSorter::getCurrentCamera().getWorldFrustumVolume(), m_usesClipRegion, m_clipRegion, m_height, m_heightDelta);
    }

protected:
    void reset() const
    {
        m_vertexArray.clear();
        m_indexArray.clear();
        m_isEmpty = true;
    }

    void tesselate(const Vector &reference, float fov, float farPlane, float resolution, unsigned quadrants) const
    {
        GlobalWaterMesh::tesselate(m_vertexArray, m_indexArray, m_height, reference, fov, farPlane, resolution, quadrants);
        m_isEmpty = m_vertexArray.empty();
    }
    unsigned potentiallyVisibleQuadrants(const Camera &camera) const
    {
        return GlobalWaterMesh::getPotentiallyVisibleQuadrants(viewOf(camera), m_height, m_heightDelta);
    }
    void fill(const VertexBufferDescriptor &descriptor, uint8_t *vertices, uint16_t *indices, bool above) const
    {
        if (m_usesVertexShader)
            GlobalWaterMesh::fillVs(m_vertexArray, m_indexArray, descriptor, vertices, indices);
        else
            GlobalWaterMesh::fillFfp(m_vertexArray, m_indexArray, descriptor, vertices, indices, Vector(0.0f, above ? 1.0f : -1.0f, 0.0f), m_shaderSize, m_time, m_heightDelta, m_clipRegion);
    }
    const Appearance &m_appearance;
    float             m_mapWidthInMeters;
    Shader           *m_shader;
    bool              m_usesVertexShader;
    bool              m_usesClipRegion;
    mutable bool      m_isEmpty;
    float             m_shaderSize;
    float             m_height;
    float             m_heightDelta;
    Rectangle2d       m_clipRegion;
    double            m_time;
    mutable std::vector<Vector> m_vertexArray;
    mutable std::vector<int>    m_indexArray;
};

// ======================================================================
// StaticShaderPrimitive
// ======================================================================

class ClientGlobalWaterManager2::StaticShaderPrimitive : public ClientGlobalWaterManager2::LocalShaderPrimitive
{
public:
    StaticShaderPrimitive(const Appearance &appearance, float mapWidthInMeters, const char *shaderTemplateName, float shaderSize, float height, const Rectangle2d *clipRegion)
    : LocalShaderPrimitive(appearance, mapWidthInMeters, shaderTemplateName, shaderSize, height, clipRegion), m_renderQuadrants(0xf), m_vertexBuffer(nullptr), m_indexBuffer(nullptr), m_above(false),
      m_fieldOfView(0.0f), m_farPlane(0.0f), m_resolution(0.0f) {}
    virtual ~StaticShaderPrimitive()
    {
        delete m_vertexBuffer;
        delete m_indexBuffer;
    }

    virtual void prepareToDraw() const
    {
        const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
        const float resolution = static_cast<float>(camera.getViewportWidth());
        const float fov = camera.getHorizontalFieldOfView();
        const float farPlane = camera.getFarPlane();
        const Vector position = camera.getPosition_w();
        const bool above = m_height < position.y;

        m_renderQuadrants = potentiallyVisibleQuadrants(camera);
        if (m_renderQuadrants == 0)
            return;

        if (!m_vertexBuffer || fov != m_fieldOfView || farPlane != m_farPlane || resolution != m_resolution || (!m_usesVertexShader && above != m_above))
        {
            m_farPlane = farPlane;
            m_fieldOfView = fov;
            m_resolution = resolution;
            m_above = above;
            buildGraphicsBuffers();
        }
        if (m_isEmpty)
            return;

        X87::Rounder r;
        const float normalY = above ? 1.0f : -1.0f;
        const float xref = GlobalWaterMesh::posQuantize(position.x);
        const float zref = GlobalWaterMesh::posQuantize(position.z);
        Graphics::setVertexShaderUserConstants(0, normalY, static_cast<float>(r(m_time + m_time)), 1.0f / m_shaderSize, m_heightDelta);
        Graphics::setVertexShaderUserConstants(1, 0.0f, 0.0f, 0.0f, 0.0f);
        Graphics::setVertexShaderUserConstants(2, xref, 0.0f, zref, 0.0f);
        Graphics::setVertexShaderUserConstants(3, m_clipRegion.x0, -65536.0f, m_clipRegion.y0, -65536.0f);
        Graphics::setVertexShaderUserConstants(4, m_clipRegion.x1, 65536.0f, m_clipRegion.y1, 65536.0f);
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        Graphics::setVertexBuffer(*m_vertexBuffer);
        Graphics::setIndexBuffer(*m_indexBuffer);
    }

    virtual void draw() const
    {
        if (m_renderQuadrants == 0 || m_isEmpty)
            return;
        const GlCullMode cullMode = Graphics::getCullMode();
        Graphics::setCullMode(GCM_none);
        const int numQuadVerts = static_cast<int>(m_vertexArray.size()) / 4;
        const int numQuadIndices = static_cast<int>(m_indexArray.size()) / 4;
        const int numQuadPrimitives = numQuadIndices / 3;
        for (int q = 0; q < 4; ++q)
            if (m_renderQuadrants & (1u << q))
                Graphics::drawIndexedTriangleList(0, q * numQuadVerts, numQuadVerts, q * numQuadIndices, numQuadPrimitives);
        Graphics::setCullMode(cullMode);
    }

private:
    void buildGraphicsBuffers() const
    {
        delete m_vertexBuffer;
        m_vertexBuffer = nullptr;
        delete m_indexBuffer;
        m_indexBuffer = nullptr;
        reset();
        tesselate(Vector(0.0f, m_height + 2.0f, 0.0f), m_fieldOfView, m_farPlane, m_resolution, GlobalWaterMesh::ALL_QUADRANTS);
        if (m_isEmpty)
            return;
        m_vertexBuffer = new StaticVertexBuffer(makeFormat(m_usesVertexShader), static_cast<int>(m_vertexArray.size()));
        m_indexBuffer = new StaticIndexBuffer(static_cast<int>(m_indexArray.size()));
        m_vertexBuffer->lock();
        m_indexBuffer->lock();
        VertexBufferReadWriteIterator vertexIterator = m_vertexBuffer->begin();
        fill(*vertexIterator.getDescriptor(), vertexIterator.rawData(), m_indexBuffer->begin(), m_above);
        m_vertexBuffer->unlock();
        m_indexBuffer->unlock();
    }

    mutable unsigned            m_renderQuadrants;
    mutable StaticVertexBuffer *m_vertexBuffer;
    mutable StaticIndexBuffer  *m_indexBuffer;
    mutable bool                m_above;
    mutable float               m_fieldOfView, m_farPlane, m_resolution;
};

// ======================================================================
// DynamicShaderPrimitive
// ======================================================================

class ClientGlobalWaterManager2::DynamicShaderPrimitive : public ClientGlobalWaterManager2::LocalShaderPrimitive
{
public:
    DynamicShaderPrimitive(const Appearance &appearance, float mapWidthInMeters, const char *shaderTemplateName, float shaderSize, float height, const Rectangle2d *clipRegion)
    : LocalShaderPrimitive(appearance, mapWidthInMeters, shaderTemplateName, shaderSize, height, clipRegion), m_vertexBuffer(makeFormat(m_usesVertexShader)) {}   // vertex buffer, index buffer
    virtual ~DynamicShaderPrimitive() {}

    virtual void prepareToDraw() const
    {
        reset();
        const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
        const unsigned quadrants = potentiallyVisibleQuadrants(camera);
        if (quadrants == 0)
            return;
        const Vector position = camera.getPosition_w();
        tesselate(position, camera.getHorizontalFieldOfView(), camera.getFarPlane(), static_cast<float>(camera.getViewportWidth()), quadrants);
        if (m_isEmpty)
            return;
        const bool above = m_height < position.y;
        m_vertexBuffer.lock(static_cast<int>(m_vertexArray.size()));
        VertexBufferWriteIterator vertexIterator = m_vertexBuffer.begin();
        m_indexBuffer.lock(static_cast<int>(m_indexArray.size()));
        fill(*vertexIterator.getDescriptor(), vertexIterator.rawData(), m_indexBuffer.begin(), above);
        m_vertexBuffer.unlock();
        m_indexBuffer.unlock();
        if (m_usesVertexShader)
        {
            X87::Rounder r;
            Graphics::setVertexShaderUserConstants(0, above ? 1.0f : -1.0f, static_cast<float>(r(m_time + m_time)), 1.0f / m_shaderSize, m_heightDelta);
            Graphics::setVertexShaderUserConstants(1, 0.0f, 0.0f, 0.0f, 0.0f);
            Graphics::setVertexShaderUserConstants(2, 0.0f, 0.0f, 0.0f, 0.0f);
            Graphics::setVertexShaderUserConstants(3, m_clipRegion.x0, -65536.0f, m_clipRegion.y0, -65536.0f);
            Graphics::setVertexShaderUserConstants(4, m_clipRegion.x1, 65536.0f, m_clipRegion.y1, 65536.0f);
        }
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        Graphics::setVertexBuffer(m_vertexBuffer);
        Graphics::setIndexBuffer(m_indexBuffer);
    }

    virtual void draw() const
    {
        if (m_isEmpty)
            return;
        const GlCullMode cullMode = Graphics::getCullMode();
        Graphics::setCullMode(GCM_none);
        Graphics::drawIndexedTriangleList();
        Graphics::setCullMode(cullMode);
    }

private:
    mutable DynamicVertexBuffer m_vertexBuffer;
    mutable DynamicIndexBuffer  m_indexBuffer;
};

// ======================================================================
// ClientGlobalWaterManager2
// ======================================================================

void ClientGlobalWaterManager2::install() { ExitChain::add(&ClientGlobalWaterManager2::remove, "ClientGlobalWaterManager2::remove", 0, false); }
void ClientGlobalWaterManager2::remove() {}

ClientGlobalWaterManager2::ClientGlobalWaterManager2(const Appearance &appearance, float mapWidthInMeters, const char *shaderTemplateName, float shaderSize,
                                                     float height, const Rectangle2d *clipRegion)
: WaterManager(), m_appearance(appearance), m_localShaderPrimitive(nullptr)
{
    if (Graphics::getShaderCapability() < 0x101)
        m_localShaderPrimitive = new DynamicShaderPrimitive(appearance, mapWidthInMeters, shaderTemplateName, shaderSize, height, clipRegion);
    else
        m_localShaderPrimitive = new StaticShaderPrimitive(appearance, mapWidthInMeters, shaderTemplateName, shaderSize, height, clipRegion);
}

ClientGlobalWaterManager2::~ClientGlobalWaterManager2() { delete m_localShaderPrimitive; }

void ClientGlobalWaterManager2::alter(float elapsedTime) { m_localShaderPrimitive->alter(elapsedTime); }

void ClientGlobalWaterManager2::draw() const
{
    if (m_localShaderPrimitive->isPotentiallyVisible())
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive, ShaderPrimitiveSorter::getPhase(TAG_WATR));
}
