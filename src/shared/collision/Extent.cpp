// Extent.cpp -- see Extent.h.
#include "Extent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExtentList.h"
#include "Intersect3d.h"
#include "X87Precision.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_EXSP = TAG(E, X, S, P);
    const Tag TAG_CNTR = TAG(C, N, T, R);
    const Tag TAG_RADI = TAG(R, A, D, I);
    const Tag TAG_SPHR = TAG(S, P, H, R);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value

    // the check every Sphere constructor of the original performs (string)
    inline void checkRadius(float radius)
    {
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius");
    }

    // Extent::contains(point) / testSphereOnly(point): x87 evaluation of ((dz*dz + dy*dy) + dx*dx) against r*r, both
    // kept in registers: true unless r*r < dist^2 (NaN counts as "not contained").  Every fsub / fmul
    // faddp is rounded to the precision control (X87::Ext: 24 bits in the retail client's collision update, identity at 53).
    inline bool sphereContainsPoint(const Sphere &s, const Vector &p)
    {
        const X87::Rounder q;
        const X87::Ext dx = q.e(s.getCenter().x) - p.x;
        const X87::Ext dy = q.e(s.getCenter().y) - p.y;
        const X87::Ext dz = q.e(s.getCenter().z) - p.z;
        const X87::Ext dist2 = (dz * dz + dy * dy) + dx * dx;
        const X87::Ext r2 = q.e(s.getRadius()) * s.getRadius();
        return dist2.v <= r2.v;
    }

    // Vector::magnitudeBetweenSquared(this = a, b): d = a - b, ((dz*dz + dy*dy) + dx*dx) returned in a register, every step rounded to
    // the precision control
    inline X87::Ext magnitudeBetweenSquared(const X87::Rounder &q, const Vector &a, const Vector &b)
    {
        const X87::Ext dx = q.e(a.x) - b.x;
        const X87::Ext dy = q.e(a.y) - b.y;
        const X87::Ext dz = q.e(a.z) - b.z;
        return (dz * dz + dy * dy) + dx * dx;
    }
}

// compile-time layout checks (recovered offsets)
SWG_ORIGINAL_LAYOUT(sizeof(BaseExtent) == 8, "BaseExtent is {vptr, type}");
SWG_ORIGINAL_LAYOUT(sizeof(Extent) == 0x1c, "Extent is 0x1c bytes (operator new(0x1c))");

void Extent::install()
{
    ExtentList::assignBinding(TAG_EXSP, Extent::create);
}

void Extent::remove() {}

Extent *Extent::create(Iff &iff)
{
    Extent *extent = new Extent();
    extent->load(iff);
    return extent;
}

// BaseExtent(0), then the sphere and the reference count are zeroed
Extent::Extent() : BaseExtent(ET_Sphere), m_sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f), m_referenceCount(0) {}

Extent::Extent(const ExtentType &type) : BaseExtent(type), m_sphere(Vector(0.0f, 0.0f, 0.0f), 0.0f), m_referenceCount(0) {}

Extent::Extent(const Sphere &sphere) : BaseExtent(ET_Sphere), m_sphere(sphere), m_referenceCount(0) {}

Extent::Extent(const ExtentType &type, const Sphere &sphere) : BaseExtent(type), m_sphere(sphere), m_referenceCount(0) {}

Extent::Extent(const Vector &center, float radius) : BaseExtent(ET_Sphere), m_sphere(center, radius), m_referenceCount(0)
{
    checkRadius(radius);
}

Extent::~Extent() {}

void Extent::loadSphere_old(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_CNTR);
    const Vector center = CollisionIff::readFloatVector(iff);
    CollisionIff::exitChunk(iff);
    CollisionIff::enterChunk(iff, TAG_RADI);
    const float radius = iff.read_float();
    CollisionIff::exitChunk(iff);
    checkRadius(radius);
    m_sphere = Sphere(center, radius);
}

