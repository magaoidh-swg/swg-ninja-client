// TriangleTests.cpp -- see TriangleTests.h.
// x87 note: the original is x87 code that the retail client runs at precision control 24 bits (CollisionWorld::update sets it through
// FloatingPointUnit::setPrecision).  TestPointPlaneInside, intersectTriangleBox
// (used by CollisionBuckets::build), IntersectLinePlane and TestSkewOriented (the line / ray / segment against
// plane / triangle tests have no arithmetic of their own and reach them) replay their x87 chains
// with X87::Ext, rounded to the precision control of the calling thread (identity at 53 bits), and round to float exactly where the original
// stores a float (see the per-function comments).  The segment helpers (one fsub per stored float) are exact in double
// at either precision.
#include "TriangleTests.h"

#include "Plane.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value

    // "a < b" lexicographically on (x, y, z) with the original's comparison structure: components that compare exactly equal
    // defer to the next one, anything else (including NaN) decides on the strict ordered "less" test (flags C0 && !C2).
    inline bool lexLess(const Vector &a, const Vector &b)
    {
        if (a.x == b.x)
        {
            if (a.y == b.y)
                return a.z != b.z && a.z < b.z;
            return a.y < b.y;
        }
        return a.x < b.x;
    }

    inline Line3d segmentLine(const Segment3d &seg)    // {begin, end - begin}
    {
        const Vector &b = seg.getBegin(), &e = seg.getEnd();
        return Line3d(b, Vector(f(static_cast<double>(e.x) - b.x), f(static_cast<double>(e.y) - b.y), f(static_cast<double>(e.z) - b.z)));
    }

    inline Line3d segmentLineReversed(const Segment3d &seg)    // {end, begin - end}
    {
        const Vector &b = seg.getBegin(), &e = seg.getEnd();
        return Line3d(e, Vector(f(static_cast<double>(b.x) - e.x), f(static_cast<double>(b.y) - e.y), f(static_cast<double>(b.z) - e.z)));
    }

    inline Segment3d triEdge(const Triangle3d &tri, int which)
    {
        return Segment3d(tri.getCorner(which), tri.getCorner(which + 1));
    }

    // table, indexed by the sum of the three edge twists (-1 counted as 4)
    const HitResult kReturnTable[13] = {HR_Miss,    HR_HitFront, HR_HitFront, HR_HitFront, HR_HitBack, HR_Miss, HR_Miss,
                                        HR_Miss,    HR_HitBack,  HR_Miss,     HR_Miss,     HR_Miss,    HR_HitBack};
}


namespace
{
    // x87 faithful Vector helpers of the sharedMath routines intersectTriangleBox calls
    inline Vector sub3(const Vector &a, const Vector &b) { return Vector(f(static_cast<double>(a.x) - b.x), f(static_cast<double>(a.y) - b.y), f(static_cast<double>(a.z) - b.z)); }

    // every component is formed and subtracted in extended precision, then stored as a float
    inline Vector cross3(const Vector &a, const Vector &b)
    {
        return Vector(f(static_cast<double>(a.y) * b.z - static_cast<double>(a.z) * b.y), f(static_cast<double>(a.z) * b.x - static_cast<double>(b.z) * a.x),
                      f(static_cast<double>(a.x) * b.y - static_cast<double>(a.y) * b.x));
    }

    // z, y, x order, result left in the register
    inline double dot3(const Vector &a, const Vector &b) { return (static_cast<double>(a.z) * b.z + static_cast<double>(a.y) * b.y) + static_cast<double>(a.x) * b.x; }

}

Plane3d Overlap3d::TriangleToPlane(const Triangle3d &tri)
{
    Plane3d plane;
    plane.point = tri.getCorner(0);
    plane.normal = tri.getNormal();
    plane.normal.normalize();
    return plane;
}

