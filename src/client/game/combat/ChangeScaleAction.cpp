// ChangeScaleAction.cpp -- see ChangeScaleAction.h.
#include "ChangeScaleAction.h"

#include "ChangeScaleActionTemplate.h"
#include "CreatureObject.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "Vector.h"
#include "X87Precision.h"

namespace
{
    const float cs_defaultDuration = 0.5f;   // 0x3f000000 stored into +0x14 before the variable is read
}

ChangeScaleAction::ChangeScaleAction(const ChangeScaleActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_initialized(false), m_scaleRate(1.0f), m_elapsedTime(0.0f), m_duration(1.0f), m_baseScale(1.0f)
{
}

ChangeScaleAction::~ChangeScaleAction() {}

const ChangeScaleActionTemplate &ChangeScaleAction::getOurTemplate() const
{
    return *static_cast<const ChangeScaleActionTemplate *>(getPlaybackActionTemplate());
}

// false (and the action ends) when the actor is not a creature, a variable is missing (the original only builds the four letter tag text for a debug
// warning that the release build drops) or the duration / target scale is not positive.  The default duration 0.5 is written before the variable is read, so a
// failed read leaves it there.
bool ChangeScaleAction::initialize(PlaybackScript &script)
{
    const ChangeScaleActionTemplate &actionTemplate = getOurTemplate();
    CreatureObject *const creature = dynamic_cast<CreatureObject *>(script.getActor(actionTemplate.getActorIndex()));   // Object -> CreatureObject
    if (!creature)
        return false;
    const float currentScale = creature->getScaleFactor();                                // +0x734

    m_duration = cs_defaultDuration;
    if (!script.getFloatVariable(actionTemplate.getTimeDurationVariable(), m_duration))
        return false;
    if (m_duration <= 0.0f)                                                                 // test ah, 0x41 / jp: an unordered duration goes on
        return false;

    float targetScale = 1.0f;
    if (!script.getFloatVariable(actionTemplate.getTargetScaleVariable(), targetScale))
        return false;
    if (targetScale <= 0.0f)
        return false;

    const X87::Rounder r;
    double change = 0.0;                                                                    // fld 0.0 before the switch: the value of the other blend modes
    switch (static_cast<int>(actionTemplate.getBlendMode()))
    {
    case 0:
        m_baseScale = currentScale;
        change = r(static_cast<double>(targetScale) - currentScale);
        break;
    case 1:
        m_baseScale = targetScale;
        change = r(static_cast<double>(currentScale) - targetScale);
        break;
    default:
        break;
    }
    m_elapsedTime = 0.0f;
    m_scaleRate = static_cast<float>(r(change / m_duration));
    return true;
}

bool ChangeScaleAction::update(float deltaTime, PlaybackScript &script)
{
    if (!m_initialized)
    {
        if (!initialize(script))
            return false;
        m_initialized = true;
    }
    else
    {
        Object *const actor = script.getActor(getOurTemplate().getActorIndex());
        if (!actor)
            return false;
        const X87::Rounder r;
        const float elapsed = static_cast<float>(r(static_cast<double>(deltaTime) + m_elapsedTime));
        m_elapsedTime = (m_duration < elapsed) ? m_duration : elapsed;
        const float scale = static_cast<float>(r(r(static_cast<double>(m_elapsedTime) * m_scaleRate) + m_baseScale));
        actor->setScale(Vector(scale, scale, scale));
    }
    return m_elapsedTime < m_duration;
}
