// ShapeUtils.cpp -- see ShapeUtils.h.
//
// Numerical fidelity: the client is x87 code.  Inside one C++ statement every temporary stays in an extended precision register
// (X87::Ext models it: a double rounded to the precision control after every operation -- 24 bits in the retail client, identity at 53 bits)
// and a value is rounded to float only where the
// compiler stored it to memory.  The sums below keep the original's association.
#include "ShapeUtils.h"

#include "Fatal.h"
#include "Random.h"
#include "X87Precision.h"
#if defined(_MSC_VER) && defined(_M_X64)
#include "X87Instructions.h"   // the fcos / fsin / fpatan routines of x64
#endif

#include <cmath>

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value

    const char kNegativeRadius[] = "Sphere has negative radius!";

    // fcos / fsin / fpatan results have a 64 bit mantissa and the original stores them straight to a float (fstp dword); going through a
    // CRT double first would round twice, so the x87 instructions are used where they are available.
#if defined(_MSC_VER) && defined(_M_X64)
    // x64: the same loads, instructions and float stores as ml64 routines (X87Instructions.h) under the calling thread's software x87 word;
    // a float operand loads exactly, so the widening to double changes nothing
    inline void x87CosSinFloat(float angle, float &cosine, float &sine)
    {
        cosine = X87::Instr::fcosToFloat(static_cast<double>(angle));
        sine = X87::Instr::fsinToFloat(static_cast<double>(angle));
    }
    inline float x87Atan2Float(float y, float x) { return X87::Instr::fpatanToFloat(static_cast<double>(y), static_cast<double>(x)); }
#else
    inline void x87CosSinFloat(float angle, float &cosine, float &sine)
    {
        cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
        sine = static_cast<float>(std::sin(static_cast<double>(angle)));
    }
    inline float x87Atan2Float(float y, float x) { return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x))); }
#endif

    // Sphere::Sphere(center, radius) check inlined by the compiler: WarningStrictFatal when radius < 0 (ordered compare)
    inline void checkRadius(double radius)
    {
        if (radius < 0.0)
            WarningStrictFatal(kNegativeRadius);
    }

    // full 3x4 transform of a point, each component ((a + b) + c) + translation in the association of the asm
    inline Vector transformPointSphere(const Vector &p, const Transform &t)
    {
        const X87::Rounder q;
        const float(*m)[4] = t.matrix;
        return Vector(f(((q.e(p.y) * m[0][1] + q.e(p.z) * m[0][2]) + q.e(p.x) * m[0][0]) + m[0][3]),
                      f(((q.e(p.y) * m[1][1] + q.e(p.x) * m[1][0]) + q.e(p.z) * m[1][2]) + m[1][3]),
                      f(((q.e(p.y) * m[2][1] + q.e(p.x) * m[2][0]) + q.e(p.z) * m[2][2]) + m[2][3]));
    }

    // base point
    inline Vector transformPointCylinder(const Vector &s, const Transform &t)
    {
        const X87::Rounder q;
        const float(*m)[4] = t.matrix;
        return Vector(f(((q.e(m[0][2]) * s.z + q.e(s.y) * m[0][1]) + q.e(s.x) * m[0][0]) + m[0][3]),
                      f(((q.e(s.y) * m[1][1] + q.e(m[1][2]) * s.z) + q.e(m[1][0]) * s.x) + m[1][3]),
                      f(((q.e(m[2][2]) * s.z + q.e(s.y) * m[2][1]) + q.e(m[2][0]) * s.x) + m[2][3]));
    }
}

// ----------------------------------------------------------------------------------------------------------------------------------
// Detail helpers
// ----------------------------------------------------------------------------------------------------------------------------------

void ShapeUtilsDetail::translateCylinderRaw(const Vector &base, const Vector &delta, Vector &outBase)
{
    outBase = Vector(f(d(base.x) + delta.x), f(d(base.y) + delta.y), f(d(base.z) + delta.z));
}

