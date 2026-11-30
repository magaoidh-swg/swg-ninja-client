// ShapeTests.cpp -- see ShapeTests.h.  Precision: the x87 register expressions are replayed with X87::Ext (rounded to
// the precision control of the calling thread: 24 bits in the retail client, 53 in tests that install nothing); they were compared
// with the original at both precisions.
#include "ShapeTests.h"

#include "Containment3d.h"
#include "Fatal.h"
#include "FloorGeometry.h"
#include "Intersect3dSwept.h"
#include "ShapeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
    typedef X87::Ext E;
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const E &v) { return v.toFloat(); }

    // b - a| with the differences on the x87 stack, (dz * dz + dy * dy) + dx * dx, not rounded to a float (returned as an x87 register value)
    E distancePointPoint(const Vector &a, const Vector &b)
    {
        const X87::Rounder q;
        const E dx = q.e(b.x) - a.x;
        const E dy = q.e(b.y) - a.y;
        const E dz = q.e(b.z) - a.z;
        return q.sqrt((dz * dz + dy * dy) + dx * dx);
    }

    // a helper with no original counterpart: the point of a solid MultiShape that is closest to `p` (the point itself when
    // inside).  The cylinder and the boxes use the original closest point functions; the sphere and the oriented cylinder (which the original
    // has none for) are clamped directly.  Used by the walk replay's obstacle search and by tests.
    Vector closestPointOf(const Vector &p, const MultiShape &s)
    {
        switch (s.getShapeType())
        {
        case MultiShape::MST_Sphere:
        {
            const Sphere sp = s.getSphere();
            const Vector d = p - sp.getCenter();
            const float m = d.magnitude();
            if (m <= sp.getRadius() || m == 0.0f)
                return p;
            return sp.getCenter() + d * (sp.getRadius() / m);
        }
        case MultiShape::MST_Cylinder:
            return ShapeTests::closestPointCylinder(p, s.getCylinder());
        case MultiShape::MST_AxialBox:
            return ShapeTests::closestPointABox(p, s.getAxialBox());
        case MultiShape::MST_YawedBox:
            return ShapeTests::closestPointYBox(p, s.getYawedBox());
        case MultiShape::MST_OrientedBox:
            return ShapeTests::closestPointOBox(p, s.getOrientedBox());
        default:
        {
            // the oriented cylinder: clamp in the local frame spanned by the axes (stand-in, see ShapeTests.h)
            const Vector d = p - s.getCenter();
            float lx = d.dot(s.getAxisX()), ly = d.dot(s.getAxisY()), lz = d.dot(s.getAxisZ());
            const float r = s.getExtentX();
            const float m = std::sqrt(lx * lx + lz * lz);
            if (m > r && m > 0.0f)
            {
                lx *= r / m;
                lz *= r / m;
            }
            ly = std::min(std::max(ly, -s.getExtentY()), s.getExtentY());
            return s.getCenter() + s.getAxisX() * lx + s.getAxisY() * ly + s.getAxisZ() * lz;
        }
        }
    }

    // result -> style answers
    int overlapFromInside(int pointInSphere) { return pointInSphere == CR_Inside ? CR_Overlap : CR_Outside; }
}

namespace ShapeTests
{
    // the horizontal offset is stored as floats, its length (dz * dz + dx * dx) is rounded to a float before the compare with the radius;
    // x keeps the product with the clamped length unrounded, z stores it first.  The height: base.y when the base is above
    // the point (only an ordered "greater"), else top when the point is above it, else the point's y
    // (an unordered compare keeps the point).
    Vector closestPointCylinder(const Vector &point, const Cylinder &cyl)
    {
        const X87::Rounder q;
        Vector offset(f(q.e(point.x) - cyl.getBase().x), 0.0f, f(q.e(point.z) - cyl.getBase().z));
        const float length = f(q.sqrt(q.e(offset.z) * offset.z + q.e(offset.x) * offset.x));
        offset.normalize();
        const float radius = cyl.getRadius();
        const float use = (length < radius) ? length : radius;
        const float x = f(q.e(offset.x) * use + cyl.getBase().x);
        const float z = f(q.e(f(q.e(offset.z) * use)) + cyl.getBase().z);
        const float base = cyl.getBase().y;
        const float top = f(q.e(cyl.getHeight()) + base);
        float y;
        if (base > point.y)
            y = base;
        else
            y = (point.y > top) ? top : point.y;
        return Vector(x, y, z);
    }

