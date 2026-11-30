// Plane.h -- plane {normal, d} with signed distance n.p + d.
#ifndef SWG_SHARED_MATH_PLANE_H
#define SWG_SHARED_MATH_PLANE_H

#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Transform;

class Plane
{
public:
    Plane() : m_normal(Vector::unitZ), m_d(0.0f) {}
    Plane(const Vector &normal, float d) : m_normal(normal), m_d(d) {}
    Plane(const Vector &point0, const Vector &point1, const Vector &point2);
    Plane(const Vector &normal, const Vector &pointOnPlane) : m_normal(normal), m_d(computeD(normal, pointOnPlane)) {}

    void set(const Vector &normal, float d) { m_normal = normal; m_d = d; }
    void set(const Vector &point0, const Vector &point1, const Vector &point2);
    void set(const Vector &normal, const Vector &point) { m_normal = normal; m_d = computeD(normal, point); }
    void set(const Plane &other, const Transform &t) { m_normal = other.m_normal; m_d = other.m_d; transform(t); }
    void transform(const Transform &t);
    void transform_p2l(const Transform &t);

    const Vector &getNormal() const { return m_normal; }
    float getD() const { return m_d; }
    // The binary evaluates p.x*n.x + p.y*n.y + p.z*n.z + d (operand order matters for rounding)
    float computeDistanceTo(const Vector &p) const { return p.x * m_normal.x + p.y * m_normal.y + p.z * m_normal.z + m_d; }

    bool findIntersection(const Vector &p0, const Vector &p1) const;
    bool findIntersection(const Vector &p0, const Vector &p1, Vector &intersection) const;
    bool findIntersection(const Vector &p0, const Vector &p1, Vector &intersection, float &t) const;
    bool findIntersection(const Vector &p0, const Vector &p1, float &t) const;
    bool findDirectedIntersection(const Vector &p0, const Vector &p1) const;
    bool findDirectedIntersection(const Vector &p0, const Vector &p1, Vector &intersection) const;
    bool findDirectedIntersection(const Vector &p0, const Vector &p1, Vector &intersection, float &t) const;
    bool findDirectedIntersection(const Vector &p0, const Vector &p1, float &t) const;

    Vector project(const Vector &p) const { return p - (m_normal * computeDistanceTo(p)); }
    static float computeD(const Vector &normal, const Vector &point) { return -normal.dot(point); }

private:
    Vector m_normal;
    float  m_d;
};

SWG_PORTABLE_LAYOUT(sizeof(Plane) == 16, "Plane is {Vector normal; float d}");

#endif