// base + the translation column of the transform
void ShapeUtilsDetail::transformTCylinderRaw(const Vector &base, const Transform &t, Vector &outBase)
{
    outBase = Vector(f(d(t.matrix[0][3]) + base.x), f(d(t.matrix[1][3]) + base.y), f(d(t.matrix[2][3]) + base.z));
}

// base.y - amount, radius + amount, height = (amount + amount) + height; the base x/z are copied
void ShapeUtilsDetail::inflateCylinderRaw(const Vector &base, float radius, float height, float amount, Vector &outBase, float &outRadius, float &outHeight)
{
    outBase = Vector(base.x, f(d(base.y) - amount), base.z);
    outRadius = f(d(radius) + amount);
    outHeight = f((d(amount) + amount) + height);
}

// point - translation column (extended, not rounded), rotated by the transpose of the 3x3 part, the float-rounded local
// coordinates are multiplied by the extended reciprocal 1.0f / scale (the z component stays unrounded until the multiplication).
void ShapeUtilsDetail::transformP2lSegmentRaw(const Vector &begin, const Vector &end, const Transform &t, float scale, Vector &outBegin, Vector &outEnd)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    const X87::Ext r = 1.0 / q.e(scale);
    const Vector *points[2] = {&begin, &end};
    Vector *outs[2] = {&outBegin, &outEnd};
    for (int i = 0; i < 2; ++i)
    {
        const X87::Ext dx = q.e(points[i]->x) - m[0][3];
        const X87::Ext dy = q.e(points[i]->y) - m[1][3];
        const X87::Ext dz = q.e(points[i]->z) - m[2][3];
        const float u0 = f((dx * m[0][0] + dz * m[2][0]) + dy * m[1][0]);
        const float u1 = f((dx * m[0][1] + dz * m[2][1]) + dy * m[1][1]);
        const X87::Ext u2 = (dx * m[0][2] + dz * m[2][2]) + dy * m[1][2];
        *outs[i] = Vector(f(q.e(u0) * r), f(q.e(u1) * r), f(u2 * r));
    }
}

// rigid transform of the base, axis = unitY rotated by the 3x3 part (associations from the asm), radius / height copied
// axis normalised (Vector::normalize)
void ShapeUtilsDetail::transformRtCylinderRaw(const Vector &base, float radius, float height, const Transform &t, OrientedCylinder &out)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    out.base = transformPointCylinder(base, t);
    const Vector &u = Vector::unitY;
    out.axis = Vector(f((q.e(u.z) * m[0][2] + q.e(u.y) * m[0][1]) + q.e(u.x) * m[0][0]),
                      f((q.e(u.x) * m[1][0] + q.e(u.z) * m[1][2]) + q.e(u.y) * m[1][1]),
                      f((q.e(u.x) * m[2][0] + q.e(u.z) * m[2][2]) + q.e(u.y) * m[2][1]));
    out.radius = radius;
    out.height = height;
    out.axis.normalize();
}

// ----------------------------------------------------------------------------------------------------------------------------------
// ShapeUtils
// ----------------------------------------------------------------------------------------------------------------------------------

OrientedCylinder ShapeUtils::transform(const OrientedCylinder &cylinder, const Transform &tform, float scaleFactor)
{
    return transform_rt(scale(cylinder, scaleFactor), tform);
}

// the radius is copied; the constructor's negative radius check runs on it
Sphere ShapeUtils::translate(const Sphere &sphere, const Vector &t)
{
    const Vector c(f(d(sphere.getCenter().x) + t.x), f(d(sphere.getCenter().y) + t.y), f(d(sphere.getCenter().z) + t.z));
    checkRadius(sphere.getRadius());
    return Sphere(c, sphere.getRadius());
}

// the translated corners go through the AxialBox(min, max) constructor
AxialBox ShapeUtils::translate(const AxialBox &box, const Vector &t)
{
    const Vector a(f(d(box.getMin().x) + t.x), f(d(box.getMin().y) + t.y), f(d(box.getMin().z) + t.z));
    const Vector b(f(d(box.getMax().x) + t.x), f(d(box.getMax().y) + t.y), f(d(box.getMax().z) + t.z));
    return AxialBox(a, b);
}

