// GrenadeLobAction.cpp -- see GrenadeLobAction.h.
#include "GrenadeLobAction.h"

#include "Appearance.h"
#include "CallbackAnimationNotification.h"
#include "CellProperty.h"
#include "ClientEffectManager.h"
#include "ClientEventManager.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "CreatureObject.h"
#include "GrenadeLobActionTemplate.h"
#include "Object.h"
#include "PlaySkeletalAnimationAction.h"
#include "PlaybackScript.h"
#include "Random.h"
#include "SharedCreatureObjectTemplate.h"
#include "SkeletalAppearance2.h"
#include "Sphere.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cstring>
#include <string>

namespace
{
    const float cs_pi = 3.1415927f;                                           // 0x40490fdb
    const float cs_degree = cs_pi * 0.0055555556900799274f;                   // PI * (1/180)f
    const float cs_minPitchSpeed = cs_degree * 180.0f;
    const float cs_maxPitchSpeed = cs_degree * 720.0f;
    const float cs_oneThird = 0.333333343f;                                   // 0x3eaaaaab: the original multiplies, it does not divide by 3
    const float cs_minYawSpeed = cs_minPitchSpeed * cs_oneThird;
    const float cs_maxYawSpeed = cs_maxPitchSpeed * cs_oneThird;
    const float cs_defaultGravity = -9.8f;                                    // 0xc11ccccd
    const double cs_randomScale = 4.656612873077393e-10;                      // 0x30000000 = 2^-31: 1 / (RandomGenerator's range)
    const unsigned cs_collisionFlags = 0x1ff;                                 // ClientWorld::collide flags of (terrain .. skeletal only)

    // the CollideParameters::cms_default the original passes; ClientWorld::collide takes it as an opaque pointer (as NonTrackingProjectile does)
    struct LocalCollideParameters { int quality; int type; };
    const LocalCollideParameters cs_defaultCollideParameters = { 0, 0 };

    const CrcLowerString &explodeEventName()
    {
        static const ConstCharCrcLowerString s_name("explode");
        return s_name;
    }
    const CrcLowerString &flyEventName()
    {
        static const ConstCharCrcLowerString s_name("fly");
        return s_name;
    }

    // fild Random::random; fld max; fsub min; fmulp; fmul 2^-31; fadd min: one draw in [min, max)
    double randomInRange(const X87::Rounder &r, float minValue, float maxValue)
    {
        const double draw = static_cast<double>(Random::random());
        return r(r(r.mul(draw, r(static_cast<double>(maxValue) - minValue)) * cs_randomScale) + minValue);
    }
}

float GrenadeLobAction::getMinPitchSpeed() { return cs_minPitchSpeed; }
float GrenadeLobAction::getMaxPitchSpeed() { return cs_maxPitchSpeed; }
float GrenadeLobAction::getMinYawSpeed() { return cs_minYawSpeed; }
float GrenadeLobAction::getMaxYawSpeed() { return cs_maxYawSpeed; }

