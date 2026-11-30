// Plane.cpp -- see Plane.h.  Evaluation orders and float store points follow the original (see the numerical
// fidelity note in Vector.cpp).  The signed distance is formed with a different operand order in different
// functions (the compiler scheduled each copy differently); the three shapes seen are distA / distB / distC below.
#include "Plane.h"
#include "X87Precision.h"
#include "Transform.h"

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // The helpers of the intersection functions round every product and sum to the x87 precision control (X87Precision.h
    // identity at 53 bits, the retail 24 bit mode otherwise) WITH the x87's exponent range (Rounder::full): the float-range model
    // (Rounder::operator()) would flush the ratio t0 / (t0 - t1) to zero, and denormalise the lerp, when a segment end lies within a denormal of the plane
    // a triangle corner a few ulps off a bucket face at 0 in CollisionBuckets::build (intersectTriangleBox): the x87 keeps the
    // 24-bit value there and the lerp lands exactly on the plane.  Inside the normal float range both models are the same.
    // ((p.x*nx + nz*p.z) + ny*p.y) + d  -- first point of the intersection functions
    inline double distA(const Vector &n, float pd, const Vector &p)
    {
        const X87::Rounder r;
        return r.full(r.full(r.full(r.full(d(p.x) * n.x) + r.full(d(n.z) * p.z)) + r.full(d(n.y) * p.y)) + pd);
    }
    // ((p.y*ny + p.x*nx) + nz*p.z) + d      -- second point of the intersection functions
    inline double distB(const Vector &n, float pd, const Vector &p)
    {
        const X87::Rounder r;
        return r.full(r.full(r.full(r.full(d(p.y) * n.y) + r.full(d(p.x) * n.x)) + r.full(d(n.z) * p.z)) + pd);
    }
    // ((p.z*nz + p.y*ny) + p.x*nx) + d      -- boolean tests and the t-only variants
    inline double distC(const Vector &n, float pd, const Vector &p)
    {
        const X87::Rounder r;
        return r.full(r.full(r.full(r.full(d(p.z) * n.z) + r.full(d(p.y) * n.y)) + r.full(d(p.x) * n.x)) + pd);
    }

    // (b - a) * t + a with every intermediate rounded to the x87 precision control.  t is a register value (24 bits at PC_24) that may lie below the
    // float range; the product of two 24-bit values is exact in double, so one round24 is the x87's single rounding.
    inline Vector lerpPoint(const Vector &a, const Vector &b, double t)
    {
        const X87::Rounder r;
        return Vector(f(r.full(r.full(r.full(d(b.x) - a.x) * t) + a.x)), f(r.full(r.full(r.full(d(b.y) - a.y) * t) + a.y)), f(r.full(r.full(r.full(d(b.z) - a.z) * t) + a.z)));
    }
    // t0 / (t0 - t1) with rounded intermediates
    inline double ratio(float t0, float t1)
    {
        const X87::Rounder r;
        return r.full(d(t0) / r.full(d(t0) - t1));
    }
}

// zeroes the 4 floats, then runs
Plane::Plane(const Vector &p0, const Vector &p1, const Vector &p2) : m_normal(), m_d(0.0f) { set(p0, p1, p2); }

// normal = (p0 - p2) x (p1 - p0), normalized (unitZ on failure), d = -n.p0.  The p0-p2 differences in x
// and y are stored to floats first; everything else is extended.
void Plane::set(const Vector &p0, const Vector &p1, const Vector &p2)
{
    const X87::Rounder r;
    const float ax = f(r(d(p0.x) - p2.x));
    const float ay = f(r(d(p0.y) - p2.y));
    const double a1 = r(d(p1.x) - p0.x), a2 = r(d(p1.y) - p0.y), a3 = r(d(p1.z) - p0.z), az = r(d(p0.z) - p2.z);
    m_normal.x = f(r(r(d(ay) * a3) - r(az * a2)));
    m_normal.y = f(r(r(az * a1) - r(d(ax) * a3)));
    m_normal.z = f(r(r(d(ax) * a2) - r(d(ay) * a1)));
    if (!m_normal.normalize())
        m_normal = Vector::unitZ;
    m_d = f(-r(r(r(d(m_normal.z) * p0.z) + r(d(m_normal.y) * p0.y)) + r(d(p0.x) * m_normal.x)));
}

// true when the segment strictly straddles the plane (extended precision product of the two distances)
bool Plane::findIntersection(const Vector &p0, const Vector &p1) const
{
    return distC(m_normal, m_d, p0) * distC(m_normal, m_d, p1) < 0.0;
}

// degenerate both-on-plane case returns p1.  The first distance is rounded to float, the second is
// rounded for the later arithmetic but its extended value takes part in the sign test.
bool Plane::findIntersection(const Vector &p0, const Vector &p1, Vector &out) const
{
    const double e0 = distA(m_normal, m_d, p0), e1 = distB(m_normal, m_d, p1);
    const float t0 = f(e0), t1 = f(e1);
    if (e1 * t0 > 0.0)
        return false;
    if (t0 == t1)
    {
        out = p1;
        return true;
    }
    out = lerpPoint(p0, p1, ratio(t0, t1));
    return true;
}

// degenerate case returns p0 and t = 0
bool Plane::findIntersection(const Vector &p0, const Vector &p1, Vector &out, float &tOut) const
{
    const double e0 = distA(m_normal, m_d, p0), e1 = distB(m_normal, m_d, p1);
    const float t0 = f(e0), t1 = f(e1);
    if (e1 * t0 > 0.0)
        return false;
    if (t0 == t1)
    {
        out = p0;
        tOut = 0.0f;
        return true;
    }
    const double t = ratio(t0, t1);
    out = lerpPoint(p0, p1, t);
    tOut = f(t);
    return true;
}

