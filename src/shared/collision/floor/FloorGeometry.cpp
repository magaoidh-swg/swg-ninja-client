// FloorGeometry.cpp -- see FloorGeometry.h.  Each routine stores a float at the same points as the original.
#include "FloorGeometry.h"

#include "Intersect3d.h"
#include "Containment3d.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace FloorGeometry
{
    namespace
    {
        inline float f(double v) { return static_cast<float>(v); }
        inline double d(float v) { return static_cast<double>(v); }
        const float kRealMax = FLT_MAX;

        // Range::clamp as: the unit range is {0, 1}; a reversed range leaves the value alone
        inline float clampUnit(float t)
        {
            const float lo = 0.0f, hi = 1.0f;
            if (lo <= hi)
            {
                if (!(lo <= t))
                    return lo;
                if (hi < t)
                    return hi;
            }
            return t;
        }

        Vector toVector(float x, float y, float z) { return Vector(x, y, z); }

        // The original's output parameters of a few helpers alias its own argument slots (which hold pointers); when the helper
        // writes nothing the "result" is the pointer's bit pattern read as a float.
        inline float pointerBitsAsFloat(const void *p)
        {
            const uint32_t bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
            float result;
            std::memcpy(&result, &bits, sizeof(result));
            return result;
        }
    }

    // ---- Ribbon3d ----------------------------------------------------------------------------------------------------
    // plane through pointA with the normal (B - A) x dir, normalised; the differences stay unrounded
    Plane3d Ribbon3d::getPlane() const
    {
        const double ex = d(m_pointB.x) - m_pointA.x;
        const double ey = d(m_pointB.y) - m_pointA.y;
        const double ez = d(m_pointB.z) - m_pointA.z;
        Plane3d plane;
        plane.point = m_pointA;
        plane.normal.x = f(ey * m_dir.z - ez * m_dir.y);
        plane.normal.y = f(ez * m_dir.x - ex * m_dir.z);
        plane.normal.z = f(ex * m_dir.y - ey * m_dir.x);
        plane.normal.normalize();
        return plane;
    }

    Line3d Ribbon3d::getEdgeA() const { return Line3d(m_pointA, m_dir); }

    Line3d Ribbon3d::getEdgeB() const { return Line3d(m_pointB, m_dir); }

    // ---- shape accessors ---------------------------------------------------------------------------------------------
    Vector segmentDelta(const Segment3d &seg)
    {
        return Vector(f(d(seg.getEnd().x) - seg.getBegin().x), f(d(seg.getEnd().y) - seg.getBegin().y), f(d(seg.getEnd().z) - seg.getBegin().z));
    }

    Line3d segmentLine(const Segment3d &seg) { return Line3d(seg.getBegin(), segmentDelta(seg)); }

    Segment3d triEdgeSegment(const Triangle3d &tri, int edge) { return Segment3d(tri.getCorner(edge), tri.getCorner(edge + 1)); }

    Vector triEdgeDir(const Triangle3d &tri, int edge)
    {
        const Vector &a = tri.getCorner(edge);
        const Vector &b = tri.getCorner(edge + 1);
        return Vector(f(d(b.x) - a.x), f(d(b.y) - a.y), f(d(b.z) - a.z));
    }

    // ---- Collision2d -------------------------------------------------------------------------------------------------
    namespace Collision2d
    {
        // component of v along n in the X-Z plane, scaled by 1 / |n|^2 (0 for a degenerate n)
        // (the x87 precision control followed through X87::Ext; asm: (n.z n.z + n.x n.x), (v.z n.z + n.x v.x))
        double ComponentAlong(const Vector &v, const Vector &n)
        {
            const X87::Rounder q;
            const X87::Ext len2 = q.e(n.z) * n.z + q.e(n.x) * n.x;
            if (len2 > 0.0)
                return ((q.e(v.z) * n.z + q.e(n.x) * v.x) / len2).v;
            return 0.0;
        }
    }

    // ---- Distance2d --------------------------------------------------------------------------------------------------
    namespace Distance2d
    {
        // parameter of the point on the line closest to v in the X-Z plane (false for a vertical line)
        bool ClosestParamLine(const Vector &v, const Line3d &line, double &outParam)
        {
            const float nx = line.getNormal().x;
            const float nz = line.getNormal().z;
            const float len2 = f(d(nz) * nz + d(nx) * nx);
            if (len2 > 0.0f)
            {
                outParam = static_cast<double>(f(((d(v.z) - line.getPoint().z) * nz + (d(v.x) - line.getPoint().x) * nx) / d(len2)));
                return true;
            }
            return false;
        }

        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg)
        {
            const Line3d line = segmentLine(seg);
            double t = 0.0;
            if (!ClosestParamLine(v, line, t))
                return seg.getBegin();
            const float c = clampUnit(static_cast<float>(t));
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            // the x87 stack spills: x and y products are stored as floats, z uses the stored float delta
            const double dx = d(e.x) - b.x;
            const double dy = d(e.y) - b.y;
            const float dzf = f(d(e.z) - b.z);
            const float px = f(dx * c);
            const float py = f(dy * c);
            return Vector(f(d(px) + b.x), f(d(py) + b.y), f(d(c) * dzf + b.z));
        }

        // rounded to the x87 precision control of the caller -- 24 bits in the retail client -- through X87::Ext; the
        // Containment2d circle tests call it
        double DistancePointPoint(const Vector &a, const Vector &b)
        {
            const X87::Rounder q;
            const X87::Ext dx = q.e(b.x) - a.x;
            const X87::Ext dz = q.e(b.z) - a.z;
            return q.sqrt(dz * dz + dx * dx).v;
        }

        double Distance2PointPoint(const Vector &a, const Vector &b)
        {
            const double dx = d(b.x) - a.x;
            const double dz = d(b.z) - a.z;
            return dz * dz + dx * dx;
        }

        double DistancePointSeg(const Vector &v, const Segment3d &seg)
        {
            const Vector closest = ClosestPointSeg(v, seg);
            return DistancePointPoint(v, closest);
        }

        double Distance2PointSeg(const Vector &v, const Segment3d &seg)
        {
            const Vector closest = ClosestPointSeg(v, seg);
            return Distance2PointPoint(v, closest);
        }

        // the offset from the line's point is stored as floats first
        double ProjectAxis(const Line3d &line, const Vector &v)
        {
            const Vector offset(f(d(v.x) - line.getPoint().x), f(d(v.y) - line.getPoint().y), f(d(v.z) - line.getPoint().z));
            return Collision2d::ComponentAlong(offset, line.getNormal());
        }

        Range ProjectAxis(const Line3d &line, const Circle &circle)
        {
            const float n = line.getNormal().x, m = line.getNormal().z;
            const float radiusPerLength = f(d(circle.getRadius()) / std::sqrt(d(m) * m + d(n) * n));
            const double c = ProjectAxis(line, circle.getCenter());
            return Range(f(c - d(radiusPerLength)), f(c + d(radiusPerLength)));
        }
    }

    // ---- Distance3d --------------------------------------------------------------------------------------------------
    namespace Distance3d
    {
        // signed distance of v from the plane {point, normal} (extended precision, not normalised again)
        double DistancePointPlane(const Vector &v, const Plane3d &plane)
        {
            // asm: z and y terms are summed first, the x term is added last
            return ((d(v.z) - plane.point.z) * plane.normal.z + (d(v.y) - plane.point.y) * plane.normal.y) +
                   (d(v.x) - plane.point.x) * plane.normal.x;
        }

        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg)
        {
            // asm: dx and dz are stored as floats, dy stays an unrounded register value; the numerator sums the z term
            // adds the y term, then the x term; the parameter t is never rounded to a float, and a NaN t passes the clamp unchanged
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            const float dx = f(d(e.x) - b.x);
            const double dy = d(e.y) - b.y;
            const float dz = f(d(e.z) - b.z);
            const double numerator = ((d(v.z) - b.z) * dz + (d(v.y) - b.y) * dy) + (d(v.x) - b.x) * dx;
            const double denominator = (d(dz) * dz + d(dx) * dx) + dy * dy;
            double t = numerator / denominator;
            if (t < 0.0)
                t = 0.0;
            else if (t > 1.0)
                t = 1.0;
            const float py = f(dy * t);
            const float pz = f(d(dz) * t);
            return Vector(f(d(dx) * t + b.x), f(d(py) + b.y), f(d(pz) + b.z));
        }

        Vector ClosestPointPlane(const Vector &v, const Plane3d &plane)
        {
            const Line3d line(v, plane.normal);
            Vector out;
            float t = 0.0f;
            if (::Intersect3d::IntersectLinePlane(line, plane, out, t))
                return out;
            return plane.point;
        }

        // whichever of a and b is closer to the reference point
        Vector CloserPoint(const Vector &reference, const Vector &a, const Vector &b)
        {
            // asm: both sums add the z term, then y, then x; only b's z difference is stored as a float
            const double ax = d(reference.x) - a.x, ay = d(reference.y) - a.y, az = d(reference.z) - a.z;
            const double bx = d(reference.x) - b.x, by = d(reference.y) - b.y;
            const float bz = f(d(reference.z) - b.z);
            const double da = (az * az + ay * ay) + ax * ax;
            const double db = (d(bz) * bz + by * by) + bx * bx;
            return (da < db) ? a : b;
        }

        // z term first, then x, then y; extended precision result
        double Distance2PointPoint(const Vector &a, const Vector &b)
        {
            const double dx = d(b.x) - a.x, dy = d(b.y) - a.y, dz = d(b.z) - a.z;
            return (dz * dz + dx * dx) + dy * dy;
        }

        // per axis, the minimum when the point is below it, the maximum when above, the point otherwise.  an unordered compare (a NaN
        // coordinate) keeps the point: asm fcomp min / test ah, 5 / jp takes the max branch for C3 = C2 = C0 = 1, and fcomp max
        // test ah, 0x41 / jne then keeps the point (the former reading gave the minimum)
        Vector ClosestPointABox(const Vector &v, const AxialBox &box)
        {
            const Vector &lo = box.getMin();
            const Vector &hi = box.getMax();
            const float x = (v.x < lo.x) ? lo.x : ((v.x > hi.x) ? hi.x : v.x);
            const float y = (v.y < lo.y) ? lo.y : ((v.y > hi.y) ? hi.y : v.y);
            const float z = (v.z < lo.z) ? lo.z : ((v.z > hi.z) ? hi.z : v.z);
            return Vector(x, y, z);
        }

        double Distance2PointABox(const Vector &v, const AxialBox &box) { return Distance2PointPoint(v, ClosestPointABox(v, box)); }

        // a point that projects (along the triangle normal) into the triangle is its own closest point, otherwise the
        // closest of the three edge points
        Vector ClosestPointTri(const Vector &v, const Triangle3d &tri)
        {
            Vector onTri;
            float t = 0.0f;
            if (::Intersect3d::IntersectLineTriUnsided(Line3d(v, tri.getNormal()), tri, onTri, t))
                return onTri;
            const Vector p0 = ClosestPointSeg(v, triEdgeSegment(tri, 0));
            const Vector p1 = ClosestPointSeg(v, triEdgeSegment(tri, 1));
            const Vector p2 = ClosestPointSeg(v, triEdgeSegment(tri, 2));
            return CloserPoint(v, CloserPoint(v, p0, p1), p2);
        }

        // closest approach parameters of two (3d) lines; false when they are parallel.  the sums in the order of the machine code
        // (asm: every dot product as (z + y) + x), the x87 precision control followed (X87::Ext), and the determinant test as
        // compiled (fcompp 1e-6 against |det|, test ah,0x41 / je: only an ordered 1e-6 > |det| fails, a NaN determinant goes on)
        bool ClosestParamsLineLine(const Line3d &a, const Line3d &b, float &outParamA, float &outParamB)
        {
            typedef X87::Ext E;
            const X87::Rounder q;
            const Vector &an = a.getNormal();
            const Vector &bn = b.getNormal();
            const E dx = q.e(b.getPoint().x) - a.getPoint().x;
            const E dy = q.e(b.getPoint().y) - a.getPoint().y;
            const E dz = q.e(b.getPoint().z) - a.getPoint().z;
            const E dotAB = (q.e(bn.z) * an.z + q.e(bn.y) * an.y) + q.e(bn.x) * an.x;
            const float aa = f(((q.e(an.z) * an.z + q.e(an.y) * an.y) + q.e(an.x) * an.x).v);
            const float ab = f((-dotAB).v);
            const float bb = f(((q.e(bn.z) * bn.z + q.e(bn.y) * bn.y) + q.e(bn.x) * bn.x).v);
            const float ra = f(((q.e(an.z) * dz + q.e(an.y) * dy) + dx * an.x).v);
            const float rb = f((-((q.e(bn.z) * dz + q.e(bn.y) * dy) + dx * bn.x)).v);
            const E det = q.e(bb) * aa - q.e(ab) * ab;
            if (static_cast<double>(1e-06f) > std::fabs(det.v))
                return false;
            const E inv = 1.0 / det;
            const float aInv = f((inv * aa).v);
            const float abInv = f((-(q.e(ab) * inv)).v);
            outParamA = f(((-(q.e(ab) * inv)) * rb + (q.e(bb) * inv) * ra).v);
            outParamB = f((q.e(aInv) * rb + q.e(abInv) * ra).v);
            return true;
        }

        // the point of the segment closest (in the sense of the skew line distance) to the vertical line through pos
        Vector ClosestPointYLine(const Segment3d &seg, const Vector &pos)
        {
            const Line3d segLine = segmentLine(seg);
            const Line3d yLine(pos, Vector::unitY);
            // the original passes its own argument slots as the output parameters: for parallel lines (ClosestParamsLineLine
            // returns false and writes nothing) the "parameter" is the bit pattern of the segment pointer, a tiny denormal
            float s = pointerBitsAsFloat(&seg), t = 0.0f;
            ClosestParamsLineLine(segLine, yLine, s, t);
            float c = s;
            if (c < 0.0f)   // asm: a NaN passes the clamp unchanged
                c = 0.0f;
            else if (c > 1.0f)
                c = 1.0f;
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            // asm: the x and y products are stored as floats, the z delta is stored first
            const float dzf = f(d(e.z) - b.z);
            const float px = f((d(e.x) - b.x) * c);
            const float py = f((d(e.y) - b.y) * c);
            return Vector(f(d(px) + b.x), f(d(py) + b.y), f(d(c) * dzf + b.z));
        }

        Vector ClosestPointPoly(const Vector &v, const std::vector<Vector> &poly)
        {
            const int count = static_cast<int>(poly.size());
            if (count == 0)
                return v;
            if (count == 1)
                return poly[0];
            if (count == 2)
                return ClosestPointSeg(v, Segment3d(poly[0], poly[1]));
            Vector best = ClosestPointTri(v, Triangle3d(poly[0], poly[1], poly[2]));
            for (int i = 2; i < count - 1; ++i)
            {
                const Vector candidate = ClosestPointTri(v, Triangle3d(poly[0], poly[static_cast<size_t>(i)], poly[static_cast<size_t>(i) + 1]));
                best = CloserPoint(v, best, candidate);
            }
            return best;
        }
    }

    // ---- Intersect2d -------------------------------------------------------------------------------------------------
    namespace Intersect2d
    {
        bool IntersectLineLine(const Line3d &a, const Line3d &b, float &outParamA, float &outParamB)
        {
            const float m00 = a.getNormal().x;
            const float m10 = a.getNormal().z;
            const float m01 = f(-d(b.getNormal().x));
            const float m11 = f(-d(b.getNormal().z));
            const float dx = f(d(b.getPoint().x) - a.getPoint().x);
            const float dz = f(d(b.getPoint().z) - a.getPoint().z);
            const double det = d(m11) * m00 - d(m10) * m01;
            if (1e-06f <= std::fabs(det))
            {
                const double inv = 1.0f / det;
                const float q0 = f(-(d(m10) * inv));
                const float q1 = f(inv * m00);
                outParamA = f((-(d(m01) * inv) * dz) + ((d(m11) * inv) * dx));
                outParamB = f(d(q1) * dz + d(q0) * dx);
                return true;
            }
            return false;
        }

        // the segment parameter must lie in [0, 1]
        bool IntersectLineSeg(const Line3d &line, const Segment3d &seg, float &outParamA, float &outParamB)
        {
            const Line3d segLine = segmentLine(seg);
            // asm: the temporaries are the argument slots (pointers to the line and the segment); parallel lines write
            // nothing, so the caller receives the pointer bit patterns (denormal floats inside [0, 1]) and a true result
            float tempA = pointerBitsAsFloat(&line), tempB = pointerBitsAsFloat(&seg);
            IntersectLineLine(line, segLine, tempA, tempB);
            if (tempB >= 0.0f && tempB <= 1.0f)
            {
                outParamA = tempA;
                outParamB = tempB;
                return true;
            }
            return false;
        }

        namespace
        {
            // Intersect1d::IntersectRangeFloat(range, v, 0): the times t at which range.min <= t * v <= range.max
            Range rangeFloat(const Range &r, float v)
            {
                const Range first = ::Intersect3d::HalfLineAtLeast(f(-d(r.getMin())), v, 0.0f);
                const Range second = ::Intersect3d::HalfLineAtMost(f(-d(r.getMax())), v, 0.0f);
                return ::Intersect3d::IntersectRanges(first, second);
            }
        }

        Range IntersectCircleLine(const Circle &circle, const Vector &v, const Line3d &line)
        {
            // a line perpendicular to the given one through its point: D = (-n.z, 0, n.x)
            const Vector n = line.getNormal();
            const Vector dir(f(-d(n.z)), 0.0f, n.x);
            const Line3d perpendicular(line.getPoint(), dir);
            const Range r = Distance2d::ProjectAxis(perpendicular, circle);
            const float negv = f(-Collision2d::ComponentAlong(v, dir));
            return rangeFloat(r, negv);
        }

        // circle versus point == point versus circle with the velocity negated (the one body in sharedCollision's Intersect3d)
        Range IntersectCirclePoint(const Circle &circle, const Vector &v, const Vector &p)
        {
            return ::Intersect3d::IntersectCirclePoint(Sphere(circle.getCenter(), circle.getRadius()), v, p);
        }

        Range IntersectCircleSeg(const Circle &circle, const Vector &v, const Segment3d &seg)
        {
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            const Vector n(f(d(e.x) - b.x), 0.0f, f(d(e.z) - b.z));
            const Line3d line(b, n);
            const float c = f(Distance2d::ProjectAxis(line, circle.getCenter()));
            const float vAlong = f(Collision2d::ComponentAlong(v, line.getNormal()));
            const Range slabLow = ::Intersect3d::HalfLineAtLeast(c, vAlong, 0.0f);
            const Range slabHigh = ::Intersect3d::HalfLineAtMost(c, vAlong, 1.0f);
            const Range slab = ::Intersect3d::IntersectRanges(slabLow, slabHigh);
            const Range tube = IntersectCircleLine(circle, v, line);
            // inner = tube & slab with the comparison directions of the machine code
            const float innerMax = (tube.getMax() <= slab.getMax()) ? tube.getMax() : slab.getMax();
            const float innerMin = (slab.getMin() <= tube.getMin()) ? tube.getMin() : slab.getMin();
            const Range inner(innerMin, innerMax);
            const Range beginRange = IntersectCirclePoint(circle, v, b);
            const Range endRange = IntersectCirclePoint(circle, v, e);
            return ::Intersect3d::EncloseRanges(::Intersect3d::EncloseRanges(beginRange, inner), endRange);
        }
    }

    // ---- Intersect3d -------------------------------------------------------------------------------------------------
    namespace Intersect3d
    {
        // the part of the segment at or below the circle's height is tested in the X-Z plane
        Range IntersectCircleSeg_Below(const Circle &circle, const Vector &v, const Segment3d &seg)
        {
            const Vector flatV(v.x, 0.0f, v.z);
            Vector a = seg.getBegin();
            Vector b = seg.getEnd();
            if (b.y < a.y)
            {
                const Vector tmp = a;
                a = b;
                b = tmp;
            }
            Segment3d useSeg = seg;
            if (circle.getCenter().y <= b.y)
            {
                if (a.y <= circle.getCenter().y && a.y != b.y)
                {
                    // asm: the x and y products are stored as floats before the begin point is added
                    const double param = (d(circle.getCenter().y) - a.y) / (d(b.y) - a.y);
                    const float cx = f(d(f((d(b.x) - a.x) * param)) + a.x);
                    const float cy = f(d(f((d(b.y) - a.y) * param)) + a.y);
                    const float dz = f(d(b.z) - a.z);   // stored as a float before the multiplication
                    const float cz = f(d(dz) * param + a.z);
                    useSeg = Segment3d(Vector(cx, cy, cz), b);
                }
                return Intersect2d::IntersectCircleSeg(circle, flatV, useSeg);
            }
            return RangeConstants::empty();
        }
    }

    // ---- Overlap2d / Containment2d ------------------------------------------------------------------------------------
    namespace Overlap2d
    {
        // which side of the directed edge a -> b the point is on (Containment1d::TestFloatAbove of the 2d cross product)
        int TestPointSeg(const Vector &p, const Vector &a, const Vector &b)
        {
            const double cross = (d(p.x) - a.x) * (d(b.z) - a.z) + -((d(b.x) - a.x) * (d(p.z) - a.z));
            return Containment1d::TestFloatAbove(f(cross), 0.0f);
        }

        bool TestPointTri(const Vector &p, const Triangle3d &tri)
        {
            const Vector &a = tri.getCorner(0);
            const Vector &b = tri.getCorner(1);
            const Vector &c = tri.getCorner(2);
            if (TestPointSeg(p, a, b) == 0)
                return false;
            if (TestPointSeg(p, b, c) == 0)
                return false;
            return TestPointSeg(p, c, a) != 0;
        }

        // squared distance from the circle's centre to the segment (X-Z plane) <= radius^2
        bool TestSegCircle(const Segment3d &seg, const Circle &circle)
        {
            const double dist2 = Distance2d::Distance2PointSeg(circle.getCenter(), seg);
            const double r2 = d(circle.getRadius()) * circle.getRadius();
            return dist2 <= r2;
        }
    }

    // ---- Overlap3d ---------------------------------------------------------------------------------------------------
    namespace Overlap3d
    {
        HitResult TestLineRibbon(const Line3d &line, const Ribbon3d &ribbon)
        {
            const int a = ::Overlap3d::TestLineLineTwist(line, ribbon.getEdgeA());
            const int b = ::Overlap3d::TestLineLineTwist(line, ribbon.getEdgeB());
            if (a == 0)
            {
                if (b == 0)
                    return HR_Miss;
                return (b != 1) ? HR_HitBack : HR_HitFront;
            }
            if (a != 1)
            {
                if (b == 0)
                    return HR_HitFront;
                return (b != 1) ? HR_Miss : HR_HitFront;
            }
            if (b == 0)
                return HR_HitBack;
            return (b != 1) ? HR_HitBack : HR_Miss;
        }

        HitResult TestSegRibbon(const Segment3d &seg, const Ribbon3d &ribbon)
        {
            if (TestLineRibbon(segmentLine(seg), ribbon) == HR_Miss)
                return HR_Miss;
            return ::Overlap3d::TestSegPlane(seg, ribbon.getPlane());
        }

        // the segment's part at or below the circle's height
        bool TestSegCircle_Below(const Segment3d &seg, const Circle &circle)
        {
            Vector a = seg.getBegin();
            Vector b = seg.getEnd();
            if (b.y < a.y)
            {
                const Vector tmp = a;
                a = b;
                b = tmp;
            }
            const float cy = circle.getCenter().y;
            if (b.y < cy)
                return false;
            if (cy < a.y || a.y == b.y)
                return Overlap2d::TestSegCircle(seg, circle);
            const float param = f((d(cy) - a.y) / (d(b.y) - a.y));
            const Vector hit(f((d(b.x) - a.x) * param + a.x), f((d(b.y) - a.y) * param + a.y), f((d(b.z) - a.z) * param + a.z));
            return Overlap2d::TestSegCircle(Segment3d(hit, b), circle);
        }
    }

    // ---- Collision3d -------------------------------------------------------------------------------------------------
    namespace Collision3d
    {
        // one caller, FloorMesh exit test: first edge that goes through the ribbon back to front (HitBack == 3)
        int TestExitTri(const Ribbon3d &ribbon, const Triangle3d &tri)
        {
            if (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(0), tri.getCorner(1)), ribbon) == HR_HitBack)
                return 0;
            if (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(1), tri.getCorner(2)), ribbon) == HR_HitBack)
                return 1;
            return (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(2), tri.getCorner(0)), ribbon) != HR_HitBack) ? -1 : 2;
        }

        // two callers, FloorMesh entrance test: first edge that goes through the ribbon front to back (HitFront == 2)
        int TestEntranceTri(const Ribbon3d &ribbon, const Triangle3d &tri)
        {
            if (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(0), tri.getCorner(1)), ribbon) == HR_HitFront)
                return 0;
            if (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(1), tri.getCorner(2)), ribbon) == HR_HitFront)
                return 1;
            return (Overlap3d::TestSegRibbon(Segment3d(tri.getCorner(2), tri.getCorner(0)), ribbon) != HR_HitFront) ? -1 : 2;
        }

        // push the point at least desiredDist inside each edge plane of the triangle
        Vector MoveIntoTriangle(const Vector &point, const Triangle3d &tri, float desiredDist)
        {
            Vector out = point;
            for (int i = 0; i < 3; ++i)
            {
                const Vector &corner = tri.getCorner(i);
                const Vector &next = tri.getCorner(i + 1);
                const Vector edge(f(d(next.x) - corner.x), f(d(next.y) - corner.y), f(d(next.z) - corner.z));
                const Vector normal = tri.getNormal();
                Vector planeNormal(f(d(normal.y) * edge.z - d(normal.z) * edge.y), f(d(normal.z) * edge.x - d(edge.z) * normal.x),
                                   f(d(normal.x) * edge.y - d(normal.y) * edge.x));
                planeNormal.normalize();
                Plane3d plane;
                plane.point = corner;
                plane.normal = planeNormal;
                plane.normal.normalize();
                const double dist = Distance3d::DistancePointPlane(out, plane);
                if (dist < d(desiredDist))
                {
                    const double push = d(desiredDist) - dist;
                    const float ny = f(d(planeNormal.y) * push);
                    const float nz = f(d(planeNormal.z) * push);
                    out.x = f(d(planeNormal.x) * push + d(out.x));
                    out.y = f(d(out.y) + ny);
                    out.z = f(d(out.z) + nz);
                }
            }
            return out;
        }
    }
}
