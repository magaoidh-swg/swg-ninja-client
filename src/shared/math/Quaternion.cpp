// Quaternion.cpp -- see Quaternion.h.  Evaluation orders and float store points follow the original (see the
// numerical fidelity note in Vector.cpp).
#include "Quaternion.h"
#include "Transform.h"
#include "X87Precision.h"

const Quaternion Quaternion::identity;

namespace
{
    // The two epsilons are FLOAT constants in the binary (bytes 12 9e 74 d2 / 33 ff ff d7 read as `fld dword` / `fcomp dword`):
    // float(1e-27) = 1.0000000272452012e-27 and float(1.19209e-07) = 1.1920899822825959e-07
    const double kEqualityEpsilon = 1.0000000272452012e-27;
    const double kEpsilon = 1.1920899822825959e-07;

    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }
}

// Every x87 operation rounds to the precision control (X87::Rounder); fsqrt too.
Quaternion::Quaternion(const Transform &t) : w(1.0f), x(0.0f), y(0.0f), z(0.0f)
{
    const X87::Rounder q;
    const float(&m)[3][4] = t.matrix;
    const double trace = q(q(q(d(m[2][2]) + m[0][0]) + m[1][1]) + 1.0);
    if (trace >= 2.0)
    {
        const double s = q(std::sqrt(trace));
        w = f(q(0.5 * s));
        const double k = q(0.5 / s);
        x = f(q(q(d(m[2][1]) - m[1][2]) * k));
        y = f(q(q(d(m[0][2]) - m[2][0]) * k));
        z = f(q(q(d(m[1][0]) - m[0][1]) * k));
        return;
    }
    int i = 0, j = 1, k = 2;
    if (m[0][0] < m[1][1])
    {
        i = 1;
        j = 2;
        k = 0;
    }
    if (m[i][i] < m[2][2])
    {
        i = 2;
        j = 0;
        k = 1;
    }
    float *v = &x;
    const double root = q(q(std::sqrt(q(q(q(d(m[i][i]) - m[j][j]) - m[k][k]) + 1.0))) * 0.5);
    v[i] = f(root);
    const double dd = q(1.0 / q(root * 4.0));
    v[j] = f(q(q(d(m[j][i]) + m[i][j]) * dd));
    v[k] = f(q(q(d(m[k][i]) + m[i][k]) * dd));
    w = f(q(q(d(m[k][j]) - m[j][k]) * dd));
}

// sin/cos of the half angle and the products are evaluated in extended precision (fsin / fcos are not rounded to the precision control).
Quaternion::Quaternion(float angle, const Vector &axis) : w(0), x(0), y(0), z(0)
{
    const X87::Rounder q;
    const double half = q(d(angle) * 0.5);
    const double s = std::sin(half);
    w = f(std::cos(half));
    x = f(q(s * axis.x));
    y = f(q(s * axis.y));
    z = f(q(s * axis.z));
}

// the off-diagonal "2ab" terms used twice are rounded to float, the diagonals stay extended.  `2ab` is `fmul; fadd st0, st0`: the
// product is rounded to the precision control, the doubling is exact.
void Quaternion::getTransformPreserveTranslation(Transform *t) const
{
    const X87::Rounder q;
    float(&m)[3][4] = t->matrix;
    if (q(kEqualityEpsilon + d(w)) < 1.0)
    {
        auto two = [&q](float a, float b) { return 2.0 * q(d(a) * b); };
        const double yy2 = two(y, y), zz2 = two(z, z), xy2 = two(x, y), zw2 = two(z, w);
        const float xz2 = f(two(x, z));
        const float yw2 = f(two(y, w));
        m[0][0] = f(q(q(1.0 - yy2) - zz2));
        m[0][1] = f(q(xy2 - zw2));
        m[0][2] = f(q(d(yw2) + xz2));
        const float xx2 = f(two(x, x));
        const float yz2 = f(two(z, y));
        const float xw2 = f(two(x, w));
        m[1][0] = f(q(zw2 + xy2));
        const double oneMinusXX2Ext = q(1.0 - xx2);
        m[1][1] = f(q(oneMinusXX2Ext - zz2));
        m[1][2] = f(q(d(yz2) - xw2));
        m[2][0] = f(q(d(xz2) - yw2));
        m[2][1] = f(q(d(xw2) + yz2));
        const float oneMinusXX2 = f(oneMinusXX2Ext);        // the original stores a rounded float copy here
        m[2][2] = f(q(d(oneMinusXX2) - yy2));
    }
    else
    {
        t->resetRotate_l2p();
    }
}

void Quaternion::getTransform(Transform *t) const
{
    getTransformPreserveTranslation(t);
    t->matrix[0][3] = Vector::zero.x;
    t->matrix[1][3] = Vector::zero.y;
    t->matrix[2][3] = Vector::zero.z;
}