// (dz*nz + dy*ny) + dx*nx < 0 (rounded to the x87 precision control, X87::Ext)
bool Overlap3d::TestPointPlaneInside(const Vector &point, const Plane3d &plane)
{
    const X87::Rounder q;
    const X87::Ext dx = q.e(point.x) - plane.point.x;
    const X87::Ext dy = q.e(point.y) - plane.point.y;
    const X87::Ext dz = q.e(point.z) - plane.point.z;
    const X87::Ext d = (dz * plane.normal.z + dy * plane.normal.y) + dx * plane.normal.x;
    return d < 0.0;
}

HitResult Overlap3d::TestSegPlane(const Segment3d &seg, const Plane3d &plane)
{
    const bool a = TestPointPlaneInside(seg.getBegin(), plane);
    const bool b = TestPointPlaneInside(seg.getEnd(), plane);
    if (a == b)
        return HR_Miss;
    return a ? HR_HitBack : HR_HitFront;
}

// sign of the (ordered) twist of two lines.  The directions are normalised with float stores (length is the float
// square root of the float sum), the cross product components are stored as floats except the last one, which stays in a register.
// Every register step is rounded to the precision control (X87::Ext), in the order
//   a|^2 = (az*az + ay*ay) + ax*ax stored as a float, its fsqrt stored, 1.0f / |a| in a register, a's direction components
//   multiplied by it and stored;
//   b the same, but b's normalised components stay in registers;
//   cx = ay*bz - by*az and cy = az*bx - bz*ax are stored as floats, cz = by*ax - ay*bx stays in a register;
//   (cz*dz + dy*cy) + dx*cx with d = b.point - a.point, compared with +-5e-5 (a NaN gives 0).
int Overlap3d::TestSkewOriented(const Line3d &a, const Line3d &b)
{
    typedef X87::Ext E;
    const X87::Rounder q;

    // direction of a (stored)
    float ax = a.getNormal().x, ay = a.getNormal().y, az = a.getNormal().z;
    const float sa = f(q.sqrt(q.e(f((q.e(az) * az + q.e(ay) * ay) + q.e(ax) * ax))));
    const E invA = q.e(1.0) / sa;
    ax = f(q.e(ax) * invA);
    ay = f(q.e(ay) * invA);
    az = f(q.e(az) * invA);

    // direction of b (register values)
    const float bx0 = b.getNormal().x, by0 = b.getNormal().y, bz0 = b.getNormal().z;
    const float sb = f(q.sqrt(q.e(f((q.e(bz0) * bz0 + q.e(by0) * by0) + q.e(bx0) * bx0))));
    const E invB = q.e(1.0) / sb;
    const E bxn = q.e(bx0) * invB, byn = q.e(by0) * invB, bzn = q.e(bz0) * invB;

    const float cx = f(q.e(ay) * bzn - byn * az);
    const float cy = f(q.e(az) * bxn - bzn * ax);
    const E cz = byn * ax - q.e(ay) * bxn;

    const E dx = q.e(b.getPoint().x) - a.getPoint().x;
    const E dy = q.e(b.getPoint().y) - a.getPoint().y;
    const E dz = q.e(b.getPoint().z) - a.getPoint().z;
    const E v = (cz * dz + dy * cy) + dx * cx;
    if (v.v > 4.999999873689376e-05)
        return 1;
    if (v.v < -4.999999873689376e-05)
        return -1;
    return 0;
}

// canonical ordering of the two lines (by point, lexicographically), directions flipped into the positive half
// space, twist sign negated for each flip.
int Overlap3d::TestLineLineTwist(const Line3d &a, const Line3d &b)
{
    Line3d l1 = a, l2 = b;
    bool negate = false;
    if (lexLess(l2.m_point, l1.m_point))
        std::swap(l1, l2);
    const Vector zero(0.0f, 0.0f, 0.0f);
    if (lexLess(l1.m_normal, zero))
    {
        negate = true;
        l1.m_normal = Vector(-l1.m_normal.x, -l1.m_normal.y, -l1.m_normal.z);
    }
    if (lexLess(l2.m_normal, zero))
    {
        negate = !negate;
        l2.m_normal = Vector(-l2.m_normal.x, -l2.m_normal.y, -l2.m_normal.z);
    }
    const int result = TestSkewOriented(l1, l2);
    return negate ? -result : result;
}