Sphere ShapeUtils::transform_rt(const Sphere &sphere, const Transform &t)
{
    const Vector c = transformPointSphere(sphere.getCenter(), t);
    checkRadius(sphere.getRadius());
    return Sphere(c, sphere.getRadius());
}

Sphere ShapeUtils::transform_yt(const Sphere &sphere, const Transform &t)
{
    const Vector c = transformPointSphere(sphere.getCenter(), t);
    checkRadius(sphere.getRadius());
    return Sphere(c, sphere.getRadius());
}

// the AxialBox is turned into the axis aligned box around its transformed centre (the extents are not rotated) and wrapped
// in a YawedBox whose yaw is atan2(m[0][2], m[2][2]) (fpatan).
YawedBox ShapeUtils::transform_yt(const AxialBox &box, const Transform &t)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    const float m02 = m[0][2];
    const float m22 = m[2][2];

    const Vector sum(f(q.e(mn.x) + mx.x), f(q.e(mx.y) + mn.y), f(q.e(mx.z) + mn.z));   // stored as floats by the Vector constructor
    const Vector h(f(q.e(sum.x) * 0.5), f(q.e(sum.y) * 0.5), f(q.e(sum.z) * 0.5));
    const Vector c(f(((q.e(h.y) * m[0][1] + q.e(h.x) * m[0][0]) + q.e(h.z) * m[0][2]) + m[0][3]),
                   f(((q.e(h.z) * m[1][2] + q.e(h.y) * m[1][1]) + q.e(h.x) * m[1][0]) + m[1][3]),
                   f(((q.e(h.y) * m[2][1] + q.e(h.x) * m[2][0]) + q.e(h.z) * m[2][2]) + m[2][3]));
    const Vector diff(f(q.e(mx.x) - mn.x), f(q.e(mx.y) - mn.y), f(q.e(mx.z) - mn.z));
    const Vector e(f(q.e(diff.x) * 0.5), f(q.e(diff.y) * 0.5), f(q.e(diff.z) * 0.5));
    const Vector lo(f(q.e(c.x) - e.x), f(q.e(c.y) - e.y), f(q.e(c.z) - e.z));
    const Vector hi(f(q.e(e.x) + c.x), f(q.e(e.y) + c.y), f(q.e(e.z) + c.z));
    const AxialBox transformed(lo, hi);
    const float yaw = x87Atan2Float(m02, m22);   // fpatan, stored as a float
    return YawedBox(transformed, yaw);
}

// transform_rt(Cylinder) is the template in the header (ShapeUtilsDetail::transformRtCylinderRaw)

// rigid transform of an OrientedCylinder
OrientedCylinder ShapeUtils::transform_rt(const OrientedCylinder &s, const Transform &t)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    OrientedCylinder out;
    out.base = transformPointCylinder(s.base, t);
    out.axis = Vector(f((q.e(m[0][2]) * s.axis.z + q.e(m[0][0]) * s.axis.x) + q.e(m[0][1]) * s.axis.y),
                      f((q.e(m[1][0]) * s.axis.x + q.e(m[1][2]) * s.axis.z) + q.e(m[1][1]) * s.axis.y),
                      f((q.e(s.axis.z) * m[2][2] + q.e(s.axis.y) * m[2][1]) + q.e(m[2][0]) * s.axis.x));
    out.radius = s.radius;
    out.height = s.height;
    out.axis.normalize();
    return out;
}

