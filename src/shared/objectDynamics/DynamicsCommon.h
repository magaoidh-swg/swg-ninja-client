// DynamicsCommon.h -- constants and the compiler-emitted rotation helpers shared by the Dynamics family.
//
#ifndef SWG_SHARED_OBJECTDYNAMICS_DYNAMICSCOMMON_H
#define SWG_SHARED_OBJECTDYNAMICS_DYNAMICSCOMMON_H

#include "Transform.h"
#include "Vector.h"
#include "X87Math.h"

namespace ObjectDynamics
{
    const float cms_alterNextFrame = 0.0f;

    // ecx = transform, [esp+8] = source
    //   x' = (m20*z + m10*y) + x*m00      y' = (m21*z + m01*x) + m11*y      z' = (m22*z + m02*x) + m12*y
    inline Vector rotate_p2l_571cb0(const Transform &t, const Vector &v)
    {
        using X87Math::d;
        using X87Math::f;
        const Transform::matrix_t &m = t.matrix;
        const double z = d(v.z), y = d(v.y), x = d(v.x);
        Vector r;
        r.z = f((d(m[2][2]) * z + d(m[0][2]) * x) + d(m[1][2]) * y);
        r.y = f((d(m[2][1]) * z + d(m[0][1]) * x) + d(m[1][1]) * y);
        r.x = f((d(m[2][0]) * z + d(m[1][0]) * y) + x * d(m[0][0]));
        return r;
    }

    // ecx = transform, [esp+8] = source
    //   x' = (m02*z + m01*y) + x*m00      y' = (m12*z + m10*x) + m11*y      z' = (m22*z + m20*x) + m21*y
    inline Vector rotate_l2p_4361f0(const Transform &t, const Vector &v)
    {
        using X87Math::d;
        using X87Math::f;
        const Transform::matrix_t &m = t.matrix;
        const double z = d(v.z), y = d(v.y), x = d(v.x);
        Vector r;
        r.z = f((d(m[2][2]) * z + d(m[2][0]) * x) + d(m[2][1]) * y);
        r.y = f((d(m[1][2]) * z + d(m[1][0]) * x) + d(m[1][1]) * y);
        r.x = f((d(m[0][2]) * z + d(m[0][1]) * y) + x * d(m[0][0]));
        return r;
    }
}

#endif
