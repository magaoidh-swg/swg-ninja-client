// SeesawDynamics.cpp -- see SeesawDynamics.h.  realAlter read from the assembly.
#include "SeesawDynamics.h"
#include "DynamicsCommon.h"
#include "MathCommon.h"
#include "Object.h"
#include "Random.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

SeesawDynamics::SeesawDynamics(Object *owner, Type type, float seesawsPerSecond, float seesawMagnitude)
: StateDynamics(owner), m_type(type), m_seesawsPerSecond(seesawsPerSecond), m_seesawMagnitude(seesawMagnitude),
  m_dy(Random::randomReal(0.0f, SharedMath::PI_TIMES_2))
{
}

SeesawDynamics::~SeesawDynamics()
{
}

// t = (sin(sum * seesawsPerSecond) + 1) * 0.5 and angle = (mag - (-mag)) * t + (-mag) stay in extended precision; only the
// final angle is stored as a float.
void SeesawDynamics::realAlter(float elapsedTime)
{
    StateDynamics::realAlter(elapsedTime);
    Object *const owner = m_owner;
    if (!owner)
        return;

    const double sum = d(elapsedTime) + d(m_dy);
    m_dy = f(sum);
    const double negMagnitude = -d(m_seesawMagnitude);
    const double t = (X87Math::sin(sum * d(m_seesawsPerSecond)) + 1.0) * 0.5;
    const float angle = f((d(m_seesawMagnitude) - negMagnitude) * t + negMagnitude);

    owner->resetRotate_o2p();
    switch (m_type)
    {
    case T_yaw:   owner->yaw_o(angle);   break;
    case T_pitch: owner->pitch_o(angle); break;
    case T_roll:  owner->roll_o(angle);  break;
    }
}
