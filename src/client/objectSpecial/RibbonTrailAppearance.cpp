// RibbonTrailAppearance.cpp -- see RibbonTrailAppearance.h.
#include "RibbonTrailAppearance.h"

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

namespace
{
    SpecialPool s_pool;                                    // "RibbonTrailAppearance memoryBlockManager" (0x5c)
    SpecialPool s_primitivePool;                           // "RibbonTrailAppearance::LocalShaderPrimitive memoryBlockManager" (0x70)
    std::vector<RibbonTrailAppearance::PointList *> s_pointListPool;   // 10, the recycled sample lists
    const float s_radius = 4.0f;                           // the constant sphere radius / DPVS box half size (0x40800000)
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RibbonTrailAppearance::LocalShaderPrimitive

// the pool and the ExitChain entry
void RibbonTrailAppearance::LocalShaderPrimitive::install()
{
    s_primitivePool.install("RibbonTrailAppearance::LocalShaderPrimitive memoryBlockManager", memoryBlockElementSize<RibbonTrailAppearance::LocalShaderPrimitive>(0x70));
    ExitChain::add(&RibbonTrailAppearance::LocalShaderPrimitive::remove, "RibbonTrailAppearance::LocalShaderPrimitive::remove", 0, false);
}

// the recycled sample lists are destroyed, then the pool
void RibbonTrailAppearance::LocalShaderPrimitive::remove()
{
    for (size_t i = 0; i < s_pointListPool.size(); ++i)
        delete s_pointListPool[i];
    s_pointListPool.clear();
    s_primitivePool.remove();
}

void *RibbonTrailAppearance::LocalShaderPrimitive::operator new(size_t) { return s_primitivePool.allocate("RibbonTrailAppearance::LocalShaderPrimitive"); }
void *RibbonTrailAppearance::LocalShaderPrimitive::operator new(size_t, void *place) { return place; }
void RibbonTrailAppearance::LocalShaderPrimitive::operator delete(void *pointer) { s_primitivePool.free(pointer); }
void RibbonTrailAppearance::LocalShaderPrimitive::operator delete(void *, void *) {}

// flags 9
VertexBufferFormat RibbonTrailAppearance::LocalShaderPrimitive::getVertexBufferFormat()
{
    VertexBufferFormat format;
    format.setPosition();
    format.setColor0();
    return format;
}

// a recycled list (emptied) or a new one
RibbonTrailAppearance::PointList *RibbonTrailAppearance::LocalShaderPrimitive::createPointList()
{
    if (!s_pointListPool.empty())
    {
        PointList *const pointList = s_pointListPool.back();
        s_pointListPool.pop_back();
        pointList->clear();
        return pointList;
    }
    return new PointList;
}

void RibbonTrailAppearance::LocalShaderPrimitive::destroyPointList(PointList *pointList) { s_pointListPool.push_back(pointList); }

int RibbonTrailAppearance::LocalShaderPrimitive::getPooledPointListCount() { return static_cast<int>(s_pointListPool.size()); }

RibbonTrailAppearance::LocalShaderPrimitive::LocalShaderPrimitive(const RibbonTrailAppearance &owner, const Object *followObject, float width, const VectorArgb &color)
: ShaderPrimitive(),
  m_owner(owner),
  m_followObject(followObject),
  m_width(width),
  m_color(color),
  m_sphere(Vector::zero, s_radius),
  m_vertexBuffer(getVertexBufferFormat()),
  m_startPosition_w(),
  m_killTime(1.0f),
  m_killTimeElapsed(0.0f),
  m_kill(false),
  m_dead(false),
  m_pointList(nullptr)
{
    const Transform &transform = followObject->getTransform_o2w();
    m_startPosition_w = Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
    m_pointList = createPointList();
}

RibbonTrailAppearance::LocalShaderPrimitive::~LocalShaderPrimitive()
{
    destroyPointList(m_pointList);
}

float RibbonTrailAppearance::LocalShaderPrimitive::alter(float elapsedTime)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    if (m_kill)
    {
        // Timer::updateZero: time += elapsed (stored as a float); expired -> time = 0
        const double advanced = rd(d(elapsedTime) + m_killTimeElapsed);
        m_killTimeElapsed = f(advanced);
        bool dead = false;
        if (advanced >= m_killTime)                                // a smaller or unordered time is not expired
        {
            m_killTimeElapsed = 0.0f;
            dead = true;
        }
        m_dead = dead;
        return dead ? AlterResult::cms_kill : 0.0f;
    }

    if (!m_followObject.getPointer())
    {
        kill();
        return AlterResult::cms_kill;
    }

