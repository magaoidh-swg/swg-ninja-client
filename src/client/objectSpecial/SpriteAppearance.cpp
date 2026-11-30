// SpriteAppearance.cpp -- see SpriteAppearance.h.
#include "SpriteAppearance.h"

#include "AlterResult.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "Extent.h"
#include "ExtentList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Object.h"
#include "Shader.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cmath>
#include <cstdlib>

namespace
{
    SpecialPool s_pool;   // "SpriteAppearance::memoryBlockManager" (0x5c)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SpriteAppearance::LocalShaderPrimitive

// flags 0x110d
VertexBufferFormat SpriteAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setNormal();
    format.setColor0();
    format.setNumberOfTextureCoordinateSets(1);
    format.setTextureCoordinateSetDimension(0, 2);
    return format;
}

SpriteAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const SpriteAppearance &owner, const Vector &center, float radius, Shader *shader, const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_vertexBuffer(getVertexBufferFormat()),
  m_sphere(center, radius),
  m_width(radius),
  m_height(radius),
  m_shader(shader),
  m_color(color),
  m_expireTime(0.0f),
  m_time(0.0f),
  m_forward(true),
  m_pulse(false)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    if (!(radius >= 0.0f))
        WarningStrictFatal("Sphere has negative radius!");            // inlined Sphere::Sphere

    // the pulse period is random in [0.25, 1.24] and the shader animation starts at a random frame
    m_time = 0.0f;
    m_expireTime = f(rd(rd(static_cast<double>(std::rand() % 100) * 0.01f) + 0.25f));
    m_shader->alter(f(rd(static_cast<double>(std::rand() % 100) * 0.01f)));            // Shader slot 4
}

SpriteAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    m_shader->release();
}

// the pulse; the alpha runs 0..1 and back over the random period
float SpriteAppearance::LocalShaderPrimitive::alter(float time)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    if (!m_pulse)
        return AlterResult::cms_keepNoAlter;

    const double advanced = rd(d(time) + m_time);
    m_time = f(advanced);
    if (advanced >= m_expireTime)                                    // fcomp; test ah,1 (C0): a smaller or unordered value skips the reset
    {
        m_time = 0.0f;
        m_forward = !m_forward;
    }

    // alpha: expire == 0 (a zero C3 flag) -> 0; unordered falls through to the division like the machine code does
    float alpha;
    const bool expireIsZero = (m_expireTime == 0.0f);
    if (expireIsZero)
        alpha = 0.0f;
    else if (m_forward)
        alpha = f(rd(d(m_time) / m_expireTime));
    else
        alpha = f(rd(rd(d(m_expireTime) - m_time) / m_expireTime));
    m_color.a = alpha;

    if (m_color.a < 0.0f)                                             // fcomp; test ah,5; jp: only an ordered negative value is clamped (NaN keeps going)
    {
        m_color.a = 0.0f;
        return 0.0f;
    }
    if (m_color.a > 1.0f)
        m_color.a = 1.0f;
    return 0.0f;
}

const StaticShader &SpriteAppearance::LocalShaderPrimitive::prepareToView() const
{
    return m_shader->prepareToView();                                // Shader slot 5
}

const Vector SpriteAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float SpriteAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

int SpriteAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_vertexBuffer.getSortKey();
}

// up to the lock: the centre of the sphere scaled by the uniform scale of the owner (x component), rotated / translated by the owner transform (the third
// rotateTranslate_l2p variant of the binary: z, y, x rows each (c.z*m + c.y*m) + c.x*m) + translation), then into the frame of the current camera
Vector SpriteAppearance::LocalShaderPrimitive::computeCameraSpacePosition() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    const float scale = m_owner.getScale().x;                         // Appearance slot 19
    const Vector &center = m_sphere.getCenter();
    const Vector scaled(f(rd(d(scale) * center.x)), f(rd(d(scale) * center.y)), f(rd(d(scale) * center.z)));

    const float (*m)[4] = m_owner.getTransform_w().matrix;
    const float z = f(rd(rd(rd(rd(d(scaled.z) * m[2][2]) + rd(d(scaled.y) * m[2][1])) + rd(d(scaled.x) * m[2][0])) + m[2][3]));
    const float y = f(rd(rd(rd(rd(d(scaled.z) * m[1][2]) + rd(d(scaled.y) * m[1][1])) + rd(d(scaled.x) * m[1][0])) + m[1][3]));
    const float x = f(rd(rd(rd(rd(d(scaled.z) * m[0][2]) + rd(d(scaled.y) * m[0][1])) + rd(d(scaled.x) * m[0][0])) + m[0][3]));
    const Vector world(x, y, z);

    return ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w().rotateTranslate_p2l(world);     // Object::getTransform_o2w
}