    // per axis the minimum when the point is below it, the maximum when it is above, the point otherwise (FloorGeometry's copy)
    Vector closestPointABox(const Vector &point, const AxialBox &box) { return FloorGeometry::Distance3d::ClosestPointABox(point, box); }

    Vector closestPointYBox(const Vector &point, const YawedBox &box)
    {
        return box.transformToWorld(closestPointABox(box.transformToLocal(point), box.getLocalShape()));
    }

    Vector closestPointOBox(const Vector &point, const OrientedBox &box)
    {
        return box.transformToWorld(closestPointABox(box.transformToLocal(point), box.getLocalShape()));
    }

    Vector closestPoint(const Vector &point, const MultiShape &shape) { return closestPointOf(point, shape); }

    double distancePointSphere(const Vector &point, const Sphere &sphere)   // minus the radius, clamped at zero
    {
        const E distance = distancePointPoint(point, sphere.getCenter()) - sphere.getRadius();
        return (distance < 0.0) ? 0.0 : distance.v;
    }

    // the closest point, then from the point to it
    double distancePointCylinder(const Vector &point, const Cylinder &cylinder) { return distancePointPoint(point, closestPointCylinder(point, cylinder)).v; }
    double distancePointABox(const Vector &point, const AxialBox &box) { return distancePointPoint(point, closestPointABox(point, box)).v; }
    double distancePointYBox(const Vector &point, const YawedBox &box) { return distancePointPoint(point, closestPointYBox(point, box)).v; }
    double distancePointOBox(const Vector &point, const OrientedBox &box) { return distancePointPoint(point, closestPointOBox(point, box)).v; }

    // Distance3d::DistanceSphereCylinder: minus the sphere's radius, in the x87 register (float10)
    double distanceSphereCylinder(const Sphere &sphere, const Cylinder &cylinder)
    {
        const X87::Rounder q;
        return (q.e(distancePointCylinder(sphere.getCenter(), cylinder)) - sphere.getRadius()).v;
    }

    // Distance3d::ClosestPointSphere: the direction from the sphere's centre to the point (stored floats, normalised in place by
    // whatever its length), scaled by the radius and added to the centre: x keeps the product unrounded, y and z store it first
    Vector closestPointSphere(const Vector &point, const Sphere &sphere)
    {
        const X87::Rounder q;
        const Vector &c = sphere.getCenter();
        Vector direction(f(q.e(point.x) - c.x), f(q.e(point.y) - c.y), f(q.e(point.z) - c.z));
        direction.normalize();
        const float r = sphere.getRadius();
        const float py = f(q.e(direction.y) * r);
        const float pz = f(q.e(direction.z) * r);
        return Vector(f(q.e(direction.x) * r + c.x), f(q.e(py) + c.y), f(q.e(pz) + c.z));
    }

    double distancePointShape(const Vector &point, const MultiShape &shape)
    {
        switch (shape.getShapeType())
        {
        case MultiShape::MST_Sphere: return distancePointSphere(point, shape.getSphere());
        case MultiShape::MST_Cylinder: return distancePointCylinder(point, shape.getCylinder());
        case MultiShape::MST_AxialBox: return distancePointABox(point, shape.getAxialBox());
        case MultiShape::MST_YawedBox: return distancePointYBox(point, shape.getYawedBox());
        case MultiShape::MST_OrientedBox: return distancePointOBox(point, shape.getOrientedBox());
        default:                             // the oriented cylinder and the invalid types (fld, REAL_MAX)
            return FLT_MAX;
        }
    }

    // Containment2d::TestPointABox: the x range test composed with the z range test (the box's y range is not looked at)
    int testPointABoxXZ(const Vector &point, const AxialBox &box)
    {
        const int x = Containment1d::TestFloatRange(point.x, box.getRangeX());
        const int z = Containment1d::TestFloatRange(point.z, box.getRangeZ());
        return Containment::ComposeAxisTests(x, z);
    }

