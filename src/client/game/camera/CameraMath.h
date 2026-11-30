// CameraMath.h -- the x87 building blocks the clientGame cameras share: the small compiler-emitted transform helpers of the original (each with its
// own summation order) and the angle helpers of FreeCamera.
//
#ifndef SWG_CLIENT_GAME_CAMERA_CAMERAMATH_H
#define SWG_CLIENT_GAME_CAMERA_CAMERAMATH_H

#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>

namespace CameraMath
{
    const float kPi = 3.1415927f;
    const float kTwoPi = 6.2831855f;                                 // float(pi + pi)
    const float kHalfPi = 1.5707964f;                                // float(pi * 0.5)
    const float kQuarterPi = 0.78539819f;                            // float(pi * 0.25)

    inline double D(float v) { return static_cast<double>(v); }
    inline double D(int v) { return static_cast<double>(v); }       // fild is exact
    inline float F(double v) { return static_cast<float>(v); }

    // rotates `in` by the transform (local to parent)
    inline Vector rotateL2P_4361f0(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        const float x2 = F(r(r(r(D(m[2][2]) * in.z) + r(D(m[2][0]) * in.x)) + r(D(m[2][1]) * in.y)));
        const float x1 = F(r(r(r(D(m[1][2]) * in.z) + r(D(m[1][0]) * in.x)) + r(D(m[1][1]) * in.y)));
        const float x0 = F(r(r(r(D(m[0][2]) * in.z) + r(D(m[0][1]) * in.y)) + r(D(in.x) * m[0][0])));
        return Vector(x0, x1, x2);
    }

    // the transposed rotation
    inline Vector rotateP2L_571cb0(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        const float z = F(r(r(r(D(m[2][2]) * in.z) + r(D(m[0][2]) * in.x)) + r(D(m[1][2]) * in.y)));
        const float y = F(r(r(r(D(m[2][1]) * in.z) + r(D(m[0][1]) * in.x)) + r(D(m[1][1]) * in.y)));
        const float x = F(r(r(r(D(m[2][0]) * in.z) + r(D(m[1][0]) * in.y)) + r(D(in.x) * m[0][0])));
        return Vector(x, y, z);
    }

    // rotate_l2p as it is written inline in the cameras: ((z*m2 + y*m1) + x*m0) in every row
    inline Vector rotateL2P_inline(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        return Vector(F(r(r(r(D(in.z) * m[0][2]) + r(D(in.y) * m[0][1])) + r(D(in.x) * m[0][0]))),
                      F(r(r(r(D(in.z) * m[1][2]) + r(D(in.y) * m[1][1])) + r(D(in.x) * m[1][0]))),
                      F(r(r(r(D(in.z) * m[2][2]) + r(D(in.y) * m[2][1])) + r(D(in.x) * m[2][0]))));
    }

    // the transposed rotation as it is written inline in the cameras: ((z*m[2][c] + y*m[1][c]) + x*m[0][c]) in every column
    inline Vector rotateP2L_inline(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        return Vector(F(r(r(r(D(in.z) * m[2][0]) + r(D(in.y) * m[1][0])) + r(D(in.x) * m[0][0]))),
                      F(r(r(r(D(in.z) * m[2][1]) + r(D(in.y) * m[1][1])) + r(D(in.x) * m[0][1]))),
                      F(r(r(r(D(in.z) * m[2][2]) + r(D(in.y) * m[1][2])) + r(D(in.x) * m[0][2]))));
    }

