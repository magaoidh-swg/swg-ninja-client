// Intersect3d.cpp -- see Intersect3d.h.  Each routine follows the original's evaluation order, the points where a float is stored,
// and the exact (NaN-sensitive) comparison directions.
//
// Precision: every x87 register expression is replayed with X87::Ext, which rounds each + - * / sqrt to the precision control
// of the calling thread: 24 bits in the retail client (FloatingPointUnit::install), 53 bits in the unit tests that install nothing.  At 53
// bits Ext is plain double arithmetic (the earlier model); at 24 bits it is the single rounding the x87 performs.  Stores to a float
// (fstp dword) are the explicit f(...) calls.
#include "Intersect3d.h"

#include "Fatal.h"
#include "ShapeUtils.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    typedef X87::Ext E;

    const float kRealMax = SharedMath::REAL_MAX;

    // cs_boxPlaneNormals
    const float kBoxNormals[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

    inline float f(const E &v) { return v.toFloat(); }

    // the common tail of IntersectRay* (limit = REAL_MAX) and IntersectSeg* (limit = 1.0)
    //   max = (limit < r.max) ? limit : r.max ; min = (r.min < 0) ? 0 : r.min
    inline Range clampTo(const Range &r, float limit)
    {
        const float mx = (limit < r.getMax()) ? limit : r.getMax();
        const float mn = (r.getMin() < 0.0f) ? 0.0f : r.getMin();
        return Range(mn, mx);
    }

    // Segment3d::getLine: {begin, end - begin} (each difference a single subtraction stored to a float)
    inline Line3d segmentLine(const Segment3d &seg)
    {
        const X87::Rounder q;
        return Line3d(seg.getBegin(), Vector(f(q.e(seg.getEnd().x) - seg.getBegin().x), f(q.e(seg.getEnd().y) - seg.getBegin().y),
                                             f(q.e(seg.getEnd().z) - seg.getBegin().z)));
    }
}

// Distance3d::DistancePointPoint(point, velocity, center) -> Quadratic: the coefficients (a, b, c) of |p + t*n - center|^2
// (the three differences stay on the x87 stack; a = (n.y n.y + n.z n.z) + n.x n.x, b = ((dz n.z + dy n.y) + dx n.x) * -2,
// c = (dy dy + dx dx) + dz dz, each stored to a float)
void Intersect3d::QuadraticPointPoint(float out[3], const Vector &point, const Vector &n, const Vector &center)
{
    const X87::Rounder q;
    const E dx = q.e(center.x) - point.x;
    const E dy = q.e(center.y) - point.y;
    const E dz = q.e(center.z) - point.z;
    const E b = ((dz * n.z + dy * n.y) + dx * n.x) * -2.0;
    const E a = (q.e(n.y) * n.y + q.e(n.z) * n.z) + q.e(n.x) * n.x;
    const E c = (dy * dy + dx * dx) + dz * dz;
    out[0] = f(a);
    out[1] = f(b);
    out[2] = f(c);
}

// the same in the xz plane (asm: dx is stored as a float, dz stays a register value
// a = n.z n.z + n.x n.x, b = (n.z dz + dx n.x) * -2, c = dz dz + dx dx)
void Intersect3d::QuadraticPointPointXZ(float out[3], const Vector &point, const Vector &n, const Vector &center)
{
    const X87::Rounder q;
    const float dx = f(q.e(center.x) - point.x);
    const E dz = q.e(center.z) - point.z;
    out[0] = f(q.e(n.z) * n.z + q.e(n.x) * n.x);
    out[1] = f((q.e(n.z) * dz + q.e(dx) * n.x) * -2.0);
    out[2] = f(dz * dz + q.e(dx) * dx);
}

