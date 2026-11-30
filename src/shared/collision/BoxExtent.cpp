// BoxExtent.cpp -- see BoxExtent.h.
#include "BoxExtent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "Intersect3d.h"
#include "MemoryBlockManager.h"
#include "X87Precision.h"

#include <cmath>
#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_EXBX = TAG(E, X, B, X);
    const Tag TAG_BOX = TAG_STR("BOX ");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    MemoryBlockManager *s_memoryBlockManager = nullptr;

    inline float f(double v) { return static_cast<float>(v); }
}

SWG_ORIGINAL_LAYOUT(sizeof(BoxExtent) == 0x34, "BoxExtent is 0x34 bytes (MemoryBlockManager element size)");

// creates the shared block manager, binds EXBX and registers the removal on the exit chain
void BoxExtent::install()
{
    s_memoryBlockManager = new MemoryBlockManager("BoxExtent::memoryBlockManager", true, memoryBlockElementSize<BoxExtent>(0x34), 0, 0, 0);
    ExtentList::assignBinding(TAG_EXBX, BoxExtent::create);
    ExitChain::add(BoxExtent::remove, "BoxExtent::remove", 0, false);
}

void BoxExtent::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *BoxExtent::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("BoxExtent is not installed");
    return s_memoryBlockManager->allocate(false);
}

void BoxExtent::operator delete(void *pointer)
{
    if (s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
}

Extent *BoxExtent::create(Iff &iff)
{
    BoxExtent *extent = new BoxExtent();
    extent->load(iff);
    return extent;
}

BoxExtent::BoxExtent() : Extent(ET_Box), m_box() {}

BoxExtent::BoxExtent(const AxialBox &box) : Extent(ET_Box), m_box(box) {}

BoxExtent::BoxExtent(const Vector &vmin, const Vector &vmax, const Sphere &sphere) : Extent(ET_Box, sphere), m_box(vmin, vmax) {}

BoxExtent::~BoxExtent() {}

void BoxExtent::loadBox(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_BOX);
    Vector max = CollisionIff::readFloatVector(iff);
    Vector min = CollisionIff::readFloatVector(iff);
    if (max.x < min.x || max.y < min.y || max.z < min.z)
    {
        // "box extent is inside out": replaced by the unit box around the origin (the warning itself is debug only)
        min = Vector(-Vector::xyz111.x, -Vector::xyz111.y, -Vector::xyz111.z);
        max = Vector::xyz111;
        m_sphere.setCenter(Vector::zero);
        m_sphere.setRadius(f(std::sqrt(static_cast<double>(Vector::xyz111.x) * Vector::xyz111.x +
                                       static_cast<double>(Vector::xyz111.y) * Vector::xyz111.y +
                                       static_cast<double>(Vector::xyz111.z) * Vector::xyz111.z)));
    }
    m_box = AxialBox(min, max);
    CollisionIff::exitChunk(iff);
}

void BoxExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    loadBox(iff);
    loadSphere_old(iff);
    CollisionIff::exitForm(iff);
}

void BoxExtent::load_0001(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0001);
    Extent::load(iff);
    loadBox(iff);
    CollisionIff::exitForm(iff);
}

void BoxExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_EXBX);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        Fatal("BoxExtent::load - unsupported format");
    CollisionIff::exitForm(iff);
}

// write FORM EXBX > 0001 > { EXSP, BOX(max, min) }.
// UNIMPLEMENTED: the reconstruction's Iff is read-only.
void BoxExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: BoxExtent::write: Iff writing is not part of the reconstruction");
}

void BoxExtent::setNegative()
{
    m_box.setMin(Vector::maxXYZ);
    m_box.setMax(Vector::negativeMaxXYZ);
    m_sphere = Sphere(Vector::zero, 0.0f);
}

void BoxExtent::updateMinAndMax(const Vector &vector)
{
    m_box.add(vector);
}

