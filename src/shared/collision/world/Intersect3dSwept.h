// Intersect3dSwept.h -- the swept (moving shape) tests of sharedCollision's Intersect3d: the time range in which a shape moving by a velocity touches
// a static one, as a fraction of that velocity (Range::empty when never).  Contact3d and CollisionDetect's swept test of two simple
// extents are built on them.
//
#ifndef SWG_SHARED_COLLISION_WORLD_INTERSECT3DSWEPT_H
#define SWG_SHARED_COLLISION_WORLD_INTERSECT3DSWEPT_H

#include "AxialBox.h"
#include "Intersect3d.h"
#include "MultiShape.h"
#include "Range.h"
#include "Shapes3d.h"
#include "ShapeUtils.h"
#include "Sphere.h"
#include "Triangle3d.h"
#include "TriangleTests.h"
#include "Vector.h"

namespace Intersect3d
{
    // ---- Range helpers --------------------------------------------------------------------------------------------------------------------
    Range EncloseRanges(const Range &a, const Range &b, const Range &c);                     // enclose(enclose(a, b), c)
    Range EncloseRanges(const Range &a, const Range &b, const Range &c, const Range &d);     // enclose(enclose(a, b), enclose(c, d))
    // Intersect1d::IntersectRangeRange / IntersectFloatRange, inlined by the original: the times at which range a (or the point p) moving by v
    // overlaps range b: AtLeast(a.max, v, b.min) & AtMost(a.min, v, b.max)
    Range IntersectRangeRange(const Range &a, float v, const Range &b);
    Range IntersectFloatRange(float p, float v, const Range &b);

    // ---- moving point / sphere against points and lines -------------------------------------------------------------------------------
    Range IntersectPointSphere(const Vector &point, const Vector &velocity, const Sphere &sphere);
    Range IntersectSpherePoint(const Sphere &sphere, const Vector &velocity, const Vector &point);
    // Intersect2d::IntersectCirclePoint: declared in Intersect3d.h (sharedCollision), shared with FloorGeometry
    Range IntersectSphereXLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint);
    Range IntersectSphereYLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint);
    Range IntersectSphereZLine(const Sphere &sphere, const Vector &velocity, const Vector &linePoint);
    Range IntersectBoxEdgesX(const Sphere &sphere, const Vector &velocity, const AxialBox &box);
    Range IntersectBoxEdgesY(const Sphere &sphere, const Vector &velocity, const AxialBox &box);
    Range IntersectBoxEdgesZ(const Sphere &sphere, const Vector &velocity, const AxialBox &box);

    // ---- the torus (the rims of a cylinder) ---------------------------------------------------------------------------------------------
    // inttor, Graphics Gems II: the quartic of a line (base, unit direction) against the torus around the y axis; the roots in
    // rhits (pairs swapped as solveQuartic returns them reversed), the count in *nhits; true when there is any
    bool inttor(const Vector &base, const Vector &dcos, double radius, double rplane, double rnorm, int *nhits, double rhits[4]);
    Range IntersectLineTorus_local(const Line3d &line, const Torus &torus);
    Range IntersectLineTorus(const Line3d &line, const Torus &torus);
    Range IntersectSphereRing(const Sphere &sphere, const Vector &velocity, const Sphere &ring);   // Ring {centre, radius} = the Sphere layout

    // ---- moving sphere against volumes ----------------------------------------------------------------------------------------------------
    Range IntersectCircleCircle(const Sphere &a, const Vector &velocity, const Sphere &b);           // Intersect2d; circles as {centre, radius}
    Range IntersectSphereSphere(const Sphere &a, const Vector &velocity, const Sphere &b);
    Range IntersectSphereCylinder(const Sphere &a, const Vector &velocity, const Cylinder &b);
    Range IntersectSphereOCylinder(const Sphere &a, const Vector &velocity, const OrientedCylinder &b);
    Range IntersectSphereABox(const Sphere &a, const Vector &velocity, const AxialBox &b);
    Range IntersectSphereYBox(const Sphere &a, const Vector &velocity, const YawedBox &b);
    Range IntersectSphereOBox(const Sphere &a, const Vector &velocity, const OrientedBox &b);
    Range IntersectMultiShapes(const MultiShape &a, const Vector &velocity, const MultiShape &b);

    // Distance3d::ProjectAxis: the parameter of a point along a line (Collision3d::ComponentAlong: (d . n) / (n . n), 0 for a
    // zero direction), the range of a sphere (centre -/+ radius / |n|) and of a segment (the two ends; when the begin projects
    // below the end the range comes back as (end, begin) -- reversed, as in the original)
    double ComponentAlong3d(const Vector &v, const Vector &n);
    double ProjectAxis(const Line3d &line, const Vector &point);
    Range ProjectAxis(const Line3d &line, const Sphere &sphere);
    Range ProjectAxis(const Line3d &line, const Segment3d &segment);
    Range IntersectPointPlane(const Vector &point, const Vector &velocity, const Plane3d &plane);       // t = -dist / (n. V); parallel: empty
    Range IntersectLineLine(const Line3d &a, const Vector &velocity, const Line3d &b);
    Range IntersectLineSeg(const Line3d &a, const Vector &velocity, const Segment3d &b);
    Range IntersectRaySeg(const Ray3d &a, const Vector &velocity, const Segment3d &b);
    Range IntersectLineTri(const Line3d &a, const Vector &velocity, const Triangle3d &t);
    Range IntersectRayPlane(const Ray3d &a, const Vector &velocity, const Plane3d &plane);
    Range IntersectSegPlane(const Segment3d &a, const Vector &velocity, const Plane3d &plane);
    Range IntersectRayTri(const Ray3d &a, const Vector &velocity, const Triangle3d &t);
    Range IntersectSegTri(const Segment3d &a, const Vector &velocity, const Triangle3d &t);
    Range IntersectSpherePlane(const Sphere &a, const Vector &velocity, const Plane3d &plane);
    Range IntersectSphereTorus(const Sphere &a, const Vector &velocity, const Torus &torus);
    Range IntersectABoxABox(const AxialBox &a, const Vector &velocity, const AxialBox &b);
}

#endif
