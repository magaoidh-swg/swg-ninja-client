// MarkerAppearance.cpp -- see MarkerAppearance.h.
#include "MarkerAppearance.h"

#include "AlterResult.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "MarkerAppearanceTemplate.h"
#include "Object.h"
#include "Shader.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

namespace
{
    SpecialPool s_pool;   // "MarkerAppearance::memoryBlockManager" (0x5c)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// MarkerAppearance::LocalShaderPrimitive

// flags 0x110d
VertexBufferFormat MarkerAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setNormal();
    format.setColor0();
    format.setNumberOfTextureCoordinateSets(1);
    format.setTextureCoordinateSetDimension(0, 2);
    return format;
}

MarkerAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const MarkerAppearance &owner, const MarkerAppearanceTemplate &appearanceTemplate)
: ShaderPrimitive(),
  m_owner(owner),
  m_appearanceTemplate(appearanceTemplate),
  m_vertexBuffer(getVertexBufferFormat()),
  m_sphere(Vector::zero, 1.0f),
  m_width(1.0f),
  m_height(1.0f),
  m_shader(appearanceTemplate.fetchShader()),
  m_color(VectorArgb::solidWhite),
  m_texturesPerSecond(appearanceTemplate.getTexturesPerSecond()),
  m_textureStartIndex(static_cast<float>(appearanceTemplate.getTextureStartIndex())),
  m_textureStopIndexPlusOne(0.0f),
  m_currentTextureIndex(0.0f)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    m_textureStopIndexPlusOne = f(rd(static_cast<double>(appearanceTemplate.getTextureStopIndex()) + 1.0));

    // size and sphere follow the appearance of the parent object
    const Appearance *const target = getTargetAppearance();
    if (target)
    {
        const Sphere &targetSphere = *target->getSphere();                 // Appearance slot 2
        m_sphere = targetSphere;
        m_width = f(rd(d(targetSphere.getRadius()) + targetSphere.getRadius()));
        m_height = m_width;
    }
}

MarkerAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shader)
        m_shader->release();
    m_shader = nullptr;
}

// owner object -> parent (the object it is a child of) -> appearance
const Appearance *MarkerAppearance::LocalShaderPrimitive::getTargetAppearance() const
{
    const Object *const ownerObject = m_owner.getOwner();
    if (!ownerObject)
        return nullptr;
    const Object *const parent = ownerObject->getParent();
    if (!parent)
        return nullptr;
    return parent->getAppearance();
}

// advance the sub-texture index (time * textures per second); beyond the ends it wraps, ping pongs or (mode none) loops until the index is back in range
float MarkerAppearance::LocalShaderPrimitive::alter(float time)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    m_currentTextureIndex = f(rd(rd(d(time) * m_texturesPerSecond) + m_currentTextureIndex));
    for (;;)
    {
        if (m_currentTextureIndex < m_textureStartIndex)
        {
            m_texturesPerSecond = -m_texturesPerSecond;
            m_currentTextureIndex = f(rd(rd(d(m_textureStartIndex) - m_currentTextureIndex) + m_textureStartIndex));
        }
        else if (m_currentTextureIndex >= m_textureStopIndexPlusOne)
        {
            const int mode = m_appearanceTemplate.getTextureAnimationMode();
            if (mode == MarkerAppearanceTemplate::AM_timeBasedWrap)
                m_currentTextureIndex = f(rd(rd(d(m_currentTextureIndex) - m_textureStopIndexPlusOne) + m_textureStartIndex));
            else if (mode == MarkerAppearanceTemplate::AM_timeBasedPingPong)
            {
                m_texturesPerSecond = -m_texturesPerSecond;
                m_currentTextureIndex = f(rd(d(m_textureStopIndexPlusOne) - rd(d(m_currentTextureIndex) - m_textureStopIndexPlusOne)));
            }
        }
        // leave when the index is in [start, stop + 1); an unordered value ends the loop too
        if (m_currentTextureIndex < m_textureStartIndex)
            continue;
        if (m_currentTextureIndex >= m_textureStopIndexPlusOne)
            continue;
        return 0.0f;
    }
}

const StaticShader &MarkerAppearance::LocalShaderPrimitive::prepareToView() const { return m_shader->prepareToView(); }       // Shader slot 5

const Vector MarkerAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float MarkerAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

int MarkerAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// first part: the sphere centre of the target appearance (the parent's, the marker's own without parent) in the space of the current camera, moved towards the camera by
// radius * multiplier + addition
Vector MarkerAppearance::LocalShaderPrimitive::computeCameraSpacePosition(const Sphere *&targetSphere) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    const Appearance *target = getTargetAppearance();
    if (!target)
        target = &m_owner;
    targetSphere = target->getSphere();                                           // Appearance slot 2
    const Vector &c = targetSphere->getCenter();
    const float radius = targetSphere->getRadius();

    float adjustment = f(rd(d(m_appearanceTemplate.getParentRadiusMultiplier()) * radius));
    adjustment = f(rd(d(m_appearanceTemplate.getParentRadiusAddition()) + adjustment));

    const float (*m)[4] = target->getTransform_w().matrix;
    const float z = f(rd(rd(rd(rd(d(m[2][0]) * c.x) + rd(d(m[2][2]) * c.z)) + rd(d(m[2][1]) * c.y)) + m[2][3]));
    const float y = f(rd(rd(rd(rd(d(m[1][0]) * c.x) + rd(d(m[1][2]) * c.z)) + rd(d(m[1][1]) * c.y)) + m[1][3]));
    const float x = f(rd(rd(rd(rd(d(m[0][2]) * c.z) + rd(d(m[0][1]) * c.y)) + rd(d(m[0][0]) * c.x)) + m[0][3]));
    const Vector world(x, y, z);

    Vector position = ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w().rotateTranslate_p2l(world);
    position.z = f(rd(d(position.z) - adjustment));
    return position;
}

// the four vertices: half extent radius * 0.5, the sub-texture rectangle of the current index
void MarkerAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v, const Vector &p, float radius) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    // __ftol of the current index (truncation toward zero), then the sheet rectangle
    const int textureIndex = static_cast<int>(m_currentTextureIndex);
    float left, top, right, bottom;
    m_appearanceTemplate.getUvCoordinates(textureIndex, left, top, right, bottom);

    const float half = f(rd(d(radius) * 0.5f));
    const PackedArgb color(m_color);
    const float xLeft = f(rd(d(p.x) - half));
    const float xRight = f(rd(d(p.x) + half));
    const float yTop = f(rd(d(p.y) + half));
    const float yBottom = f(rd(d(p.y) - half));

    v.setPosition(xLeft, yTop, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, left, top);
    ++v;

    v.setPosition(xRight, yTop, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, right, top);
    ++v;

    v.setPosition(xRight, yBottom, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, right, bottom);
    ++v;

    v.setPosition(xLeft, yBottom, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, left, bottom);
}

void MarkerAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const Sphere *targetSphere = nullptr;
    const Vector position = computeCameraSpacePosition(targetSphere);
    m_vertexBuffer.lock(4);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v, position, targetSphere->getRadius());
    m_vertexBuffer.unlock();
    Graphics::setVertexBuffer(m_vertexBuffer);
    Graphics::setObjectToWorldTransformAndScale(ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w(), Vector::xyz111);
}

void MarkerAppearance::LocalShaderPrimitive::draw() const { Graphics::drawTriangleFan(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// MarkerAppearance

void MarkerAppearance::install()
{
    s_pool.install("MarkerAppearance::memoryBlockManager", 0x5c);
    ExitChain::add(&MarkerAppearance::remove, "MarkerAppearance", 0, false);
}

void MarkerAppearance::remove() { s_pool.remove(); }

void *MarkerAppearance::operator new(size_t) { return s_pool.allocate("MarkerAppearance"); }
void *MarkerAppearance::operator new(size_t, void *place) { return place; }
void MarkerAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void MarkerAppearance::operator delete(void *, void *) {}

MarkerAppearance::MarkerAppearance(const MarkerAppearanceTemplate &appearanceTemplate)
: Appearance(reinterpret_cast<const AppearanceTemplate *>(&appearanceTemplate)),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, appearanceTemplate);
    DPVS::Model *const model = ClientObjectDpvs::createSphereModel(m_localShaderPrimitive->getSphere());
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
}

MarkerAppearance::~MarkerAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

const Sphere *MarkerAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

float MarkerAppearance::alter(float time) { return m_localShaderPrimitive->alter(time); }

void MarkerAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_localShaderPrimitive->setAlpha(alphaAlpha); }

void MarkerAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }

DPVS::Object *MarkerAppearance::getDpvsObject() const { return m_dpvsObject; }
