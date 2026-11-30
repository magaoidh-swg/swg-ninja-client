// GlowAppearance.cpp -- see GlowAppearance.h (clientGame).
#include "GlowAppearance.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "Clock.h"
#include "Extent.h"
#include "ExtentList.h"
#include "ClientObjectServices.h"
#include "Object.h"
#include "Random.h"
#include "Shader.h"
#include "SpecialSupport.h"
#include "UtilityDiag.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/VertexBufferFormat.h"

namespace
{
    const float cms_randomScale = 1.1641532e-10f;
    const float cms_quarter = 0.25f;
    const float cms_half = 0.5f;
    const float cms_fadeOutSpeed = 4.0f;
    const float cms_fadeInSpeed = 8.0f;
    GlowAppearance::LineOfSightFunction s_lineOfSight;

    // position | color0 | one two dimensional texture coordinate set
    VertexBufferFormat glowVertexFormat()
    {
        VertexBufferFormat format;
        format.setFlags(0x1109);
        return format;
    }

    // The original asks ClientWorld::collide with CollideParameters quality 1 and the flags 0x18c (tangible, not targetable, child objects,
    // skeletal); true = something is in the way.  ClientWorld::collide is not available to this library, so this default cannot
    // ask the world: it logs UNIMPLEMENTED once and reports the line of sight as clear (glows are never occluded) until a function is installed with setLineOfSightFunction.
    bool defaultLineOfSight(const Object &, const Vector &, const Vector &)
    {
        static bool s_logged = false;
        if (!s_logged)
        {
            s_logged = true;
            UtilityDiag::unimplemented("GlowAppearance line of sight: ClientWorld::collide is not reconstructed; glows are never occluded");
        }
        return false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// LocalShaderPrimitive

GlowAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const GlowAppearance &owner, float sizeEdge, float sizeBehind, float sizeFront, Shader *shaderBehind, Shader *shaderFront,
                                                           const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_shaderBehind(shaderBehind),
  m_shaderFront(shaderFront),
  m_shaderInUse(shaderBehind),
  m_vertexBuffer(glowVertexFormat()),
  m_size(1.0f),
  m_sizeEdge(sizeEdge),
  m_sizeBehind(sizeBehind),
  m_sizeFront(sizeFront),
  m_sphere(Vector::zero, 0.0f),
  m_color(color)
{
    if (m_shaderBehind)
        m_shaderBehind->fetch();
    if (m_shaderFront)
        m_shaderFront->fetch();
    const float radius = (m_sizeBehind < m_sizeFront) ? m_sizeFront : m_sizeBehind;
    m_sphere = Sphere(Vector::zero, radius);
    m_size = m_sizeFront;
}

GlowAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    if (m_shaderBehind)
        m_shaderBehind->release();
    if (m_shaderFront)
        m_shaderFront->release();
    m_shaderInUse = nullptr;
}

// the shader in use animates; the primitive asks to be altered again next frame
float GlowAppearance::LocalShaderPrimitive::alter(float time)
{
    float result = m_shaderInUse->alter(time);                              // Shader slot 4
    AlterResult::incorporateAlterResult(result, 0.0f);
    return result;
}

const StaticShader &GlowAppearance::LocalShaderPrimitive::prepareToView() const { return m_shaderInUse->prepareToView(); }

const Vector GlowAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float GlowAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const { return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w()); }

// the sort key of the vertex buffer
int GlowAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

void GlowAppearance::LocalShaderPrimitive::draw() const { Graphics::drawTriangleFan(); }