// The centre is transformed twice (the original calls the point transform on the already transformed centre).
OrientedBox ShapeUtils::transform_rt(const AxialBox &box, const Transform &t)
{
    const X87::Rounder q;
    const float(*m)[4] = t.matrix;
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();

    const Vector diff(f(q.e(mx.x) - mn.x), f(q.e(mx.y) - mn.y), f(q.e(mx.z) - mn.z));
    const float ex = f(q.e(diff.x) * 0.5), ey = f(q.e(diff.y) * 0.5), ez = f(q.e(diff.z) * 0.5);
    const Vector sum(f(q.e(mx.x) + mn.x), f(q.e(mx.y) + mn.y), f(q.e(mx.z) + mn.z));
    const Vector c(f(q.e(sum.x) * 0.5), f(q.e(sum.y) * 0.5), f(q.e(sum.z) * 0.5));

    const Vector c1(f(((q.e(c.z) * m[0][2] + q.e(c.y) * m[0][1]) + q.e(c.x) * m[0][0]) + m[0][3]),
                    f(((q.e(c.y) * m[1][1] + q.e(c.z) * m[1][2]) + q.e(c.x) * m[1][0]) + m[1][3]),
                    f(((q.e(c.y) * m[2][1] + q.e(c.z) * m[2][2]) + q.e(c.x) * m[2][0]) + m[2][3]));

    const Vector &ux = Vector::unitX;
    const Vector &uy = Vector::unitY;
    const Vector &uz = Vector::unitZ;
    const Vector axisX(f((q.e(ux.z) * m[0][2] + q.e(ux.y) * m[0][1]) + q.e(ux.x) * m[0][0]),
                       f((q.e(ux.y) * m[1][1] + q.e(ux.z) * m[1][2]) + q.e(ux.x) * m[1][0]),
                       f((q.e(ux.y) * m[2][1] + q.e(ux.z) * m[2][2]) + q.e(ux.x) * m[2][0]));
    const Vector axisY(f((q.e(uy.z) * m[0][2] + q.e(uy.y) * m[0][1]) + q.e(uy.x) * m[0][0]),
                       f((q.e(uy.y) * m[1][1] + q.e(uy.z) * m[1][2]) + q.e(uy.x) * m[1][0]),
                       f((q.e(uy.y) * m[2][1] + q.e(uy.z) * m[2][2]) + q.e(uy.x) * m[2][0]));
    const Vector axisZ(f((q.e(uz.z) * m[0][2] + q.e(uz.y) * m[0][1]) + q.e(uz.x) * m[0][0]),
                       f((q.e(uz.y) * m[1][1] + q.e(uz.z) * m[1][2]) + q.e(uz.x) * m[1][0]),
                       f((q.e(uz.y) * m[2][1] + q.e(uz.z) * m[2][2]) + q.e(uz.x) * m[2][0]));

    // applied to the already transformed centre
    const Vector c2(f(((q.e(m[0][2]) * c1.z + q.e(m[0][1]) * c1.y) + q.e(c1.x) * m[0][0]) + m[0][3]),
                    f(((q.e(m[1][2]) * c1.z + q.e(m[1][0]) * c1.x) + q.e(m[1][1]) * c1.y) + m[1][3]),
                    f(((q.e(m[2][2]) * c1.z + q.e(m[2][0]) * c1.x) + q.e(m[2][1]) * c1.y) + m[2][3]));
    return OrientedBox(c2, axisX, axisY, axisZ, ex, ey, ez);
}

OrientedCylinder ShapeUtils::scale(const OrientedCylinder &s, float scaleFactor)
{
    OrientedCylinder out;
    out.base = Vector(f(d(scaleFactor) * s.base.x), f(d(scaleFactor) * s.base.y), f(d(scaleFactor) * s.base.z));
    out.axis = s.axis;
    out.radius = f(d(s.radius) * scaleFactor);
    out.height = f(d(s.height) * scaleFactor);
    out.axis.normalize();
    return out;
}

YawedBox ShapeUtils::scale(const YawedBox &s, float scaleFactor)
{
    YawedBox out;
    out.base = Vector(f(d(scaleFactor) * s.base.x), f(d(scaleFactor) * s.base.y), f(d(scaleFactor) * s.base.z));
    out.axisX = s.axisX;
    out.axisZ = s.axisZ;
    out.extentX = f(d(s.extentX) * scaleFactor);
    out.extentZ = f(d(s.extentZ) * scaleFactor);
    out.height = f(d(s.height) * scaleFactor);
    return out;
}

