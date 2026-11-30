// SkyMath.h -- float sequences of the sky appearances whose evaluation order matters (the retail x87 code runs with the 24 bit precision control, so plain
// float arithmetic in the same association order is bit exact, see client/particle/runtime/ParticleMath.h).
//
#ifndef SWG_CLIENT_ENVIRONMENT_SKY_SKYMATH_H
#define SWG_CLIENT_ENVIRONMENT_SKY_SKYMATH_H

#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"

#if !defined(_M_IX86)
#include <cmath>
#endif

namespace SkyMath
{
    // compiler emitted copy of Transform::rotate_p2l, the transposed rotation
    //   x = in.x * m00 + m10 * in.y + m20 * in.z      y = m11 * in.y + m01 * in.x + m21 * in.z      z = m12 * in.y + m02 * in.x + m22 * in.z
    inline Vector rotateP2L(const Transform &t, const Vector &in)
    {
        const float x = in.x * t.matrix[0][0] + t.matrix[1][0] * in.y + t.matrix[2][0] * in.z;
        const float y = t.matrix[1][1] * in.y + t.matrix[0][1] * in.x + t.matrix[2][1] * in.z;
        const float z = t.matrix[1][2] * in.y + t.matrix[0][2] * in.x + t.matrix[2][2] * in.z;
        return Vector(x, y, z);
    }

    // compiler emitted copy of Transform::rotate_l2p
    //   x = in.x * m00 + m01 * in.y + m02 * in.z      y = m11 * in.y + m10 * in.x + m12 * in.z      z = m21 * in.y + m20 * in.x + m22 * in.z
    inline Vector rotateL2P(const Transform &t, const Vector &in)
    {
        const float x = in.x * t.matrix[0][0] + t.matrix[0][1] * in.y + t.matrix[0][2] * in.z;
        const float y = t.matrix[1][1] * in.y + t.matrix[1][0] * in.x + t.matrix[1][2] * in.z;
        const float z = t.matrix[2][1] * in.y + t.matrix[2][0] * in.x + t.matrix[2][2] * in.z;
        return Vector(x, y, z);
    }

    // ---- the x87 transcendental instructions (executed by the FPU itself: the result of fsin / fcos / fpatan has the full 64 bit mantissa and is not affected by
    // the precision control; the multiply that follows it is) -----------------------------------------------------------------------------------------------
#if defined(_M_IX86)
    // (float)fcos(a)
    inline float cosF(float a)
    {
        float r;
        __asm { fld dword ptr [a]
                fcos
                fstp dword ptr [r] }
        return r;
    }
    // (float)(fsin(a) * fsin(b))
    inline float sinTimesSin(float a, float b)
    {
        float r;
        __asm { fld dword ptr [a]
                fsin
                fld dword ptr [b]
                fsin
                fmulp st(1), st
                fstp dword ptr [r] }
        return r;
    }
    // (float)(fsin(a) * fcos(b))
    inline float sinTimesCos(float a, float b)
    {
        float r;
        __asm { fld dword ptr [a]
                fsin
                fld dword ptr [b]
                fcos
                fmulp st(1), st
                fstp dword ptr [r] }
        return r;
    }
    // (float)fpatan(y, x) = atan2(y, x) (ST1 = y, ST0 = x).  One body: X87::fpatanToFloat (src/shared/foundation/X87Precision.h).
    inline float fpatan(float y, float x) { return X87::fpatanToFloat(y, x); }
#else
    inline float cosF(float a) { return static_cast<float>(std::cos(static_cast<double>(a))); }
    inline float sinTimesSin(float a, float b) { return static_cast<float>(std::sin(static_cast<double>(a)) * std::sin(static_cast<double>(b))); }
    inline float sinTimesCos(float a, float b) { return static_cast<float>(std::sin(static_cast<double>(a)) * std::cos(static_cast<double>(b))); }
    inline float fpatan(float y, float x) { return X87::fpatanToFloat(y, x); }
#endif
}

#endif