// the segment is used in its canonical direction (begin <= end lexicographically), the result is negated when the
// segment had to be reversed
int Overlap3d::TestLineSegTwist(const Line3d &line, const Segment3d &seg)
{
    if (lexLess(seg.getEnd(), seg.getBegin()))
        return -TestLineLineTwist(line, segmentLineReversed(seg));
    return TestLineLineTwist(line, segmentLine(seg));
}

HitResult Overlap3d::TestLineTri(const Line3d &line, const Triangle3d &tri)
{
    int a = TestLineSegTwist(line, triEdge(tri, 0));
    int b = TestLineSegTwist(line, triEdge(tri, 1));
    int c = TestLineSegTwist(line, triEdge(tri, 2));
    if (a == -1) a = 4;
    if (b == -1) b = 4;
    if (c == -1) c = 4;
    return kReturnTable[a + b + c];
}

HitResult Overlap3d::TestRayTri(const Ray3d &ray, const Triangle3d &tri)
{
    const HitResult hit = TestLineTri(Line3d(ray.getPoint(), ray.getNormal()), tri);
    if (hit == HR_Miss)
        return HR_Miss;
    const bool inside = TestPointPlaneInside(ray.getPoint(), TriangleToPlane(tri));
    if (hit == HR_HitFront && !inside)
        return HR_HitFront;
    if (hit == HR_HitBack && inside)
        return HR_HitBack;
    return HR_Miss;
}

HitResult Overlap3d::TestSegTri(const Segment3d &seg, const Triangle3d &tri)
{
    if (TestSegPlane(seg, TriangleToPlane(tri)) == HR_Miss)
        return HR_Miss;
    return TestLineTri(segmentLine(seg), tri);
}

bool Overlap3d::TestLineTriSided(const Line3d &line, const Triangle3d &tri) { return TestLineTri(line, tri) == HR_HitFront; }
bool Overlap3d::TestLineTriUnsided(const Line3d &line, const Triangle3d &tri) { return TestLineTri(line, tri) != HR_Miss; }
bool Overlap3d::TestRayTriSided(const Ray3d &ray, const Triangle3d &tri) { return TestRayTri(ray, tri) == HR_HitFront; }
bool Overlap3d::TestRayTriUnsided(const Ray3d &ray, const Triangle3d &tri) { return TestRayTri(ray, tri) != HR_Miss; }
bool Overlap3d::TestSegTriSided(const Segment3d &seg, const Triangle3d &tri) { return TestSegTri(seg, tri) == HR_HitFront; }
bool Overlap3d::TestSegTriUnsided(const Segment3d &seg, const Triangle3d &tri) { return TestSegTri(seg, tri) != HR_Miss; }

bool Overlap3d::TestSegPlaneUnsided(const Segment3d &seg, const Plane3d &plane)
{
    return TestSegPlane(seg, plane) != HR_Miss;
}

// t = ((pz-oz)nz + (py-oy)ny + (px-ox)nx) / (dz*nz + dy*ny + dx*nx); the point is o + t*d with float stores (the z
// product is stored first, then added).  The x87 sequence, every fsub / fmul / faddp / fdivp rounded to the
// precision control (X87::Ext: 24 bits in the retail client's collision update, identity at 53):
//   n.d = (n.z*d.z + n.y*d.y) + n.x*d.x stays in a register and is compared with the float 0.0 (only an exact 0 -- not a NaN --
//   returns false);
//   the numerator ((p.z-o.z)*n.z + (p.y-o.y)*n.y) + (p.x-o.x)*n.x and the denominator (d.z*n.z + d.y*n.y) + d.x*n.x are formed again in
//   registers and divided (fdivp); t stays in a register;
//   t*d.x, t*d.y, t*d.z are three register products: the z product is stored as a float first, x and y get o.x / o.y added in the register
//   and are stored, z is the stored product plus o.z; the parameter is t stored as a float.
bool Intersect3d::IntersectLinePlane(const Line3d &line, const Plane3d &plane, Vector &outPoint, float &outParam)
{
    typedef X87::Ext E;
    const X87::Rounder q;
    const Vector &o = line.getPoint();
    const Vector &d = line.getNormal();
    const Vector &p = plane.point;
    const Vector &n = plane.normal;
    const E denominator = (q.e(n.z) * d.z + q.e(n.y) * d.y) + q.e(n.x) * d.x;
    if (denominator.v == 0.0)
        return false;
    const E numerator = ((q.e(p.z) - o.z) * n.z + (q.e(p.y) - o.y) * n.y) + (q.e(p.x) - o.x) * n.x;
    const E denominator2 = (q.e(d.z) * n.z + q.e(d.y) * n.y) + q.e(d.x) * n.x;
    const E t = numerator / denominator2;
    const float tz = f(t * d.z);
    outPoint.x = f(t * d.x + o.x);
    outPoint.y = f(t * d.y + o.y);
    outPoint.z = f(q.e(tz) + o.z);
    outParam = f(t);
    return true;
}

