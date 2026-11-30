// SpherePolygonOverlap.h -- sphere against a convex polygon (the test Portal::testOverlap needs for every triangle of a portal).
//
#ifndef SWG_SHARED_OBJECT_SPHEREPOLYGONOVERLAP_H
#define SWG_SHARED_OBJECT_SPHEREPOLYGONOVERLAP_H

#include "Vector.h"

#include <vector>

class Sphere;

namespace SpherePolygonOverlap
{
    // signed distance of the point from the plane (point + unit normal)
    double planeDistance(const Vector &point, const Vector &planePoint, const Vector &planeNormal);
    Vector closestPointOnSegment(const Vector &point, const Vector &a, const Vector &b);
    Vector closestPointOnTriangle(const Vector &point, const Vector &c0, const Vector &c1, const Vector &c2);
    Vector closestPointOnPolygon(const Vector &point, const std::vector<Vector> &polygon);
    bool testSpherePoly(const Sphere &sphere, const std::vector<Vector> &polygon, const Vector &planePoint, const Vector &planeNormal);
}

#endif