    // Containment2d::TestCircleABox.  A centre within the box's x / z extent: the circle's x and z ranges (centre -/+ radius,
    // each stored) against the box's, composed.  Otherwise the closest point of the box (all three axes) and its x / z distance to the centre,
    // stored to a float, against the radius: outside 0, on the circle 5 (touching outside), inside 3 (overlap).
    int testCircleABox(const FloorGeometry::Circle &circle, const AxialBox &box)
    {
        const Vector &c = circle.getCenter();
        const float r = circle.getRadius();
        if (testPointABoxXZ(c, box) != CR_Outside)
        {
            const int x = Containment1d::TestRangeRange(Range(c.x - r, c.x + r), box.getRangeX());   // one float operation each
            const int z = Containment1d::TestRangeRange(Range(c.z - r, c.z + r), box.getRangeZ());
            return Containment::ComposeAxisTests(x, z);
        }
        const Vector closest = closestPointABox(c, box);
        const float distance = f(FloorGeometry::Distance2d::DistancePointPoint(closest, c));
        const int result = Containment1d::TestFloatBelow(distance, r);
        if (result == CR_Outside)
            return CR_Outside;
        return result == CR_Boundary ? CR_TouchingOutside : CR_Overlap;
    }

    // Containment2d::TestCircleYBox: the centre minus the translation of YawedBox::getTransform_l2p (the box's BASE), rotated by the
    // transposed frame (the three differences stay on the x87 stack, each output is (m2i dz + m1i dy) + m0i dx, stored), then the
    // circle with the same radius against the local box.  The local y is the height above the base while the local box is centred: testCircleABox only
    // looks at x / z, and the y of its closest point does not enter the distance either.
    int testCircleYBox(const FloorGeometry::Circle &circle, const YawedBox &box)
    {
        const Transform l2p = box.getTransform_l2p();
        const float (&m)[3][4] = l2p.matrix;
        const X87::Rounder q;
        const Vector &c = circle.getCenter();
        const X87::Ext dx = q.e(c.x) - m[0][3];
        const X87::Ext dy = q.e(c.y) - m[1][3];
        const X87::Ext dz = q.e(c.z) - m[2][3];
        const Vector local(f((q.e(m[2][0]) * dz + q.e(m[1][0]) * dy) + q.e(m[0][0]) * dx),
                           f((q.e(m[2][1]) * dz + q.e(m[1][1]) * dy) + q.e(m[0][1]) * dx),
                           f((q.e(m[2][2]) * dz + q.e(m[1][2]) * dy) + q.e(m[0][2]) * dx));
        return testCircleABox(FloorGeometry::Circle(local, circle.getRadius()), box.getLocalShape());
    }

    // Containment3d::TestSphereOCylinder: the centre through OrientedCylinder::transformToLocal, the radius checked (WarningStrictFatal
    // with when negative), then the local cylinder
    int overlapSphereOCylinder(const Sphere &sphere, const OrientedCylinder &cylinder)
    {
        const Vector center = cylinder.transformToLocal(sphere.getCenter());
        const float radius = sphere.getRadius();
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return overlapSphereCylinder(Sphere(center, radius), cylinder.getLocalShape<Cylinder>());
    }

    // Containment3d::TestSphereABox: the centre inside the box (1) is an overlap (3); otherwise the box's closest point must be inside the sphere
    // a closest point ON the sphere answers 0: dec / neg / sbb / and / add
    int overlapSphereABox(const Sphere &sphere, const AxialBox &box)
    {
        if (Containment3d::TestPointABox(sphere.getCenter(), box) == CR_Inside)
            return CR_Overlap;
        return overlapFromInside(Containment3d::TestPointSphere(closestPointABox(sphere.getCenter(), box), sphere));
    }

    int overlapSphereYBox(const Sphere &sphere, const YawedBox &box)
    {
        if (Containment3d::TestPointYBox(sphere.getCenter(), box) == CR_Inside)
            return CR_Overlap;
        return overlapFromInside(Containment3d::TestPointSphere(closestPointYBox(sphere.getCenter(), box), sphere));
    }