// the four vertices (triangle fan) of the camera facing quad: half extents (scale * width * 0.5, scale * height * 0.5), normal (0, 0, -1), the colour of the sprite and the
// texture coordinates (0,0) (1,0) (1,1) (0,1)
void SpriteAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v, const Vector &p) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const float scale = m_owner.getScale().x;
    const float halfWidth = f(rd(rd(d(scale) * m_width) * 0.5f));
    const float halfHeight = f(rd(rd(d(scale) * m_height) * 0.5f));
    const PackedArgb color(m_color);

    const float left = f(rd(d(p.x) - halfWidth));
    const float right = f(rd(d(p.x) + halfWidth));
    const float top = f(rd(d(p.y) + halfHeight));
    const float bottom = f(rd(d(p.y) - halfHeight));

    v.setPosition(left, top, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, 0.0f, 0.0f);
    ++v;

    v.setPosition(right, top, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, 1.0f, 0.0f);
    ++v;

    v.setPosition(right, bottom, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, 1.0f, 1.0f);
    ++v;

    v.setPosition(left, bottom, p.z);
    v.setNormal(Vector::negativeUnitZ);
    v.setColor0(color);
    v.setTextureCoordinates(0, 0.0f, 1.0f);
}

void SpriteAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const Vector position = computeCameraSpacePosition();
    m_vertexBuffer.lock(4);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v, position);
    m_vertexBuffer.unlock();
    Graphics::setVertexBuffer(m_vertexBuffer);
    Graphics::setObjectToWorldTransformAndScale(ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w(), Vector::xyz111);
}

void SpriteAppearance::LocalShaderPrimitive::draw() const
{
    Graphics::drawTriangleFan();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SpriteAppearance

void SpriteAppearance::install()
{
    s_pool.install("SpriteAppearance::memoryBlockManager", 0x5c);
    ExitChain::add(&SpriteAppearance::remove, "SpriteAppearance::remove", 0, false);
}

void SpriteAppearance::remove() { s_pool.remove(); }

void *SpriteAppearance::operator new(size_t) { return s_pool.allocate("SpriteAppearance"); }
void *SpriteAppearance::operator new(size_t, void *place) { return place; }
void SpriteAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void SpriteAppearance::operator delete(void *, void *) {}

SpriteAppearance::SpriteAppearance(const SpriteAppearanceTemplate *spriteAppearanceTemplate, const Vector &center, float radius, Shader *shader, const VectorArgb &color)
: Appearance(reinterpret_cast<const AppearanceTemplate *>(spriteAppearanceTemplate)),
  m_dpvsObject(nullptr),
  m_localShaderPrimitive(nullptr)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    // the quad is made to contain the sphere: radius * sqrt(2) (function local static, fsqrt of 2.0 stored as a float)
    static const float sqrt2 = f(rd(std::sqrt(2.0)));
    const float scaledRadius = f(rd(d(sqrt2) * radius));

    m_localShaderPrimitive = new LocalShaderPrimitive(*this, center, scaledRadius, shader, color);

    if (!spriteAppearanceTemplate)
    {
        Extent *const extent = new Extent();
        extent->setSphere(m_localShaderPrimitive->getSphere());
        setExtent(ExtentList::fetch(extent));
    }

    DPVS::Model *const model = ClientObjectDpvs::createSphereModel(m_localShaderPrimitive->getSphere());
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
}

SpriteAppearance::~SpriteAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

const Sphere *SpriteAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

// the bounding box of the extent (an empty box without extent)
AxialBox SpriteAppearance::getTangibleExtent() const
{
    const Extent *const extent = static_cast<const Extent *>(getExtent());     // slot 5
    if (extent)
        return extent->getBoundingBox();                                       // Extent slot 12 (+0x30)
    return AxialBox();
}

float SpriteAppearance::alter(float time) { return m_localShaderPrimitive->alter(time); }

// only the alpha of the colour (fourth argument)
void SpriteAppearance::setAlpha(bool, float, bool, float alphaAlpha) { m_localShaderPrimitive->setAlpha(alphaAlpha); }

void SpriteAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }

Shader *SpriteAppearance::getShader() const { return m_localShaderPrimitive->getShader(); }

void SpriteAppearance::setPulse(bool pulse) { m_localShaderPrimitive->setPulse(pulse); }

void SpriteAppearance::setColor(const VectorArgb &color) { m_localShaderPrimitive->setColor(color); }

void SpriteAppearance::setRadius(float radius) { m_localShaderPrimitive->setRadius(radius); }

DPVS::Object *SpriteAppearance::getDpvsObject() const { return m_dpvsObject; }