// solves a*t^2 + b*t + c = rhs.  Returns false when there is no solution.
bool Intersect3d::SolveQuadratic(const float coefficients[3], float rhs, float *t0, float *t1)
{
    const X87::Rounder q;
    const float a = coefficients[0], b = coefficients[1], c = coefficients[2];
    if (a == 0.0f)
    {
        if (b == 0.0f)
        {
            if (c != rhs)
                return false;
            *t0 = -kRealMax;
            *t1 = kRealMax;
            return true;
        }
        *t0 = f((q.e(rhs) - c) / b);
        *t1 = f((q.e(rhs) - c) / b);
        return true;
    }
    // disc = b*b - ((c - rhs) * a) * 4.0  (everything in x87 registers); a NaN discriminant goes on (asm test ah,5 / jp)
    const E disc = q.e(b) * b - ((q.e(c) - rhs) * a) * 4.0;
    if (disc < 0.0)
        return false;
    const E s = q.sqrt(disc);
    const E inv = 1.0 / (q.e(a) + a);
    const float x1 = f((s - b) * inv);
    const E x2 = (-q.e(b) - s) * inv;    // not rounded before the comparison
    if (x1 < x2.v)
    {
        *t0 = x1;
        *t1 = f(x2);
    }
    else
    {
        *t0 = f(x2);
        *t1 = x1;
    }
    return true;
}

Range Intersect3d::IntersectRanges(const Range &a, const Range &b)
{
    const float mx = (b.getMax() < a.getMax()) ? b.getMax() : a.getMax();
    const float mn = (a.getMin() < b.getMin()) ? b.getMin() : a.getMin();
    return Range(mn, mx);
}

// The smallest range containing both; an empty operand (max < min) is ignored.  The compares follow the original's
// fcomp / test ah,5 / jp: a range with a NaN end counts as not empty, the maximum is (a.max < b.max) ? b.max : a.max.
// The body is sharedMath's RangeUtils::enclose (sharedCollision links sharedMath), which answers
// (REAL_MAX, -REAL_MAX) for two empty operands.
Range Intersect3d::EncloseRanges(const Range &a, const Range &b)
{
    return RangeUtils::enclose(a, b);
}

// parameters t with p + t*d >= bound
Range Intersect3d::HalfLineAtLeast(float p, float d, float bound)
{
    if (d != 0.0f)
    {
        const X87::Rounder q;
        const float t = f((q.e(bound) - p) / d);
        if (d > 0.0f)
            return Range(t, kRealMax);
        return Range(-kRealMax, t);
    }
    if (!(bound < p))
        return RangeConstants::empty();
    return RangeConstants::inf();
}

// parameters t with p + t*d <= bound
Range Intersect3d::HalfLineAtMost(float p, float d, float bound)
{
    if (d != 0.0f)
    {
        const X87::Rounder q;
        const float t = f((q.e(bound) - p) / d);
        if (d < 0.0f)
            return Range(t, kRealMax);
        return Range(-kRealMax, t);
    }
    if (p < bound)
        return RangeConstants::inf();
    return RangeConstants::empty();
}

Range Intersect3d::IntersectPointCircle(const Vector &point, const Vector &normal, const Sphere &circle)
{
    const X87::Rounder q;
    float c[3];
    QuadraticPointPointXZ(c, point, normal, circle.getCenter());
    const float r2 = f(q.e(circle.getRadius()) * circle.getRadius());
    float t0, t1;
    if (SolveQuadratic(c, r2, &t0, &t1))
        return Range(t0, t1);
    // asm: (n.y n.y + n.z n.z) + n.x n.x against zero, then c[2] < r2
    const E lengthSquared = (q.e(normal.y) * normal.y + q.e(normal.z) * normal.z) + q.e(normal.x) * normal.x;
    if (lengthSquared.v == 0.0 && c[2] < r2)
        return RangeConstants::inf();
    return RangeConstants::empty();
}

// Intersect2d::IntersectCirclePoint: the point moving by -V against the circle
Range Intersect3d::IntersectCirclePoint(const Sphere &circle, const Vector &velocity, const Vector &point)
{
    return IntersectPointCircle(point, Vector(-velocity.x, -velocity.y, -velocity.z), circle);
}

Range Intersect3d::IntersectLineSphere(const Line3d &line, const Sphere &sphere)
{
    const X87::Rounder q;
    float c[3];
    QuadraticPointPoint(c, line.getPoint(), line.getNormal(), sphere.getCenter());
    const float r2 = f(q.e(sphere.getRadius()) * sphere.getRadius());
    float t0, t1;
    if (SolveQuadratic(c, r2, &t0, &t1))
        return Range(t0, t1);
    return RangeConstants::empty();
}

Range Intersect3d::IntersectRaySphere(const Ray3d &ray, const Sphere &sphere)
{
    return clampTo(IntersectLineSphere(Line3d(ray.getPoint(), ray.getNormal()), sphere), kRealMax);
}