    int overlapSphereOBox(const Sphere &sphere, const OrientedBox &box)
    {
        if (Containment3d::TestPointOBox(sphere.getCenter(), box) == CR_Inside)
            return CR_Overlap;
        return overlapFromInside(Containment3d::TestPointSphere(closestPointOBox(sphere.getCenter(), box), sphere));
    }

    int overlapCylinderSphere(const Cylinder &cylinder, const Sphere &sphere) { return overlapSphereCylinder(sphere, cylinder); }

    // Containment3d::TestCylinderABox: the base circle against the box, the cylinder's y range against the box's
    // composed
    int overlapCylinderABox(const Cylinder &cylinder, const AxialBox &box)
    {
        const int radial = testCircleABox(FloorGeometry::Circle(cylinder.getBase(), cylinder.getRadius()), box);
        const Range rangeY(cylinder.getBase().y, f(static_cast<double>(cylinder.getHeight()) + cylinder.getBase().y));   // one add of two floats
        return Containment::ComposeAxisTests(radial, Containment1d::TestRangeRange(rangeY, box.getRangeY()));
    }

    // Containment3d::TestCylinderYBox: the same with and YawedBox::getRangeY
    int overlapCylinderYBox(const Cylinder &cylinder, const YawedBox &box)
    {
        const int radial = testCircleYBox(FloorGeometry::Circle(cylinder.getBase(), cylinder.getRadius()), box);
        const Range rangeY(cylinder.getBase().y, f(static_cast<double>(cylinder.getHeight()) + cylinder.getBase().y));   // one add of two floats
        return Containment::ComposeAxisTests(radial, Containment1d::TestRangeRange(rangeY, box.getRangeY()));
    }

    // the radial range of the sphere against the cylinder radius, the vertical ranges, and for the corner case the closest point on the
    // cylinder against the sphere.  The horizontal distance is stored as a float.
    int overlapSphereCylinder(const Sphere &sphere, const Cylinder &cylinder)
    {
        const X87::Rounder q;
        const E dx = q.e(cylinder.getBase().x) - sphere.getCenter().x;
        const E dz = q.e(cylinder.getBase().z) - sphere.getCenter().z;
        const float distance = f(q.sqrt(dz * dz + dx * dx));
        const Range radialRange(f(q.e(distance) - sphere.getRadius()), f(q.e(sphere.getRadius()) + distance));
        const Range cylinderRadial(-cylinder.getRadius(), cylinder.getRadius());
        const int radial = Containment1d::TestRangeRange(radialRange, cylinderRadial);
        const int centerRadial = Containment1d::TestFloatRange(distance, cylinderRadial);
        const Range cylinderY(cylinder.getBase().y, f(q.e(cylinder.getHeight()) + cylinder.getBase().y));
        const Range sphereY(f(q.e(sphere.getCenter().y) - sphere.getRadius()), f(q.e(sphere.getCenter().y) + sphere.getRadius()));
        const int vertical = Containment1d::TestRangeRange(sphereY, cylinderY);
        const int centerVertical = Containment1d::TestFloatRange(sphere.getCenter().y, cylinderY);

        if (radial == CR_Outside)
            return CR_Outside;
        if (radial == CR_TouchingOutside || radial == CR_Boundary)
            return (centerVertical == CR_Inside || centerVertical == CR_Boundary) ? CR_TouchingOutside : CR_Outside;
        if (radial == CR_Inside || radial == CR_TouchingInside)
            return Containment::ComposeAxisTests(radial, vertical);
        if (vertical == CR_Outside)
            return CR_Outside;
        if (vertical == CR_Inside || vertical == CR_TouchingInside)
            return CR_Overlap;
        if (vertical == CR_Boundary)
            return CR_Boundary;
        if (vertical == CR_TouchingOutside)
            return (centerRadial == CR_Inside || centerRadial == CR_Boundary) ? CR_TouchingOutside : CR_Outside;
        if (centerVertical == CR_Inside || centerVertical == CR_Boundary)
            return CR_Overlap;
        const Vector closest = closestPointCylinder(sphere.getCenter(), cylinder);
        const int corner = Containment3d::TestPointSphere(closest, sphere);
        if (corner == CR_Outside)
            return CR_Outside;
        return (corner == CR_Boundary) ? CR_TouchingOutside : CR_Overlap;
    }

