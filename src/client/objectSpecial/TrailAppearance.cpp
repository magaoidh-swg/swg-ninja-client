// TrailAppearance.cpp -- see TrailAppearance.h.
#include "TrailAppearance.h"

#include "AlterResult.h"
#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "Object.h"
#include "ShaderTemplateList.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "StaticShader.h"
#include "Transform.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cmath>
#include <utility>

namespace
{
    SpecialPool s_pool;             // "TrailAppearance memoryBlockManager" (0x5c)
    SpecialPool s_primitivePool;    // "TrailAppearance::LocalShaderPrimitive memoryBlockManager" (0x78)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// TrailAppearance::LocalShaderPrimitive

void TrailAppearance::LocalShaderPrimitive::install()
{
    s_primitivePool.install("TrailAppearance::LocalShaderPrimitive memoryBlockManager", memoryBlockElementSize<TrailAppearance::LocalShaderPrimitive>(0x78));
    ExitChain::add(&TrailAppearance::LocalShaderPrimitive::remove, "TrailAppearance::LocalShaderPrimitive::remove", 0, false);
}

void TrailAppearance::LocalShaderPrimitive::remove() { s_primitivePool.remove(); }

void *TrailAppearance::LocalShaderPrimitive::operator new(size_t) { return s_primitivePool.allocate("TrailAppearance::LocalShaderPrimitive"); }
void *TrailAppearance::LocalShaderPrimitive::operator new(size_t, void *place) { return place; }
void TrailAppearance::LocalShaderPrimitive::operator delete(void *pointer) { s_primitivePool.free(pointer); }
void TrailAppearance::LocalShaderPrimitive::operator delete(void *, void *) {}

// flags 9
VertexBufferFormat TrailAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    return format;
}

TrailAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const TrailAppearance &owner, const Object *followObject, float width, const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_followObject(followObject),
  m_width(width),
  m_color(color),
  m_sphere(Sphere::unit),
  m_vertexBuffer(getVertexBufferFormat()),
  m_startPosition_w(),
  m_endPosition_w(),
  m_killTime(1.0f),
  m_killTimeElapsed(0.0f),
  m_dead(false)
{
    const Transform &transform = followObject->getTransform_o2w();
    m_startPosition_w = Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
    m_endPosition_w = m_startPosition_w;
}

TrailAppearance::LocalShaderPrimitive::~LocalShaderPrimitive() {}

float TrailAppearance::LocalShaderPrimitive::alter(float elapsedTime)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    if (m_followObject.getPointer())
    {
        const Transform &transform = m_followObject->getTransform_o2w();
        m_endPosition_w = Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
        return 0.0f;
    }

    // the followed object is gone: fade out for the kill time (Timer::updateZero)
    const double advanced = rd(d(elapsedTime) + m_killTimeElapsed);
    m_killTimeElapsed = f(advanced);
    const bool expired = advanced >= m_killTime;                // smaller or unordered -> not expired
    if (expired)
        m_killTimeElapsed = 0.0f;
    m_dead = expired;
    return expired ? AlterResult::cms_kill : 0.0f;
}

const StaticShader &TrailAppearance::LocalShaderPrimitive::prepareToView() const
{
    return ShaderTemplateList::get3dVertexColorAStaticShader().prepareToView();
}

const Vector TrailAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float TrailAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

int TrailAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// sqrt(end.magnitudeBetweenSquared(start)): the squared distance, then fsqrt, stored as a float
float TrailAppearance::LocalShaderPrimitive::computeLength() const
{
    const X87::Rounder rd;
    const double squared = SpecialSupport::magnitudeBetweenSquaredRegister(m_endPosition_w, m_startPosition_w, rd);
    return SpecialSupport::f(rd(std::sqrt(squared)));
}

