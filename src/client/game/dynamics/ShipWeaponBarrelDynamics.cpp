// ShipWeaponBarrelDynamics.cpp -- see ShipWeaponBarrelDynamics.h.  alter read from the assembly.
#include "ShipWeaponBarrelDynamics.h"
#include "AlterResult.h"
#include "Object.h"
#include "X87Math.h"

using X87Math::d;
using X87Math::f;

ShipWeaponBarrelDynamics::ShipWeaponBarrelDynamics(Object *owner, const Transform &defaultTransform, float maxRecoilDistance, float recoilRate,
                                                   float recoilReturnRate)
: Dynamics(owner), m_defaultTransform(defaultTransform), m_maxRecoilDistance(maxRecoilDistance), m_recoilRate(recoilRate),
  m_recoilReturnRate(recoilReturnRate), m_active(false), m_recoilDistance(0.0f)
{
}

ShipWeaponBarrelDynamics::~ShipWeaponBarrelDynamics() {}

void ShipWeaponBarrelDynamics::onFired() { m_active = true; }

float ShipWeaponBarrelDynamics::alter(float time)
{
    float result = Dynamics::alter(time);
    const bool changed = m_active || m_recoilDistance > 0.0f;

    if (m_active)
    {
        // the end time stays in an x87 register (not rounded to float)
        const double recoilEndTime = (d(m_maxRecoilDistance) - d(m_recoilDistance)) / d(m_recoilRate);
        if (d(time) < recoilEndTime)
            m_recoilDistance = f(d(time) * d(m_recoilRate) + d(m_recoilDistance));
        else
        {
            m_active = false;
            time = f(d(time) - recoilEndTime);
            m_recoilDistance = m_maxRecoilDistance;
        }
    }
    if (!m_active && m_recoilDistance > 0.0f)
    {
        const float returned = f(d(m_recoilDistance) - d(time) * d(m_recoilReturnRate));
        m_recoilDistance = (0.0f < returned) ? returned : 0.0f;
    }

    if (changed)
    {
        Transform tr(m_defaultTransform);
        // tr.move_l(Vector::unitZ * -recoil): the scaled vector stays unrounded, the x and y lanes are stored as floats, the z lane is added unrounded
        const double n = d(-m_recoilDistance);
        const double ux = d(Vector::unitZ.x) * n, uy = d(Vector::unitZ.y) * n, uz = d(Vector::unitZ.z) * n;
        const Transform::matrix_t &m = tr.matrix;
        const float x = f((d(m[0][2]) * uz + d(m[0][1]) * uy) + d(m[0][0]) * ux);
        const float y = f((d(m[1][2]) * uz + d(m[1][0]) * ux) + d(m[1][1]) * uy);
        const double z = (d(m[2][2]) * uz + d(m[2][0]) * ux) + d(m[2][1]) * uy;
        tr.matrix[0][3] = f(d(tr.matrix[0][3]) + d(x));
        tr.matrix[1][3] = f(d(tr.matrix[1][3]) + d(y));
        tr.matrix[2][3] = f(d(tr.matrix[2][3]) + z);
        m_owner->setTransform_o2p(tr);
    }

    AlterResult::incorporateAlterResult(result, 0.0f);
    return result;
}