    // the radial range of a against the radius of b (the horizontal distance stays unrounded) composed with the vertical ranges
    int overlapCylinderCylinder(const Cylinder &a, const Cylinder &b)
    {
        const X87::Rounder q;
        const E dx = q.e(b.getBase().x) - a.getBase().x;
        const E dz = q.e(b.getBase().z) - a.getBase().z;
        const E distance = q.sqrt(dz * dz + dx * dx);
        const Range radialRange(f(distance - a.getRadius()), f(q.e(a.getRadius()) + distance));
        const int radial = Containment1d::TestRangeRange(radialRange, Range(-b.getRadius(), b.getRadius()));
        const Range rangeA(a.getBase().y, f(q.e(a.getHeight()) + a.getBase().y));
        const Range rangeB(b.getBase().y, f(q.e(b.getHeight()) + b.getBase().y));
        return Containment::ComposeAxisTests(radial, Containment1d::TestRangeRange(rangeA, rangeB));
    }

    // Containment3d::TestMultiShapes.  A cylinder first (A, then B), then a sphere A
    // then a sphere B against the SPHERE of A (MultiShape::getSphere of whatever A is: centre and extentX).  Every other pair answers 0.
    int overlap(const MultiShape &a, const MultiShape &b)
    {
        const MultiShape::ShapeType ta = a.getShapeType(), tb = b.getShapeType();
        if (ta == MultiShape::MST_Cylinder)
        {
            const Cylinder cylinderA = a.getCylinder();
            switch (tb)
            {
            case MultiShape::MST_Sphere: return overlapCylinderSphere(cylinderA, b.getSphere());
            case MultiShape::MST_Cylinder: return overlapCylinderCylinder(cylinderA, b.getCylinder());
            case MultiShape::MST_YawedBox: return overlapCylinderYBox(cylinderA, b.getYawedBox());
            case MultiShape::MST_AxialBox: return overlapCylinderABox(cylinderA, b.getAxialBox());
            default: return CR_Outside;
            }
        }
        if (tb == MultiShape::MST_Cylinder)
        {
            const Cylinder cylinderB = b.getCylinder();
            switch (ta)
            {
            case MultiShape::MST_Sphere: return overlapSphereCylinder(a.getSphere(), cylinderB);
            case MultiShape::MST_AxialBox: return overlapCylinderABox(cylinderB, a.getAxialBox());
            case MultiShape::MST_YawedBox: return overlapCylinderYBox(cylinderB, a.getYawedBox());
            default: return CR_Outside;
            }
        }
        if (ta == MultiShape::MST_Sphere)
        {
            const Sphere sphereA = a.getSphere();
            switch (tb)
            {
            case MultiShape::MST_Sphere: return Containment3d::TestSphereSphere(sphereA, b.getSphere());
            case MultiShape::MST_OrientedCylinder: return overlapSphereOCylinder(sphereA, b.getOrientedCylinder());
            case MultiShape::MST_AxialBox: return overlapSphereABox(sphereA, b.getAxialBox());
            case MultiShape::MST_YawedBox: return overlapSphereYBox(sphereA, b.getYawedBox());
            case MultiShape::MST_OrientedBox: return overlapSphereOBox(sphereA, b.getOrientedBox());
            default: return CR_Outside;
            }
        }
        if (tb == MultiShape::MST_Sphere)
        {
            const Sphere sphereB = b.getSphere();
            return Containment3d::TestSphereSphere(a.getSphere(), sphereB);
        }
        return CR_Outside;
    }

    // the original swept test, Intersect3d::IntersectMultiShapes (src/shared/collision/world/Intersect3dSwept.cpp)
    Range swept(const MultiShape &a, const Vector &velocity, const MultiShape &b) { return Intersect3d::IntersectMultiShapes(a, velocity, b); }
}