// between lock and unlock.  The quad lies along the local Z axis of the owner: its width direction is Z x (camera in the local frame), normalized and scaled; the
// near end (the end position, at `length`) carries the colour with alpha 0.33 * fade, the far end alpha 0.  Vertices (triangle fan): (Z*len + w) (Z*len - w) (-w) (w).
void TrailAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v, const Vector &cameraPosition) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const Transform &transform = m_owner.getTransform_w();

    // the camera relative to the owner, in the owner's local frame (the translation is subtracted first and stays unrounded)
    const double dx = rd(d(cameraPosition.x) - transform.matrix[0][3]);
    const double dy = rd(d(cameraPosition.y) - transform.matrix[1][3]);
    const double dz = rd(d(cameraPosition.z) - transform.matrix[2][3]);
    const Vector local = SpecialSupport::inverseRotate(transform, dx, dy, dz, rd);

    Vector widthVector = SpecialSupport::crossStored(Vector::unitZ, local, rd);     // b0 x local
    widthVector.normalize();
    widthVector.x = f(rd(d(widthVector.x) * m_width));
    widthVector.y = f(rd(d(widthVector.y) * m_width));
    widthVector.z = f(rd(d(widthVector.z) * m_width));

    const float length = computeLength();

    // the fade: 1 while the followed object lives, then (kill time - elapsed) / kill time (0 for a zero kill time), times 0.33
    double fade;
    if (m_followObject.getPointer())
        fade = 1.0;
    else if (m_killTime == 0.0f)
        fade = 0.0;
    else
        fade = rd(rd(d(m_killTime) - m_killTimeElapsed) / m_killTime);
    const VectorArgb nearColor(f(rd(fade * 0.33f)), m_color.r, m_color.g, m_color.b);
    const VectorArgb farColor(0.0f, m_color.r, m_color.g, m_color.b);

    const Vector alongA(f(rd(d(Vector::unitZ.x) * length)), f(rd(d(Vector::unitZ.y) * length)), f(rd(d(Vector::unitZ.z) * length)));
    const Vector plus(f(rd(d(alongA.x) + widthVector.x)), f(rd(d(alongA.y) + widthVector.y)), f(rd(d(alongA.z) + widthVector.z)));
    v.setPosition(plus);
    v.setColor0(PackedArgb(nearColor));
    ++v;

    const Vector alongB(f(rd(d(Vector::unitZ.x) * length)), f(rd(d(Vector::unitZ.y) * length)), f(rd(d(Vector::unitZ.z) * length)));
    const Vector minus(f(rd(d(alongB.x) - widthVector.x)), f(rd(d(alongB.y) - widthVector.y)), f(rd(d(alongB.z) - widthVector.z)));
    v.setPosition(minus);
    v.setColor0(PackedArgb(nearColor));
    ++v;

    v.setPosition(-widthVector);
    v.setColor0(PackedArgb(farColor));
    ++v;

    v.setPosition(widthVector);
    v.setColor0(PackedArgb(farColor));
}

void TrailAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const Transform &cameraTransform = ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w();
    const Vector cameraPosition(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
    m_vertexBuffer.lock(4);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v, cameraPosition);
    m_vertexBuffer.unlock();
    Graphics::setObjectToWorldTransformAndScale(m_owner.getTransform_w(), Vector::xyz111);
    Graphics::setVertexBuffer(m_vertexBuffer);
}

void TrailAppearance::LocalShaderPrimitive::draw() const { Graphics::drawTriangleFan(); }

// the sphere is centred at (0, 0, d) with radius d where d is the approximate length of end - start: the three absolute differences (each stored as a float)
// sorted ascending, largest + (middle * 0.34375 + smallest * 0.25)
const Sphere &TrailAppearance::LocalShaderPrimitive::getSphere() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    float smallest = std::fabs(f(rd(d(m_endPosition_w.x) - m_startPosition_w.x)));
    float middle = std::fabs(f(rd(d(m_endPosition_w.y) - m_startPosition_w.y)));
    float largest = std::fabs(f(rd(d(m_endPosition_w.z) - m_startPosition_w.z)));
    if (middle < smallest)
        std::swap(smallest, middle);
    if (largest < smallest)
        std::swap(largest, smallest);
    if (largest < middle)
        std::swap(largest, middle);
    const double length = rd(d(largest) + rd(rd(d(middle) * 0.34375f) + rd(d(smallest) * 0.25f)));

    m_sphere.setCenter(f(rd(d(Vector::unitZ.x) * length)), f(rd(d(Vector::unitZ.y) * length)), f(rd(d(Vector::unitZ.z) * length)));
    m_sphere.setRadius(f(length));
    return m_sphere;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// TrailAppearance

void TrailAppearance::install()
{
    s_pool.install("TrailAppearance memoryBlockManager", memoryBlockElementSize<TrailAppearance>(0x5c));
    LocalShaderPrimitive::install();
    ExitChain::add(&TrailAppearance::remove, "TrailAppearanceNamespace::remove", 0, false);
}

void TrailAppearance::remove() { s_pool.remove(); }

void *TrailAppearance::operator new(size_t) { return s_pool.allocate("TrailAppearance"); }
void *TrailAppearance::operator new(size_t, void *place) { return place; }
void TrailAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void TrailAppearance::operator delete(void *, void *) {}

TrailAppearance::TrailAppearance(const Object *followObject, float width, const VectorArgb &color)
: Appearance(nullptr),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, followObject, width, color);
    updateDpvsTestModel();
    useRenderEffectsFlag(true);
}

TrailAppearance::~TrailAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

// LocalShaderPrimitive slot 19
const Sphere *TrailAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

float TrailAppearance::alter(float time) { return m_localShaderPrimitive->alter(time); }

void TrailAppearance::render() const { ShaderPrimitiveSorter::add(*m_localShaderPrimitive); }

bool TrailAppearance::isAlive() const { return m_localShaderPrimitive->isAlive(); }

DPVS::Object *TrailAppearance::getDpvsObject() const { return m_dpvsObject; }

// the box (-w,-w,0)..(w,w,128)
void TrailAppearance::updateDpvsTestModel()
{
    const float width = m_localShaderPrimitive->getWidth();
    AxialBox box;
    box.setMin(Vector(-width, -width, 0.0f));
    box.setMax(Vector(width, width, 128.0f));
    if (m_dpvsObject)
    {
        DPVS::Model *const model = ClientObjectDpvs::createBoxModel(box);
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
    }
    else
        m_dpvsObject = ClientObjectDpvs::createObject(this, box);
}
