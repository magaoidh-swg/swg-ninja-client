// ShapeTests.h -- the shape / shape tests CollisionDetect runs on the shapes of two simple extents, and the point distances CollisionProperty::getDistance needs.
//
#ifndef SWG_SHARED_COLLISION_WORLD_SHAPETESTS_H
#define SWG_SHARED_COLLISION_WORLD_SHAPETESTS_H

#include "MultiShape.h"
#include "Shapes3d.h"
#include "Sphere.h"
#include "Vector.h"

namespace FloorGeometry { class Circle; }

namespace ShapeTests
{
    // Containment3d::TestMultiShapes: 0 = the shapes do not touch; any other value = they do (ContainmentResult codes).  The original only knows the
    // pairs below; every other pair (box / box, oriented box / cylinder, oriented cylinder / anything but a sphere ...) answers 0.
    int overlap(const MultiShape &a, const MultiShape &b);

    // two cylinders (a horizontal radial test composed with the vertical range test)
    int overlapCylinderCylinder(const Cylinder &a, const Cylinder &b);

    // a sphere and an upright cylinder
    int overlapSphereCylinder(const Sphere &sphere, const Cylinder &cylinder);

    // the remaining pairs (YawedBox / OrientedBox / OrientedCylinder are sharedMath's records: include ShapeUtils.h)
    int overlapSphereOCylinder(const Sphere &sphere, const OrientedCylinder &cylinder);   // the sphere in the cylinder's frame, then the sphere / upright cylinder test
    int overlapSphereABox(const Sphere &sphere, const AxialBox &box);                    // centre inside -> overlap, else the closest point in the sphere
    int overlapSphereYBox(const Sphere &sphere, const YawedBox &box);
    int overlapSphereOBox(const Sphere &sphere, const OrientedBox &box);
    int overlapCylinderSphere(const Cylinder &cylinder, const Sphere &sphere);           // overlapSphereCylinder(sphere, cylinder)
    int overlapCylinderABox(const Cylinder &cylinder, const AxialBox &box);              // base circle against the box (x / z) composed with the y ranges
    int overlapCylinderYBox(const Cylinder &cylinder, const YawedBox &box);
    int testPointABoxXZ(const Vector &point, const AxialBox &box);                       // the x and z range tests composed
    int testCircleABox(const FloorGeometry::Circle &circle, const AxialBox &box);
    int testCircleYBox(const FloorGeometry::Circle &circle, const YawedBox &box);         // the circle's centre in the box's base frame, then testCircleABox

    // the time range (in units of `velocity`) in which shape `a` moving by `velocity` touches the static shape `b`; Range::empty when never.  A
    // sphere A is tested against every shape type; otherwise only a sphere B, against the sphere of A (MultiShape::getSphere: centre and extentX).
    Range swept(const MultiShape &a, const Vector &velocity, const MultiShape &b);

    Vector closestPointCylinder(const Vector &point, const Cylinder &cylinder);
    Vector closestPointABox(const Vector &point, const AxialBox &box);
    Vector closestPointYBox(const Vector &point, const YawedBox &box);            // into the box's frame, clamped, back
    Vector closestPointOBox(const Vector &point, const OrientedBox &box);
    // reconstruction helper (status S): the point of the solid shape closest to `point` (the point itself inside): the cylinder, the axial box
    // the yawed / oriented boxes (exact); the sphere and the oriented cylinder (no original counterpart) are clamped directly
    Vector closestPoint(const Vector &point, const MultiShape &shape);
    Vector closestPointSphere(const Vector &point, const Sphere &sphere);          // centre + radius * normalize(point - centre) (inside or not)
    double distanceSphereCylinder(const Sphere &sphere, const Cylinder &cylinder); // minus the radius (may be negative)
    double distancePointSphere(const Vector &point, const Sphere &sphere);
    double distancePointCylinder(const Vector &point, const Cylinder &cylinder);
    double distancePointABox(const Vector &point, const AxialBox &box);
    double distancePointYBox(const Vector &point, const YawedBox &box);
    double distancePointOBox(const Vector &point, const OrientedBox &box);
    double distancePointShape(const Vector &point, const MultiShape &shape);      // FLT_MAX for the oriented cylinder and the invalid types
}

#endif
