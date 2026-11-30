// WaitForBoltAction.cpp -- see WaitForBoltAction.h.
#include "WaitForBoltAction.h"

#include "Object.h"
#include "PlaybackScript.h"
#include "Tag.h"
#include "Transform.h"
#include "WaitForBoltActionTemplate.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    const Tag   TAG_PVEL = TAG(P, V, E, L);       // 0x5056454c: the bolt speed variable
    const float cs_defaultBoltSpeed = 55.0f;
    const float cs_initialWaitDistance = 10.0f;
}

WaitForBoltAction::WaitForBoltAction(const WaitForBoltActionTemplate &actionTemplate) : PlaybackAction(&actionTemplate), m_initialized(false), m_timeRemaining(0.0f)
{
}

// nothing of its own
WaitForBoltAction::~WaitForBoltAction() {}

float WaitForBoltAction::getDefaultBoltSpeed() { return cs_defaultBoltSpeed; }

const WaitForBoltActionTemplate &WaitForBoltAction::getOurTemplate() const
{
    return *static_cast<const WaitForBoltActionTemplate *>(getPlaybackActionTemplate());
}

// the first update turns the attacker -> defender distance into a flight time (distance / bolt speed, 10 m less when the template subtracts the initial
// wait); every update counts the time down, the action ends when it is used up.  A missing attacker or defender ends it at once.
bool WaitForBoltAction::update(float deltaTime, PlaybackScript &script)
{
    const WaitForBoltActionTemplate &actionTemplate = getOurTemplate();
    Object *const attacker = script.getActor(actionTemplate.getAttackerActorIndex());
    if (!attacker)
        return false;
    Object *const defender = script.getActor(actionTemplate.getDefenderActorIndex());
    if (!defender)
        return false;

    const X87::Rounder r;
    if (!m_initialized)
    {
        const Vector a = attacker->getTransform_o2w().getPosition_p();                   // stored as floats
        const Vector d = defender->getTransform_o2w().getPosition_p();
        // x is stored as a float before it is squared, y and z stay in registers; ((z*z + y*y) + x*x), fsqrt, fstp
        const double dx = static_cast<float>(r(static_cast<double>(a.x) - d.x));
        const double dy = r(static_cast<double>(a.y) - d.y);
        const double dz = r(static_cast<double>(a.z) - d.z);
        float distance = static_cast<float>(r(std::sqrt(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)))));
        if (actionTemplate.getSubtractInitialWait())
        {
            const double reduced = r(static_cast<double>(distance) - cs_initialWaitDistance);
            distance = static_cast<float>(reduced);
            if (reduced < 0.0)
                distance = 0.0f;
        }
        float speed = 0.0f;
        if (!script.getFloatVariable(TAG_PVEL, speed))
            speed = cs_defaultBoltSpeed;
        m_initialized = true;
        m_timeRemaining = static_cast<float>(r(static_cast<double>(distance) / speed));
    }
    const double remaining = r(static_cast<double>(m_timeRemaining) - deltaTime);
    m_timeRemaining = static_cast<float>(remaining);
    return remaining > 0.0;
}