Range Intersect3d::IntersectSegSphere(const Segment3d &seg, const Sphere &sphere)
{
    return clampTo(IntersectLineSphere(segmentLine(seg), sphere), 1.0f);
}

Range Intersect3d::IntersectLineABox(const Line3d &line, const AxialBox &box)
{
    const float p[3] = {line.getPoint().x, line.getPoint().y, line.getPoint().z};
    const float d[3] = {line.getNormal().x, line.getNormal().y, line.getNormal().z};
    const float lo[3] = {box.getMin().x, box.getMin().y, box.getMin().z};
    const float hi[3] = {box.getMax().x, box.getMax().y, box.getMax().z};
    Range axis[3];
    for (int i = 0; i < 3; ++i)
    {
        // the "p + t*d >= lo" half line is inlined in the original: identical to HalfLineAtLeast
        axis[i] = IntersectRanges(HalfLineAtLeast(p[i], d[i], lo[i]), HalfLineAtMost(p[i], d[i], hi[i]));
    }
    return IntersectRanges(IntersectRanges(axis[0], axis[1]), axis[2]);
}

Range Intersect3d::IntersectRayABox(const Ray3d &ray, const AxialBox &box)
{
    return clampTo(IntersectLineABox(Line3d(ray.getPoint(), ray.getNormal()), box), kRealMax);
}

Range Intersect3d::IntersectSegABox(const Segment3d &seg, const AxialBox &box)
{
    return clampTo(IntersectLineABox(segmentLine(seg), box), 1.0f);
}

Range Intersect3d::IntersectLineCylinder(const Line3d &line, const Cylinder &cylinder)
{
    const X87::Rounder q;
    const float lowY = cylinder.getBase().y;
    const float highY = f(q.e(cylinder.getHeight()) + cylinder.getBase().y);
    const Range slab = IntersectRanges(HalfLineAtLeast(line.getPoint().y, line.getNormal().y, lowY),
                                       HalfLineAtMost(line.getPoint().y, line.getNormal().y, highY));
    const Range tube = IntersectPointCircle(line.getPoint(), line.getNormal(), Sphere(cylinder.getBase(), cylinder.getRadius()));
    return IntersectRanges(slab, tube);
}

Range Intersect3d::IntersectRayCylinder(const Ray3d &ray, const Cylinder &cylinder)
{
    return clampTo(IntersectLineCylinder(Line3d(ray.getPoint(), ray.getNormal()), cylinder), kRealMax);
}

Range Intersect3d::IntersectSegCylinder(const Segment3d &seg, const Cylinder &cylinder)
{
    return clampTo(IntersectLineCylinder(segmentLine(seg), cylinder), 1.0f);
}

bool Intersect3d::intersectRaySphereWithData(const Ray3d &ray, const Sphere &sphere, ResultData *data)
{
    const X87::Rounder q;
    const Vector &o = ray.getPoint();
    const Vector &c = sphere.getCenter();
    const E lx = q.e(c.x) - o.x;
    const E ly = q.e(c.y) - o.y;
    const E lz = q.e(c.z) - o.z;
    const float lSquared = f((lz * lz + ly * ly) + lx * lx);
    const float rSquared = f(q.e(sphere.getRadius()) * sphere.getRadius());
    if (lSquared <= rSquared)
    {
        if (data)
        {
            if (data->m_getSurfaceNormal)
            {
                Vector normal(f(q.e(o.x) - c.x), f(q.e(o.y) - c.y), f(q.e(o.z) - c.z));
                if (!normal.normalize())
                    normal = Vector(-ray.getNormal().x, -ray.getNormal().y, -ray.getNormal().z);
                data->m_surfaceNormal = normal;
            }
            data->m_length = 0.0f;
        }
        return true;
    }
    const Vector &dir = ray.getNormal();
    // asm: (lz d.z + ly d.y) + lx d.x, stored (fst) and the register compared with zero
    const E dReg = (lz * dir.z + ly * dir.y) + lx * dir.x;
    const float d = f(dReg);
    if (dReg < 0.0)
        return false;
    const E mSquared = q.e(lSquared) - q.e(d) * d;
    if (mSquared > rSquared)
        return false;
    const E root = q.sqrt(q.e(rSquared) - mSquared);
    const float length = (lSquared < rSquared) ? f(root + d) : f(q.e(d) - root);
    if (data)
    {
        if (data->m_getSurfaceNormal)
        {
            // asm: the z product is stored as a float before origin.z is added
            const float hx = f(q.e(length) * dir.x + o.x);
            const float hy = f(q.e(length) * dir.y + o.y);
            const float hz = f(q.e(f(q.e(length) * dir.z)) + o.z);
            Vector normal(f(q.e(hx) - c.x), f(q.e(hy) - c.y), f(q.e(hz) - c.z));
            normal.normalize();
            data->m_surfaceNormal = normal;
        }
        data->m_length = length;
    }
    return true;
}