    // out.x = ((m02*z + m01*y) + x*m00) + m03,  out.y = ((m12*z + m10*x) + m11*y) + m13,  out.z = ((m22*z + m20*x) + m21*y) + m23
    inline Vector rotateTranslateL2P_53dda0(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        const float z = F(r(r(r(r(D(m[2][2]) * in.z) + r(D(m[2][0]) * in.x)) + r(D(m[2][1]) * in.y)) + m[2][3]));
        const float y = F(r(r(r(r(D(m[1][2]) * in.z) + r(D(m[1][0]) * in.x)) + r(D(m[1][1]) * in.y)) + m[1][3]));
        const float x = F(r(r(r(r(D(m[0][2]) * in.z) + r(D(m[0][1]) * in.y)) + r(D(in.x) * m[0][0])) + m[0][3]));
        return Vector(x, y, z);
    }

    // dx and dy are stored to float, dz is stored too but the z row keeps the unrounded difference on the stack
    inline Vector rotateTranslateP2L_429520(const Transform &t, const Vector &in)
    {
        X87::Rounder r;
        const float(&m)[3][4] = t.matrix;
        const float dx = F(r(D(in.x) - m[0][3]));
        const float dy = F(r(D(in.y) - m[1][3]));
        const double dzExtended = r(D(in.z) - m[2][3]);
        const float dz = F(dzExtended);
        const float z = F(r(r(r(dzExtended * m[2][2]) + r(D(dy) * m[1][2])) + r(D(dx) * m[0][2])));
        const float y = F(r(r(r(D(dz) * m[2][1]) + r(D(dy) * m[1][1])) + r(D(dx) * m[0][1])));
        const float x = F(r(r(r(D(dz) * m[2][0]) + r(D(dy) * m[1][0])) + r(D(dx) * m[0][0])));
        return Vector(x, y, z);
    }

    // fpatan on the real FPU (the transcendental result is not affected by the precision control and cannot be reproduced with std::atan2):
    // atan2(y, x) = fld y; fld x; fpatan; fstp result
    inline float x87Atan2(float y, float x)
    {
        float result = 0.0f;
#if defined(_M_IX86)
        __asm
        {
            fld dword ptr [y]
            fld dword ptr [x]
            fpatan
            fstp dword ptr [result]
        }
#else
        result = static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)));
#endif
        return result;
    }

    // yaw - (atan2(newX, newZ) - atan2(oldX, oldZ)) with both fpatan results kept in extended registers
    inline float x87YawCorrection(float yaw, float newX, float newZ, float oldX, float oldZ)
    {
        float result = 0.0f;
#if defined(_M_IX86)
        __asm
        {
            fld dword ptr [newX]
            fld dword ptr [newZ]
            fpatan
            fld dword ptr [oldX]
            fld dword ptr [oldZ]
            fpatan
            fsubp st(1), st(0)
            fsubr dword ptr [yaw]
            fstp dword ptr [result]
        }
#else
        const double a = std::atan2(static_cast<double>(newX), static_cast<double>(newZ));
        const double b = std::atan2(static_cast<double>(oldX), static_cast<double>(oldZ));
        result = static_cast<float>(static_cast<double>(yaw) - (a - b));
#endif
        return result;
    }

    // cdecl, result in st0 = extended: (a - b) brought into [-pi, pi]
    inline double angleDifference_6db9e0(float a, float b)
    {
        X87::Rounder r;
        const double d = r(D(a) - D(b));
        if (d < -D(kPi))
            return r(d + D(kTwoPi));
        if (d > D(kPi))
            return r(d - D(kTwoPi));
        return d;
    }

    // cdecl, result in st0 = extended: angles below 0 are lifted by whole turns, angles above 2 pi lowered
    inline double wrapAngle_6dba20(float p)
    {
        X87::Rounder r;
        if (p < 0.0f)
        {
            const double quotient = r(D(p) / D(kTwoPi));
            const double turns = std::floor(-quotient);
            return r(r(r(turns + 1.0) * D(kTwoPi)) + D(p));
        }
        if (kTwoPi < p)
        {
            const double quotient = r(D(p) / D(kTwoPi));
            const double turns = std::floor(quotient);
            return r(D(p) - r(turns * D(kTwoPi)));
        }
        return D(p);
    }
}

#endif
