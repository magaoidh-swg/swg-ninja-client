// Intersect3d.h -- the subset of sharedCollision's Intersect3d / Intersect1d / Intersect2d that the extent classes call.
#ifndef SWG_SHARED_COLLISION_INTERSECT3D_H
#define SWG_SHARED_COLLISION_INTERSECT3D_H

#include "Shapes3d.h"
#include "AxialBox.h"
#include "MultiShape.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace Intersect3d
{
    struct ResultData
    {
        explicit ResultData(bool getSurfaceNormal)
            : m_getSurfaceNormal(getSurfaceNormal), m_surfaceNormal(), m_length(0.0f) {}
        bool   m_getSurfaceNormal;   // +0
        Vector m_surfaceNormal;      // +4
        float  m_length;             // +0x10
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ResultData) == 0x14, "ResultData is 0x14 bytes (writes +0..+0x10)");

    // parametric line/ray/segment versus volume
    Range IntersectLineSphere(const Line3d &line, const Sphere &sphere);
    Range IntersectRaySphere(const Ray3d &ray, const Sphere &sphere);
    Range IntersectSegSphere(const Segment3d &seg, const Sphere &sphere);
    Range IntersectLineABox(const Line3d &line, const AxialBox &box);
    Range IntersectRayABox(const Ray3d &ray, const AxialBox &box);
    Range IntersectSegABox(const Segment3d &seg, const AxialBox &box);
    Range IntersectLineCylinder(const Line3d &line, const Cylinder &cylinder);
    Range IntersectRayCylinder(const Ray3d &ray, const Cylinder &cylinder);
    Range IntersectSegCylinder(const Segment3d &seg, const Cylinder &cylinder);

    Range IntersectLineShape(const Line3d &line, const MultiShape &shape);
    Range IntersectRayShape(const Ray3d &ray, const MultiShape &shape);
    Range IntersectSegShape(const Segment3d &seg, const MultiShape &shape);

    bool intersectRaySphereWithData(const Ray3d &ray, const Sphere &sphere, ResultData *data);
    bool intersectRayABoxWithData(const Ray3d &ray, const AxialBox &box, ResultData *data);
    bool intersectRayCylinderWithData(const Ray3d &ray, const Cylinder &cylinder, ResultData *data);
    // the ray moved into the shape's frame (transformToLocal / rotateToLocal), tested against the local cylinder / box, the surface normal
    // rotated back (rotateToWorld); the length is the local one (the frames are rigid).  The records are sharedMath's (include ShapeUtils.h).
    bool intersectRayOCylinderWithData(const Ray3d &ray, const OrientedCylinder &cylinder, ResultData *data);
    bool intersectRayYBoxWithData(const Ray3d &ray, const YawedBox &box, ResultData *data);
    bool intersectRayOBoxWithData(const Ray3d &ray, const OrientedBox &box, ResultData *data);

    bool intersectRayShapeWithData(const Ray3d &ray, const MultiShape &shape, ResultData *data);

    // Intersect1d / Intersect2d helpers (exposed for the tests)
    Range IntersectRanges(const Range &a, const Range &b);
    Range EncloseRanges(const Range &a, const Range &b);
    Range HalfLineAtLeast(float p, float d, float bound);
    Range HalfLineAtMost(float p, float d, float bound);
    Range IntersectPointCircle(const Vector &point, const Vector &normal, const Sphere &circle);
    // Intersect2d::IntersectCirclePoint: the point moving by -V against the circle; the circle as {centre, radius}.  The one
    // body behind the swept chain (world/Intersect3dSwept) and FloorGeometry::Intersect2d (floor)
    Range IntersectCirclePoint(const Sphere &circle, const Vector &velocity, const Vector &point);
    bool  SolveQuadratic(const float coefficients[3], float rhs, float *t0, float *t1);
    // Distance3d::DistancePointPoint(point, velocity, center) -> Quadratic {a, b, c} of |point + t velocity - center|^2, and
    // the same in the xz plane (Distance2d)
    void  QuadraticPointPoint(float out[3], const Vector &point, const Vector &velocity, const Vector &center);
    void  QuadraticPointPointXZ(float out[3], const Vector &point, const Vector &velocity, const Vector &center);
}

#endif