// Woo's method; the face table is cs_boxPlaneNormals
bool Intersect3d::intersectRayABoxWithData(const Ray3d &ray, const AxialBox &box, ResultData *data)
{
    const X87::Rounder q;
    const float origin[3] = {ray.getPoint().x, ray.getPoint().y, ray.getPoint().z};
    const float dir[3] = {ray.getNormal().x, ray.getNormal().y, ray.getNormal().z};
    const float minB[3] = {box.getMin().x, box.getMin().y, box.getMin().z};
    const float maxB[3] = {box.getMax().x, box.getMax().y, box.getMax().z};
    bool middle[3] = {false, false, false};
    float candidate[3] = {0.0f, 0.0f, 0.0f};
    bool inside = true;
    for (int i = 0; i < 3; ++i)
    {
        if (origin[i] < minB[i])
        {
            candidate[i] = minB[i];
            inside = false;
        }
        else if (origin[i] > maxB[i])
        {
            candidate[i] = maxB[i];
            inside = false;
        }
        else
            middle[i] = true;
    }

    if (inside)
    {
        if (data)
        {
            if (data->m_getSurfaceNormal)
            {
                // planeD[i] = -(n . p) with p = max for the +normals and min for the -normals, in the operand order of
                const float *pt[6] = {maxB, minB, maxB, minB, maxB, minB};
                float planeD[6];
                for (int i = 0; i < 6; ++i)
                {
                    const float *n = kBoxNormals[i];
                    const float *p = pt[i];
                    E sum = q.e(0.0);
                    if (i < 4)
                        sum = (q.e(p[2]) * n[2] + q.e(p[1]) * n[1]) + q.e(n[0]) * p[0];
                    else if (i == 4)
                        sum = (q.e(n[1]) * p[1] + q.e(n[0]) * p[0]) + q.e(p[2]) * n[2];
                    else
                        sum = (q.e(n[2]) * p[2] + q.e(n[1]) * p[1]) + q.e(n[0]) * p[0];
                    planeD[i] = f(-sum);
                }
                E minLength = q.e(kRealMax);
                int whichPlane = 0;
                for (int i = 0; i < 6; ++i)
                {
                    const float *n = kBoxNormals[i];
                    const E dot = (q.e(n[1]) * dir[1] + q.e(n[2]) * dir[2]) + q.e(n[0]) * dir[0];
                    if (dot > 0.0)
                    {
                        const E ax = q.e(n[0]) * -1.0, ay = q.e(n[1]) * -1.0, az = q.e(n[2]) * -1.0;
                        const E num = ((az * origin[2] + ax * origin[0]) + ay * origin[1]) - planeD[i];
                        const float length = f(num / dot);
                        if (length > 0.0f && length < minLength.v)
                        {
                            whichPlane = i;
                            minLength = q.e(length);
                        }
                    }
                }
                data->m_surfaceNormal = Vector(-kBoxNormals[whichPlane][0], -kBoxNormals[whichPlane][1], -kBoxNormals[whichPlane][2]);
            }
            data->m_length = 0.0f;
        }
        return true;
    }

    float maxT[3];
    for (int i = 0; i < 3; ++i)
    {
        if (!middle[i] && dir[i] != 0.0f)
            maxT[i] = f((q.e(candidate[i]) - origin[i]) / dir[i]);
        else
            maxT[i] = -1.0f;
    }
    int which = 0;
    for (int i = 1; i < 3; ++i)
        if (maxT[which] < maxT[i])
            which = i;
    if (maxT[which] < 0.0f)
        return false;

    for (int i = 0; i < 3; ++i)
    {
        if (which != i)
        {
            // the comparison is made on the unrounded register value (asm: dir * maxT + origin, fcom, then fst)
            const E hit = q.e(dir[i]) * maxT[which] + origin[i];
            if (hit < minB[i] || hit > maxB[i])
                return false;
        }
    }

    if (data)
    {
        if (data->m_getSurfaceNormal)
        {
            float n[3] = {0.0f, 0.0f, 0.0f};
            n[which] = 1.0f;
            const E dot = (q.e(n[2]) * dir[2] + q.e(n[1]) * dir[1]) + q.e(n[0]) * dir[0];
            if (!(dot < 0.0))
            {
                n[0] = -n[0];
                n[1] = -n[1];
                n[2] = -n[2];
            }
            data->m_surfaceNormal = Vector(n[0], n[1], n[2]);
        }
        data->m_length = maxT[which];
    }
    return true;
}

