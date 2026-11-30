// FloorGeometry.cpp -- see FloorGeometry.h.
// Each routine stores a float exactly where the original's x87 code stores one.
// The x87 sequences follow the precision control (X87::Rounder / X87::Ext: one rounding per fadd / fsub / fmul / fdiv / fsqrt
// at 24 bits, identity at 53): the retail client runs them at 24 bits inside CollisionWorld::update (see FloorGeometry.h).
#include "FloorGeometry.h"

#include "BoxTree.h"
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
        typedef X87::Ext E;
        inline float f(double v) { return static_cast<float>(v); }
        inline float f(const E &v) { return static_cast<float>(v.v); }   // fstp dword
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
            const uint32_t bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)) & 0x007fffffu;   // x64: the x86 reading of a stack address
            float result;
            std::memcpy(&result, &bits, sizeof(result));
            return result;
        }
    }

    // ---- Ribbon3d ----------------------------------------------------------------------------------------------------
    // plane through pointA with the normal (B - A) x dir, normalised (Vector::normalize).  The three
    // differences stay in registers, each cross product term is two products and their difference in the register precision, stored as a float
    Plane3d Ribbon3d::getPlane() const
    {
        const X87::Rounder q;
        const E ex = q.e(m_pointB.x) - m_pointA.x;
        const E ey = q.e(m_pointB.y) - m_pointA.y;
        const E ez = q.e(m_pointB.z) - m_pointA.z;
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
        // (the x87 precision control is followed through X87::Ext; (n.z n.z + n.x n.x), (v.z n.z + n.x v.x))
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
        // parameter of the point on the line closest to v in the X-Z plane (false for a vertical line).
        // len2 = nz*nz + nx*nx is stored as a float but the register value is compared with zero (only an
        // ordered len2 > 0 goes on); the numerator (v.z - p.z)*nz + (v.x - p.x)*nx stays in registers and is divided by the stored float
        bool ClosestParamLine(const Vector &v, const Line3d &line, double &outParam)
        {
            const X87::Rounder q;
            const float nx = line.getNormal().x;
            const float nz = line.getNormal().z;
            const E len2 = q.e(nz) * nz + q.e(nx) * nx;
            if (len2 > 0.0)
            {
                const E dx = q.e(v.x) - line.getPoint().x;
                const E dz = q.e(v.z) - line.getPoint().z;
                outParam = static_cast<double>(f((dz * nz + dx * nx) / d(f(len2))));
                return true;
            }
            return false;
        }

        // the three differences in registers, dz stored as a float; dx * c and dy * c stored as
        // floats before the begin point is added, c * dz (the stored float) added to begin.z in registers
        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg)
        {
            const Line3d line = segmentLine(seg);
            double t = 0.0;
            if (!ClosestParamLine(v, line, t))
                return seg.getBegin();
            const float c = clampUnit(static_cast<float>(t));
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            const X87::Rounder q;
            const E dx = q.e(e.x) - b.x;
            const E dy = q.e(e.y) - b.y;
            const float dzf = f(q.e(e.z) - b.z);
            const float px = f(dx * c);
            const float py = f(dy * c);
            return Vector(f(q.e(px) + b.x), f(q.e(py) + b.y), f(q.e(c) * dzf + b.z));
        }

        // rounded to the x87 precision control of the caller (24 bits in the retail client) through X87::Ext; the
        // Containment2d circle tests call it
        double DistancePointPoint(const Vector &a, const Vector &b)
        {
            const X87::Rounder q;
            const X87::Ext dx = q.e(b.x) - a.x;
            const X87::Ext dz = q.e(b.z) - a.z;
            return q.sqrt(dz * dz + dx * dx).v;
        }

        // dz*dz + dx*dx, returned as an x87 register value (the sequence of DistancePointPoint without the fsqrt)
        double Distance2PointPoint(const Vector &a, const Vector &b)
        {
            const X87::Rounder q;
            const E dx = q.e(b.x) - a.x;
            const E dz = q.e(b.z) - a.z;
            return (dz * dz + dx * dx).v;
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

        // radius / fsqrt(nz*nz + nx*nx) in registers, stored as a float; the projected centre (the register
        // value) minus and plus that float, each stored as a float
        Range ProjectAxis(const Line3d &line, const Circle &circle)
        {
            const X87::Rounder q;
            const float n = line.getNormal().x, m = line.getNormal().z;
            const float radiusPerLength = f(q.e(circle.getRadius()) / q.sqrt(q.e(m) * m + q.e(n) * n));
            const E c = q.e(ProjectAxis(line, circle.getCenter()));
            return Range(f(c - radiusPerLength), f(c + radiusPerLength));
        }
    }

    // ---- Distance3d --------------------------------------------------------------------------------------------------
    namespace Distance3d
    {
        // signed distance of v from the plane {point, normal} (the x87 register value, not normalised again)
        double DistancePointPlane(const Vector &v, const Plane3d &plane)
        {
            // the three differences, then the z and y terms summed first and the x term added last
            const X87::Rounder q;
            return (((q.e(v.z) - plane.point.z) * plane.normal.z + (q.e(v.y) - plane.point.y) * plane.normal.y) +
                    (q.e(v.x) - plane.point.x) * plane.normal.x).v;
        }

        Vector ClosestPointSeg(const Vector &v, const Segment3d &seg)
        {
            // dx and dz are stored as floats, dy stays a register value; the numerator sums the z term
            // adds the y term, then the x term; the parameter t is never rounded to a float, and a NaN t passes the clamp unchanged
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            const X87::Rounder q;
            const float dx = f(q.e(e.x) - b.x);
            const E dy = q.e(e.y) - b.y;
            const float dz = f(q.e(e.z) - b.z);
            const E numerator = ((q.e(v.z) - b.z) * dz + (q.e(v.y) - b.y) * dy) + (q.e(v.x) - b.x) * dx;
            const E denominator = (q.e(dz) * dz + q.e(dx) * dx) + dy * dy;
            E t = numerator / denominator;
            if (t < 0.0)
                t = q.e(0.0);
            else if (t > 1.0)
                t = q.e(1.0);
            const float py = f(dy * t);
            const float pz = f(q.e(dz) * t);
            return Vector(f(q.e(dx) * t + b.x), f(q.e(py) + b.y), f(q.e(pz) + b.z));
        }

        // no arithmetic of its own; the line {v, plane normal} against the plane through IntersectLinePlane (TriangleTests.cpp
        // modelled at the precision control)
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
            // both sums add the z term, then y, then x; only b's z difference is stored as a float; the two
            // register sums are compared: a only when b's sum is (ordered) greater, b on a tie or a NaN -- near ties are decided by the
            // rounding of every step
            const X87::Rounder q;
            const E ax = q.e(reference.x) - a.x, ay = q.e(reference.y) - a.y, az = q.e(reference.z) - a.z;
            const E bx = q.e(reference.x) - b.x, by = q.e(reference.y) - b.y;
            const float bz = f(q.e(reference.z) - b.z);
            const E da = (az * az + ay * ay) + ax * ax;
            const E db = (q.e(bz) * bz + by * by) + bx * bx;
            return (db > da) ? a : b;
        }

        // z term first, then x, then y; the x87 register value is returned
        double Distance2PointPoint(const Vector &a, const Vector &b)
        {
            const X87::Rounder q;
            const E dx = q.e(b.x) - a.x, dy = q.e(b.y) - a.y, dz = q.e(b.z) - a.z;
            return ((dz * dz + dx * dx) + dy * dy).v;
        }

        // per axis, the minimum when the point is below it, the maximum when above, the point otherwise; a NaN coordinate keeps the point.
        // The one copy lives in BoxTree (sharedCollision, which this library builds on)
        Vector ClosestPointABox(const Vector &v, const AxialBox &box) { return BoxTree::closestPointBox(v, box); }

        // Distance2PointPoint of the point and, z term first (BoxTree's copy)
        double Distance2PointABox(const Vector &v, const AxialBox &box) { return BoxTree::distanceSquaredPointBox(v, box); }

        // a point that projects (along the triangle normal) into the triangle is its own closest point, otherwise the
        // closest of the three edge points.  No arithmetic of its own: IntersectLineTriUnsided (-> TestLineTri, IntersectLinePlane)
        // then ClosestPointSeg per edge and CloserPoint twice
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

        // closest approach parameters of two (3d) lines; false when they are parallel.  The sums are in the original's order
        // (every dot product as (z + y) + x), the x87 precision control is followed (X87::Ext), and the determinant test is the
        // original's (1e-6 against |det|: only an ordered 1e-6 > |det| fails, a NaN determinant goes on)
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
            if (c < 0.0f)   // a NaN passes the clamp unchanged
                c = 0.0f;
            else if (c > 1.0f)
                c = 1.0f;
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            // the sequence of Distance2d::ClosestPointSeg: the three differences in registers, the z delta stored
            // as a float first, the x and y products stored as floats before the begin point is added
            const X87::Rounder q;
            const E dx = q.e(e.x) - b.x;
            const E dy = q.e(e.y) - b.y;
            const float dzf = f(q.e(e.z) - b.z);
            const float px = f(dx * c);
            const float py = f(dy * c);
            return Vector(f(q.e(px) + b.x), f(q.e(py) + b.y), f(q.e(c) * dzf + b.z));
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
        // the matrix entries and the point differences are stored as floats, the determinant
        // m11*m00 - m10*m01 stays in a register and is compared with 1e-6f against |det|: only an ordered
        // 1e-6 > |det| fails (a NaN determinant goes on); 1 / det, the products with it and the two sums in registers, q0 and q1 stored as floats
        bool IntersectLineLine(const Line3d &a, const Line3d &b, float &outParamA, float &outParamB)
        {
            const X87::Rounder q;
            const float m00 = a.getNormal().x;
            const float m10 = a.getNormal().z;
            const float m01 = -b.getNormal().x;   // fchs: exact
            const float m11 = -b.getNormal().z;
            const float dx = f(q.e(b.getPoint().x) - a.getPoint().x);
            const float dz = f(q.e(b.getPoint().z) - a.getPoint().z);
            const E det = q.e(m11) * m00 - q.e(m10) * m01;
            if (static_cast<double>(1e-06f) > std::fabs(det.v))
                return false;
            const E inv = 1.0 / det;   // fdivr dword 1.0f
            const float q0 = f(-(q.e(m10) * inv));
            const float q1 = f(inv * m00);
            outParamA = f((-(q.e(m01) * inv)) * dz + (q.e(m11) * inv) * dx);
            outParamB = f(q.e(q1) * dz + q.e(q0) * dx);
            return true;
        }

        // the segment parameter must lie in [0, 1]
        bool IntersectLineSeg(const Line3d &line, const Segment3d &seg, float &outParamA, float &outParamB)
        {
            const Line3d segLine = segmentLine(seg);
            // the temporaries are the argument slots (pointers to the line and the segment); parallel lines write
            // nothing, so the caller receives the pointer bit patterns (denormal floats inside [0, 1]) and a true result
            float tempA = pointerBitsAsFloat(&line), tempB = pointerBitsAsFloat(&seg);
            IntersectLineLine(line, segLine, tempA, tempB);
            // the test fails only for an ordered tempB < 0 or an
            // ordered tempB > 1 (a NaN parameter is accepted)
            if (!(tempB < 0.0f) && !(tempB > 1.0f))
            {
                outParamA = tempA;
                outParamB = tempB;
                return true;
            }
            return false;
        }

        namespace
        {
            // Intersect1d::IntersectRangeFloat(range, v, 0) as the original inlines it: the times t at which -t * v lies
            // in the range.  The first zero test reads the register value of v (only an
            // ordered equal takes the zero path), the second the stored float: they differ for a
            // register value that underflows to 0 as a float.  The divisions and the sign tests read the stored float; the two half lines are
            // intersected
            Range rangeFloat(const Range &r, double vRegister)
            {
                const X87::Rounder q;
                const float v = f(vRegister);
                Range first, second;
                if (vRegister == 0.0)
                    first = (0.0f > r.getMin()) ? RangeConstants::inf() : RangeConstants::empty();
                else
                {
                    const float t = f(q.e(r.getMin()) / v);
                    first = (v > 0.0f) ? Range(t, kRealMax) : Range(-kRealMax, t);
                }
                if (v == 0.0f)
                    second = (0.0f < r.getMax()) ? RangeConstants::inf() : RangeConstants::empty();
                else
                {
                    const float t = f(q.e(r.getMax()) / v);
                    second = (v < 0.0f) ? Range(t, kRealMax) : Range(-kRealMax, t);
                }
                return ::Intersect3d::IntersectRanges(first, second);
            }
        }

        Range IntersectCircleLine(const Circle &circle, const Vector &v, const Line3d &line)
        {
            // a line perpendicular to the given one through its point: D = (-n.z, 0, n.x)
            const Vector n = line.getNormal();
            const Vector dir(-n.z, 0.0f, n.x);   // fchs: exact
            const Line3d perpendicular(line.getPoint(), dir);
            const Range r = Distance2d::ProjectAxis(perpendicular, circle);
            return rangeFloat(r, -Collision2d::ComponentAlong(v, dir));
        }

        // circle versus point == point versus circle with the velocity negated (the one body is in sharedCollision's Intersect3d)
        Range IntersectCirclePoint(const Circle &circle, const Vector &v, const Vector &p)
        {
            return ::Intersect3d::IntersectCirclePoint(Sphere(circle.getCenter(), circle.getRadius()), v, p);
        }

        Range IntersectCircleSeg(const Circle &circle, const Vector &v, const Segment3d &seg)
        {
            const Vector &b = seg.getBegin();
            const Vector &e = seg.getEnd();
            // the delta is built as a float Vector, its y replaced by zero in the line's direction
            const Vector n(f(d(e.x) - b.x), 0.0f, f(d(e.z) - b.z));
            const Line3d line(b, n);
            const float c = f(Distance2d::ProjectAxis(line, circle.getCenter()));
            // the "p + t*d >= 0" half line is inlined; its zero test reads ComponentAlong's register value
            // the division (-c / v) and the sign test the stored float.  The "<= 1" half line is the.
            const double vAlongRegister = Collision2d::ComponentAlong(v, line.getNormal());
            const float vAlong = f(vAlongRegister);
            Range slabLow;
            if (vAlongRegister == 0.0)
                slabLow = (c > 0.0f) ? RangeConstants::inf() : RangeConstants::empty();
            else
            {
                const X87::Rounder q;
                const float t = f((-q.e(c)) / vAlong);
                slabLow = (vAlong > 0.0f) ? Range(t, kRealMax) : Range(-kRealMax, t);
            }
            const Range slabHigh = ::Intersect3d::HalfLineAtMost(c, vAlong, 1.0f);
            const Range slab = ::Intersect3d::IntersectRanges(slabLow, slabHigh);
            const Range tube = IntersectCircleLine(circle, v, line);
            // inner = tube & slab with the comparison directions of the original (an
            // unordered compare picks the tube's end)
            const float innerMax = (slab.getMax() < tube.getMax()) ? slab.getMax() : tube.getMax();
            const float innerMin = (tube.getMin() < slab.getMin()) ? slab.getMin() : tube.getMin();
            const Range inner(innerMin, innerMax);
            const Range beginRange = IntersectCirclePoint(circle, v, b);
            const Range endRange = IntersectCirclePoint(circle, v, e);
            return ::Intersect3d::EncloseRanges(::Intersect3d::EncloseRanges(beginRange, inner), endRange);
        }
    }

    // ---- the point of a segment at a given height ----------------------------------------------------------------------
    namespace
    {
        // The x87 sequence both "below the circle" tests inline (IntersectCircleSeg_Below, Overlap3d::TestSegCircle_Below
        // dy = b.y - a.y stays in a register and is the divisor of param = (height - a.y) / dy; the x difference stays
        // in a register, the z difference is stored as a float; dx * param and dy * param are stored as floats before a.x / a.y are added,
        // dz * param is added to a.z in registers.
        Vector pointAtHeight(const Vector &a, const Vector &b, float height)
        {
            const X87::Rounder q;
            const E dy = q.e(b.y) - a.y;
            const E param = (q.e(height) - a.y) / dy;
            const E dx = q.e(b.x) - a.x;
            const float dzf = f(q.e(b.z) - a.z);
            const float px = f(dx * param);
            const float py = f(dy * param);
            return Vector(f(q.e(px) + a.x), f(q.e(py) + a.y), f(q.e(dzf) * param + a.z));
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
            if (b.y < a.y)   // swapped only for an ordered a.y > b.y
            {
                const Vector tmp = a;
                a = b;
                b = tmp;
            }
            const float cy = circle.getCenter().y;
            // empty only for an ordered cy > b.y; the clip is skipped for an ordered cy < a.y or a.y == b.y, where the
            // call gets the caller's segment (not the swapped one)
            if (cy > b.y)
                return RangeConstants::empty();
            if (cy < a.y || a.y == b.y)
                return Intersect2d::IntersectCircleSeg(circle, flatV, seg);
            return Intersect2d::IntersectCircleSeg(circle, flatV, Segment3d(pointAtHeight(a, b, cy), b));
        }
    }

    // ---- Overlap2d / Containment2d ------------------------------------------------------------------------------------
    namespace Overlap2d
    {
        // which side of the directed edge a -> b the point is on (Containment1d::TestFloatAbove of the 2d cross product).
        // -((p.z - a.z) * (b.x - a.x)) + (b.z - a.z) * (p.x - a.x) in registers, stored as a float: near the edge the
        // sign is decided by the rounding of every step (TestPointTri answers differently at 24 and at 53 bits)
        int TestPointSeg(const Vector &p, const Vector &a, const Vector &b)
        {
            const X87::Rounder q;
            const E cross = -((q.e(p.z) - a.z) * (q.e(b.x) - a.x)) + (q.e(b.z) - a.z) * (q.e(p.x) - a.x);
            return Containment1d::TestFloatAbove(f(cross), 0.0f);
        }

        // its third test is the tail: no arithmetic of its own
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

        // squared distance from the circle's centre to the segment (X-Z plane) <= radius^2.  Radius * radius
        // is stored as a float and the register value of the squared distance is compared with it (below or equal)
        bool TestSegCircle(const Segment3d &seg, const Circle &circle)
        {
            const X87::Rounder q;
            const float r2 = f(q.e(circle.getRadius()) * circle.getRadius());
            const double dist2 = Distance2d::Distance2PointSeg(circle.getCenter(), seg);
            return dist2 <= d(r2);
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
            // the clip of IntersectCircleSeg_Below (the parameter stays in a register and the x / y products are
            // stored as floats)
            return Overlap2d::TestSegCircle(Segment3d(pointAtHeight(a, b, cy), b), circle);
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

        // push the point at least desiredDist inside each edge plane of the triangle.  The edge is stored
        // as floats; each term of normal x edge is two products and their difference in registers, stored as a float, then normalised;
        // the plane {corner, that normal normalised once more} gives DistancePointPlane's register value, compared with desiredDist
        // (only an ordered dist < desiredDist pushes); push = desiredDist - dist stays in a register, the y and z offsets are
        // stored as floats, the x offset is added to out.x in registers -- with the once-normalised normal, not the plane's
        Vector MoveIntoTriangle(const Vector &point, const Triangle3d &tri, float desiredDist)
        {
            const X87::Rounder q;
            Vector out = point;
            for (int i = 0; i < 3; ++i)
            {
                const Vector &corner = tri.getCorner(i);
                const Vector &next = tri.getCorner(i + 1);
                const Vector edge(f(q.e(next.x) - corner.x), f(q.e(next.y) - corner.y), f(q.e(next.z) - corner.z));
                const Vector normal = tri.getNormal();
                Vector planeNormal(f(q.e(normal.y) * edge.z - q.e(normal.z) * edge.y), f(q.e(normal.z) * edge.x - q.e(edge.z) * normal.x),
                                   f(q.e(normal.x) * edge.y - q.e(normal.y) * edge.x));
                planeNormal.normalize();
                Plane3d plane;
                plane.point = corner;
                plane.normal = planeNormal;
                plane.normal.normalize();
                const double dist = Distance3d::DistancePointPlane(out, plane);
                if (dist < d(desiredDist))
                {
                    const E push = q.e(desiredDist) - dist;
                    const E px = q.e(planeNormal.x) * push;
                    const float ny = f(q.e(planeNormal.y) * push);
                    const float nz = f(q.e(planeNormal.z) * push);
                    out.x = f(px + out.x);
                    out.y = f(q.e(out.y) + ny);
                    out.z = f(q.e(out.z) + nz);
                }
            }
            return out;
        }
    }
}
