// RibbonAppearance.cpp -- see RibbonAppearance.h.
#include "RibbonAppearance.h"

#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "StaticShader.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>

namespace
{
    SpecialPool s_pool;             // "RibbonAppearance memoryBlockManager" (0x5c)
    SpecialPool s_primitivePool;    // "RibbonAppearance::LocalShaderPrimitive memoryBlockManager" (0x5c)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RibbonAppearance::LocalShaderPrimitive

void RibbonAppearance::LocalShaderPrimitive::install()
{
    s_primitivePool.install("RibbonAppearance::LocalShaderPrimitive memoryBlockManager", memoryBlockElementSize<RibbonAppearance::LocalShaderPrimitive>(0x5c));
    ExitChain::add(&RibbonAppearance::LocalShaderPrimitive::remove, "RibbonAppearance::LocalShaderPrimitive::remove", 0, false);
}

void RibbonAppearance::LocalShaderPrimitive::remove() { s_primitivePool.remove(); }

void *RibbonAppearance::LocalShaderPrimitive::operator new(size_t) { return s_primitivePool.allocate("RibbonAppearance::LocalShaderPrimitive"); }
void *RibbonAppearance::LocalShaderPrimitive::operator new(size_t, void *place) { return place; }
void RibbonAppearance::LocalShaderPrimitive::operator delete(void *pointer) { s_primitivePool.free(pointer); }
void RibbonAppearance::LocalShaderPrimitive::operator delete(void *, void *) {}

// flags 9
VertexBufferFormat RibbonAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    return format;
}

RibbonAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const RibbonAppearance &owner, const PointList &pointList, float width, const VectorArgb &color, bool closed)
: ShaderPrimitive(),
  m_owner(owner),
  m_pointList(pointList),
  m_width(width),
  m_color(color),
  m_closed(closed),
  m_sphere(Sphere::unit),
  m_vertexBuffer(getVertexBufferFormat())
{
}

RibbonAppearance::LocalShaderPrimitive::~LocalShaderPrimitive() {}

// ShaderTemplateList::get3dVertexColorAZStaticShader.prepareToView (the static shader's virtual slot 5)
const StaticShader &RibbonAppearance::LocalShaderPrimitive::prepareToView() const
{
    return ShaderTemplateList::get3dVertexColorAZStaticShader().prepareToView();
}

const Vector RibbonAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float RibbonAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

// DynamicVertexBuffer::getSortKey (virtual slot 3 of the buffer)
int RibbonAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const
{
    return m_vertexBuffer.getSortKey();
}

// the vertices; see writeVertices
void RibbonAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const int count = static_cast<int>((m_pointList.size() + (m_closed ? 1u : 0u)) * 2u);
    m_vertexBuffer.lock(count);
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v);
    m_vertexBuffer.unlock();
    Graphics::setObjectToWorldTransformAndScale(m_owner.getTransform_w(), Vector::xyz111);
    Graphics::setVertexBuffer(m_vertexBuffer);
}

// The body of between the lock and the unlock.  Two vertices per point: the point (rotated into world space) offset by +-width along the world Y axis, brought back
// into the local frame of the owner; the first vertex goes through the inlined copy of Transform::rotateTranslate_p2l, the second through the out of line copy.
void RibbonAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    const Transform &transform = m_owner.getTransform_w();
    const PackedArgb color(m_color);

    Vector first0;
    Vector first1;
    const size_t n = m_pointList.size();
    for (size_t i = 0; i < n; ++i)
    {
        const Vector position = SpecialSupport::inlineLocalToParent(transform, m_pointList[i], rd);
        const Vector offsetA(f(rd(d(Vector::unitY.x) * m_width)), f(rd(d(Vector::unitY.y) * m_width)), f(rd(d(Vector::unitY.z) * m_width)));
        const Vector plus(f(rd(d(position.x) + offsetA.x)), f(rd(d(position.y) + offsetA.y)), f(rd(d(position.z) + offsetA.z)));
        const Vector vertex0 = SpecialSupport::inlineParentToLocal(transform, plus, rd);
        v.setPosition(vertex0);
        v.setColor0(color);
        ++v;

        const Vector offsetB(f(rd(d(m_width) * Vector::unitY.x)), f(rd(d(Vector::unitY.y) * m_width)), f(rd(d(Vector::unitY.z) * m_width)));
        const Vector minus(f(rd(d(position.x) - offsetB.x)), f(rd(d(position.y) - offsetB.y)), f(rd(d(position.z) - offsetB.z)));
        const Vector vertex1 = transform.rotateTranslate_p2l(minus);
        v.setPosition(vertex1);
        v.setColor0(color);
        ++v;

        if (i == 0)
        {
            first0 = vertex0;
            first1 = vertex1;
        }
    }

    if (m_closed)
    {
        v.setPosition(first0);
        v.setColor0(color);
        ++v;
        v.setPosition(first1);
        v.setColor0(color);
        ++v;
    }
}

