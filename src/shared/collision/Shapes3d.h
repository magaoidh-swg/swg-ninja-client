// Shapes3d.h -- the small sharedMath shape records the extent code passes around (Line3d, Ray3d, Segment3d,
// Cylinder) and the Range helpers used by the intersection code.
#ifndef SWG_SHARED_COLLISION_SHAPES3D_H
#define SWG_SHARED_COLLISION_SHAPES3D_H

#include "Vector.h"
#include "Range.h"
#include "Sphere.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Line3d
{
public:
    Line3d() {}
    Line3d(const Vector &point, const Vector &normal) : m_point(point), m_normal(normal) {}
    const Vector &getPoint() const { return m_point; }
    const Vector &getNormal() const { return m_normal; }
    Vector m_point;
    Vector m_normal;
};

class Ray3d
{
public:
    Ray3d() {}
    Ray3d(const Vector &point, const Vector &normal) : m_point(point), m_normal(normal) {}
    const Vector &getPoint() const { return m_point; }
    const Vector &getNormal() const { return m_normal; }
    Vector m_point;
    Vector m_normal;
};

class Segment3d
{
public:
    Segment3d() {}
    Segment3d(const Vector &begin, const Vector &end) : m_begin(begin), m_end(end) {}
    const Vector &getBegin() const { return m_begin; }
    const Vector &getEnd() const { return m_end; }
    Vector m_begin;
    Vector m_end;
};

class Cylinder
{
public:
    Cylinder() : m_base(), m_radius(0.0f), m_height(0.0f) {}
    Cylinder(const Vector &base, float radius, float height) : m_base(base), m_radius(radius), m_height(height) {}
    const Vector &getBase() const { return m_base; }
    float getRadius() const { return m_radius; }
    float getHeight() const { return m_height; }
    Vector m_base;
    float m_radius;
    float m_height;
};

SWG_PORTABLE_LAYOUT(sizeof(Line3d) == 24 && sizeof(Ray3d) == 24 && sizeof(Segment3d) == 24, "6 floats");
SWG_PORTABLE_LAYOUT(sizeof(Cylinder) == 20, "Cylinder is {base, radius, height}");

namespace RangeConstants
{
    inline Range empty() { return Range(SharedMath::REAL_MAX, -SharedMath::REAL_MAX); }
    inline Range inf() { return Range(-SharedMath::REAL_MAX, SharedMath::REAL_MAX); }
    inline Range plus() { return Range(0.0f, SharedMath::REAL_MAX); }
    inline Range minus() { return Range(-SharedMath::REAL_MAX, 0.0f); }
    inline Range unit() { return Range(0.0f, 1.0f); }
}

#endif
