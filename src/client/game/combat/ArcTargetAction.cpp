// ArcTargetAction.cpp -- see ArcTargetAction.h.
#include "ArcTargetAction.h"

#include "Appearance.h"
#include "ArcTargetActionTemplate.h"
#include "ClientWorld.h"
#include "CreatureController.h"
#include "Extent.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "Random.h"
#include "SimpleDynamics.h"
#include "Sphere.h"
#include "TimerObject.h"
#include "Transform.h"
#include "World.h"
#include "X87Precision.h"

ArcTargetAction::ArcTargetAction(const ArcTargetActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_targetCreated(false), m_target(), m_hasCreatureController(false)
{
}

// deletes the target watcher
ArcTargetAction::~ArcTargetAction() {}

const ArcTargetActionTemplate &ArcTargetAction::getOurTemplate() const
{
    return *static_cast<const ArcTargetActionTemplate *>(getPlaybackActionTemplate());
}

Object *ArcTargetAction::getAttacker(PlaybackScript &script) const { return script.getActor(getOurTemplate().getAttackerActorIndex()); }
Object *ArcTargetAction::getDefender(PlaybackScript &script) const { return script.getActor(getOurTemplate().getDefenderActorIndex()); }

CreatureController *ArcTargetAction::getAttackerController(PlaybackScript &script) const
{
    if (!m_hasCreatureController)
        return nullptr;
    Object *const attacker = getAttacker(script);
    if (!attacker)
        return nullptr;
    return static_cast<CreatureController *>(attacker->getController());
}

// the script's float variables, 0 when missing
float ArcTargetAction::getArcTime(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getArcTimeVariable(), value) ? value : 0.0f;
}
float ArcTargetAction::getArcDistanceMultiple(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getArcDistanceMultipleVariable(), value) ? value : 0.0f;
}
float ArcTargetAction::getArcHeightMultiple(const PlaybackScript &script) const
{
    float value = 0.0f;
    return script.getFloatVariable(getOurTemplate().getArcHeightMultipleVariable(), value) ? value : 0.0f;
}

// the arc target.  side = defender J x (defender - attacker) normalised (sphere centres), flipped when Random::random % 101 > 50; the target starts at
// defender sphere centre + J * height - side * distance / 2 and moves at side * distance / arcTime, where height and distance are the template's multiples of
// the defender's extent radius.  Every product, sum and difference is rounded as the x87 code does (floats where it stores, registers elsewhere).
Object *ArcTargetAction::createTarget(PlaybackScript &script) const
{
    Object *const attacker = getAttacker(script);
    if (!attacker)
        return nullptr;
    Object *const defender = getDefender(script);
    if (!defender)
        return nullptr;

    const X87::Rounder r;
    const Vector defenderCenter = defender->getAppearanceSphereCenter_w();
    const Vector attackerCenter = attacker->getAppearanceSphereCenter_w();
    Vector direction(static_cast<float>(r(static_cast<double>(defenderCenter.x) - attackerCenter.x)),
                     static_cast<float>(r(static_cast<double>(defenderCenter.y) - attackerCenter.y)),
                     static_cast<float>(r(static_cast<double>(defenderCenter.z) - attackerCenter.z)));
    direction.normalize();

    const Vector j = defender->getTransform_o2w().getLocalFrameJ_p();                     // (+4, +0x14, +0x24) through Vector's constructor
    Vector side(static_cast<float>(r(r(static_cast<double>(j.y) * direction.z) - r(static_cast<double>(j.z) * direction.y))),
                static_cast<float>(r(r(static_cast<double>(j.z) * direction.x) - r(static_cast<double>(direction.z) * j.x))),
                static_cast<float>(r(r(static_cast<double>(direction.y) * j.x) - r(static_cast<double>(j.y) * direction.x))));
    if (Random::random() % 101 > 50)                                                       // cdq; idiv 0x65; cmp edx, 0x32
        side = Vector(-side.x, -side.y, -side.z);

    const float arcTime = getArcTime(script);
    if (arcTime <= 0.0f)                                                                   // test ah, 0x41 / jp: an unordered time goes on
        return nullptr;
    const Appearance *const appearance = defender->getAppearance();
    if (!appearance)
        return nullptr;
    const Extent *const extent = appearance->getExtent();                                 // vtable slot 5
    if (!extent)
        return nullptr;
    const double radius = extent->getSphere().getRadius();                                 // +0x14

    const double sideDistance = r(getArcDistanceMultiple(script) * radius);                // fst dword: the float copy is used for the offset below
    const float sideDistanceFloat = static_cast<float>(sideDistance);
    const double speed = static_cast<float>(r(sideDistance / arcTime));
    const Vector velocity(static_cast<float>(r(side.x * speed)), static_cast<float>(r(side.y * speed)), static_cast<float>(r(side.z * speed)));

    const double height = r(getArcHeightMultiple(script) * radius);
    const double heightJx = static_cast<float>(r(height * j.x));
    const double heightJy = static_cast<float>(r(static_cast<double>(j.y) * height));
    const double heightJz = static_cast<float>(r(static_cast<double>(j.z) * height));
    Vector start(static_cast<float>(r(heightJx + defenderCenter.x)), static_cast<float>(r(defenderCenter.y + heightJy)),
                 static_cast<float>(r(defenderCenter.z + heightJz)));
    const double half = r(sideDistanceFloat * 0.5);
    const Vector offset(static_cast<float>(r(half * side.x)), static_cast<float>(r(side.y * half)), static_cast<float>(r(side.z * half)));
    start = Vector(static_cast<float>(r(static_cast<double>(start.x) - offset.x)), static_cast<float>(r(static_cast<double>(start.y) - offset.y)),
                   static_cast<float>(r(static_cast<double>(start.z) - offset.z)));

    TimerObject *const target = new TimerObject(arcTime, false);
    target->addNotification(ClientWorld::getIntangibleNotification());
    target->setPosition_w(start);                                                          // when the new object is attached to a parent
    SimpleDynamics *const dynamics = new SimpleDynamics(target);
    dynamics->setCurrentVelocity_w(velocity);
    target->setDynamics(dynamics);
    World::queueObject(target);
    return target;
}

bool ArcTargetAction::update(float, PlaybackScript &script)
{
    if (!m_targetCreated)
    {
        if (Object *const target = createTarget(script))
            m_target = target;
        m_targetCreated = true;
        if (Object *const attacker = getAttacker(script))
            m_hasCreatureController = dynamic_cast<CreatureController *>(attacker->getController()) != nullptr;
    }
    if (Object *const target = m_target.getPointer())
        if (CreatureController *const controller = getAttackerController(script))
            controller->setLookAtOverride(target, true);
    return m_target.getPointer() != nullptr;
}