    // age the samples and drop the expired ones (ordered age < 0)
    PointList &list = *m_pointList;
    size_t n = list.size();
    size_t i = 0;
    while (i < n)
    {
        const double age = rd(d(list[i].age) - elapsedTime);
        list[i].age = f(age);
        if (age < 0.0)
        {
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
            --n;
        }
        else
            ++i;
    }

    // add the current world position of the followed object when it is farther than 0.1 from the newest sample (0.010000001 = float(0.1)^2)
    const Transform &transform = m_followObject->getTransform_o2w();
    const Vector position(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
    bool shouldAdd = list.empty();
    if (!shouldAdd)
    {
        const double e = SpecialSupport::magnitudeBetweenSquaredRegister(list.back().position, position, rd);
        shouldAdd = e > static_cast<double>(0.010000001f);         // compared with: only a greater (ordered) value adds
    }
    if (shouldAdd)
    {
        const Transform &again = m_followObject->getTransform_o2w();
        Sample sample;
        sample.position = Vector(again.matrix[0][3], again.matrix[1][3], again.matrix[2][3]);
        sample.age = 1.0f;
        list.push_back(sample);
    }
    return 0.0f;
}

const StaticShader &RibbonTrailAppearance::LocalShaderPrimitive::prepareToView() const
{
    return ShaderTemplateList::get3dVertexColorAZStaticShader().prepareToView();
}

const Vector RibbonTrailAppearance::LocalShaderPrimitive::getPosition_w() const
{
    const Transform &transform = m_owner.getTransform_w();
    return Vector(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
}

float RibbonTrailAppearance::LocalShaderPrimitive::getDepthSquaredSortKey() const
{
    return SpecialSupport::distanceSquaredSortKey(m_owner.getTransform_w());
}

int RibbonTrailAppearance::LocalShaderPrimitive::getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

// the loop between lock and unlock.  For every sample: the direction to the next sample (to the previous one for the last), cross the direction with the vector to the
// camera, normalize, scale by the width: the ribbon is perpendicular to both.  The first vertex goes through the inlined inverse transform of the owner, the second through
// the out of line Transform::rotateTranslate_p2l.  The alpha runs from 0 at the oldest sample to 0.5 * fade at the newest.
void RibbonTrailAppearance::LocalShaderPrimitive::writeVertices(VertexBufferWriteIterator &v, const Vector &cameraPosition) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;

    const PointList &list = *m_pointList;
    const size_t n = list.size();
    const Transform &transform = m_owner.getTransform_w();

    for (size_t i = 0; i < n; ++i)
    {
        const Vector &position = list[i].position;
        const Vector toCamera(f(rd(d(position.x) - cameraPosition.x)), f(rd(d(position.y) - cameraPosition.y)), f(rd(d(position.z) - cameraPosition.z)));

        Vector direction;
        if (i == n - 1)
        {
            const Vector &previous = list[i - 1].position;
            direction = Vector(f(rd(d(position.x) - previous.x)), f(rd(d(position.y) - previous.y)), f(rd(d(position.z) - previous.z)));
        }
        else
        {
            const Vector &next = list[i + 1].position;
            direction = Vector(f(rd(d(next.x) - position.x)), f(rd(d(next.y) - position.y)), f(rd(d(next.z) - position.z)));
        }

        Vector widthVector = SpecialSupport::crossStored(direction, toCamera, rd);
        widthVector.normalize();
        widthVector.x = f(rd(d(widthVector.x) * m_width));
        widthVector.y = f(rd(d(widthVector.y) * m_width));
        widthVector.z = f(rd(d(widthVector.z) * m_width));

        // fade: 1 while alive; while dying (kill time - elapsed) / kill time, 0 for a zero kill time
        double fade;
        if (!m_kill)
            fade = 1.0;
        else if (m_killTime == 0.0f)
            fade = 0.0;
        else
            fade = rd(rd(d(m_killTime) - m_killTimeElapsed) / m_killTime);
        const double halfFade = rd(rd(fade) * 0.5f);                                    // fade * 0.5
        const float alpha = f(rd(rd(static_cast<double>(i) / static_cast<double>(static_cast<int>(n) - 1)) * f(halfFade)));    // i / (n - 1), times the stored float
        const VectorArgb color(alpha, m_color.r, m_color.g, m_color.b);
        const PackedArgb packed(color);

        const Vector plus(f(rd(d(widthVector.x) + position.x)), f(rd(d(widthVector.y) + position.y)), f(rd(d(widthVector.z) + position.z)));
        const double dx = rd(d(plus.x) - transform.matrix[0][3]);
        const double dy = rd(d(plus.y) - transform.matrix[1][3]);
        const double dz = rd(d(plus.z) - transform.matrix[2][3]);
        v.setPosition(SpecialSupport::inverseRotate(transform, dx, dy, dz, rd));
        v.setColor0(packed);
        ++v;

        const Vector minus(f(rd(d(position.x) - widthVector.x)), f(rd(d(position.y) - widthVector.y)), f(rd(d(position.z) - widthVector.z)));
        v.setPosition(transform.rotateTranslate_p2l(minus));
        v.setColor0(PackedArgb(color));
        ++v;
    }
}

void RibbonTrailAppearance::LocalShaderPrimitive::prepareToDraw() const
{
    const Transform &cameraTransform = ShaderPrimitiveSorter::getCurrentCamera().getTransform_o2w();
    const Vector cameraPosition(cameraTransform.matrix[0][3], cameraTransform.matrix[1][3], cameraTransform.matrix[2][3]);
    m_vertexBuffer.lock(static_cast<int>(m_pointList->size() << 1));
    VertexBufferWriteIterator v = m_vertexBuffer.begin();
    writeVertices(v, cameraPosition);
    m_vertexBuffer.unlock();
    Graphics::setObjectToWorldTransformAndScale(m_owner.getTransform_w(), Vector::xyz111);
    Graphics::setVertexBuffer(m_vertexBuffer);
}

void RibbonTrailAppearance::LocalShaderPrimitive::draw() const { Graphics::drawTriangleStrip(); }

const Sphere &RibbonTrailAppearance::LocalShaderPrimitive::getSphere() const { return m_sphere; }

bool RibbonTrailAppearance::LocalShaderPrimitive::shouldRender() const { return m_pointList->size() > 1; }

bool RibbonTrailAppearance::LocalShaderPrimitive::isAlive() const { return !m_dead; }

void RibbonTrailAppearance::LocalShaderPrimitive::kill() { m_kill = true; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// RibbonTrailAppearance

void RibbonTrailAppearance::install()
{
    s_pool.install("RibbonTrailAppearance memoryBlockManager", memoryBlockElementSize<RibbonTrailAppearance>(0x5c));
    LocalShaderPrimitive::install();
    ExitChain::add(&RibbonTrailAppearance::remove, "RibbonTrailAppearanceNamespace::remove", 0, false);
}

void RibbonTrailAppearance::remove() { s_pool.remove(); }

void *RibbonTrailAppearance::operator new(size_t) { return s_pool.allocate("RibbonTrailAppearance"); }
void *RibbonTrailAppearance::operator new(size_t, void *place) { return place; }
void RibbonTrailAppearance::operator delete(void *pointer) { s_pool.free(pointer); }
void RibbonTrailAppearance::operator delete(void *, void *) {}

RibbonTrailAppearance::RibbonTrailAppearance(const Object *followObject, float width, const VectorArgb &color)
: Appearance(nullptr),
  m_localShaderPrimitive(nullptr),
  m_dpvsObject(nullptr)
{
    m_localShaderPrimitive = new LocalShaderPrimitive(*this, followObject, width, color);
    updateDpvsTestModel();
    useRenderEffectsFlag(true);
}

RibbonTrailAppearance::~RibbonTrailAppearance()
{
    delete m_localShaderPrimitive;
    ClientObjectDpvs::release(m_dpvsObject);
}

const Sphere *RibbonTrailAppearance::getSphere() const { return &m_localShaderPrimitive->getSphere(); }

float RibbonTrailAppearance::alter(float time) { return m_localShaderPrimitive->alter(time); }

void RibbonTrailAppearance::render() const
{
    if (m_localShaderPrimitive->shouldRender())
        ShaderPrimitiveSorter::add(*m_localShaderPrimitive);
}

bool RibbonTrailAppearance::isAlive() const { return m_localShaderPrimitive->isAlive(); }

void RibbonTrailAppearance::kill() { m_localShaderPrimitive->kill(); }

DPVS::Object *RibbonTrailAppearance::getDpvsObject() const { return m_dpvsObject; }

// the box (-4,-4,-4)..(4,4,4)
void RibbonTrailAppearance::updateDpvsTestModel()
{
    AxialBox box;
    box.setMin(Vector(-s_radius, -s_radius, -s_radius));
    box.setMax(Vector(s_radius, s_radius, s_radius));
    if (m_dpvsObject)
    {
        DPVS::Model *const model = ClientObjectDpvs::createBoxModel(box);
        ClientObjectDpvs::setTestModel(m_dpvsObject, model);
        ClientObjectDpvs::release(model);
    }
    else
        m_dpvsObject = ClientObjectDpvs::createObject(this, box);
}