bool Plane::findIntersection(const Vector &p0, const Vector &p1, float &tOut) const
{
    const double e0 = distC(m_normal, m_d, p0), e1 = distC(m_normal, m_d, p1);
    const float t0 = f(e0), t1 = f(e1);
    if (e1 * t0 > 0.0)
        return false;
    if (t0 == t1)
    {
        tOut = 0.0f;
        return true;
    }
    tOut = f(ratio(t0, t1));
    return true;
}

// p0 must be on the front side (>= 0) and p1 on the back side (<= 0), extended precision
bool Plane::findDirectedIntersection(const Vector &p0, const Vector &p1) const
{
    return 0.0 <= distC(m_normal, m_d, p0) && distC(m_normal, m_d, p1) <= 0.0;
}

bool Plane::findDirectedIntersection(const Vector &p0, const Vector &p1, Vector &out) const
{
    const float t0 = f(distA(m_normal, m_d, p0)), t1 = f(distB(m_normal, m_d, p1));
    if (!(t0 >= 0.0f) || !(t1 <= 0.0f))
        return false;
    if (t0 == t1)
    {
        out = p1;
        return true;
    }
    out = lerpPoint(p0, p1, ratio(t0, t1));
    return true;
}

bool Plane::findDirectedIntersection(const Vector &p0, const Vector &p1, Vector &out, float &tOut) const
{
    const float t0 = f(distA(m_normal, m_d, p0)), t1 = f(distB(m_normal, m_d, p1));
    if (!(t0 >= 0.0f) || !(t1 <= 0.0f))
        return false;
    if (t0 == t1)
    {
        out = p0;
        tOut = 0.0f;
        return true;
    }
    const double t = ratio(t0, t1);
    tOut = f(t);
    out = lerpPoint(p0, p1, t);
    return true;
}

bool Plane::findDirectedIntersection(const Vector &p0, const Vector &p1, float &tOut) const
{
    const float t0 = f(distC(m_normal, m_d, p0)), t1 = f(distC(m_normal, m_d, p1));
    if (!(t0 >= 0.0f) || !(t1 <= 0.0f))
        return false;
    if (t0 == t1)
    {
        tOut = 0.0f;
        return true;
    }
    tOut = f(ratio(t0, t1));
    return true;
}

// re-express the plane (given in the transform's local frame) in the parent frame
//   p = rotateTranslate_l2p(normal * -d);  normal = rotate_l2p(normal);  d = -(normal . p)
// The point's x and y are rounded to float, its z stays extended; -d*n is recomputed (unrounded) in each use.
void Plane::transform(const Transform &t)
{
    const X87::Rounder r;
    const float(&m)[3][4] = t.matrix;
    const double k = -d(m_d);
    const double kx = r(k * m_normal.x), ky = r(k * m_normal.y), kz = r(k * m_normal.z);
    const float nx = m_normal.x, ny = m_normal.y, nz = m_normal.z;
    const float qx = f(r(r(r(r(ky * m[0][1]) + r(kz * m[0][2])) + r(kx * m[0][0])) + m[0][3]));
    const float qy = f(r(r(r(r(kz * m[1][2]) + r(kx * m[1][0])) + r(ky * m[1][1])) + m[1][3]));
    const float nx2 = f(r(r(r(d(m[0][1]) * ny) + r(d(m[0][0]) * nx)) + r(d(m[0][2]) * nz)));
    const float ny2 = f(r(r(r(d(m[1][2]) * nz) + r(d(nx) * m[1][0])) + r(d(m[1][1]) * ny)));
    const float nz2 = f(r(r(r(d(m[2][1]) * ny) + r(d(nz) * m[2][2])) + r(d(m[2][0]) * nx)));
    const double qz = r(r(r(r(kx * m[2][0]) + r(ky * m[2][1])) + r(kz * m[2][2])) + m[2][3]);
    m_normal.x = nx2;
    m_normal.y = ny2;
    m_normal.z = nz2;
    m_d = f(-r(r(r(qz * nz2) + r(d(qx) * nx2)) + r(d(qy) * ny2)));
}

// the inverse direction (parent -> local)
//   p = rotateTranslate_p2l(normal * -d);  normal = rotate_p2l(normal);  d = -(normal . p)
void Plane::transform_p2l(const Transform &t)
{
    const X87::Rounder r;
    const float(&m)[3][4] = t.matrix;
    const double k = -d(m_d);
    const float nx = m_normal.x, ny = m_normal.y, nz = m_normal.z;
    const float f1 = f(r(k * ny)), f2 = f(r(k * nz));                  // stored floats
    const double tz = r(d(f2) - m[2][3]), ty = r(d(f1) - m[1][3]), tx = r(r(k * nx) - m[0][3]);
    const float qx = f(r.dot3(tz, m[2][0], ty, m[1][0], tx, m[0][0]));
    const float qy = f(r.dot3(tx, m[0][1], tz, m[2][1], ty, m[1][1]));
    const float nx2 = f(r.dot3(m[1][0], ny, m[0][0], nx, m[2][0], nz));
    const float ny2 = f(r.dot3(m[0][1], nx, nz, m[2][1], m[1][1], ny));
    const float nz2 = f(r.dot3(m[1][2], ny, m[2][2], nz, nx, m[0][2]));
    const double qz = r.dot3(tz, m[2][2], ty, m[1][2], tx, m[0][2]);
    m_normal.x = nx2;
    m_normal.y = ny2;
    m_normal.z = nz2;
    m_d = f(-r.dot3(qz, nz2, qx, nx2, qy, ny2));
}
