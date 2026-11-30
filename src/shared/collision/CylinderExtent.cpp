// CylinderExtent.cpp -- see CylinderExtent.h.
#include "CylinderExtent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExtentList.h"
#include "Intersect3d.h"
#include "X87Precision.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_XCYL = TAG(X, C, Y, L);
    const Tag TAG_CYLN = TAG(C, Y, L, N);
    const Tag TAG_0000 = TAG_STR("0000");

    inline float f(double v) { return static_cast<float>(v); }
}

SWG_ORIGINAL_LAYOUT(sizeof(CylinderExtent) == 0x30, "CylinderExtent is 0x30 bytes (operator new(0x30))");

void CylinderExtent::install()
{
    ExtentList::assignBinding(TAG_XCYL, CylinderExtent::create);
}

void CylinderExtent::remove() {}

Extent *CylinderExtent::create(Iff &iff)
{
    CylinderExtent *extent = new CylinderExtent();
    extent->load(iff);
    return extent;
}

CylinderExtent::CylinderExtent() : Extent(ET_Cylinder), m_cylinder(Vector::zero, 1.0f, 1.0f) {}

CylinderExtent::CylinderExtent(const Cylinder &cylinder) : Extent(ET_Cylinder), m_cylinder(cylinder) {}

CylinderExtent::~CylinderExtent() {}

void CylinderExtent::loadCylinder(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_CYLN);
    const Vector base = CollisionIff::readFloatVector(iff);
    const float radius = iff.read_float();
    const float height = iff.read_float();
    m_cylinder = Cylinder(base, radius, height);
    CollisionIff::exitChunk(iff);
}

void CylinderExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    loadCylinder(iff);
    CollisionIff::exitForm(iff);
}

void CylinderExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_XCYL);
    if (iff.getCurrentName() != TAG_0000)
        Fatal("CylinderExtent::load - unsupported format");
    else
        load_0000(iff);
    CollisionIff::exitForm(iff);
}

// write FORM XCYL > 0000 > CYLN(base, radius, height).  UNIMPLEMENTED: the Iff is read-only.
void CylinderExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: CylinderExtent::write: Iff writing is not part of the reconstruction");
}

bool CylinderExtent::contains(const Vector &vector) const
{
    const int result = Containment3d::TestPointCylinder(vector, m_cylinder);
    return result == CR_Inside || result == CR_TouchingInside || result == CR_Boundary;
}

bool CylinderExtent::contains(const Vector &begin, const Vector &end) const
{
    return contains(begin) && contains(end);
}

bool CylinderExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    Vector direction(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (!direction.normalize())
        return false;
    const Ray3d ray(begin, direction);
    Intersect3d::ResultData data(surfaceNormal != nullptr);
    if (!Intersect3d::intersectRayCylinderWithData(ray, m_cylinder, &data))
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

Range CylinderExtent::rangedIntersect(const Line3d &line) const
{
    return Intersect3d::IntersectLineCylinder(line, m_cylinder);
}

Range CylinderExtent::rangedIntersect(const Ray3d &ray) const
{
    return Intersect3d::IntersectRayCylinder(ray, m_cylinder);
}

Range CylinderExtent::rangedIntersect(const Segment3d &segment) const
{
    return Intersect3d::IntersectSegCylinder(segment, m_cylinder);
}

// release build: empty
void CylinderExtent::drawDebugShapes(DebugShapeRenderer *) const {}

BaseExtent *CylinderExtent::clone() const
{
    return new CylinderExtent(m_cylinder);
}

void CylinderExtent::copy(const BaseExtent *source)
{
    if (source)
        m_cylinder = static_cast<const CylinderExtent *>(source)->m_cylinder;
}

void CylinderExtent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    if (source)
        m_cylinder = ShapeUtils::transform(static_cast<const CylinderExtent *>(source)->m_cylinder, tform, scale);
}

AxialBox CylinderExtent::getBoundingBox() const
{
    return Containment3d::EncloseABox(m_cylinder);
}

Sphere CylinderExtent::getBoundingSphere() const
{
    return Containment3d::EncloseSphere(m_cylinder);
}
