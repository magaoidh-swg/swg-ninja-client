// SpecialSupport.h -- the x87 evaluation sequences shared by the appearances of this library.
//
// The retail client runs the x87 unit at 24 bit precision control and the original clientObject code is x87 code whose intermediates stay in registers; X87::Rounder (sharedMath)
// models that for code written in double arithmetic: r(a op b) is one x87 operation (rounded to the precision control), f() the store to a float.  Every sequence below
// keeps the evaluation order and the store points of the original.
#ifndef SWG_CLIENT_OBJECTSPECIAL_SPECIALSUPPORT_H
#define SWG_CLIENT_OBJECTSPECIAL_SPECIALSUPPORT_H

#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

namespace SpecialSupport
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // getDepthSquaredSortKey of the ribbon / beam / sprite / trail primitives: the squared distance between the world position of the
    // owner appearance (translation of its transform) and the camera position of the sorter: dx is stored as a float, dy / dz stay in registers, (dz*dz + dy*dy) + dx*dx.
    inline float distanceSquaredSortKey(const Transform &transform_w)
    {
        const X87::Rounder rd;
        const Vector &camera = ShaderPrimitiveSorter::getCurrentCameraPosition();
        const float dx = f(rd(d(transform_w.matrix[0][3]) - camera.x));
        const double dy = rd(d(transform_w.matrix[1][3]) - camera.y);
        const double dz = rd(d(transform_w.matrix[2][3]) - camera.z);
        return f(rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(d(dx) * dx)));
    }

    // fld st1; fld st0; fpatan; fchs; fstp float -- atan2(st1, st0) negated, from the real FPU (fpatan is not affected by the precision control and std::atan2 differs from it by
    // up to an ulp of the extended result, which can change the stored float)
    inline float x87NegatedAtan2(float st1, float st0)
    {
        float result;
        __asm
        {
            fld dword ptr [st1]
            fld dword ptr [st0]
            fpatan
            fchs
            fstp dword ptr [result]
        }
        return result;
    }

    // the inline copy of Transform::rotateTranslate_l2p(const Vector &) in (ribbon positions)
    //   x = ((m00*x + m01*y) + z*m02) + m03     y = ((x*m10 + z*m12) + y*m11) + m13     z = ((z*m22 + m21*y) + x*m20) + m23
    inline Vector inlineLocalToParent(const Transform &t, const Vector &p, const X87::Rounder &rd)
    {
        const float (*m)[4] = t.matrix;
        const float z = f(rd(rd(rd(rd(d(p.z) * m[2][2]) + rd(d(m[2][1]) * p.y)) + rd(d(p.x) * m[2][0])) + m[2][3]));
        const float y = f(rd(rd(rd(rd(d(p.x) * m[1][0]) + rd(d(p.z) * m[1][2])) + rd(d(p.y) * m[1][1])) + m[1][3]));
        const float x = f(rd(rd(rd(rd(d(m[0][0]) * p.x) + rd(d(m[0][1]) * p.y)) + rd(d(p.z) * m[0][2])) + m[0][3]));
        return Vector(x, y, z);
    }

    // the inline copy of Transform::rotateTranslate_p2l(const Vector &) in (ribbon vertex 0): the differences stay in registers
    //   x = (dx*m00 + dz*m20) + dy*m10     y = (dy*m11 + dz*m21) + dx*m01     z = (dy*m12 + dz*m22) + dx*m02
    inline Vector inlineParentToLocal(const Transform &t, const Vector &p, const X87::Rounder &rd)
    {
        const float (*m)[4] = t.matrix;
        const double dx = rd(d(p.x) - m[0][3]);
        const double dy = rd(d(p.y) - m[1][3]);
        const double dz = rd(d(p.z) - m[2][3]);
        const float z = f(rd(rd(rd(dy * m[1][2]) + rd(dz * m[2][2])) + rd(dx * m[0][2])));
        const float y = f(rd(rd(rd(dy * m[1][1]) + rd(dz * m[2][1])) + rd(dx * m[0][1])));
        const float x = f(rd(rd(rd(dx * m[0][0]) + rd(dz * m[2][0])) + rd(dy * m[1][0])));
        return Vector(x, y, z);
    }
}

namespace SpecialSupport
{
    // The inline rotation into the local frame of a transform of a (register) difference vector, as emitted for the trail and ribbon trail primitives
    // x = (dz*m20 + dy*m10) + dx*m00  y = (dz*m21 + dy*m11) + dx*m01  z = (dz*m22 + dy*m12) + dx*m02
    inline Vector inverseRotate(const Transform &t, double dx, double dy, double dz, const X87::Rounder &rd)
    {
        const float (*m)[4] = t.matrix;
        const float z = f(rd(rd(rd(dz * m[2][2]) + rd(dy * m[1][2])) + rd(dx * m[0][2])));
        const float y = f(rd(rd(rd(dz * m[2][1]) + rd(dy * m[1][1])) + rd(dx * m[0][1])));
        const float x = f(rd(rd(rd(dz * m[2][0]) + rd(dy * m[1][0])) + rd(dx * m[0][0])));
        return Vector(x, y, z);
    }

    // Vector::magnitudeBetweenSquared as the original evaluates it: this - other, the differences unrounded, (dz*dz + dy*dy) + dx*dx
    inline double magnitudeBetweenSquaredRegister(const Vector &a, const Vector &b, const X87::Rounder &rd)
    {
        const double dx = rd(d(a.x) - b.x);
        const double dy = rd(d(a.y) - b.y);
        const double dz = rd(d(a.z) - b.z);
        return rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx));
    }

    // cross product a x b with every product rounded and the differences stored as floats: (a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x)
    inline Vector crossStored(const Vector &a, const Vector &b, const X87::Rounder &rd)
    {
        return Vector(f(rd(rd(d(a.y) * b.z) - rd(d(a.z) * b.y))),
                      f(rd(rd(d(a.z) * b.x) - rd(d(b.z) * a.x))),
                      f(rd(rd(d(b.y) * a.x) - rd(d(a.y) * b.x))));
    }
}

#endif