// the strip is drawn without culling
void RibbonAppearance::LocalShaderPrimitive::draw() const
{
    const GlCullMode cullMode = Graphics::getCullMode();
    Graphics::setCullMode(GCM_none);
    Graphics::drawTriangleStrip();
    Graphics::setCullMode(cullMode);
}

const Sphere &RibbonAppearance::LocalShaderPrimitive::getSphere() const { return m_sphere; }

// the list is copied, the sphere is the centroid and the distance of the farthest point (x87 order)
void RibbonAppearance::LocalShaderPrimitive::setPointList(const PointList &pointList)
{
    if (&pointList != &m_pointList)
        m_pointList = pointList;

    const size_t n = m_pointList.size();
    if (n == 0)
    {
        m_sphere = Sphere::unit;
        return;
    }

    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    // the three sums stay in x87 registers (each add rounded to the precision control)
    double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        sumX = rd(sumX + m_pointList[i].x);
        sumY = rd(sumY + m_pointList[i].y);
        sumZ = rd(sumZ + m_pointList[i].z);
    }
    // sumZ is stored to a float before the reciprocal is formed
    const float sumZStored = f(sumZ);

    // fild n; fdivr 1.0: the reciprocal stays in a register for the x product and is stored (as a float) for the y and z products
    const double inverse = rd(1.0 / static_cast<double>(n));
    const float inverseStored = f(inverse);
    const float centerX = f(rd(inverse * sumX));
    const float centerY = f(rd(sumY * inverseStored));
    const float centerZ = f(rd(d(sumZStored) * inverseStored));

    // largest squared distance: (dz*dz + dy*dy) + dx*dx with the differences kept in registers; the maximum is the stored float of the sum.  fcomp / test ah,5 / jnp keeps the
    // old maximum only when the new value is smaller (C0 alone); equal, larger and unordered values replace it
    float maximum = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const double dx = rd(d(centerX) - m_pointList[i].x);
        const double dy = rd(d(centerY) - m_pointList[i].y);
        const double dz = rd(d(centerZ) - m_pointList[i].z);
        const double e = rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx));
        if (!(e < static_cast<double>(maximum)))
            maximum = f(e);
    }

    m_sphere.setCenter(centerX, centerY, centerZ);
    m_sphere.setRadius(f(rd(std::sqrt(static_cast<double>(maximum)))));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RibbonAppearance

// pool, the primitive pool, ExitChain "RibbonAppearanceNamespace::remove"
void RibbonAppearance::install()
{
    s_pool.install("RibbonAppearance memoryBlockManager", memoryBlockElementSize<RibbonAppearance>(0x5c));
    LocalShaderPrimitive::install();
    ExitChain::add(&RibbonAppearance::remove, "RibbonAppearanceNamespace::remove", 0, false);
}

void RibbonAppearance::remove() { s_pool.remove(); }

void *RibbonAppearance::operator new(size_t) { return s_pool.allocate("RibbonAppearance"); }
void *RibbonAppearance::operator new(size_t, void *place) { return place; }
void RibbonAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void RibbonAppearance::operator delete(void *, void *) {}

RibbonAppearance::RibbonAppearance(const PointList &pointList, float width, const VectorArgb &color, bool closed)
: Appearance(nullptr),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, pointList, width, color, closed);
    updateDpvsTestModel();
}

RibbonAppearance::~RibbonAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

const Sphere *RibbonAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

void RibbonAppearance::render() const
{
    if (m_localShaderPrimitive->shouldRender())
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}

const RibbonAppearance::PointList &RibbonAppearance::getPointList() const { return m_localShaderPrimitive->getPointList(); }

void RibbonAppearance::setPointList(const PointList &pointList)
{
    m_localShaderPrimitive->setPointList(pointList);
    updateDpvsTestModel();
}

DPVS::Object *RibbonAppearance::getDpvsObject() const { return m_dpvsObject; }

// the box of the cube around the primitive's sphere
void RibbonAppearance::updateDpvsTestModel()
{
    using SpecialSupport::f;
    const X87::Rounder rd;
    const Sphere &sphere = m_localShaderPrimitive->getSphere();
    const Vector &center = sphere.getCenter();
    const float radius = sphere.getRadius();

    const Vector minimum(f(rd(static_cast<double>(center.x) - radius)), f(rd(static_cast<double>(center.y) - radius)), f(rd(static_cast<double>(center.z) - radius)));
    const Vector maximum(f(rd(static_cast<double>(radius) + center.x)), f(rd(static_cast<double>(radius) + center.y)), f(rd(static_cast<double>(radius) + center.z)));
    AxialBox box;
    box.setMin(minimum);
    box.setMax(maximum);

    if (m_dpvsObject)
    {
        DPVS::Model *const model = ClientObjectDpvs::createBoxModel(box);
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
    }
    else
        m_dpvsObject = ClientObjectDpvs::createObject(this, box);
}