void Extent::loadSphere(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_SPHR);
    const Vector center = CollisionIff::readFloatVector(iff);
    const float radius = iff.read_float();
    checkRadius(radius);
    m_sphere = Sphere(center, radius);
    CollisionIff::exitChunk(iff);
}

void Extent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    loadSphere_old(iff);
    CollisionIff::exitForm(iff);
}

void Extent::load_0001(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0001);
    loadSphere(iff);
    CollisionIff::exitForm(iff);
}

void Extent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_EXSP);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else
        Fatal("Extent::load - unsupported format");
    CollisionIff::exitForm(iff);
}

// write FORM EXSP > 0001 > SPHR(center, radius).
// UNIMPLEMENTED: the reconstruction's Iff is read-only, so extents cannot be written back (nothing in the client does).
void Extent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: Extent::write: Iff writing is not part of the reconstruction");
}

bool Extent::testSphereOnly(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    Vector direction(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (!direction.normalize())
    {
        // the segment is (almost) a point: the original tests the begin point with against r*r stored as a float
        // then the end point with the register-precision test of Extent::contains
        const X87::Rounder q;
        const float r2 = f(q.e(m_sphere.getRadius()) * m_sphere.getRadius());
        const bool beginInside = magnitudeBetweenSquared(q, m_sphere.getCenter(), begin).v <= r2;
        if (beginInside || sphereContainsPoint(m_sphere, end))
        {
            if (surfaceNormal)
            {
                Vector normal(f(static_cast<double>(begin.x) - m_sphere.getCenter().x), f(static_cast<double>(begin.y) - m_sphere.getCenter().y),
                              f(static_cast<double>(begin.z) - m_sphere.getCenter().z));
                if (!normal.normalize())
                    normal = Vector(-direction.x, -direction.y, -direction.z);
                *surfaceNormal = normal;
            }
            if (time)
                *time = beginInside ? 0.0f : 1.0f;
            return true;
        }
        return false;
    }

    const Ray3d ray(begin, direction);
    Intersect3d::ResultData data(surfaceNormal != nullptr);
    if (!Intersect3d::intersectRaySphereWithData(ray, m_sphere, &data))
        return false;
    // the segment's length is the x87 sequence of BoxExtent::realIntersect: the differences, ((dz*dz + dy*dy) + dx*dx) and the fsqrt
    // rounded to the precision control (X87Precision.h) within the x87's exponent range, the length stored as a float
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

bool Extent::testSphereOnly(const Vector &point) const
{
    return sphereContainsPoint(m_sphere, point);
}

bool Extent::contains(const Vector &vector) const
{
    return sphereContainsPoint(m_sphere, vector);
}

bool Extent::contains(const Vector &begin, const Vector &end) const
{
    return contains(begin) && contains(end);
}

bool Extent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    return testSphereOnly(begin, end, surfaceNormal, time);
}

Range Extent::rangedIntersect(const Line3d &line) const
{
    return Intersect3d::IntersectLineSphere(line, m_sphere);
}

Range Extent::rangedIntersect(const Ray3d &ray) const
{
    return Intersect3d::IntersectRaySphere(ray, m_sphere);
}

Range Extent::rangedIntersect(const Segment3d &segment) const
{
    return Intersect3d::IntersectSegSphere(segment, m_sphere);
}

// release build: empty
void Extent::drawDebugShapes(DebugShapeRenderer *) const {}

BaseExtent *Extent::clone() const
{
    return new Extent(m_sphere);
}

void Extent::copy(const BaseExtent *source)
{
    if (source)
        m_sphere = static_cast<const Extent *>(source)->m_sphere;
}

void Extent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    if (source)
        m_sphere = ShapeUtils::transform(static_cast<const Extent *>(source)->m_sphere, tform, scale);
}

AxialBox Extent::getBoundingBox() const
{
    return Containment3d::EncloseABox(m_sphere);
}

Sphere Extent::getBoundingSphere() const
{
    return m_sphere;
}
