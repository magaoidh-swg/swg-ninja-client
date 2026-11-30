// PulseDynamics.cpp -- see PulseDynamics.h.  alter read from the assembly.
#include "PulseDynamics.h"
#include "DynamicsCommon.h"
#include "Object.h"

using namespace ObjectDynamics;
using X87Math::d;
using X87Math::f;

PulseDynamics::PulseDynamics(Object *owner, float minimumSize, float maximumSize, float speed)
: SimpleDynamics(owner), m_minimumSize(minimumSize), m_maximumSize(maximumSize), m_speed(speed), m_baseScale(owner->getScale()),
  m_currentSize(1.0f), m_pulseGrowDirection(1.0f)
{
}

PulseDynamics::~PulseDynamics()
{
    if (m_owner)
        m_owner->setRecursiveScale(m_baseScale);
}

// size := size + ((time * speed) * direction)  (x87: three operations in extended precision, one float store)
float PulseDynamics::alter(float elapsedTime)
{
    if (m_owner)
    {
        m_currentSize = f(d(elapsedTime) * d(m_speed) * d(m_pulseGrowDirection) + d(m_currentSize));
        // out of range?  (fcomp min: C0 -> out;  fcomp max: C3 or C0 clear and not "equal" -> out, i.e. !(size <= max))
        if (m_currentSize < m_minimumSize || !(m_currentSize <= m_maximumSize))
        {
            // clamp(min, size, max)
            if (m_currentSize < m_minimumSize)
                m_currentSize = m_minimumSize;
            else if (m_currentSize > m_maximumSize)
                m_currentSize = m_maximumSize;
            m_pulseGrowDirection = f(d(m_pulseGrowDirection) * -1.0);
        }
        const double size = d(m_currentSize);
        const Vector scale(f(size * d(m_baseScale.x)), f(size * d(m_baseScale.y)), f(size * d(m_baseScale.z)));
        m_owner->setRecursiveScale(scale);
    }
    return SimpleDynamics::alter(elapsedTime);
}
