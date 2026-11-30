// RotationDynamics.cpp -- see RotationDynamics.h.  realAlter follows the assembly.
#include "RotationDynamics.h"
#include "DynamicsCommon.h"
#include "Object.h"
#include "Transform.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

RotationDynamics::RotationDynamics(Object *owner, const Vector &rotationsPerSecond)
: StateDynamics(owner), m_rotationsPerSecond(rotationsPerSecond), m_rotateAroundAppearanceCenter(false)
{
}

RotationDynamics::~RotationDynamics()
{
}

void RotationDynamics::setRotateAroundAppearanceCenter(bool rotateAroundAppearanceCenter)
{
    m_rotateAroundAppearanceCenter = rotateAroundAppearanceCenter;
}

void RotationDynamics::realAlter(float elapsedTime)
{
    StateDynamics::realAlter(elapsedTime);
    Object *const owner = m_owner;
    if (!owner)
        return;

    if (m_rotateAroundAppearanceCenter)
    {
        Transform t = owner->getTransform_o2p();

        // t.move_l(center): the position moves by the compiler copy of rotate_l2p, added with a float store per lane
        const Vector center = owner->getAppearanceSphereCenter();
        const Vector moved = rotate_l2p_4361f0(t, center);
        t.matrix[0][3] = f(d(t.matrix[0][3]) + d(moved.x));
        t.matrix[1][3] = f(d(t.matrix[1][3]) + d(moved.y));
        t.matrix[2][3] = f(d(t.matrix[2][3]) + d(moved.z));

        t.yaw_l(f(d(elapsedTime) * d(m_rotationsPerSecond.x)));
        t.pitch_l(f(d(elapsedTime) * d(m_rotationsPerSecond.y)));
        t.roll_l(f(d(elapsedTime) * d(m_rotationsPerSecond.z)));

        // t.move_l(-center): lanes (m*2 * -z + m*1 * -y) + m*0 * -x, i.e. Transform::rotate_l2p
        const Vector center2 = owner->getAppearanceSphereCenter();
        const Vector negCenter(-center2.x, -center2.y, -center2.z);
        const Vector back = t.rotate_l2p(negCenter);
        t.matrix[0][3] = f(d(t.matrix[0][3]) + d(back.x));      // Transform::move_p
        t.matrix[1][3] = f(d(t.matrix[1][3]) + d(back.y));
        t.matrix[2][3] = f(d(t.matrix[2][3]) + d(back.z));

        owner->setTransform_o2p(t);
        return;
    }

    owner->yaw_o(f(d(elapsedTime) * d(m_rotationsPerSecond.x)));
    owner->pitch_o(f(d(elapsedTime) * d(m_rotationsPerSecond.y)));
    owner->roll_o(f(d(elapsedTime) * d(m_rotationsPerSecond.z)));
}
