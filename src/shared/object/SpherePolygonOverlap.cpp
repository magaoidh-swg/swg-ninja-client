// SpherePolygonOverlap.cpp -- see SpherePolygonOverlap.h.
#include "SpherePolygonOverlap.h"

#include "Sphere.h"
#include "TriangleTests.h"

#include <cmath>

namespace
{
    // the candidate that is strictly closer to the point, else the second one.  The x87 code keeps the differences and squares in
    // (53 bit) registers; only the z difference of the second candidate is stored through a float temporary (fstp [ebp-4]).
    const Vector &closer(const Vector &point, const Vector &a, const Vector &b)
    {
        const double x1 = static_cast<double>(point.x) - a.x;
        const double y1 = static_cast<double>(point.y) - a.y;
        const double z1 = static_cast<double>(point.z) - a.z;
        const double x2 = static_cast<double>(point.x) - b.x;
        const double y2 = static_cast<double>(point.y) - b.y;
        const float z2 = static_cast<float>(static_cast<double>(point.z) - b.z);
        const double sum1 = (z1 * z1 + y1 * y1) + x1 * x1;
        const double sum2 = (static_cast<double>(z2) * z2 + y2 * y2) + x2 * x2;
        return sum1 < sum2 ? a : b;
    }
}

double SpherePolygonOverlap::planeDistance(const Vector &point, const Vector &planePoint, const Vector &planeNormal)
{
    const double dx = static_cast<double>(point.x) - planePoint.x;
    const double dy = static_cast<double>(point.y) - planePoint.y;
    const double dz = static_cast<double>(point.z) - planePoint.z;
    return (dy * planeNormal.y + dz * planeNormal.z) + dx * planeNormal.x;
}

// dx and dz are stored through float temporaries, dy stays in its register; the parameter t is a register double that is never rounded.
Vector SpherePolygonOverlap::closestPointOnSegment(const Vector &point, const Vector &a, const Vector &b)
{
    const float dx = static_cast<float>(static_cast<double>(b.x) - a.x);
    const double dy = static_cast<double>(b.y) - a.y;
    const float dz = static_cast<float>(static_cast<double>(b.z) - a.z);
    const double px = static_cast<double>(point.x) - a.x;
    const double py = static_cast<double>(point.y) - a.y;
    const double pz = static_cast<double>(point.z) - a.z;
    const double numerator = px * dx + (py * dy + pz * dz);
    const double denominator = (static_cast<double>(dz) * dz + static_cast<double>(dx) * dx) + dy * dy;
    double t = numerator / denominator;
    if (t < 0.0)
        t = 0.0;
    else if (t > 1.0)
        t = 1.0;
    const float yOffset = static_cast<float>(dy * t);
    const float zOffset = static_cast<float>(static_cast<double>(dz) * t);
    return Vector(static_cast<float>(static_cast<double>(dx) * t + a.x), static_cast<float>(static_cast<double>(yOffset) + a.y),
                  static_cast<float>(static_cast<double>(zOffset) + a.z));
}

Vector SpherePolygonOverlap::closestPointOnTriangle(const Vector &point, const Vector &c0, const Vector &c1, const Vector &c2)
{
    const Triangle3d triangle(c0, c1, c2);
    Vector hit;
    float t = 0.0f;
    if (Intersect3d::IntersectLineTriUnsided(Line3d(point, triangle.getNormal()), triangle, hit, t))
        return hit;

    Vector best = closestPointOnSegment(point, c0, c1);
    best = closer(point, best, closestPointOnSegment(point, c1, c2));
    const Vector last = closestPointOnSegment(point, c2, c0);
    return closer(point, best, last);
}

Vector SpherePolygonOverlap::closestPointOnPolygon(const Vector &point, const std::vector<Vector> &polygon)
{
    const size_t count = polygon.size();
    if (count == 0)
        return point;
    if (count == 1)
        return polygon[0];
    if (count == 2)
        return closestPointOnSegment(point, polygon[0], polygon[1]);

    Vector best = closestPointOnTriangle(point, polygon[0], polygon[1], polygon[2]);
    for (size_t i = 3; i < count; ++i)
    {
        const Vector candidate = closestPointOnTriangle(point, polygon[0], polygon[i - 1], polygon[i]);
        best = closer(point, best, candidate);
    }
    return best;
}

bool SpherePolygonOverlap::testSpherePoly(const Sphere &sphere, const std::vector<Vector> &polygon, const Vector &planePoint, const Vector &planeNormal)
{
    const Vector &center = sphere.getCenter();
    if (!(std::fabs(planeDistance(center, planePoint, planeNormal)) <= static_cast<double>(sphere.getRadius())))
        return false;

    const Vector closest = closestPointOnPolygon(center, polygon);
    const double dx = static_cast<double>(center.x) - closest.x;
    const double dy = static_cast<double>(center.y) - closest.y;
    const double dz = static_cast<double>(center.z) - closest.z;
    const double distanceSquared = (dz * dz + dx * dx) + dy * dy;
    return distanceSquared < static_cast<double>(sphere.getRadius()) * static_cast<double>(sphere.getRadius());
}
