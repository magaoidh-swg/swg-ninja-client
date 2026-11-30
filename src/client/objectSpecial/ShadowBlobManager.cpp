// ShadowBlobManager.cpp -- see ShadowBlobManager.h.
#include "ShadowBlobManager.h"

#include "Appearance.h"
#include "Colors.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Object.h"
#include "ObjectList.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "ShadowBlobObject.h"
#include "ShadowManager.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "StaticShader.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/VertexBufferFormat.h"

using namespace ShadowBlobManagerNamespace;

namespace
{
    bool         s_installed;
    bool         s_enabled;
    bool         s_renderShadowBlobGeometry;
    ObjectList  *s_objectList;
    SpecialPool  s_pool;
    const Shader *s_shadowBlobShader;
    ShadowBlobShaderPrimitive *s_currentPrimitive;
    std::vector<VertexList *> s_vertexListPool;
    ShadowBlobManager::DrawStatistics s_drawStatistics = { 0, 0, 0, 0 };

    // the centre of the appearance sphere in world space (the translation of the object transform without an appearance), with the register rounding of the x87
    Vector appearanceSphereCenter_w(const Object &object)
    {
        using SpecialSupport::d;
        using SpecialSupport::f;
        const Transform &t = object.getTransform_o2w();
        const float (*m)[4] = t.matrix;
        if (!object.getAppearance())
            return Vector(m[0][3], m[1][3], m[2][3]);
        const X87::Rounder rd;
        const Vector &c = object.getAppearanceSphereCenter();
        const float z = f(rd(rd(rd(rd(d(m[2][2]) * c.z) + rd(d(m[2][1]) * c.y)) + rd(d(m[2][0]) * c.x)) + m[2][3]));
        const float y = f(rd(rd(rd(rd(d(m[1][2]) * c.z) + rd(d(m[1][1]) * c.y)) + rd(d(m[1][0]) * c.x)) + m[1][3]));
        const float x = f(rd(rd(rd(rd(d(m[0][2]) * c.z) + rd(d(m[0][1]) * c.y)) + rd(d(m[0][0]) * c.x)) + m[0][3]));
        return Vector(x, y, z);
    }