OrientedBox ShapeUtils::scale(const OrientedBox &s, float scaleFactor)
{
    OrientedBox out;
    out.center = Vector(f(d(scaleFactor) * s.center.x), f(d(scaleFactor) * s.center.y), f(d(scaleFactor) * s.center.z));
    out.axisX = s.axisX;
    out.axisY = s.axisY;
    out.axisZ = s.axisZ;
    out.extentX = f(d(s.extentX) * scaleFactor);
    out.extentY = f(d(s.extentY) * scaleFactor);
    out.extentZ = f(d(s.extentZ) * scaleFactor);
    return out;
}

Sphere ShapeUtils::inflate(const Sphere &sphere, float amount)
{
    const double radius = d(sphere.getRadius()) + amount;
    const float stored = f(radius);
    checkRadius(radius);
    return Sphere(sphere.getCenter(), stored);
}

// ----------------------------------------------------------------------------------------------------------------------------------
// YawedBox
// ----------------------------------------------------------------------------------------------------------------------------------

YawedBox::YawedBox(const AxialBox &box, float yaw)
    : base(), axisX(), axisZ(), extentX(0.0f), extentZ(0.0f), height(0.0f)
{
    const Vector &mn = box.getMin();
    const Vector &mx = box.getMax();
    base = Vector(f((d(mn.x) + mx.x) * 0.5), mn.y, f((d(mn.z) + mx.z) * 0.5));
    extentX = f((d(mx.x) - mn.x) * 0.5);
    extentZ = f((d(mx.z) - mn.z) * 0.5);
    height = f(d(mx.y) - mn.y);
    float c, s;
    x87CosSinFloat(yaw, c, s);   // fcos / fsin of the float argument, each stored to a float
    axisX = Vector(c, 0.0f, -s);
    axisZ = Vector(s, 0.0f, c);
}

// ----------------------------------------------------------------------------------------------------------------------------------
// Range helpers
// ----------------------------------------------------------------------------------------------------------------------------------

// the one body (Intersect3d::EncloseRanges of sharedCollision forwards here).  The comparisons follow the original
// (fcomp / test ah,5 / jp): a range with a NaN end is not empty, the maximum is (a.max < b.max) ? b.max : a.max.
Range RangeUtils::enclose(const Range &a, const Range &b)
{
    if (!(a.getMax() < a.getMin()))
    {
        if (b.getMax() < b.getMin())
            return a;
        const float mx = (a.getMax() < b.getMax()) ? b.getMax() : a.getMax();
        const float mn = (b.getMin() < a.getMin()) ? b.getMin() : a.getMin();
        return Range(mn, mx);
    }
    if (b.getMax() < b.getMin())
        return Range(SharedMath::REAL_MAX, -SharedMath::REAL_MAX);
    return b;
}

Range RangeUtils::enclose(const Range &a, const Range &b, const Range &c)
{
    return enclose(enclose(a, b), c);
}

Range RangeUtils::enclose(const Range &a, const Range &b, const Range &c, const Range &dd)
{
    const Range cd = enclose(c, dd);
    const Range ab = enclose(a, b);
    return enclose(ab, cd);
}

// (high - low) * random * 4.656613e-10 + low, high / low being the larger / smaller end (x87, 53 bit)
float RangeUtils::random(const Range &range)
{
    const X87::Rounder q;
    const float first = range.getMin();
    const float second = range.getMax();
    if (!(first > second))   // fcomp; test ah,0x41 -> jne: not strictly greater (or unordered)
    {
        const double r = static_cast<double>(Random::random());
        return f(q(q(q(q(d(second) - first) * r) * 4.656613e-10f) + first));
    }
    const double r = static_cast<double>(Random::random());
    return f(q(q(q(q(d(first) - second) * r) * 4.656613e-10f) + second));
}
