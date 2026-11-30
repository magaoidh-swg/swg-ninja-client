// HomingTargetAction.cpp -- see HomingTargetAction.h.
#include "HomingTargetAction.h"

#include "ClientWorld.h"
#include "CreatureController.h"
#include "HomingTargetActionTemplate.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "TimerObject.h"
#include "Transform.h"
#include "World.h"
#include "X87Precision.h"

HomingTargetAction::HomingTargetAction(const HomingTargetActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_targetCreated(false), m_target(), m_hasCreatureController(false), m_targetFraction(0.0f), m_deltaTargetFractionPerTime(1.0f)
{
}

// deletes the target watcher (the target itself dies with its timer)
HomingTargetAction::~HomingTargetAction() {}

const HomingTargetActionTemplate &HomingTargetAction::getOurTemplate() const
{
    return *static_cast<const HomingTargetActionTemplate *>(getPlaybackActionTemplate());
}

Object *HomingTargetAction::getAttacker(PlaybackScript &script) const { return script.getActor(getOurTemplate().getAttackerActorIndex()); }
Object *HomingTargetAction::getDefender(PlaybackScript &script) const { return script.getActor(getOurTemplate().getDefenderActorIndex()); }

// the attacker's controller, only when the first update found a CreatureController on it (no second cast)
CreatureController *HomingTargetAction::getAttackerController(PlaybackScript &script) const
{
    if (!m_hasCreatureController)
        return nullptr;
    Object *const attacker = getAttacker(script);
    if (!attacker)
        return nullptr;
    return static_cast<CreatureController *>(attacker->getController());
}

// the script's float variables; travel time and start fraction default to 0, the end fraction to 1
float HomingTargetAction::getTravelTime(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getTravelTimeVariable(), value) ? value : 0.0f;
}
float HomingTargetAction::getStartDistanceFraction(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getStartDistanceFractionVariable(), value) ? value : 0.0f;
}
float HomingTargetAction::getEndDistanceFraction(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getEndDistanceFractionVariable(), value) ? value : 1.0f;
}

// (end - start) / travel time, a travel time that is not positive counts as one second
float HomingTargetAction::calculateDeltaTargetFraction(const PlaybackScript &script) const
{
    const float scriptTravelTime = getTravelTime(script);
    const float travelTime = (scriptTravelTime > 0.0f) ? scriptTravelTime : 1.0f;
    const float startFraction = getStartDistanceFraction(script);
    const float endFraction = getEndDistanceFraction(script);
    const X87::Rounder r;
    return static_cast<float>(r(r(static_cast<double>(endFraction) - startFraction) / travelTime));
}

// a TimerObject living for the travel time, intangible, queued into the world
Object *HomingTargetAction::createTarget(const PlaybackScript &script) const
{
    const float timeToLive = getTravelTime(script);
    TimerObject *const target = new TimerObject(timeToLive, false);
    target->addNotification(ClientWorld::getIntangibleNotification());
    World::queueObject(target);
    return target;
}

// the target sits at attacker * (1 - fraction) + defender * fraction (1 - fraction stored as a float, the sums of the products in registers)
void HomingTargetAction::updateTargetPosition(PlaybackScript &script) const
{
    Object *const target = m_target.getPointer();
    if (!target)
        return;
    Object *const attacker = getAttacker(script);
    if (!attacker)
        return;
    Object *const defender = getDefender(script);
    if (!defender)
        return;
    const Vector defenderPosition = defender->getTransform_o2w().getPosition_p();
    const Vector attackerPosition = attacker->getTransform_o2w().getPosition_p();
    const X87::Rounder r;
    const double fraction = m_targetFraction;
    const double oneMinusFraction = static_cast<float>(r(1.0 - fraction));
    const Vector position(static_cast<float>(r(r(attackerPosition.x * oneMinusFraction) + r(defenderPosition.x * fraction))),
                          static_cast<float>(r(r(attackerPosition.y * oneMinusFraction) + r(defenderPosition.y * fraction))),
                          static_cast<float>(r(r(attackerPosition.z * oneMinusFraction) + r(defenderPosition.z * fraction))));
    target->setPosition_w(position);                                       // inline: rotateTranslate_p2l of the parent, positionChanged (slot 20)
}

bool HomingTargetAction::update(float deltaTime, PlaybackScript &script)
{
    if (m_targetCreated)
    {
        const X87::Rounder r;
        m_targetFraction = static_cast<float>(r(r(static_cast<double>(deltaTime) + 1.0) * m_targetFraction));
    }
    else
    {
        if (Object *const target = createTarget(script))
            m_target = target;                                             // new Watcher<Object>(target)
        m_targetCreated = true;
        m_targetFraction = getStartDistanceFraction(script);
        m_deltaTargetFractionPerTime = calculateDeltaTargetFraction(script);
        if (Object *const attacker = getAttacker(script))
            m_hasCreatureController = dynamic_cast<CreatureController *>(attacker->getController()) != nullptr;
    }

    // the original tests the watcher pointer (set only when a target was created) and then its target; a member Watcher that is empty in both cases behaves the same
    if (Object *const target = m_target.getPointer())
    {
        updateTargetPosition(script);
        if (CreatureController *const controller = getAttackerController(script))
            controller->setLookAtOverride(target, true);
    }
    return m_target.getPointer() != nullptr;
}
