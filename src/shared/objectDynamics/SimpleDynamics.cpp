// SimpleDynamics.cpp -- see SimpleDynamics.h.  alter read from the assembly (lane orders of the inlined/compiler-copied rotations).
#include "SimpleDynamics.h"
#include "DynamicsCommon.h"
#include "Fatal.h"
#include "Object.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

SimpleDynamics::SimpleDynamics(Object *owner)
: Dynamics(owner), m_currentVelocity(0.0f, 0.0f, 0.0f), m_movementSpace(WorldSpace)
{
}

SimpleDynamics::~SimpleDynamics()
{
}

static bool isZero(const Vector &v) { return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f; }   // compares against Vector::zero

const Vector &SimpleDynamics::getCurrentVelocity_w() const
{
    if (m_movementSpace != WorldSpace && !isZero(m_currentVelocity))
        Fatal("SimpleDynamics::getCurrentVelocity_w called when velocity is not in world space");
    return m_currentVelocity;
}

void SimpleDynamics::setCurrentVelocity_w(const Vector &v)
{
    m_movementSpace = WorldSpace;
    m_currentVelocity = v;
}

const Vector &SimpleDynamics::getCurrentVelocity_p() const
{
    if (m_movementSpace != ParentSpace && !isZero(m_currentVelocity))
        Fatal("SimpleDynamics::getCurrentVelocity_p called when velocity is not in parent space");
    return m_currentVelocity;
}

void SimpleDynamics::setCurrentVelocity_p(const Vector &v)
{
    m_movementSpace = ParentSpace;
    m_currentVelocity = v;
}

const Vector &SimpleDynamics::getCurrentVelocity_o() const
{
    if (m_movementSpace != ObjectSpace && !isZero(m_currentVelocity))
        Fatal("SimpleDynamics::getCurrentVelocity_o called when velocity is not in object space");
    return m_currentVelocity;
}

void SimpleDynamics::setCurrentVelocity_o(const Vector &v)
{
    m_movementSpace = ObjectSpace;
    m_currentVelocity = v;
}

float SimpleDynamics::alter(float time)
{
    Dynamics::alter(time);
    Object *const owner = m_owner;
    if (!owner || isZero(m_currentVelocity))
        return cms_alterNextFrame;

    // world / parent space store the scaled velocity as floats (fstp dword); the object-space case keeps the three products in x87 registers
    const Vector scaled(f(d(time) * d(m_currentVelocity.x)), f(d(time) * d(m_currentVelocity.y)), f(d(time) * d(m_currentVelocity.z)));
    switch (m_movementSpace)
    {
    case WorldSpace:
    {
        // getTransform_o2w (w2o), then with the object-to-parent transform, then Object::move_p
        const Vector inObject = rotate_p2l_571cb0(owner->getTransform_o2w(), scaled);
        owner->move_p(rotate_l2p_4361f0(owner->getTransform_o2p(), inObject));
        break;
    }
    case ParentSpace:
    {
        const Vector inObject = rotate_p2l_571cb0(owner->getTransform_o2p(), scaled);
        owner->move_p(rotate_l2p_4361f0(owner->getTransform_o2p(), inObject));
        break;
    }
    case ObjectSpace:
    {
        // inline lanes with the unrounded products a = time * v.x, b = time * v.y, c = time * v.z (same association as the copy)
        //   x = (c*m02 + b*m01) + a*m00    y = (c*m12 + a*m10) + b*m11    z = (c*m22 + a*m20) + b*m21
        const Transform &t = owner->getTransform_o2p();
        const double a = d(time) * d(m_currentVelocity.x);
        const double b = d(time) * d(m_currentVelocity.y);
        const double c = d(time) * d(m_currentVelocity.z);
        const Vector moved(f((c * d(t.matrix[0][2]) + b * d(t.matrix[0][1])) + a * d(t.matrix[0][0])),
                           f((c * d(t.matrix[1][2]) + a * d(t.matrix[1][0])) + b * d(t.matrix[1][1])),
                           f((c * d(t.matrix[2][2]) + a * d(t.matrix[2][0])) + b * d(t.matrix[2][1])));
        owner->move_p(moved);
        break;
    }
    }
    return cms_alterNextFrame;
}
