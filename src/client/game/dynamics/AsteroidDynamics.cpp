// AsteroidDynamics.cpp -- see AsteroidDynamics.h.  alter read from the assembly.
#include "AsteroidDynamics.h"
#include "Object.h"
#include "X87Math.h"

using X87Math::d;
using X87Math::f;

AsteroidDynamics::AsteroidDynamics(Object *owner, const Vector &velocity_w, const Vector &rotationsPerSecond)
: SimpleDynamics(owner), m_rotationsPerSecond(rotationsPerSecond), m_ignoreFirstFrame(true)
{
    setCurrentVelocity_w(velocity_w);
}

AsteroidDynamics::~AsteroidDynamics() {}

float AsteroidDynamics::alter(float time)
{
    if (m_ignoreFirstFrame)
    {
        // the first alter carries the time since the object was created: ignored
        m_ignoreFirstFrame = false;
        return 0.0f;
    }
    Object *const owner = m_owner;
    if (owner)
    {
        SimpleDynamics::alter(time);   // the result is discarded
        owner->yaw_o(f(d(time) * d(m_rotationsPerSecond.x)));
        owner->pitch_o(f(d(time) * d(m_rotationsPerSecond.y)));
        owner->roll_o(f(d(time) * d(m_rotationsPerSecond.z)));
    }
    return 0.0f;
}
