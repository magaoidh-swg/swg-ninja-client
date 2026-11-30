// TriangleTests.h -- line / ray / segment versus triangle overlap and intersection tests (the subset CollisionMesh uses).
#ifndef SWG_SHARED_COLLISION_TRIANGLETESTS_H
#define SWG_SHARED_COLLISION_TRIANGLETESTS_H

#include "Shapes3d.h"
#include "Triangle3d.h"
#include "AxialBox.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct Plane3d
{
    Vector point;    // +0
    Vector normal;   // +0xc
};
SWG_PORTABLE_LAYOUT(sizeof(Plane3d) == 24, "Plane3d is {point, normal}");

enum HitResult
{
    HR_Miss = 0,
    HR_HitFront = 2,
    HR_HitBack = 3
};

namespace Overlap3d
{
    Plane3d TriangleToPlane(const Triangle3d &tri);
    bool TestPointPlaneInside(const Vector &point, const Plane3d &plane);         // true == behind the plane
    HitResult TestSegPlane(const Segment3d &seg, const Plane3d &plane);
    int TestLineLineTwist(const Line3d &a, const Line3d &b);
    int TestLineSegTwist(const Line3d &line, const Segment3d &seg);
    int TestSkewOriented(const Line3d &a, const Line3d &b);
    HitResult TestLineTri(const Line3d &line, const Triangle3d &tri);
    HitResult TestRayTri(const Ray3d &ray, const Triangle3d &tri);
    HitResult TestSegTri(const Segment3d &seg, const Triangle3d &tri);

    bool TestLineTriSided(const Line3d &line, const Triangle3d &tri);
    bool TestLineTriUnsided(const Line3d &line, const Triangle3d &tri);
    bool TestRayTriSided(const Ray3d &ray, const Triangle3d &tri);
    bool TestRayTriUnsided(const Ray3d &ray, const Triangle3d &tri);
    bool TestSegTriSided(const Segment3d &seg, const Triangle3d &tri);
    bool TestSegTriUnsided(const Segment3d &seg, const Triangle3d &tri);
    bool TestSegPlaneUnsided(const Segment3d &seg, const Plane3d &plane);
}

namespace Intersect3d
{
    bool IntersectLinePlane(const Line3d &line, const Plane3d &plane, Vector &outPoint, float &outParam);
    bool IntersectSegPlane(const Segment3d &seg, const Plane3d &plane, Vector &outPoint, float &outParam);

    bool IntersectLineTriSided(const Line3d &line, const Triangle3d &tri, Vector &outPoint, float &outParam);
    bool IntersectLineTriUnsided(const Line3d &line, const Triangle3d &tri, Vector &outPoint, float &outParam);
    bool IntersectRayTriSided(const Ray3d &ray, const Triangle3d &tri, Vector &outPoint, float &outParam);
    bool IntersectRayTriUnsided(const Ray3d &ray, const Triangle3d &tri, Vector &outPoint, float &outParam);
    bool IntersectSegTriSided(const Segment3d &seg, const Triangle3d &tri, Vector &outPoint, float &outParam);
    bool IntersectSegTriUnsided(const Segment3d &seg, const Triangle3d &tri, Vector &outPoint, float &outParam);

    // does the triangle touch the box?  (a corner inside, else the triangle plane against the box sphere, the box edges
    // against the triangle and the triangle edges against the box faces)
    // Vector::inPolygon(v0, v1, v2) with the x87 evaluation order of the binary (forwards to sharedMath's Vector::inPolygon)
    bool pointInTriangle(const Vector &point, const Vector &v0, const Vector &v1, const Vector &v2);
    bool intersectTriangleBox(const AxialBox &box, const Vector &point1, const Vector &point2, const Vector &point3);
}

#endif
