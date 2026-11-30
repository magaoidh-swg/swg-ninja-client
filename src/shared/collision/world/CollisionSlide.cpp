// CollisionSlide.cpp -- see CollisionSlide.h.  The expressions follow the original's evaluation order (x87 intermediates in double,
// every float store rounds).
#include "CollisionSlide.h"

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    const float kAngleEpsilon = 0.99996191263198852539f;     // cos(0.5 degrees)
    const float kAngleTolerance1 = 0.96592581272125244141f;  // cos(15 degrees)
    const float kAngleTolerance2 = 0.08715574443340301514f;  // cos(85 degrees)
    const float kAcute = 0.0017453284f;                      // 1/10 degree

    inline Vector cross(const Vector &a, const Vector &b)
    {
        return Vector(f(d(a.y) * b.z - d(a.z) * b.y), f(d(a.z) * b.x - d(a.x) * b.z), f(d(a.x) * b.y - d(a.y) * b.x));
    }
}

// V = param_2 .. param_4, N = param_5 .. param_7
Vector CollisionSlide::singleSlide(const Vector &v, const Vector &normal)
{
    Vector n = normal;
    const float ny0 = normal.y;   // local_10: the Y component before the normalisation, used by the slope test
    if (d(v.y) * n.y + d(n.x) * v.x + d(v.z) * n.z <= 0.0)
    {
        if (n.y <= kAngleEpsilon)
        {
            // B = N x up = (-nz, 0, nx), T = B x N
            Vector b(f(d(n.y) * 0.0 - n.z), f(d(n.z) * 0.0 - d(n.x) * 0.0), f(d(n.x) - d(n.y) * 0.0));
            Vector t(f(d(b.y) * n.z - d(b.z) * n.y), f(d(b.z) * n.x - d(b.x) * n.z), f(d(b.x) * n.y - d(b.y) * n.x));
            n.normalize();
            b.normalize();
            t.normalize();
            float x = f(d(b.y) * v.y + d(b.x) * v.x + d(v.z) * b.z);
            float y = f(d(t.y) * v.y + d(t.x) * v.x + d(v.z) * t.z);
            float z = f(d(v.y) * n.y + d(n.x) * v.x + d(v.z) * n.z);
            if (z < 0.0f)
                z = 0.0f;
            if (0.0f <= n.y)
            {
                if (ny0 < kAngleTolerance1 && kAngleTolerance2 < ny0 && 0.0f < y)
                    y = 0.0f;
            }
            else if (n.y < -0.8660254f)
                return Vector(0.0f, 0.0f, 0.0f);
            const Vector nz(f(d(n.x) * z), f(d(n.y) * z), f(d(n.z) * z));
            // param_2 = Bx * x and param_3 = By * x are stored as floats before the tangent part is added; the z component stays in registers
            const Vector bt(f(d(f(d(b.x) * x)) + d(t.x) * y), f(d(f(d(b.y) * x)) + d(t.y) * y), f(d(b.z) * x + d(t.z) * y));
            return Vector(f(d(bt.x) + nz.x), f(d(bt.y) + nz.y), f(d(bt.z) + nz.z));
        }
        return Vector(v.x, 0.0f, v.z);   // a nearly horizontal surface: only the vertical part goes
    }
    return v;
}

// V = param_2 .. param_4, A = param_5 .. param_7, B = param_8 .. param_10
Vector CollisionSlide::doubleSlide(const Vector &v, const Vector &normalA, const Vector &normalB)
{
    Vector a = normalA, b = normalB;
    Vector c = cross(a, b);
    a.normalize();
    b.normalize();
    c.normalize();
    const float va = f(d(a.x) * v.x + d(a.y) * v.y + d(a.z) * v.z);
    const float vb = f(d(b.x) * v.x + d(v.y) * b.y + d(v.z) * b.z);
    if (va <= 0.0f || vb <= 0.0f)
    {
        if (d(b.x) * a.x + d(a.y) * b.y + d(a.z) * b.z < kAcute)
            return Vector(0.0f, 0.0f, 0.0f);   // an acute corner
        Vector a2(f(d(a.z) * c.y - d(a.y) * c.z), f(d(c.z) * a.x - d(a.z) * c.x), f(d(a.y) * c.x - d(c.y) * a.x));   // C x A
        Vector b2(f(d(c.z) * b.y - d(c.y) * b.z), f(d(b.z) * c.x - d(c.z) * b.x), f(d(c.y) * b.x - d(c.x) * b.y));   // B x C
        a2.normalize();
        b2.normalize();
        const float leanA = f(d(a2.x) * v.x + d(a2.y) * v.y + d(a2.z) * v.z);
        const float leanB = f(d(b2.x) * v.x + d(b2.y) * v.y + d(b2.z) * v.z);
        if (leanA < 0.0f && leanB < 0.0f)
            return Vector(0.0f, 0.0f, 0.0f);
        if (0.0f < leanA)
            return Vector(f(d(v.x) - f(d(a.x) * va)), f(d(v.y) - f(d(a.y) * va)), f(d(v.z) - f(d(a.z) * va)));   // slide along wall A
        if (0.0f < leanB)
            return Vector(f(d(v.x) - f(d(b.x) * vb)), f(d(v.y) - f(d(b.y) * vb)), f(d(v.z) - f(d(b.z) * vb)));   // slide along wall B
    }
    return v;
}