    // the world position relative to the owner object of the appearance, inlined from Object::rotateTranslate_w2o: dx / dy are stored as floats, dz stays in a
    // register for the z row (the other rows use the stored float)
    Vector worldToOwner(const Object &owner, const Vector &position_w)
    {
        using SpecialSupport::d;
        using SpecialSupport::f;
        const X87::Rounder rd;
        const float (*m)[4] = owner.getTransform_o2w().matrix;
        const float dx = f(rd(d(position_w.x) - m[0][3]));
        const float dy = f(rd(d(position_w.y) - m[1][3]));
        const double dzRegister = rd(d(position_w.z) - m[2][3]);
        const float dz = f(dzRegister);
        const float x = f(rd(rd(rd(d(dz) * m[2][0]) + rd(d(dy) * m[1][0])) + rd(d(dx) * m[0][0])));
        const float y = f(rd(rd(rd(d(dz) * m[2][1]) + rd(d(dy) * m[1][1])) + rd(d(dx) * m[0][1])));
        const float z = f(rd(rd(rd(dzRegister * m[2][2]) + rd(d(dy) * m[1][2])) + rd(d(dx) * m[0][2])));
        return Vector(x, y, z);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the recycled vertex lists

// a recycled (emptied) list or a new one
VertexList *ShadowBlobManagerNamespace::createVertexList()
{
    if (!s_vertexListPool.empty())
    {
        VertexList *const vertexList = s_vertexListPool.back();
        vertexList->clear();
        s_vertexListPool.pop_back();
        return vertexList;
    }
    return new VertexList;
}

void ShadowBlobManagerNamespace::destroyVertexList(VertexList *vertexList) { s_vertexListPool.push_back(vertexList); }

int ShadowBlobManagerNamespace::getPooledVertexListCount() { return static_cast<int>(s_vertexListPool.size()); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ShadowBlobShaderPrimitive

void ShadowBlobShaderPrimitive::install()
{
    s_pool.install("ShadowBlobManagerNamespace::ShadowBlobShaderPrimitive memoryBlockManager", 0x38);
    s_shadowBlobShader = ShaderTemplateList::fetchShader("shader/shadowblob.sht");
    ExitChain::add(&ShadowBlobShaderPrimitive::remove, "ShadowBlobManagerNamespace::ShadowBlobShaderPrimitive::remove", 0, false);
}

// the pool, then the shader
void ShadowBlobShaderPrimitive::remove()
{
    s_pool.remove();
    if (s_shadowBlobShader)
        s_shadowBlobShader->release();
    s_shadowBlobShader = nullptr;
}

void ShadowBlobShaderPrimitive::update(float elapsedTime) { s_shadowBlobShader->alter(elapsedTime); }     // Shader slot 4

void *ShadowBlobShaderPrimitive::operator new(size_t) { return s_pool.allocate("ShadowBlobShaderPrimitive"); }
void *ShadowBlobShaderPrimitive::operator new(size_t, void *place) { return place; }
void ShadowBlobShaderPrimitive::operator delete(void *pointer) { s_pool.free(pointer); }
void ShadowBlobShaderPrimitive::operator delete(void *, void *) {}

ShadowBlobShaderPrimitive::ShadowBlobShaderPrimitive(const Transform &transform)
: ShaderPrimitive(),
  m_transform(transform),
  m_vertexList(createVertexList())
{
}

ShadowBlobShaderPrimitive::~ShadowBlobShaderPrimitive() { destroyVertexList(m_vertexList); }

int ShadowBlobShaderPrimitive::getNumberOfVertices() const { return static_cast<int>(m_vertexList->size()); }

void ShadowBlobShaderPrimitive::addVertex(const Vector &position, float u, float v)
{
    Vertex vertex;
    vertex.position = position;
    vertex.u = u;
    vertex.v = v;
    m_vertexList->push_back(vertex);
}

// the wireframe debug flag draws the geometry with the vertex colour shader
const StaticShader &ShadowBlobShaderPrimitive::prepareToView() const
{
    if (s_renderShadowBlobGeometry)
        return ShaderTemplateList::get3dVertexColorStaticShader();
    return s_shadowBlobShader->prepareToView();                                  // Shader slot 5
}

const Vector ShadowBlobShaderPrimitive::getPosition_w() const { return Vector::zero; }

float ShadowBlobShaderPrimitive::getDepthSquaredSortKey() const { return 0.0f; }

int ShadowBlobShaderPrimitive::getVertexBufferSortKey() const { return 0; }

void ShadowBlobShaderPrimitive::prepareToDraw() const
{
    Graphics::setObjectToWorldTransformAndScale(m_transform, Vector::xyz111);

    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    format.setNumberOfTextureCoordinateSets(1);
    format.setTextureCoordinateSetDimension(0, 2);
    DynamicVertexBuffer vertexBuffer(format);
    const int count = static_cast<int>(m_vertexList->size());
    vertexBuffer.lock(count);
    VertexBufferWriteIterator v = vertexBuffer.begin();
    for (int i = 0; i < count; ++i, ++v)
    {
        const Vertex &vertex = (*m_vertexList)[static_cast<size_t>(i)];
        v.setPosition(vertex.position);
        v.setColor0(PackedArgb(VectorArgb::solidWhite));
        v.setTextureCoordinates(0, vertex.u, vertex.v);
    }
    vertexBuffer.unlock();
    Graphics::setVertexBuffer(vertexBuffer);
}

// draws the triangles (wireframe with the debug flag) and returns the primitive to the pool
void ShadowBlobShaderPrimitive::draw() const
{
    const GlFillMode fillMode = Graphics::getFillMode();
    if (s_renderShadowBlobGeometry)
        Graphics::setFillMode(GFM_wire);
    Graphics::drawTriangleList();
    ++s_drawStatistics.primitivesDrawn;
    if (s_renderShadowBlobGeometry)
        Graphics::setFillMode(fillMode);
    delete const_cast<ShadowBlobShaderPrimitive *>(this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ShadowBlobManager

void ShadowBlobManager::install()
{
    s_installed = true;
    ShadowBlobShaderPrimitive::install();
    s_objectList = new ObjectList(0);
    DebugFlags::registerFlag(s_renderShadowBlobGeometry, "ClientObject", "renderShadowBlobGeometry");
    ExitChain::add(&ShadowBlobManager::remove, "ShadowBlobManagerNamespace::remove", 0, false);
}

void ShadowBlobManager::remove()
{
    s_installed = false;
    delete s_objectList;
    s_objectList = nullptr;
    for (size_t i = 0; i < s_vertexListPool.size(); ++i)
        delete s_vertexListPool[i];
    s_vertexListPool.clear();
    DebugFlags::unregisterFlag(s_renderShadowBlobGeometry);
}

bool ShadowBlobManager::isInstalled() { return s_installed; }
bool ShadowBlobManager::getEnabled() { return s_enabled; }
void ShadowBlobManager::setEnabled(bool enabled) { s_enabled = enabled; }

void ShadowBlobManager::enableShadowBlobObject(const ShadowBlobObject &shadowBlobObject)
{
    if (s_enabled)
        s_objectList->addObject(const_cast<ShadowBlobObject *>(&shadowBlobObject));
}

void ShadowBlobManager::disableShadowBlobObject(const ShadowBlobObject &shadowBlobObject)
{
    if (s_enabled)
        s_objectList->removeObject(&shadowBlobObject);
}

// one primitive per rendered appearance; every entered shadow blob object that passes the simple shadow test lets the appearance add its blob triangles
void ShadowBlobManager::renderShadowBlobs(const Appearance &appearance)
{
    const int numberOfShadowBlobs = s_objectList->getNumberOfObjects();
    s_drawStatistics.lastObjectCount = numberOfShadowBlobs;
    if (numberOfShadowBlobs > 0)
    {
        const Camera &camera = ShaderPrimitiveSorter::getCurrentCamera();
        s_currentPrimitive = new ShadowBlobShaderPrimitive(appearance.getTransform_w());

        for (int i = 0; i < numberOfShadowBlobs; ++i)
        {
            const ShadowBlobObject *const shadowBlobObject = static_cast<const ShadowBlobObject *>(static_cast<const ObjectList *>(s_objectList)->getObject(i));
            if (shadowBlobObject)
            {
                const Vector position_w = appearanceSphereCenter_w(*shadowBlobObject);
                const float radius = shadowBlobObject->getRadius();
                if (ShadowManager::simpleShouldRender(camera, position_w, radius))
                    appearance.renderShadowBlob(worldToOwner(*appearance.getOwner(), position_w), radius);  // Appearance slot 27
            }
        }

        if (s_currentPrimitive->getNumberOfVertices() > 0)
        {
            ++s_drawStatistics.primitivesSubmitted;
            s_drawStatistics.verticesSubmitted += s_currentPrimitive->getNumberOfVertices();
            ShaderPrimitiveSorter::add(*s_currentPrimitive, 3);                                              // the BLOB phase
        }
        else
        {
            delete s_currentPrimitive;
            s_currentPrimitive = nullptr;
        }
    }
}

void ShadowBlobManager::addVertex(const Vector &position, float u, float v)
{
    if (s_currentPrimitive)
        s_currentPrimitive->addVertex(position, u, v);
}

void ShadowBlobManager::update(float elapsedTime) { ShadowBlobShaderPrimitive::update(elapsedTime); }

const ShadowBlobManager::DrawStatistics &ShadowBlobManager::getDrawStatistics() { return s_drawStatistics; }
int ShadowBlobManager::getNumberOfShadowBlobObjects() { return s_objectList ? s_objectList->getNumberOfObjects() : 0; }
bool ShadowBlobManager::getRenderShadowBlobGeometry() { return s_renderShadowBlobGeometry; }