bool Intersect3d::intersectRayCylinderWithData(const Ray3d &ray, const Cylinder &cyl, ResultData *data)
{
    const X87::Rounder q;
    const float lowY = cyl.getBase().y;
    const float highY = f(q.e(cyl.getHeight()) + cyl.getBase().y);
    const Range slab = IntersectRanges(HalfLineAtLeast(ray.getPoint().y, ray.getNormal().y, lowY),
                                       HalfLineAtMost(ray.getPoint().y, ray.getNormal().y, highY));
    const Range tube = IntersectPointCircle(ray.getPoint(), ray.getNormal(), Sphere(cyl.getBase(), cyl.getRadius()));
    // max = (tube.max < slab.max) ? tube.max : slab.max ; min = (slab.min < tube.min) ? tube.min : slab.min
    const float finalMax = (tube.getMax() < slab.getMax()) ? tube.getMax() : slab.getMax();
    const float finalMin = (slab.getMin() < tube.getMin()) ? tube.getMin() : slab.getMin();
    // clamp the minimum into [0, REAL_MAX]
    float t;
    if (finalMin < 0.0f)
        t = 0.0f;
    else if (kRealMax < finalMin)
        t = kRealMax;
    else
        t = finalMin;
    if (finalMax < t)
        return false;
    if (data)
    {
        if (data->m_getSurfaceNormal)
        {
            const Vector &dir = ray.getNormal();
            const Vector &o = ray.getPoint();
            // hit = (dir * t) + origin  (both outputs are stored floats)
            const float sx = f(q.e(t) * dir.x), sy = f(q.e(t) * dir.y), sz = f(q.e(t) * dir.z);
            const float hx = f(q.e(sx) + o.x), hy = f(q.e(sy) + o.y), hz = f(q.e(sz) + o.z);
            const float bx = cyl.getBase().x, by = cyl.getBase().y, bz = cyl.getBase().z;
            // base cap plane: normal -unitY through the base (D is a stored float)
            const float nx = -Vector::unitY.x, ny = -Vector::unitY.y, nz = -Vector::unitY.z;
            const float baseD = f(-(((q.e(ny) * by) + q.e(nz) * bz) + q.e(nx) * bx));
            const float distBase = f((((q.e(hz) * nz) + (q.e(hy) * ny)) + q.e(hx) * nx) + baseD);
            // top cap plane: normal +unitY through (base.x, base.y + height, base.z); (height + base.y) stays a register value
            const E topSum = q.e(cyl.getHeight()) + by;
            const E topD = -(((topSum * Vector::unitY.y) + q.e(bz) * Vector::unitY.z) + q.e(bx) * Vector::unitY.x);
            const float distTop = f((((q.e(Vector::unitY.z) * hz) + (q.e(Vector::unitY.y) * hy)) + q.e(hx) * Vector::unitY.x) + topD);
            const float eps = 0.0001f;
            if ((q.e(distBase) - eps) <= 0.0 && !((q.e(distBase) + eps) < 0.0) && distBase == distBase)
                data->m_surfaceNormal = Vector(nx, ny, nz);
            else if ((q.e(distTop) - eps) <= 0.0 && !((q.e(distTop) + eps) < 0.0) && distTop == distTop)
                data->m_surfaceNormal = Vector(Vector::unitY.x, Vector::unitY.y, Vector::unitY.z);
            else
            {
                Vector normal(f(q.e(hx) - cyl.getBase().x), 0.0f, f(q.e(hz) - cyl.getBase().z));
                normal.normalize();
                data->m_surfaceNormal = normal;
            }
        }
        data->m_length = t;
    }
    return true;
}

