// Sphere.h -- bounding sphere {center, radius}.
#ifndef SWG_SHARED_MATH_SPHERE_H
#define SWG_SHARED_MATH_SPHERE_H

#include "Vector.h"
#include "Range.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Sphere
{
public:
    static const Sphere zero;
    static const Sphere unit;

    Sphere() : m_center(), m_radius(0.0f) {}
    Sphere(const Vector &center, float radius) : m_center(center), m_radius(radius) {}
    Sphere(float x, float y, float z, float radius) : m_center(x, y, z), m_radius(radius) {}

    void setCenter(float x, float y, float z) { m_center.set(x, y, z); }
    void setCenter(const Vector &c) { m_center = c; }
    void setRadius(float r) { m_radius = r; }
    void set(const Vector &c, float r) { m_center = c; m_radius = r; }
    void set(float x, float y, float z, float r) { m_center.set(x, y, z); m_radius = r; }
    const Vector &getCenter() const { return m_center; }
    float getRadius() const { return m_radius; }

    const Vector &getAxisX() const { return Vector::unitX; }
    const Vector &getAxisY() const { return Vector::unitY; }
    const Vector &getAxisZ() const { return Vector::unitZ; }
    float getExtentX() const { return m_radius; }
    float getExtentY() const { return m_radius; }
    float getExtentZ() const { return m_radius; }

    // copies the four floats (center, radius) to `destination` (out-of-line accessor with two
    // callers in the collision code
    void getSphere(Sphere &destination) const;
    Range getRangeX() const;
    Range getRangeY() const;
    Range getRangeZ() const;

    bool contains(const Vector &point) const { return m_center.magnitudeBetweenSquared(point) <= m_radius * m_radius; }
    bool contains(const Sphere &o) const
    {
        if (o.m_radius <= m_radius)
            return m_center.magnitudeBetweenSquared(o.m_center) <= SharedMath::sqr(m_radius - o.m_radius);
        return false;
    }
    bool intersectsLine(const Vector &a, const Vector &b) const { return contains(m_center.findClosestPointOnLine(a, b)); }
    bool intersectsLineSegment(const Vector &a, const Vector &b) const { return contains(m_center.findClosestPointOnLineSegment(a, b)); }
    bool intersectsRay(const Vector &start, const Vector &normalizedDirection) const;
    bool intersectsSphere(const Sphere &o) const
    {
        return m_center.magnitudeBetweenSquared(o.m_center) < SharedMath::sqr(m_radius + o.m_radius);
    }
    bool intersectsCone(const Vector &coneBase, const Vector &coneNormal, float coneAngleRadians) const;
    Vector closestPointOnSphere(const Vector &point) const;
    Vector approximateClosestPointOnSphere(const Vector &point) const;

    bool operator==(const Sphere &r) const { return this == &r || (m_radius == r.m_radius && m_center == r.m_center); }

private:
    Vector m_center;
    float  m_radius;
};

SWG_PORTABLE_LAYOUT(sizeof(Sphere) == 16, "Sphere is {Vector center; float radius}");

#endif
