// Capsule.h -- a swept sphere {A, B, radius} used by the sphere tree range queries.
//
#ifndef SWG_SHARED_MATH_CAPSULE_H
#define SWG_SHARED_MATH_CAPSULE_H

#include "Sphere.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Capsule
{
public:
    // raw member constructor: the record exactly as the machine code stores it, for the places that build the five
    // members one by one (CollisionProperty::getQueryCapsule_w)
    Capsule(const Vector &a, const Vector &b, float radius, const Vector &normal, float segmentLength)
        : m_pointA(a), m_pointB(b), m_radius(radius), m_normal(normal), m_segmentLength(segmentLength)
    {
    }
    Capsule(const Vector &a, const Vector &b, float radius) : m_pointA(a), m_pointB(b), m_radius(radius), m_normal(), m_segmentLength(0.0f)
    {
        const Vector delta(b.x - a.x, b.y - a.y, b.z - a.z);
        m_segmentLength = delta.magnitude();
        if (m_segmentLength > 0.0f)
            m_normal = Vector(delta.x / m_segmentLength, delta.y / m_segmentLength, delta.z / m_segmentLength);
    }
    Capsule(const Sphere &s, const Vector &delta) : m_pointA(s.getCenter()), m_pointB(s.getCenter().x + delta.x, s.getCenter().y + delta.y, s.getCenter().z + delta.z),
                                                    m_radius(s.getRadius()), m_normal(), m_segmentLength(0.0f)
    {
        m_segmentLength = delta.magnitude();
        if (m_segmentLength > 0.0f)
            m_normal = Vector(delta.x / m_segmentLength, delta.y / m_segmentLength, delta.z / m_segmentLength);
    }

    const Vector &getPointA() const { return m_pointA; }
    const Vector &getPointB() const { return m_pointB; }
    float getRadius() const { return m_radius; }
    const Vector &getNormal() const { return m_normal; }
    float getSegmentLength() const { return m_segmentLength; }

    // x87 sequence reproduced statement by statement (the Z component is used unrounded for the dot product, the other two as floats)
    bool intersectsSphere(const Sphere &s) const
    {
        const X87::Rounder r;
        const float dx = static_cast<float>(r(static_cast<double>(s.getCenter().x) - m_pointA.x));
        const float dy = static_cast<float>(r(static_cast<double>(s.getCenter().y) - m_pointA.y));
        const double dzr = r(static_cast<double>(s.getCenter().z) - m_pointA.z);
        const float dz = static_cast<float>(dzr);
        double t = r(r(r(dzr * m_normal.z) + r(static_cast<double>(dy) * m_normal.y)) + r(static_cast<double>(dx) * m_normal.x));
        if (t < 0.0)
            t = 0.0;
        else if (t > m_segmentLength)
            t = m_segmentLength;
        const double sum = r(static_cast<double>(s.getRadius()) + m_radius);
        const double ntx = r(t * m_normal.x);
        const double nty = r(t * m_normal.y);
        const float ntz = static_cast<float>(r(t * m_normal.z));
        const float px = static_cast<float>(r(static_cast<double>(dx) - ntx));
        const double py = r(static_cast<double>(dy) - nty);
        const double pz = r(static_cast<double>(dz) - ntz);
        const double dist2 = r(r(r(pz * pz) + r(py * py)) + r(static_cast<double>(px) * px));
        const double sum2 = r(sum * sum);
        return dist2 < sum2;
    }

private:
    Vector m_pointA;
    Vector m_pointB;
    float m_radius;
    Vector m_normal;
    float m_segmentLength;
};

SWG_PORTABLE_LAYOUT(sizeof(Capsule) == 0x2c, "Capsule layout");

#endif
