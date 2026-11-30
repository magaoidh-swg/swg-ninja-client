// FloorGeometry.h -- the 2d / 3d geometry primitives the floor code calls (Distance2d / Distance3d / Intersect2d / Overlap2d /
// Overlap3d ribbon and circle tests / Collision3d tri tests, Circle, Ribbon3d and the Triangle3d / Segment3d edge accessors).
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORGEOMETRY_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORGEOMETRY_H

#include "AxialBox.h"
#include "Range.h"
#include "Shapes3d.h"
#include "Triangle3d.h"
#include "TriangleTests.h"
#include "Vector.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace FloorGeometry
{
    // sharedMath Circle: a circle in the X-Z plane (centre.y is the height the test is made at); sizeof 0x10
    class Circle
    {
    public:
        Circle() : m_center(), m_radius(0.0f) {}
        Circle(const Vector &center, float radius) : m_center(center), m_radius(radius) {}
        const Vector &getCenter() const { return m_center; }
        void setCenter(const Vector &center) { m_center = center; }
        float getRadius() const { return m_radius; }
        void setRadius(float radius) { m_radius = radius; }
        float getRadiusSquared() const { return m_radius * m_radius; }

    private:
        Vector m_center;
        float m_radius;
    };
    SWG_PORTABLE_LAYOUT(sizeof(Circle) == 16, "Circle is {center, radius}");

    // sharedMath Ribbon3d: a segment swept along a direction; sizeof 0x24.  ctor(pointA, pointB, dir),
    // ctor(segment, dir), getPlane, getEdgeA, getEdgeB
    class Ribbon3d
    {
    public:
        Ribbon3d(const Vector &pointA, const Vector &pointB, const Vector &dir) : m_pointA(pointA), m_pointB(pointB), m_dir(dir) {}
        Ribbon3d(const Segment3d &seg, const Vector &dir) : m_pointA(seg.getBegin()), m_pointB(seg.getEnd()), m_dir(dir) {}
        const Vector &getPointA() const { return m_pointA; }
        const Vector &getPointB() const { return m_pointB; }
        const Vector &getDir() const { return m_dir; }
        Plane3d getPlane() const;
        Line3d getEdgeA() const;
        Line3d getEdgeB() const;

    private:
        Vector m_pointA;
        Vector m_pointB;
        Vector m_dir;
    };
    SWG_PORTABLE_LAYOUT(sizeof(Ribbon3d) == 0x24, "Ribbon3d is three vectors");

    // ---- shape accessors -------------------------------------------------------------------------------------------
    Vector segmentDelta(const Segment3d &seg);                     // inline Segment3d::getDelta: end - begin, stored as floats
    Line3d segmentLine(const Segment3d &seg);                      // {begin, end - begin}
    Segment3d triEdgeSegment(const Triangle3d &tri, int edge);     // corner(edge) -> corner(edge + 1)
    Vector triEdgeDir(const Triangle3d &tri, int edge);            // corner(edge + 1) - corner(edge)

    // ---- Collision2d -----------------------------------------------------------------------------------------------
    namespace Collision2d
    {
        double ComponentAlong(const Vector &v, const Vector &n);   // extended precision result
    }

    // ---- Distance2d ------------------------------------------------------------------------------------------------
    namespace Distance2d
    {
        bool ClosestParamLine(const Vector &v, const Line3d &line, double &outParam);
        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg);
        double DistancePointPoint(const Vector &a, const Vector &b);
        double Distance2PointPoint(const Vector &a, const Vector &b);
        double DistancePointSeg(const Vector &v, const Segment3d &seg);
        double Distance2PointSeg(const Vector &v, const Segment3d &seg);
        double ProjectAxis(const Line3d &line, const Vector &v);
        Range ProjectAxis(const Line3d &line, const Circle &circle);
    }

    // ---- Distance3d ------------------------------------------------------------------------------------------------
    namespace Distance3d
    {
        double DistancePointPlane(const Vector &v, const Plane3d &plane);
        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg);
        Vector ClosestPointPlane(const Vector &v, const Plane3d &plane);
        Vector ClosestPointTri(const Vector &v, const Triangle3d &tri);
        Vector ClosestPointYLine(const Segment3d &seg, const Vector &pos);
        Vector ClosestPointPoly(const Vector &v, const std::vector<Vector> &poly);
        Vector CloserPoint(const Vector &reference, const Vector &a, const Vector &b);
        double Distance2PointPoint(const Vector &a, const Vector &b);                   // squared distance, x87 register value
        Vector ClosestPointABox(const Vector &v, const AxialBox &box);
        double Distance2PointABox(const Vector &v, const AxialBox &box);
        bool ClosestParamsLineLine(const Line3d &a, const Line3d &b, float &outParamA, float &outParamB);
    }

    // ---- Intersect2d -----------------------------------------------------------------------------------------------
    namespace Intersect2d
    {
        bool IntersectLineLine(const Line3d &a, const Line3d &b, float &outParamA, float &outParamB);
        bool IntersectLineSeg(const Line3d &line, const Segment3d &seg, float &outParamA, float &outParamB);
        Range IntersectCircleLine(const Circle &circle, const Vector &v, const Line3d &line);
        Range IntersectCirclePoint(const Circle &circle, const Vector &v, const Vector &p);
        Range IntersectCircleSeg(const Circle &circle, const Vector &v, const Segment3d &seg);
    }

    // ---- Intersect3d -----------------------------------------------------------------------------------------------
    namespace Intersect3d
    {
        Range IntersectCircleSeg_Below(const Circle &circle, const Vector &v, const Segment3d &seg);
    }

    // ---- Containment2d / Overlap2d ---------------------------------------------------------------------------------
    namespace Overlap2d
    {
        int TestPointSeg(const Vector &p, const Vector &a, const Vector &b);
        bool TestPointTri(const Vector &p, const Triangle3d &tri);
        bool TestSegCircle(const Segment3d &seg, const Circle &circle);
    }

    // ---- Overlap3d -------------------------------------------------------------------------------------------------
    namespace Overlap3d
    {
        HitResult TestLineRibbon(const Line3d &line, const Ribbon3d &ribbon);
        HitResult TestSegRibbon(const Segment3d &seg, const Ribbon3d &ribbon);
        bool TestSegCircle_Below(const Segment3d &seg, const Circle &circle);
    }

    // ---- Collision3d -----------------------------------------------------------------------------------------------
    namespace Collision3d
    {
        int TestEntranceTri(const Ribbon3d &ribbon, const Triangle3d &tri);        // first HitFront edge
        int TestExitTri(const Ribbon3d &ribbon, const Triangle3d &tri);            // first HitBack edge
        Vector MoveIntoTriangle(const Vector &point, const Triangle3d &tri, float desiredDist);
    }
}

#endif