// the camera position seen from the glow decides the shader and the size; the quad is drawn at the position of the glow with the orientation of the camera
void GlowAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    const Object &camera = ShaderPrimitiveSorter::getCurrentCamera();
    const Object *const ownerObject = m_owner.getOwner();
    const Transform &glow = ownerObject ? ownerObject->getTransform_o2w() : m_owner.getTransform_w();
    const Transform &cameraTransform = camera.getTransform_o2w();
    const float (*m)[4] = glow.matrix;

    // the camera position in the frame of the glow: dz*m2c + dy*m1c + dx*m0c (summed in that order), then normalised
    const float cx = cameraTransform.matrix[0][3], cy = cameraTransform.matrix[1][3], cz = cameraTransform.matrix[2][3];
    const double dx = rd(d(cx) - m[0][3]);
    const double dy = rd(d(cy) - m[1][3]);
    const double dz = rd(d(cz) - m[2][3]);
    Vector local(f(rd(rd(rd(dz * m[2][0]) + rd(dy * m[1][0])) + rd(dx * m[0][0]))),
                 f(rd(rd(rd(dz * m[2][1]) + rd(dy * m[1][1])) + rd(dx * m[0][1]))),
                 f(rd(rd(rd(dz * m[2][2]) + rd(dy * m[1][2])) + rd(dx * m[0][2]))));
    local.normalize();

    const float z = local.z;
    if (!(0.0f < z))
    {
        // seen from behind (or edge on): the back shader, the size grows from the edge size to the behind size
        if (!m_shaderBehind)
        {
            m_shaderInUse = m_shaderFront;
            m_size = 0.0f;
        }
        else
        {
            m_shaderInUse = m_shaderBehind;
            const double fade = m_owner.getFade();
            const double size = rd(d(m_sizeEdge) - rd(rd(d(m_sizeBehind) - m_sizeEdge) * z));
            m_size = f(rd(size * fade));
        }
    }
    else
    {
        if (!m_shaderFront)
        {
            m_shaderInUse = m_shaderBehind;
            m_size = 0.0f;
        }
        else
        {
            m_shaderInUse = m_shaderFront;
            const double fade = m_owner.getFade();
            const double size = rd(rd(rd(d(m_sizeFront) - m_sizeEdge) * z) + m_sizeEdge);
            m_size = f(rd(size * fade));
        }
    }

    m_vertexBuffer.lock(4);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    const float half = f(rd(d(m_size) * cms_half));
    v.setPosition(half, half, 0.0f);
    v.setTextureCoordinates(0, 0.0f, 0.0f);
    v.setColor0(m_color);
    ++v;
    v.setPosition(half, -half, 0.0f);
    v.setTextureCoordinates(0, 1.0f, 0.0f);
    v.setColor0(m_color);
    ++v;
    v.setPosition(-half, -half, 0.0f);
    v.setTextureCoordinates(0, 1.0f, 1.0f);
    v.setColor0(m_color);
    ++v;
    v.setPosition(-half, half, 0.0f);
    v.setTextureCoordinates(0, 0.0f, 1.0f);
    v.setColor0(m_color);
    m_vertexBuffer.unlock();

    // the transform of the camera, moved to the glow, scaled by the size
    Transform quadTransform = camera.getTransform_o2w();
    quadTransform.matrix[0][3] = m[0][3];
    quadTransform.matrix[1][3] = m[1][3];
    quadTransform.matrix[2][3] = m[2][3];
    const Vector scale(f(rd(1.0 * m_size)), f(rd(1.0 * m_size)), f(rd(1.0 * m_size)));       // Vector::xyz111 * size
    Graphics::setObjectToWorldTransformAndScale(quadTransform, scale);
    Graphics::setVertexBuffer(m_vertexBuffer);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// GlowAppearance

GlowAppearance::GlowAppearance(const ShaderTemplate *shaderTemplateBehind, const ShaderTemplate *shaderTemplateFront, const VectorArgb &color, float sizeEdge, float sizeBehind,
                               float sizeFront)