// the line is moved into the shape's local frame first, then tested against the local sphere / cylinder / box
Range Intersect3d::IntersectLineShape(const Line3d &line, const MultiShape &shape)
{
    const Line3d local = ShapeUtils::transform_p2l(line, shape.getTransform_l2p(), 1.0f);
    switch (shape.getBaseType())
    {
    case MultiShape::MSBT_Sphere: return IntersectLineSphere(local, shape.getLocalSphere());
    case MultiShape::MSBT_Cylinder: return IntersectLineCylinder(local, shape.getLocalCylinder());
    case MultiShape::MSBT_Box: return IntersectLineABox(local, shape.getLocalAxialBox());
    default: return RangeConstants::empty();
    }
}

Range Intersect3d::IntersectRayShape(const Ray3d &ray, const MultiShape &shape)
{
    return clampTo(IntersectLineShape(Line3d(ray.getPoint(), ray.getNormal()), shape), kRealMax);
}

Range Intersect3d::IntersectSegShape(const Segment3d &seg, const MultiShape &shape)
{
    return clampTo(IntersectLineShape(segmentLine(seg), shape), 1.0f);
}

// the ray's point through OrientedCylinder::transformToLocal and its direction through rotateToLocal
// copied into a local Ray3d; the test against the local cylinder runs on the caller's ResultData, whose surface
// normal (only when one was asked for) is rotated back with rotateToWorld
bool Intersect3d::intersectRayOCylinderWithData(const Ray3d &ray, const OrientedCylinder &cylinder, ResultData *data)
{
    const Ray3d local(cylinder.transformToLocal(ray.getPoint()), cylinder.rotateToLocal(ray.getNormal()));
    if (!intersectRayCylinderWithData(local, cylinder.getLocalShape<Cylinder>(), data))
        return false;
    if (data && data->m_getSurfaceNormal)
        data->m_surfaceNormal = cylinder.rotateToWorld(data->m_surfaceNormal);
    return true;
}

// YawedBox::transformToLocal / rotateToLocal, the local box
// rotateToWorld
bool Intersect3d::intersectRayYBoxWithData(const Ray3d &ray, const YawedBox &box, ResultData *data)
{
    const Ray3d local(box.transformToLocal(ray.getPoint()), box.rotateToLocal(ray.getNormal()));
    if (!intersectRayABoxWithData(local, box.getLocalShape(), data))
        return false;
    if (data && data->m_getSurfaceNormal)
        data->m_surfaceNormal = box.rotateToWorld(data->m_surfaceNormal);
    return true;
}

// OrientedBox::transformToLocal / rotateToLocal, the local box
// rotateToWorld
bool Intersect3d::intersectRayOBoxWithData(const Ray3d &ray, const OrientedBox &box, ResultData *data)
{
    const Ray3d local(box.transformToLocal(ray.getPoint()), box.rotateToLocal(ray.getNormal()));
    if (!intersectRayABoxWithData(local, box.getLocalShape(), data))
        return false;
    if (data && data->m_getSurfaceNormal)
        data->m_surfaceNormal = box.rotateToWorld(data->m_surfaceNormal);
    return true;
}

// dispatch on the shape type (jump table for the types 0..5; any other type is "no hit")
bool Intersect3d::intersectRayShapeWithData(const Ray3d &ray, const MultiShape &shape, ResultData *data)
{
    switch (shape.getShapeType())
    {
    case MultiShape::MST_Sphere: return intersectRaySphereWithData(ray, shape.getSphere(), data);
    case MultiShape::MST_Cylinder: return intersectRayCylinderWithData(ray, shape.getCylinder(), data);
    case MultiShape::MST_OrientedCylinder: return intersectRayOCylinderWithData(ray, shape.getOrientedCylinder(), data);
    case MultiShape::MST_AxialBox: return intersectRayABoxWithData(ray, shape.getAxialBox(), data);
    case MultiShape::MST_YawedBox: return intersectRayYBoxWithData(ray, shape.getYawedBox(), data);
    case MultiShape::MST_OrientedBox: return intersectRayOBoxWithData(ray, shape.getOrientedBox(), data);
    default:
        return false;
    }
}
