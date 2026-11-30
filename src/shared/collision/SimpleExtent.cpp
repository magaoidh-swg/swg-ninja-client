// SimpleExtent.cpp -- see SimpleExtent.h.
#include "SimpleExtent.h"

#include "CollisionIff.h"
#include "Containment3d.h"
#include "ExitChain.h"
#include "Intersect3d.h"
#include "MemoryBlockManager.h"
#include "X87Precision.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_XSMP = TAG(X, S, M, P);
    const Tag TAG_MSHP = TAG(M, S, H, P);
    const Tag TAG_0000 = TAG_STR("0000");

    MemoryBlockManager *s_memoryBlockManager = nullptr;

    inline float f(double v) { return static_cast<float>(v); }
}

SWG_ORIGINAL_LAYOUT(sizeof(SimpleExtent) == 0x4c, "SimpleExtent is 0x4c bytes (MemoryBlockManager element size)");

void SimpleExtent::install()
{
    s_memoryBlockManager = new MemoryBlockManager("SimpleExtent::memoryBlockManager", true, memoryBlockElementSize<SimpleExtent>(0x4c), 0, 0, 0);
    ExitChain::add(SimpleExtent::remove, "SimpleExtent::remove", 0, false);
}

void SimpleExtent::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *SimpleExtent::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("SimpleExtent is not installed");
    return s_memoryBlockManager->allocate(false);
}

void SimpleExtent::operator delete(void *pointer)
{
    if (pointer && s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
}

SimpleExtent::SimpleExtent() : BaseExtent(ET_Simple), m_shape() {}

SimpleExtent::SimpleExtent(const MultiShape &shape) : BaseExtent(ET_Simple), m_shape(shape) {}

SimpleExtent::~SimpleExtent() {}

// the shape type is read from the file, not derived from the axes
void SimpleExtent::loadShape(Iff &iff)
{
    CollisionIff::enterChunk(iff, TAG_MSHP);
    const int baseType = iff.read_int32();
    const int shapeType = iff.read_int32();
    const Vector center = CollisionIff::readFloatVector(iff);
    const Vector axisX = CollisionIff::readFloatVector(iff);
    const Vector axisY = CollisionIff::readFloatVector(iff);
    const Vector axisZ = CollisionIff::readFloatVector(iff);
    const float extentX = iff.read_float();
    const float extentY = iff.read_float();
    const float extentZ = iff.read_float();
    CollisionIff::exitChunk(iff);
    m_shape = MultiShape(static_cast<MultiShape::BaseType>(baseType), static_cast<MultiShape::ShapeType>(shapeType), center, axisX, axisY,
                         axisZ, extentX, extentY, extentZ);
}

void SimpleExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    loadShape(iff);
    CollisionIff::exitForm(iff);
}

void SimpleExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_XSMP);
    if (iff.getCurrentName() != TAG_0000)
        Fatal("SimpleExtent::load - unsupported format");
    else
        load_0000(iff);
    CollisionIff::exitForm(iff);
}

// write FORM XSMP > 0000 > MSHP.  UNIMPLEMENTED: the Iff is read-only.
void SimpleExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: SimpleExtent::write: Iff writing is not part of the reconstruction");
}

bool SimpleExtent::contains(const Vector &vector) const
{
    const int result = Containment3d::TestPointShape(vector, m_shape);
    return result == CR_Inside || result == CR_TouchingInside || result == CR_Boundary;
}

bool SimpleExtent::contains(const Vector &begin, const Vector &end) const
{
    return contains(begin) && contains(end);
}

bool SimpleExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    Vector direction(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (!direction.normalize())
        return false;
    const Ray3d ray(begin, direction);
    Intersect3d::ResultData data(surfaceNormal != nullptr);
    if (!Intersect3d::intersectRayShapeWithData(ray, m_shape, &data))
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

Range SimpleExtent::rangedIntersect(const Line3d &line) const
{
    return Intersect3d::IntersectLineShape(line, m_shape);
}

Range SimpleExtent::rangedIntersect(const Ray3d &ray) const
{
    return Intersect3d::IntersectRayShape(ray, m_shape);
}

Range SimpleExtent::rangedIntersect(const Segment3d &segment) const
{
    return Intersect3d::IntersectSegShape(segment, m_shape);
}

// release build: empty
void SimpleExtent::drawDebugShapes(DebugShapeRenderer *) const {}

BaseExtent *SimpleExtent::clone() const
{
    return new SimpleExtent(m_shape);
}

void SimpleExtent::copy(const BaseExtent *source)
{
    if (source)    // the original dereferences the source unconditionally
        m_shape = static_cast<const SimpleExtent *>(source)->m_shape;
}

void SimpleExtent::transform(const BaseExtent *source, const Transform &tform, float scale)
{
    m_shape = ShapeUtils::transform(static_cast<const SimpleExtent *>(source)->m_shape, tform, scale);
}

AxialBox SimpleExtent::getBoundingBox() const
{
    return m_shape.getBoundingBox();
}

Sphere SimpleExtent::getBoundingSphere() const
{
    return m_shape.getBoundingSphere();
}

// vtable slot 14 -- the centre of the shape
Vector SimpleExtent::getCenter() const
{
    return m_shape.getCenter();
}

// vtable slot 15 -- forwards to MultiShape::calcAvoidanceRadius: the avoidance radius of the shape
float SimpleExtent::getRadius() const
{
    return m_shape.calcAvoidanceRadius();
}
