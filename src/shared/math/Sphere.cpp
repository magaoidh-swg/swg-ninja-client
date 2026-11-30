// Sphere.cpp -- see Sphere.h.
#include "Sphere.h"
#include "X87Precision.h"

#include <cfloat>

const Sphere Sphere::zero;
const Sphere Sphere::unit(Vector::zero, 1.0f);

void Sphere::getSphere(Sphere &d) const
{
    d.m_center = m_center;
    d.m_radius = m_radius;
}

Range Sphere::getRangeX() const { return Range(m_center.x - m_radius, m_center.x + m_radius); }
Range Sphere::getRangeY() const { return Range(m_center.y - m_radius, m_center.y + m_radius); }
Range Sphere::getRangeZ() const { return Range(m_center.z - m_radius, m_center.z + m_radius); }

bool Sphere::intersectsRay(const Vector &start, const Vector &normalizedDirection) const
{
    if (contains(start))
        return true;
    const Vector toCenter = m_center - start;
    const float originRayDot = toCenter.dot(normalizedDirection);
    if (originRayDot < 0.0f)
        return false;
    const float distanceSquared = toCenter.magnitudeSquared();
    return (m_radius * m_radius - (distanceSquared - originRayDot * originRayDot)) > 0.0f;
}

// sin/cos and the vector math are carried out in x87 extended precision in the original; the
// intermediate products are kept in double here.  FLT_MIN (1.1754944e-38) is the "positive" threshold.
bool Sphere::intersectsCone(const Vector &base, const Vector &normal, float angle) const
{
    const double sine = static_cast<float>(std::sin(static_cast<double>(angle)));
    const double cosine = std::cos(static_cast<double>(angle));
    const double invSine = (sine <= FLT_MIN) ? 0.0 : 1.0 / sine;
    const float fx = m_center.x - base.x;   // stored as float in the original
    const float fy = m_center.y - base.y;
    const float fz = m_center.z - base.z;
    const double k = invSine * m_radius;
    const double px = k * normal.x + fx;
    const double py = static_cast<float>(k * normal.y) + fy;
    const double pz = static_cast<float>(k * normal.z) + fz;
    double d = (px * normal.x + pz * normal.z) + py * normal.y;
    if (d <= FLT_MIN)
        return false;
    d = d * d;
    const double lenSq = px * px + py * py + pz * pz;
    if (cosine * cosine * lenSq > d)
        return false;
    // second test: is the sphere centre behind the cone apex by more than the cone half-angle allows?
    const float vSq = static_cast<float>(fx * fx + fy * fy + fz * fz);
    const float back = static_cast<float>(-(fy * normal.y + fx * normal.x + fz * normal.z));
    if (back > FLT_MIN)
    {
        const float sinSq = static_cast<float>(sine * sine * vSq);
        const float backSq = back * back;
        if (!(sinSq < backSq || sinSq == backSq))
            return true;                       // not past the sine limit -> inside
        return vSq <= m_radius * m_radius;     // behind the apex: only inside if within `radius` of it
    }
    return true;
}

// x is center.x + n.x*radius in one extended expression, y and z first store n*radius to a float
Vector Sphere::closestPointOnSphere(const Vector &point) const
{
    Vector n(point.x - m_center.x, point.y - m_center.y, point.z - m_center.z);
    if (!n.normalize())
        return m_center;
    const X87::Rounder q;
    const float sy = static_cast<float>(q(static_cast<double>(n.y) * m_radius));
    const float sz = static_cast<float>(q(static_cast<double>(n.z) * m_radius));
    return Vector(static_cast<float>(q(q(static_cast<double>(n.x) * m_radius) + m_center.x)),
                  static_cast<float>(q(static_cast<double>(sy) + m_center.y)),
                  static_cast<float>(q(static_cast<double>(sz) + m_center.z)));
}

// same arithmetic as above, with the approximate normalisation
Vector Sphere::approximateClosestPointOnSphere(const Vector &point) const
{
    Vector n(point.x - m_center.x, point.y - m_center.y, point.z - m_center.z);
    if (!n.approximateNormalize())
        return m_center;
    const X87::Rounder q;
    const float sy = static_cast<float>(q(static_cast<double>(n.y) * m_radius));
    const float sz = static_cast<float>(q(static_cast<double>(n.z) * m_radius));
    return Vector(static_cast<float>(q(q(static_cast<double>(n.x) * m_radius) + m_center.x)),
                  static_cast<float>(q(static_cast<double>(sy) + m_center.y)),
                  static_cast<float>(q(static_cast<double>(sz) + m_center.z)));
}
