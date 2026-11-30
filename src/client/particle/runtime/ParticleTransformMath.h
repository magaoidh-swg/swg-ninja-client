// ParticleTransformMath.h -- the small compiler-emitted transform helpers the particle code calls, with the exact summation order of each.
//
#ifndef SWG_CLIENT_PARTICLE_RUNTIME_PARTICLETRANSFORMMATH_H
#define SWG_CLIENT_PARTICLE_RUNTIME_PARTICLETRANSFORMMATH_H

#include "Object.h"
#include "Transform.h"
#include "Vector.h"

namespace ParticleMath
{
    inline Vector rotateL2P_4361f0(const Transform &t, const Vector &v)
    {
        const float(&m)[3][4] = t.matrix;
        return Vector((m[0][2] * v.z + m[0][1] * v.y) + v.x * m[0][0],
                      (m[1][2] * v.z + m[1][0] * v.x) + m[1][1] * v.y,
                      (m[2][2] * v.z + m[2][0] * v.x) + m[2][1] * v.y);
    }

    inline Vector rotateTranslateL2P_53dda0(const Transform &t, const Vector &v)
    {
        const float(&m)[3][4] = t.matrix;
        return Vector(((m[0][2] * v.z + m[0][1] * v.y) + v.x * m[0][0]) + m[0][3],
                      ((m[1][2] * v.z + m[1][0] * v.x) + m[1][1] * v.y) + m[1][3],
                      ((m[2][2] * v.z + m[2][0] * v.x) + m[2][1] * v.y) + m[2][3]);
    }

    inline Vector rotateTranslateP2L_429520(const Transform &t, const Vector &v)
    {
        const float(&m)[3][4] = t.matrix;
        const float dx = v.x - m[0][3];
        const float dy = v.y - m[1][3];
        const float dz = v.z - m[2][3];
        return Vector((dz * m[2][0] + dy * m[1][0]) + dx * m[0][0],
                      (dz * m[2][1] + dy * m[1][1]) + dx * m[0][1],
                      (dz * m[2][2] + dy * m[1][2]) + dx * m[0][2]);
    }

    inline Vector cross_435d40(const Vector &a, const Vector &b)
    {
        return Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
    }

    // Object::setPosition_w with the world -> parent conversion
    inline void setPosition_w(Object &object, const Vector &position_w)
    {
        if (object.getAttachedTo())
            object.setPosition_p(rotateTranslateP2L_429520(object.getAttachedTo()->getTransform_o2w(), position_w));
        else
            object.setPosition_p(position_w);
    }
}

#endif