GrenadeLobAction::GrenadeLobAction(const GrenadeLobActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_state(S_setupNotification), m_xzVelocity(), m_yAcceleration(cs_defaultGravity), m_yStartVelocity(0.0f), m_yStartPosition(0.0f),
      m_accumulatedFlyTime(0.0f), m_totalFlyTime(0.0f), m_showGrenadeDuringFlight(false), m_grenade(), m_grenadeDestination(), m_grenadeDestinationCell(nullptr),
      m_explodeEffectName(nullptr), m_grenadePitchSpeed(0.0f), m_grenadeYawSpeed(0.0f), m_grenadeDeleted(false), m_animationNotification(nullptr),
      m_throwAnimationMessageName(), m_receivedThrowMessage(false)
{
}

// the effect name, the watcher and the notification go; a grenade that still flies stays (cleanup deletes it)
GrenadeLobAction::~GrenadeLobAction()
{
    delete m_explodeEffectName;
    m_explodeEffectName = nullptr;
    stopListening();
    m_grenadeDestinationCell = nullptr;
}

const GrenadeLobActionTemplate &GrenadeLobAction::getOurTemplate() const
{
    return *static_cast<const GrenadeLobActionTemplate *>(getPlaybackActionTemplate());
}

void GrenadeLobAction::stopListening()
{
    if (m_animationNotification)
    {
        m_animationNotification->removeCallback(&GrenadeLobAction::staticNotificationCallback, this);
        m_animationNotification->release();
        m_animationNotification = nullptr;
    }
}

void GrenadeLobAction::staticNotificationCallback(void *context, int channel, const CrcString &animationMessage, float)
{
    static_cast<GrenadeLobAction *>(context)->notificationCallback(channel, animationMessage);
}

// the primary channel's "throw" message (or the script's message name) releases the grenade
void GrenadeLobAction::notificationCallback(int channel, const CrcString &animationMessage)
{
    if (channel == 0 && animationMessage == m_throwAnimationMessageName)
        m_receivedThrowMessage = true;
}

// stop listening; unless the grenade is already gone, delete it -- the flying one, or the one still hanging on the attacker's hand hardpoint (detached
// first).  A missing attacker, a non-skeletal attacker or a missing hardpoint name variable leave it alone.
void GrenadeLobAction::cleanup(PlaybackScript &script)
{
    stopListening();
    if (m_grenadeDeleted)
        return;
    Object *grenade = m_grenade.getPointer();
    if (!grenade)
    {
        const GrenadeLobActionTemplate &actionTemplate = getOurTemplate();
        Object *const attacker = script.getActor(actionTemplate.getAttackerActorIndex());
        if (!attacker)
            return;
        SkeletalAppearance2 *const attackerAppearance = dynamic_cast<SkeletalAppearance2 *>(attacker->getAppearance());
        if (!attackerAppearance)
            return;
        CrcLowerString hardpointName;
        if (!actionTemplate.getHardpointName(script, hardpointName))
            return;
        grenade = attackerAppearance->findAttachedObject(hardpointName);
        if (grenade)
            attackerAppearance->detach(grenade);
    }
    delete grenade;                                                           // vtable slot 0 (1)
    m_grenadeDeleted = true;
}

bool GrenadeLobAction::getIsHit(const PlaybackScript &script) const
{
    int isHit = 0;
    script.getIntVariable(getOurTemplate().getIsHitVariable(), isHit);
    return isHit > 0;
}

// No caller in this build.
float GrenadeLobAction::getObjectRadius(const Object &object)
{
    if (const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(&object))
        if (const SharedCreatureObjectTemplate *const objectTemplate = dynamic_cast<const SharedCreatureObjectTemplate *>(creature->getObjectTemplate()))
        {
            const X87::Rounder r;
            return static_cast<float>(r(static_cast<double>(objectTemplate->getCollisionRadius()) * creature->getScaleFactor()));   // the scale factor is at +0x734
        }
    if (const Appearance *const appearance = object.getAppearance())
        return appearance->getSphere()->getRadius();                          // vtable slot 2, +0xc
    return 1.0f;
}

Vector GrenadeLobAction::createRandomVector(float minDistance, float maxDistance)
{
    const X87::Rounder r;
    const float twoPi = cs_pi + cs_pi;                                        // fld PI; fadd st0, st0; fstp (exact)
    const double draw = static_cast<double>(Random::random());
    const float yawAngle = static_cast<float>(r.mul(draw, twoPi) * cs_randomScale);   // fild; fmul 2 PI; fmul 2^-31 (exact); fstp

    Transform t;                                                              // the identity written field by field
    t.yaw_l(yawAngle);
    // rotate_l2p(Vector::unitZ) in the order: ((m[r][2] * z + m[r][1] * y) + x * m[r][0]) for each row, stored as floats
    const Vector &unitZ = Vector::unitZ;
    const double dx = static_cast<float>(r(r(r(static_cast<double>(t.matrix[0][2]) * unitZ.z) + r(static_cast<double>(t.matrix[0][1]) * unitZ.y)) + r(static_cast<double>(unitZ.x) * t.matrix[0][0])));
    const double dy = static_cast<float>(r(r(r(static_cast<double>(t.matrix[1][2]) * unitZ.z) + r(static_cast<double>(t.matrix[1][1]) * unitZ.y)) + r(static_cast<double>(t.matrix[1][0]) * unitZ.x)));
    const double dz = static_cast<float>(r(r(r(static_cast<double>(t.matrix[2][2]) * unitZ.z) + r(static_cast<double>(t.matrix[2][1]) * unitZ.y)) + r(static_cast<double>(t.matrix[2][0]) * unitZ.x)));

    const double distance = randomInRange(r, minDistance, maxDistance);       // stays in a register
    return Vector(static_cast<float>(r(dx * distance)), static_cast<float>(r(dy * distance)), static_cast<float>(r(dz * distance)));
}

Vector GrenadeLobAction::getTargetPosition(const Object &targetObject, bool)
{
    const X87::Rounder r;
    const Vector offset = createRandomVector(0.0f, 0.5f);
    const Vector targetPosition = targetObject.getTransform_o2w().getPosition_p();
    const Vector end(static_cast<float>(r(static_cast<double>(targetPosition.x) + offset.x)), static_cast<float>(r(static_cast<double>(offset.y) + targetPosition.y)),
                     static_cast<float>(r(static_cast<double>(targetPosition.z) + offset.z)));
    const CellProperty *const cell = targetObject.getParentCell();
    CollisionInfo info;                                                       // object, point, normal, time all zero
    if (ClientWorld::collide(cell, targetPosition, end, &cs_defaultCollideParameters, info, cs_collisionFlags, nullptr))
        return info.m_point;

    // nothing between the target and the offset point: drop a ray from a metre above it a kilometre down (the same CollisionInfo is reused)
    const float startY = static_cast<float>(r(static_cast<double>(end.y) + 1.0));
    const Vector dropStart(end.x, startY, end.z);
    const Vector dropEnd(end.x, static_cast<float>(r(static_cast<double>(startY) - 1000.0)), end.z);
    if (ClientWorld::collide(cell, dropStart, dropEnd, &cs_defaultCollideParameters, info, cs_collisionFlags, nullptr))
        return info.m_point;
    return dropEnd;
}

bool GrenadeLobAction::update(float deltaTime, PlaybackScript &script)
{
    for (;;)
    {
        switch (m_state)
        {
        case S_setupNotification:
            if (!m_animationNotification)
            {
                const GrenadeLobActionTemplate &actionTemplate = getOurTemplate();
                // the throw animation's PlaySkeletalAnimationAction (dynamic_cast PlaybackAction -> PlaySkeletalAnimationAction)
                PlaySkeletalAnimationAction *const animationAction =
                    dynamic_cast<PlaySkeletalAnimationAction *>(script.getAction(actionTemplate.getThrowAnimationThreadIndex(), actionTemplate.getThrowAnimationActionIndex()));
                if (!animationAction)
                    return false;
                m_animationNotification = animationAction->fetchNotification();
                std::string messageName("throw");
                if (!script.getStringVariable(actionTemplate.getThrowAnimationMessageNameVariable(), messageName))
                    return false;
                m_throwAnimationMessageName.set(messageName.c_str(), true);                           // vtable +0x10
                m_animationNotification->addCallback(&GrenadeLobAction::staticNotificationCallback, this);
            }
            // wait for an animation to be bound to the notification
            if (m_animationNotification->getChannelCount() < 1)
                return true;
            m_state = S_waitingForAnimation;
            break;

        case S_waitingForAnimation:
            // the throw message, or the end of the animation whatever its reason
            if (!m_receivedThrowMessage && !m_animationNotification->isAnimationDone(0))
                return true;
            m_state = S_initialize;
            break;

        case S_initialize:
            if (!updateUninitialized(script))
                return false;
            m_state = S_lobbing;
            return true;

        case S_lobbing:
            return updateLobbing(deltaTime);

        case S_landed:
            return updateLanded();

        default:
            return false;
        }
    }
}

// the flight is set up when the grenade leaves the hand
bool GrenadeLobAction::updateUninitialized(PlaybackScript &script)
{
    const GrenadeLobActionTemplate &actionTemplate = getOurTemplate();
    if (!script.getFloatVariable(actionTemplate.getAirTimeVariable(), m_totalFlyTime))
        return false;
    if (m_totalFlyTime <= 0.0f)                                               // test ah, 0x41 / jnp: an unordered time goes on
        return false;
    if (!script.getFloatVariable(actionTemplate.getGravitationalForceVariable(), m_yAcceleration))
        return false;
    if (m_yAcceleration >= 0.0f)                                              // test ah, 1 / je: gravity must pull down (an unordered value goes on)
        return false;

    Object *const attacker = script.getActor(actionTemplate.getAttackerActorIndex());
    if (!attacker)
        return false;
    SkeletalAppearance2 *const attackerAppearance = dynamic_cast<SkeletalAppearance2 *>(attacker->getAppearance());
    if (!attackerAppearance)
        return false;
    Object *const defender = script.getActor(actionTemplate.getDefenderActorIndex());
    if (!defender)
        return false;
    m_showGrenadeDuringFlight = attacker->getParentCell() == defender->getParentCell();

    CrcLowerString hardpointName;
    if (!actionTemplate.getHardpointName(script, hardpointName))
        return false;
    Object *grenade = attackerAppearance->findAttachedObject(hardpointName);
    if (m_showGrenadeDuringFlight)
        m_grenade = grenade;                                                  // new Watcher<Object>(grenade)
    if (!grenade)
        return false;

    m_explodeEffectName = new CrcLowerString();
    ClientEventManager::getEffectName(explodeEventName(), *grenade, *m_explodeEffectName);
    attackerAppearance->detach(grenade);

    const X87::Rounder r;
    if (m_showGrenadeDuringFlight)
    {
        grenade->addToWorld();                                                // vtable slot 2
        grenade->setParentCell(defender->getParentCell());                    // vtable slot 13
        ClientEventManager::playEvent(flyEventName(), grenade, CrcLowerString::getEmpty());
        m_grenadePitchSpeed = static_cast<float>(randomInRange(r, cs_minPitchSpeed, cs_maxPitchSpeed));
        m_grenadeYawSpeed = static_cast<float>(randomInRange(r, cs_minYawSpeed, cs_maxYawSpeed));
    }
    else
    {
        delete grenade;
        grenade = nullptr;
        m_grenadeDeleted = true;
    }

    // the hand hardpoint in the world (the attacker's object-to-world in the order)
    Transform hardpointTransform;
    if (!attackerAppearance->findHardpoint(hardpointName, hardpointTransform))                        // vtable slot 14
        return false;
    const double hx = hardpointTransform.matrix[0][3];
    const double hy = hardpointTransform.matrix[1][3];
    const double hz = hardpointTransform.matrix[2][3];
    const Transform &attackerToWorld = attacker->getTransform_o2w();
    const float startX = static_cast<float>(r(r(r(r(hz * attackerToWorld.matrix[0][2]) + r(hy * attackerToWorld.matrix[0][1])) + r(hx * attackerToWorld.matrix[0][0])) + attackerToWorld.matrix[0][3]));
    const float startY = static_cast<float>(r(r(r(r(hz * attackerToWorld.matrix[1][2]) + r(hy * attackerToWorld.matrix[1][1])) + r(hx * attackerToWorld.matrix[1][0])) + attackerToWorld.matrix[1][3]));
    const float startZ = static_cast<float>(r(r(r(r(hz * attackerToWorld.matrix[2][2]) + r(hy * attackerToWorld.matrix[2][1])) + r(hx * attackerToWorld.matrix[2][0])) + attackerToWorld.matrix[2][3]));
    m_yStartPosition = startY;
    if (m_showGrenadeDuringFlight)
        grenade->setPosition_w(Vector(startX, startY, startZ));              // inline: rotateTranslate_p2l of the parent, positionChanged (slot 20)

    const bool isHit = getIsHit(script);
    const Vector destination = getTargetPosition(*defender, isHit);
    m_grenadeDestinationCell = defender->getParentCell();
    m_grenadeDestination = destination;

    // the horizontal velocity (y cleared) and the vertical start velocity of the parabola that reaches the destination in totalFlyTime
    const double deltaZ = r(static_cast<double>(destination.z) - startZ);
    const double deltaY = r(static_cast<double>(destination.y) - startY);
    const double deltaX = r(static_cast<double>(destination.x) - startX);
    m_xzVelocity = Vector(static_cast<float>(deltaX), static_cast<float>(deltaY), static_cast<float>(deltaZ));
    const double inverseTime = r(1.0 / m_totalFlyTime);
    m_xzVelocity.y = 0.0f;
    m_xzVelocity.x = static_cast<float>(r(inverseTime * m_xzVelocity.x));
    m_xzVelocity.y = static_cast<float>(r(inverseTime * m_xzVelocity.y));
    m_xzVelocity.z = static_cast<float>(r(inverseTime * m_xzVelocity.z));
    m_yStartVelocity = static_cast<float>(r(r(deltaY / m_totalFlyTime) - r(r(static_cast<double>(m_totalFlyTime) * m_yAcceleration) * 0.5)));
    return true;
}

bool GrenadeLobAction::updateLobbing(float deltaTime)
{
    if (deltaTime <= 0.0f)                                                    // test ah, 0x41 / jnp: an unordered time goes on
        return true;

    const X87::Rounder r;
    const double remaining = r(static_cast<double>(m_totalFlyTime) - m_accumulatedFlyTime);
    const float step = (remaining < deltaTime) ? static_cast<float>(remaining) : deltaTime;
    m_accumulatedFlyTime = static_cast<float>(r(static_cast<double>(step) + m_accumulatedFlyTime));
    if (step < deltaTime)
    {
        // the flight is over: the grenade is put on its destination -- and the step below still moves it on (retail quirk)
        m_state = S_landed;
        if (!m_showGrenadeDuringFlight)
            return true;
        if (Object *const grenade = m_grenade.getPointer())
            grenade->setPosition_w(m_grenadeDestination);
    }
    if (!m_showGrenadeDuringFlight)
        return true;

    // height above the start: (2 v0 + a t) t / 2; the horizontal move of this step
    const float height = static_cast<float>(r(r(r(static_cast<double>(m_yAcceleration) * m_accumulatedFlyTime) + static_cast<double>(m_yStartVelocity) * 2.0) * m_accumulatedFlyTime) * 0.5);
    const float moveX = static_cast<float>(r(static_cast<double>(step) * m_xzVelocity.x));
    const float moveZ = static_cast<float>(r(static_cast<double>(step) * m_xzVelocity.z));
    Object *const grenade = m_grenade.getPointer();
    if (!grenade)
        return false;
    const Vector position = grenade->getTransform_o2w().getPosition_p();
    grenade->setPosition_w(Vector(static_cast<float>(r(static_cast<double>(position.x) + moveX)), static_cast<float>(r(static_cast<double>(height) + m_yStartPosition)),
                                  static_cast<float>(r(static_cast<double>(moveZ) + position.z))));

    // the spin: pitch_o / yaw_o with the whole frame time (inline: pitch_l / yaw_l, the rotation counter, slot 21)
    grenade->pitch_o(static_cast<float>(r(static_cast<double>(deltaTime) * m_grenadePitchSpeed)));
    grenade->yaw_o(static_cast<float>(r(static_cast<double>(deltaTime) * m_grenadeYawSpeed)));
    return true;
}

// the explosion at the destination (in the destination cell's space), the flying grenade is killed; always ends the action
bool GrenadeLobAction::updateLanded()
{
    if (!m_explodeEffectName)
        return false;
    if (std::strlen(m_explodeEffectName->getString()) == 0)                   // vtable slot 1
        return false;

    const X87::Rounder r;
    const Transform &cellToWorld = m_grenadeDestinationCell->getOwner().getTransform_o2w();   // CellProperty +4
    // rotate_p2l of (destination - cell position); the z difference is also used straight from the register for the z row
    const double differenceX = static_cast<float>(r(static_cast<double>(m_grenadeDestination.x) - cellToWorld.matrix[0][3]));
    const double differenceY = static_cast<float>(r(static_cast<double>(m_grenadeDestination.y) - cellToWorld.matrix[1][3]));
    const double differenceZRegister = r(static_cast<double>(m_grenadeDestination.z) - cellToWorld.matrix[2][3]);
    const double differenceZ = static_cast<float>(differenceZRegister);
    const Vector position_c(static_cast<float>(r(r(r(differenceZ * cellToWorld.matrix[2][0]) + r(differenceY * cellToWorld.matrix[1][0])) + r(differenceX * cellToWorld.matrix[0][0]))),
                            static_cast<float>(r(r(r(differenceZ * cellToWorld.matrix[2][1]) + r(differenceY * cellToWorld.matrix[1][1])) + r(differenceX * cellToWorld.matrix[0][1]))),
                            static_cast<float>(r(r(r(differenceZRegister * cellToWorld.matrix[2][2]) + r(differenceY * cellToWorld.matrix[1][2])) + r(differenceX * cellToWorld.matrix[0][2]))));

    if (m_showGrenadeDuringFlight)
    {
        Object *const grenade = m_grenade.getPointer();
        if (!grenade)
            return false;
        grenade->kill();                                                      // vtable slot 6
        m_grenadeDeleted = true;
    }
    ClientEffectManager::playClientEffect(*m_explodeEffectName, m_grenadeDestinationCell, position_c, Vector::unitY);
    return false;
}