: Appearance(nullptr),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr),
  m_blocked(false),
  m_fade(0.0f),
  m_visibilityTestInterval(0.0f),
  m_visibilityTimer(0.0f)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    m_visibilityTestInterval = f(rd(rd(d(static_cast<float>(Random::random())) * cms_randomScale) + cms_quarter));

    const Shader *const shaderBehind = shaderTemplateBehind ? shaderTemplateBehind->fetchShader() : nullptr;      // ShaderTemplate slot 8
    const Shader *const shaderFront = shaderTemplateFront ? shaderTemplateFront->fetchShader() : nullptr;
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, sizeEdge, sizeBehind, sizeFront, const_cast<Shader *>(shaderBehind), const_cast<Shader *>(shaderFront), color);
    if (shaderBehind)
        shaderBehind->release();
    if (shaderFront)
        shaderFront->release();

    createExtentAndDpvsObject();
    useRenderEffectsFlag(true);
}

GlowAppearance::~GlowAppearance()
{
    delete m_localShaderPrimitive;
    m_localShaderPrimitive = nullptr;
    ClientObjectDpvs::release(m_dpvsObject);
}

void GlowAppearance::createExtentAndDpvsObject()
{
    if (m_localShaderPrimitive)
    {
        Extent *const extent = new Extent();
        extent->setSphere(m_localShaderPrimitive->getSphere());
        setExtent(ExtentList::fetch(extent));
        DPVS::Model *const model = ClientObjectDpvs::createSphereModel(*getSphere());
        m_dpvsObject = ClientObjectDpvs::createObject(this, model);
        ClientObjectDpvs::release(model);
    }
}

const Sphere *GlowAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

DPVS::Object *GlowAppearance::getDpvsObject() const { return m_dpvsObject; }

float GlowAppearance::alter(float time)
{
    float result = m_localShaderPrimitive->alter(time);
    AlterResult::incorporateAlterResult(result, 0.0f);
    return result;
}

void GlowAppearance::setLineOfSightFunction(LineOfSightFunction function) { s_lineOfSight = function; }
GlowAppearance::LineOfSightFunction GlowAppearance::getLineOfSightFunction() { return s_lineOfSight; }

void GlowAppearance::updateVisibility(float time)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const Object &camera = ShaderPrimitiveSorter::getCurrentCamera();

    m_visibilityTimer = f(rd(d(time) + m_visibilityTimer));
    if (m_visibilityTimer >= m_visibilityTestInterval)             // fcomp; test ah,1: a smaller or unordered timer skips the test
    {
        if (!getRenderedLastFrame())
        {
            m_blocked = true;
        }
        else
        {
            m_blocked = false;
            const Transform &cameraTransform = camera.getTransform_o2w();
            const Vector cameraPosition(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
            const Object *const ownerObject = getOwner();
            const Transform &glow = ownerObject ? ownerObject->getTransform_o2w() : getTransform_w();
            const float (*m)[4] = glow.matrix;
            // the camera must be in front of the glow: (dz*m22 + dy*m12) + dx*m02 > 0
            const double dx = rd(d(cameraPosition.x) - m[0][3]);
            const double dy = rd(d(cameraPosition.y) - m[1][3]);
            const double dz = rd(d(cameraPosition.z) - m[2][3]);
            const double front = rd(rd(rd(dz * m[2][2]) + rd(dy * m[1][2])) + rd(dx * m[0][2]));
            if (0.0 < front)
            {
                const Vector glowPosition(m[0][3], m[1][3], m[2][3]);
                m_blocked = (s_lineOfSight ? s_lineOfSight : defaultLineOfSight)(camera, cameraPosition, glowPosition);
                m_visibilityTestInterval = f(rd(rd(d(static_cast<float>(Random::random())) * cms_randomScale) + cms_quarter));
            }
        }
    }

    if (m_blocked)
    {
        const float v = f(rd(d(m_fade) - rd(d(time) * cms_fadeOutSpeed)));
        m_fade = (0.0f < v) ? v : 0.0f;
    }
    else
    {
        const float v = f(rd(rd(d(time) * cms_fadeInSpeed) + m_fade));
        m_fade = (v < 1.0f) ? v : 1.0f;
    }
}

void GlowAppearance::render() const
{
    const float frameTime = Clock::frameTime();
    const_cast<GlowAppearance *>(this)->updateVisibility(frameTime);
    if (!m_blocked || 0.0f < m_fade)
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}