void BoxExtent::calculateCenterAndRadius()
{
    const Vector &mn = m_box.getMin();
    const Vector &mx = m_box.getMax();
    const double sx = static_cast<double>(mn.x) + mx.x;
    const double sy = static_cast<double>(mx.y) + mn.y;
    const float sz = f(static_cast<double>(mx.z) + mn.z);
    const float cx = f(sx * 0.5), cy = f(sy * 0.5), cz = f(static_cast<double>(sz) * 0.5);
    const float hx = f(static_cast<double>(f(static_cast<double>(mx.x) - mn.x)) * 0.5);
    const float hy = f(static_cast<double>(f(static_cast<double>(mx.y) - mn.y)) * 0.5);
    const float hz = f(static_cast<double>(f(static_cast<double>(mx.z) - mn.z)) * 0.5);
    // the x87 code rounds every product, sum and the square root to the precision control (24 bits in the retail client; X87Precision.h)
    const X87::Rounder rd;
    const float radius = f(rd(std::sqrt(rd(rd(rd(static_cast<double>(hz) * hz) + rd(static_cast<double>(hy) * hy)) + rd(static_cast<double>(hx) * hx)))));
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius");
    m_sphere = Sphere(Vector(cx, cy, cz), radius);
}

bool BoxExtent::contains(const Vector &vector) const
{
    return testSphereOnly(vector) && m_box.contains(vector);
}

bool BoxExtent::contains(const Vector &begin, const Vector &end) const
{
    return contains(begin) && contains(end);
}

bool BoxExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    Vector direction(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (!direction.normalize())
        return false;
    const Ray3d ray(begin, direction);
    Intersect3d::ResultData data(surfaceNormal != nullptr);
    if (!Intersect3d::intersectRayABoxWithData(ray, m_box, &data))
        return false;
    // the segment's length is x87 code: the three differences stay in registers, ((dz*dz + dy*dy) + dx*dx) and the fsqrt follow
    // every one of them rounded to the precision control (24 bits in the retail client; X87Precision.h) within the x87's exponent range, and only the
    // length is stored as a float.  The box's entry distance is compared with that float: a segment that ends on a face of the box is a tie decided in
    // its last bit.
    const X87::Rounder rd;
    const double ex = rd.full(static_cast<double>(end.x) - begin.x), ey = rd.full(static_cast<double>(end.y) - begin.y), ez = rd.full(static_cast<double>(end.z) - begin.z);
    const float magnitude = f(rd.full(std::sqrt(rd.full(rd.full(rd.full(ez * ez) + rd.full(ey * ey)) + rd.full(ex * ex)))));
    if (!(data.m_length <= magnitude))
        return false;
    if (surfaceNormal)
        *surfaceNormal = data.m_surfaceNormal;
    if (time)
        *time = f(static_cast<double>(data.m_length) / magnitude);
    return true;
}

Range BoxExtent::rangedIntersect(const Line3d &line) const
{
    return Intersect3d::IntersectLineABox(line, m_box);
}

Range BoxExtent::rangedIntersect(const Ray3d &ray) const
{
    return Intersect3d::IntersectRayABox(ray, m_box);
}

Range BoxExtent::rangedIntersect(const Segment3d &segment) const
{
    return Intersect3d::IntersectSegABox(segment, m_box);
}

// release build: empty
void BoxExtent::drawDebugShapes(DebugShapeRenderer *) const {}

void BoxExtent::grow(const BoxExtent &other)
{
    m_box.add(other.m_box);
    calculateCenterAndRadius();
}

void BoxExtent::grow(const Vector &vector, bool recompute)
{
    m_box.add(vector);
    if (recompute)
        calculateCenterAndRadius();
}

void BoxExtent::setBox(const AxialBox &box)
{
    m_box = box;
    calculateCenterAndRadius();
}

// NOTE: only the box is cloned; the clone's sphere is the default (zero) sphere, as in the original
BaseExtent *BoxExtent::clone() const
{
    return new BoxExtent(m_box);
}

void BoxExtent::copy(const BaseExtent *source)
{
    if (source)
        setBox(static_cast<const BoxExtent *>(source)->m_box);
}

void BoxExtent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    if (source)
        setBox(ShapeUtils::transform(static_cast<const BoxExtent *>(source)->m_box, tform, scale));
}

AxialBox BoxExtent::getBoundingBox() const
{
    return m_box;
}

Sphere BoxExtent::getBoundingSphere() const
{
    return m_sphere;
}