bool Intersect3d::IntersectSegPlane(const Segment3d &seg, const Plane3d &plane, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestSegPlaneUnsided(seg, plane))
        return false;
    return IntersectLinePlane(segmentLine(seg), plane, outPoint, outParam);
}

bool Intersect3d::IntersectLineTriSided(const Line3d &line, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestLineTriSided(line, tri))
        return false;
    return IntersectLinePlane(line, Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

bool Intersect3d::IntersectLineTriUnsided(const Line3d &line, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestLineTriUnsided(line, tri))
        return false;
    return IntersectLinePlane(line, Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

bool Intersect3d::IntersectRayTriSided(const Ray3d &ray, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestRayTriSided(ray, tri))
        return false;
    return IntersectLinePlane(Line3d(ray.getPoint(), ray.getNormal()), Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

bool Intersect3d::IntersectRayTriUnsided(const Ray3d &ray, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestRayTriUnsided(ray, tri))
        return false;
    return IntersectLinePlane(Line3d(ray.getPoint(), ray.getNormal()), Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

bool Intersect3d::IntersectSegTriSided(const Segment3d &seg, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestSegTriSided(seg, tri))
        return false;
    return IntersectSegPlane(seg, Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

bool Intersect3d::IntersectSegTriUnsided(const Segment3d &seg, const Triangle3d &tri, Vector &outPoint, float &outParam)
{
    if (!Overlap3d::TestSegTriUnsided(seg, tri))
        return false;
    return IntersectSegPlane(seg, Overlap3d::TriangleToPlane(tri), outPoint, outParam);
}

// Vector::inPolygon(v0, v1, v2): the point is on the inner side of all three edges.  Forwards to sharedMath's Vector::inPolygon, which is
// x87 faithful.
bool Intersect3d::pointInTriangle(const Vector &p, const Vector &v0, const Vector &v1, const Vector &v2)
{
    return p.inPolygon(v0, v1, v2);
}

// see the header.  The arithmetic follows the original: the triangle normal is (p1 - p3) x (p2 - p1) with the p1 - p3
// x/y differences stored as floats and everything else in x87 registers; the plane offset, the box centre and the half extents are float stores;
// Vector::dot sums z, y, x in that order, Vector::magnitudeSquared z, x, y.  Every register step is rounded to the
// precision control (X87::Ext: 24 bits in the retail client, where CollisionBuckets::build sorts the mesh triangles into its buckets
// with this test -- at 24 bits a triangle nearly tangent to a bucket lands in other buckets than at 53).
bool Intersect3d::intersectTriangleBox(const AxialBox &box, const Vector &p1, const Vector &p2, const Vector &p3)
{
    if (box.contains(p1) || box.contains(p2) || box.contains(p3))
        return true;

    typedef X87::Ext E;
    const X87::Rounder q;
    const E dx = q.e(p2.x) - p1.x, dy = q.e(p2.y) - p1.y, dz = q.e(p2.z) - p1.z;
    const float ex = f(q.e(p1.x) - p3.x), ey = f(q.e(p1.y) - p3.y);
    const E ez = q.e(p1.z) - p3.z;
    Vector n(f(q.e(ey) * dz - ez * dy), f(ez * dx - dz * ex), f(dy * ex - q.e(ey) * dx));
    if (!n.normalize())
        return false;

    const float planeD = f(-((q.e(n.z) * p1.z + q.e(n.y) * p1.y) + q.e(n.x) * p1.x));
    const Plane trianglePlane(n, planeD);

    const Vector &mn = box.getMin(), &mx = box.getMax();
    // centre = (min + max) / 2, half extent = (max - min) / 2: one rounded operation per stored float
    const Vector center(f(0.5 * f(static_cast<double>(mn.x) + mx.x)), f(0.5 * f(static_cast<double>(mn.y) + mx.y)), f(0.5 * f(static_cast<double>(mn.z) + mx.z)));
    const Vector half(f(0.5 * f(static_cast<double>(mx.x) - mn.x)), f(0.5 * f(static_cast<double>(mx.y) - mn.y)), f(0.5 * f(static_cast<double>(mx.z) - mn.z)));
    const float dist = f(((q.e(n.z) * center.z + q.e(n.y) * center.y) + q.e(n.x) * center.x) + planeD);
    const E radiusSquared = (q.e(half.z) * half.z + q.e(half.x) * half.x) + q.e(half.y) * half.y;
    const float distSquared = f(q.e(dist) * dist);
    if (!(radiusSquared >= static_cast<double>(distSquared)))
        return false;

    // the 12 box edges against the triangle (edge table)
    static const int kEdges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7}, {7, 6}, {6, 4}, {0, 4}, {1, 5}, {3, 7}, {2, 6}};
    for (int i = 0; i < 12; ++i)
    {
        const Vector c0 = box.getCorner(kEdges[i][0]), c1 = box.getCorner(kEdges[i][1]);
        Vector intersection(0.0f, 0.0f, 0.0f);
        if (trianglePlane.findIntersection(c0, c1, intersection) && Intersect3d::pointInTriangle(intersection, p1, p2, p3))
            return true;
    }

    // the triangle edges against the six box faces (normals cs_boxPlaneNormals, offsets as in the asm; the normals are unit
    // axes, so every product and sum is exact and the offsets need no rounding model)
    static const float kN[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    auto dot = [](const float *a, const Vector &v) { return (static_cast<double>(a[2]) * v.z + static_cast<double>(a[1]) * v.y) + static_cast<double>(a[0]) * v.x; };
    float faceD[6];
    faceD[0] = f(-dot(kN[0], mx));
    faceD[1] = f(-dot(kN[1], mn));
    faceD[2] = f(-((static_cast<double>(kN[2][1]) * mx.y + static_cast<double>(kN[2][2]) * mx.z) + static_cast<double>(kN[2][0]) * mx.x));
    faceD[3] = f(-((static_cast<double>(kN[3][1]) * mn.y + static_cast<double>(kN[3][0]) * mn.x) + static_cast<double>(kN[3][2]) * mn.z));
    faceD[4] = f(-((static_cast<double>(kN[4][1]) * mx.y + static_cast<double>(kN[4][2]) * mx.z) + static_cast<double>(kN[4][0]) * mx.x));
    faceD[5] = f(-((static_cast<double>(kN[5][1]) * mn.y + static_cast<double>(kN[5][0]) * mn.x) + static_cast<double>(kN[5][2]) * mn.z));
    for (int i = 0; i < 6; ++i)
    {
        const Plane facePlane(Vector(kN[i][0], kN[i][1], kN[i][2]), faceD[i]);
        Vector intersection(0.0f, 0.0f, 0.0f);
        if (facePlane.findIntersection(p1, p2, intersection) && box.contains(intersection))
            return true;
        if (facePlane.findIntersection(p2, p3, intersection) && box.contains(intersection))
            return true;
        if (facePlane.findIntersection(p3, p1, intersection) && box.contains(intersection))
            return true;
    }
    return false;
}
