// StateDynamics.cpp -- see StateDynamics.h.  All behaviour read from the assembly.
#include "StateDynamics.h"
#include "DynamicsCommon.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

StateDynamics::StateDynamics(Object *owner)
: Dynamics(owner), m_state(S_off), m_timerDuration(5.0f), m_timerElapsed(0.0f)
{
}

StateDynamics::~StateDynamics()   // vptr reset + Dynamics::~Dynamics
{
}

void StateDynamics::setState(bool on)
{
    m_timerElapsed = 0.0f;
    m_state = on ? S_offToOn : S_onToOff;
}

void StateDynamics::realAlter(float)
{
}

// The timer update keeps the unrounded sum (fst + fcomp on the same x87 register): the compare uses the extended value, the stored
// elapsed time is the float rounding of it.
float StateDynamics::alter(float time)
{
    Dynamics::alter(time);
    if (!m_owner)
        return cms_alterNextFrame;

    switch (m_state)
    {
    case S_offToOn:
    {
        const double sum = d(time) + d(m_timerElapsed);
        m_timerElapsed = f(sum);
        if (sum >= d(m_timerDuration))   // not C0 after fcomp (C0 = less or unordered)
        {
            m_timerElapsed = 0.0f;
            m_state = S_on;
            realAlter(time);
            return cms_alterNextFrame;
        }
        const double ratio = (m_timerDuration != 0.0f) ? d(m_timerElapsed) / d(m_timerDuration) : 0.0;
        realAlter(f(ratio * d(time)));
        return cms_alterNextFrame;
    }
    case S_on:
        realAlter(time);
        return cms_alterNextFrame;
    case S_onToOff:
    {
        const double sum = d(time) + d(m_timerElapsed);
        m_timerElapsed = f(sum);
        if (sum >= d(m_timerDuration))
        {
            m_timerElapsed = 0.0f;
            m_state = S_off;
            return cms_alterNextFrame;
        }
        const double ratio = (m_timerDuration != 0.0f) ? (d(m_timerDuration) - d(m_timerElapsed)) / d(m_timerDuration) : 0.0;
        realAlter(f(ratio * d(time)));
        return cms_alterNextFrame;
    }
    case S_off:
    default:
        break;
    }
    return cms_alterNextFrame;
}
