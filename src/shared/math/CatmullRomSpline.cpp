// CatmullRomSpline.cpp -- see CatmullRomSpline.h.
//
// Evaluation order of the original:
//   t2   = float(t*t)                       t3 = t*(t*t) (extended, never stored)
//   half = float(0.5 * t3)                  th = float(t*0.5)
//   a    = float((t2 - half) - th)          (the only weight that is stored)
//   b    = ((t3*1.5) - (t2*2.5)) + 1        c = ((t2+t2) - t3*1.5) + th        d = half - t2*0.5     (extended)
// 2D: x = ((a*x1 + b*x2) + c*x3) + d*x4, y likewise.  3D: x forward as above, y and z summed in reverse (d first).
#include "CatmullRomSpline.h"
#include "X87Precision.h"

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    struct Weights { double a, b, c, d; };

    // every x87 operation is rounded to the precision control (24 bits in the retail client): see X87Precision.h
    Weights weights(float tf, const X87::Rounder &r)
    {
        const double t = tf;
        const float t2 = f(r(t * t));
        const double t3 = r(t * r(t * t));
        const float half = f(r(0.5 * t3));
        const float th = f(r(t * 0.5));
        Weights w;
        w.a = f(r(r(d(t2) - half) - th));
        w.b = r(r(r(t3 * 1.5) - r(d(t2) * 2.5)) + 1.0);
        w.c = r(r(r(d(t2) + t2) - r(t3 * 1.5)) + th);
        w.d = r(d(half) - r(d(t2) * 0.5));
        return w;
    }
}

void CatmullRomSpline::getCatmullRomSplinePoint(float c1x, float c1y, float c2x, float c2y, float c3x, float c3y,
                                                float c4x, float c4y, float t, float &resultX, float &resultY)
{
    const X87::Rounder r;
    const Weights w = weights(t, r);
    resultX = f(r(r(r(r(w.a * c1x) + r(w.b * c2x)) + r(w.c * c3x)) + r(w.d * c4x)));
    resultY = f(r(r(r(r(w.a * c1y) + r(w.b * c2y)) + r(w.c * c3y)) + r(w.d * c4y)));
}

void CatmullRomSpline::getCatmullRomSplinePoint3d(const Vector &c1, const Vector &c2, const Vector &c3, const Vector &c4, float t, Vector &result)
{
    const X87::Rounder r;
    const Weights w = weights(t, r);
    result.x = f(r(r(r(r(w.a * c1.x) + r(w.b * c2.x)) + r(w.c * c3.x)) + r(w.d * c4.x)));
    result.y = f(r(r(r(r(w.d * c4.y) + r(w.c * c3.y)) + r(w.b * c2.y)) + r(w.a * c1.y)));
    result.z = f(r(r(r(r(w.d * c4.z) + r(w.c * c3.z)) + r(w.b * c2.z)) + r(w.a * c1.z)));
}