Quaternion Quaternion::operator-() const { return Quaternion(-w, -x, -y, -z); }

Quaternion &Quaternion::operator+=(const Quaternion &r)
{
    w = r.w + w;
    x = r.x + x;
    y = r.y + y;
    z = r.z + z;
    return *this;
}
Quaternion &Quaternion::operator-=(const Quaternion &r)
{
    w = w - r.w;
    x = x - r.x;
    y = y - r.y;
    z = z - r.z;
    return *this;
}

Quaternion &Quaternion::operator*=(const Quaternion &r)
{
    *this = *this * r;
    return *this;
}

Quaternion Quaternion::operator+(const Quaternion &r) const { return Quaternion(r.w + w, r.x + x, r.y + y, r.z + z); }
Quaternion Quaternion::operator-(const Quaternion &r) const { return Quaternion(w - r.w, x - r.x, y - r.y, z - r.z); }

// identity shortcuts first (r.w + 1e-27 >= 1, then this.w + 1e-27 >= 1).
Quaternion Quaternion::operator*(const Quaternion &r) const
{
    const X87::Rounder q;
    if (1.0 <= q(d(r.w) + kEqualityEpsilon))
        return *this;
    if (1.0 <= q(d(w) + kEqualityEpsilon))
        return r;
    const float rz = f(q(q(q(q(d(r.y) * x) - q(d(y) * r.x)) + q(d(z) * r.w)) + q(d(w) * r.z)));
    const float ry = f(q(q(q(q(d(z) * r.x) - q(d(r.z) * x)) + q(d(y) * r.w)) + q(d(r.y) * w)));
    const float rx = f(q(q(q(q(d(y) * r.z) - q(d(r.y) * z)) + q(d(r.x) * w)) + q(d(r.w) * x)));
    const float rw = f(q(q(d(r.w) * w) - q(q(q(d(z) * r.z) + q(d(r.x) * x)) + q(d(r.y) * y))));
    return Quaternion(rw, rx, ry, rz);
}

// 1/sqrt(|q|^2) is kept in extended precision and applied to each component.
void Quaternion::normalize()
{
    const X87::Rounder q;
    const double inv = q(1.0 / q(std::sqrt(q(q(q(q(d(w) * w) + q(d(x) * x)) + q(d(y) * y)) + q(d(z) * z)))));
    x = f(q(inv * x));
    y = f(q(inv * y));
    z = f(q(inv * z));
    w = f(q(inv * w));
}

// The CRT acos (_CIacos) is x87 code too: X87::acos replays it at the precision control.
Quaternion Quaternion::slerp(const Quaternion &otherOriginal, float t) const
{
    const X87::Rounder q;
    const double dot0 = q(q(q(q(d(otherOriginal.z) * z) + q(d(otherOriginal.y) * y)) + q(d(otherOriginal.x) * x)) + q(d(otherOriginal.w) * w));
    const Quaternion o = (dot0 < 0.0) ? -otherOriginal : otherOriginal;
    const double cosExt = q(q(q(q(d(o.z) * z) + q(d(o.x) * x)) + q(d(o.y) * y)) + q(d(o.w) * w));
    const float cosTheta = f(cosExt);

    if (!(q(cosExt + 1.0) > kEpsilon))
    {
        // Nearly opposite: rotate through a perpendicular quaternion (constant = PI/2).
        const double pt = q(d(SharedMath::PI) * t);
        const double c1 = std::sin(q(d(SharedMath::PI_OVER_2) - pt));
        const double c2 = std::sin(pt);
        return Quaternion(f(q(q(c1 * w) + q(c2 * z))),
                          f(q(q(c1 * x) - q(c2 * y))),
                          f(q(q(c1 * y) + q(c2 * x))),
                          f(q(q(c1 * z) - q(c2 * w))));
    }

    double c1, c2;
    if (!(q(1.0 - d(cosTheta)) > kEpsilon))
    {
        c1 = q(1.0 - d(t));
        c2 = t;
    }
    else
    {
        const double theta = X87::acos(q, d(cosTheta));
        const float ooSin = f(q(1.0 / std::sin(theta)));
        const float tTheta = f(q(d(t) * theta));
        c1 = q(std::sin(q(theta - tTheta)) * ooSin);
        c2 = q(std::sin(d(tTheta)) * ooSin);
    }
    return Quaternion(f(q(q(d(o.w) * c2) + q(c1 * w))),
                      f(q(q(d(o.x) * c2) + q(c1 * x))),
                      f(q(q(d(o.y) * c2) + q(c1 * y))),
                      f(q(q(d(o.z) * c2) + q(c1 * z))));
}
