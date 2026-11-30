// Missile.cpp -- see Missile.h for the layout.
//
// x87: the expressions keep the order and the stores of the machine code (X87::Rounder models the precision control: 24 bit in the retail client, 53 bit in
// the unit tests).  A value the machine code keeps on the FPU stack is a double here, a value it stores (fstp dword) is rounded to a float.
#include "Missile.h"

#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientObject.h"
#include "ClientShipTargeting.h"
#include "ClientWorld.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "Capsule.h"
#include "ShipChassisSlotType.h"
#include "MissileManager.h"
#include "ParticleEffectAppearance.h"
#include "RenderWorld.h"
#include "ShipObject.h"
#include "ShipObjectAttachments.h"
#include "SpaceCombatExternals.h"
#include "SpatialDatabase.h"
#include "World.h"
#include "X87Precision.h"

#include <cmath>
#include <vector>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    // the static initialisers (fld 15; fmul 15; fstp) and (5 * 5)
    const float cs_countermeasureDistanceSquared = 15.0f * 15.0f;
    const float cs_targetDistanceSquared = 5.0f * 5.0f;
    const float cs_maximumLaunchTime = 2.0f;
    const float cs_unusedE8 = 25.0f;                                // 0x41c80000
    const float cs_minimumSideLengthSquared = 0.01f;
    const float cs_collisionRadius = 1.0f;                          // 0x3f800000
    const int cs_collisionQueryMask = 3;                            // SpatialDatabase::queryFor(3, ...)

    // Transform::rotate_l2p, the copy with this evaluation order: every row is (m_i2 * z + m_i0 * x) + m_i1 * y, the first one
    // (m02 * z + m01 * y) + x * m00; the sums stay on the FPU stack and are stored as floats
    Vector rotateL2P_4361f0(const Transform &t, const Vector &v)
    {
        const X87::Rounder r;
        const float(*m)[4] = t.matrix;
        const float z = F(r(r(r(D(m[2][2]) * v.z) + r(D(m[2][0]) * v.x)) + r(D(m[2][1]) * v.y)));
        const float y = F(r(r(r(D(m[1][2]) * v.z) + r(D(m[1][0]) * v.x)) + r(D(m[1][1]) * v.y)));
        const float x = F(r(r(r(D(m[0][2]) * v.z) + r(D(m[0][1]) * v.y)) + r(D(v.x) * m[0][0])));
        return Vector(x, y, z);
    }

    // the position column of a transform read as three floats (Vector(x, y, z) of +0xc / +0x1c / +0x2c)
    inline Vector positionOf(const Transform &t) { return Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]); }

    // the client effect at a point of a cell: createClientEffect (cell, position, up), execute (vtable +4), delete (vtable 0 with 1)
    void playEffectAt(const ClientEffectTemplate &effectTemplate, const CellProperty *cell, const Vector &position)
    {
        ClientEffect *const effect = effectTemplate.createClientEffect(cell, position, Vector::unitY);
        if (effect)
        {
            effect->execute();
            delete effect;
        }
    }
}

// ======================================================================================================================================

float Missile::getCountermeasureDistanceSquared() { return cs_countermeasureDistanceSquared; }
float Missile::getTargetDistanceSquared() { return cs_targetDistanceSquared; }

Missile::Missile(int missileId, int missileTypeId, Object *targetObject, const NetworkId &source, const Transform &sourceLocation_w, const Vector &targetPosition_w,
                 int impactTime, float speed, const AppearanceTemplate *missileAppearance, const AppearanceTemplate *trailAppearance, const ClientEffectTemplate *fireEffect,
                 const ClientEffectTemplate *hitEffect, const ClientEffectTemplate *countermeasureEffect, bool foundLauncher, int targetComponent)
    : Object(),
      m_missileId(missileId),
      m_missileTypeId(missileTypeId),
      m_state(foundLauncher ? S_launch : S_tracking),   // sete: a missile without a launcher hardpoint starts homing at once
      m_target(targetObject),
      m_targetPosition_w(targetPosition_w),
      m_timeToImpact(static_cast<float>(impactTime)),   // fild, fst dword
      m_impactTime(impactTime),
      m_launchTime(0.0f),
      m_speed(speed),
      m_velocity_w(0.0f, 0.0f, 0.0f),
      m_launchVelocity_w(0.0f, 0.0f, 0.0f),
      m_unusedE8(cs_unusedE8),
      m_trail(new Object()),                              // operator new 0xa0 + Object::Object
      m_hitEffect(hitEffect),
      m_countermeasureEffect(countermeasureEffect),
      m_previousSide(Vector::randomUnit()),               // two draws of the global generator
      m_targetComponent(targetComponent),
      m_source(source)
{
    // fild impactTime; fmul 0.5 (exact) ; fcomp 2.0: the smaller of the two (2 when equal or unordered)
    const float halfImpactTime = F(static_cast<double>(impactTime) * 0.5);
    m_launchTime = (static_cast<double>(impactTime) * 0.5 < D(cs_maximumLaunchTime)) ? halfImpactTime : cs_maximumLaunchTime;

    if (m_hitEffect)
        m_hitEffect->fetch();
    if (m_countermeasureEffect)
        m_countermeasureEffect->fetch();

    if (missileAppearance)
        setAppearance(missileAppearance->createAppearance());

    // the inline setTransform_o2p: the transform is copied, then positionAndRotationChanged(false, old position) (vtable +0x58)
    setTransform_o2p(sourceLocation_w);

    // the launch velocity: the K axis of the launcher at the missile's speed
    {
        const Vector velocity = computeLaunchVelocity(getTransform_o2p(), speed);
        m_launchVelocity_w = velocity;
        m_velocity_w = velocity;
    }

    // the trail: a child object at the launcher with the trail appearance; its particles must not restart when the trail leaves the world
    Object *const trail = m_trail.getPointer();
    trail->setTransform_o2p(sourceLocation_w);
    if (trailAppearance)
    {
        trail->setAppearance(trailAppearance->createAppearance());
        ParticleEffectAppearance *const particleEffectAppearance = ParticleEffectAppearance::asParticleEffectAppearance(trail->getAppearance());
        if (particleEffectAppearance)
            particleEffectAppearance->setRestartOnRemoveFromWorld(false);
    }
    else
        SpaceCombatExternals::unimplemented("Missile: a missile type without a trail appearance (the original dereferences NULL); the trail stays empty");
    addChildObject_p(trail);
    RenderWorld::addObjectNotifications(*trail);
    trail->addNotification(ClientWorld::getIntangibleNotification());

    // the fire effect where the missile starts (the object to parent position, Vector::unitY up)
    if (fireEffect)
        playEffectAt(*fireEffect, getParentCell(), getPosition_p());
}

Missile::~Missile()
{
    MissileManager::removeMissile(m_missileId);
    if (m_hitEffect)
        m_hitEffect->release();
    if (m_countermeasureEffect)
        m_countermeasureEffect->release();
    if (m_trail.getPointer())
    {
        removeTrail();
        if (m_trail.getPointer())
            m_trail = static_cast<Object *>(0);
    }
}

// nothing (the missile flies on until it is close to the target position or out of time)
void Missile::hitTarget()
{
}

// home on the countermeasure.  The watcher is assigned whatever comes in: MissileManager passes the last countermeasure
// launched, NULL when none was (an unknown countermeasure type), and the missile then has no target object (its target position stays where it was)
void Missile::countermeasure(Object *countermeasureObject)
{
    m_state = S_countermeasured;
    m_target = countermeasureObject;
}

// ret, no argument; MissileManager when the missile has no target object to launch the countermeasures from: flies on like a miss
void Missile::countermeasure()
{
    m_state = S_noTarget;
}

void Missile::missTarget()
{
    m_state = S_noTarget;
}

void Missile::playHitEffect() const
{
    if (m_hitEffect)
        playEffectAt(*m_hitEffect, getParentCell(), getPosition_p());
}

void Missile::playCountermeasureEffect() const
{
    if (m_countermeasureEffect)
        playEffectAt(*m_countermeasureEffect, getParentCell(), getPosition_p());
}

bool Missile::isCloseToTarget() const
{
    return isCloseToTarget(getTransform_o2w(), m_targetPosition_w);
}

// (dz * dz + dy * dy) + dx * dx < 25 with dx stored as a float and dy / dz on the FPU stack
bool Missile::isCloseToTarget(const Transform &transform_o2w, const Vector &targetPosition_w)
{
    const X87::Rounder r;
    const Vector position = positionOf(transform_o2w);
    const float dx = F(r(D(targetPosition_w.x) - position.x));
    const double dy = r(D(targetPosition_w.y) - position.y);
    const double dz = r(D(targetPosition_w.z) - position.z);
    const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(D(dx) * dx));
    return distanceSquared < D(cs_targetDistanceSquared);   // test ah, 5; jp: unordered is "not close"
}

// unitZ * speed (three float products), then with the object to parent transform
Vector Missile::computeLaunchVelocity(const Transform &transform_o2p, float speed)
{
    const Vector scaled(F(D(Vector::unitZ.x) * speed), F(D(Vector::unitZ.y) * speed), F(D(speed) * Vector::unitZ.z));
    return rotateL2P_4361f0(transform_o2p, scaled);
}

void Missile::removeTrail()
{
    Object *const trail = m_trail.getPointer();
    if (!trail)
        return;
    if (!World::isValid())                                // while the world shuts down the trail goes with the missile
        return;
    trail->detachFromObjectKeepCell();
    ParticleEffectAppearance *const particleEffectAppearance = ParticleEffectAppearance::asParticleEffectAppearance(trail->getAppearance());
    if (particleEffectAppearance)
        particleEffectAppearance->setEnabled(false);      // the particles die out on their own
    if (m_trail.getPointer())
        m_trail = static_cast<Object *>(0);
}

void Missile::explode(bool hit)
{
    if (hit)
    {
        playHitEffect();
        removeTrail();
    }
    else
    {
        playCountermeasureEffect();
        removeTrail();
    }
    kill();                                               // vtable +0x18
}

void Missile::computeVelocity(Vector &velocity, float &speedOut) const
{
    computeVelocity(getTransform_o2w(), m_targetPosition_w, m_timeToImpact, m_speed, m_previousSide, velocity, speedOut);
}

// the arithmetic
void Missile::computeVelocity(const Transform &transform_o2w, const Vector &targetPosition_w, float timeToImpact, float speed, const Vector &previousSide,
                              Vector &velocity, float &speedOut)
{
    const X87::Rounder r;
    // fcomp 0; test ah, 0x41; jnp: nothing when the time to impact is negative or zero (an unordered time goes on)
    if (timeToImpact < 0.0f || timeToImpact == 0.0f)
        return;

    const Vector position = positionOf(transform_o2w);
    const double dx = r(D(targetPosition_w.x) - position.x);
    const double dy = r(D(targetPosition_w.y) - position.y);
    const float dz = F(r(D(targetPosition_w.z) - position.z));
    // fdivr 1.0; fst [inverse]: x is multiplied with the unrounded quotient, y and z with the stored float
    const double inverse = r(1.0 / D(timeToImpact));
    const float inverseFloat = F(inverse);
    velocity.x = F(r(inverse * dx));
    velocity.y = F(r(dy * D(inverseFloat)));
    velocity.z = F(r(D(dz) * inverseFloat));

    // (y * y + z * z) + x * x, stored as a float
    const float magnitudeSquared = F(r(r(r(D(velocity.y) * velocity.y) + r(D(velocity.z) * velocity.z)) + r(D(velocity.x) * velocity.x)));
    const double speedSquared = r(D(speed) * speed);
    // fcompp; test ah, 5; jp: only a velocity slower than the missile's speed is widened
    if (!(D(magnitudeSquared) < speedSquared))
    {
        speedOut = F(r.sqrt(r.e(D(magnitudeSquared))).v);
        return;
    }

    // a side direction: velocity x previousSide; when that is (nearly) parallel, J x velocity, then K x velocity
    Vector side;
    {
        const Vector &p = previousSide;
        const float sx = F(r(r(D(velocity.z) * p.y) - r(D(p.z) * velocity.y)));
        const float sy = F(r(r(D(p.z) * velocity.x) - r(D(velocity.z) * p.x)));
        const double szFull = r(r(D(p.x) * velocity.y) - r(D(velocity.x) * p.y));
        const float sz = F(szFull);
        // fst [z]; fmul [z]: the unrounded z times the stored z, then + y * y + x * x
        const double lengthSquared = r(r(r(szFull * D(sz)) + r(D(sy) * sy)) + r(D(sx) * sx));
        side = Vector(sx, sy, sz);
        if (lengthSquared < D(cs_minimumSideLengthSquared))
        {
            const Transform &o2w = transform_o2w;
            const Vector j = o2w.getLocalFrameJ_p();
            const auto cross = [&r](const Vector &a, const Vector &v) {
                // the Vector(x, y, z) arguments: z = a.x * v.y - a.y * v.x, y = a.z * v.x - a.x * v.z, x = a.y * v.z - a.z * v.y
                const float z = F(r(r(D(a.x) * v.y) - r(D(a.y) * v.x)));
                const float y = F(r(r(D(a.z) * v.x) - r(D(a.x) * v.z)));
                const float x = F(r(r(D(a.y) * v.z) - r(D(a.z) * v.y)));
                return Vector(x, y, z);
            };
            const Vector jSide = cross(j, velocity);
            const double jLengthSquared = r(r(r(D(jSide.y) * jSide.y) + r(D(jSide.x) * jSide.x)) + r(D(jSide.z) * jSide.z));
            side = jSide;
            if (jLengthSquared < D(cs_minimumSideLengthSquared))
                side = cross(o2w.getLocalFrameK_p(), velocity);
        }
    }
    side.normalize();

    // the perpendicular part that brings the length up to the speed: sqrt(speed * speed - |v|^2), kept on the FPU stack
    const double perpendicular = r.sqrt(r.e(r(r(D(speed) * speed) - magnitudeSquared))).v;
    const Vector add(F(r(D(side.x) * perpendicular)), F(r(D(side.y) * perpendicular)), F(r(D(side.z) * perpendicular)));
    velocity.x = F(r(D(add.x) + velocity.x));           // operator
    velocity.y = F(r(D(add.y) + velocity.y));
    velocity.z = F(r(D(add.z) + velocity.z));
    speedOut = speed;
}

bool Missile::avoidObstacles(Vector &velocity, float speed) const
{
    const X87::Rounder r;
    const Object *const target = m_target.getPointer();
    Vector end_w;
    if (target)
        end_w = positionOf(target->getTransform_o2w());
    else
    {
        // the point the missile reaches in the remaining time: (time * velocity) + position, the products stored as floats
        const Vector step(F(r(D(m_timeToImpact) * velocity.x)), F(r(D(m_timeToImpact) * velocity.y)), F(r(D(m_timeToImpact) * velocity.z)));
        const Vector position = positionOf(getTransform_o2w());
        end_w = Vector(F(r(D(position.x) + step.x)), F(r(D(position.y) + step.y)), F(r(D(position.z) + step.z)));
    }

    Vector hit_w(0.0f, 0.0f, 0.0f);
    const float radius = getAppearanceSphereRadius();     // passed as a float
    if (!SpaceCombatExternals::hooks().sweepSphere(getTransform_o2w(), radius, velocity, end_w, hit_w, target, false))
        return false;

    const Vector position = positionOf(getTransform_o2w());
    Vector toHit(F(r(D(hit_w.x) - position.x)), F(r(D(hit_w.y) - position.y)), F(r(D(hit_w.z) - position.z)));
    static_cast<void>(toHit.approximateNormalize());
    velocity.x = F(r(D(toHit.x) * speed));
    velocity.y = F(r(D(toHit.y) * speed));
    velocity.z = F(r(D(toHit.z) * speed));
    return true;
}

bool Missile::checkForCollision(float elapsedTime) const
{
    const Capsule capsule = makeCollisionCapsule(positionOf(getTransform_o2w()), m_velocity_w, elapsedTime);

    SpatialDatabase *const database = CollisionWorld::getDatabase();
    if (!database)
        return false;
    ColliderList results;
    database->queryFor(cs_collisionQueryMask, CellProperty::getWorldCellProperty(), true, capsule, results);
    const Object *const source = m_source.getObject();
    for (size_t i = 0; i < results.size(); ++i)
    {
        const Object *const owner = results[i] ? &results[i]->getOwner() : 0;   // CollisionProperty +4
        if (owner != source && owner != m_target.getPointer())
            return true;
    }
    return false;
}

// the capsule of this frame's movement
Capsule Missile::makeCollisionCapsule(const Vector &position, const Vector &velocity_w, float elapsedTime)
{
    const X87::Rounder r;
    // this frame's movement: elapsed * velocity (z, y, x evaluated, stored as floats)
    const Vector delta(F(r(D(elapsedTime) * velocity_w.x)), F(r(D(elapsedTime) * velocity_w.y)), F(r(D(elapsedTime) * velocity_w.z)));
    // (delta + position), every sum stored
    const Vector end(F(r(D(delta.x) + position.x)), F(r(D(delta.y) + position.y)), F(r(D(delta.z) + position.z)));
    // (z * z + x * x) + y * y on the FPU stack, fsqrt; the length is stored, the comparison uses the register
    const double length = r.sqrt(r.e(r(r(r(D(delta.z) * delta.z) + r(D(delta.x) * delta.x)) + r(D(delta.y) * delta.y)))).v;
    const float lengthFloat = F(length);
    Vector normal(Vector::zero);
    if (length > 0.0)                                     // test ah, 0x41; jne: negative, zero and unordered lengths give the zero normal
    {
        // delta * (1 / length): z with the unrounded reciprocal, y and x with the stored float
        const double inverse = r(1.0 / D(lengthFloat));
        const float inverseFloat = F(inverse);
        normal = Vector(F(r(D(inverseFloat) * delta.x)), F(r(D(inverseFloat) * delta.y)), F(r(inverse * D(delta.z))));
    }
    return Capsule(position, end, cs_collisionRadius, normal, lengthFloat);
}

// the common tail: move by elapsed * velocity, face along the velocity, count the time to impact down
void Missile::moveAlongVelocity(float elapsedTime)
{
    const X87::Rounder r;
    const Vector delta(F(r(D(elapsedTime) * m_velocity_w.x)), F(r(D(elapsedTime) * m_velocity_w.y)), F(r(D(elapsedTime) * m_velocity_w.z)));
    {
        const Vector position = positionOf(getTransform_o2w());
        const Vector newPosition_w(F(r(D(position.x) + delta.x)), F(r(D(position.y) + delta.y)), F(r(D(position.z) + delta.z)));
        // attached: the parent's rotateTranslate_p2l and the inline setPosition_p; else (setPosition_p)
        setPosition_w(newPosition_w);
    }
    if (m_velocity_w.x != Vector::zero.x || m_velocity_w.y != Vector::zero.y || m_velocity_w.z != Vector::zero.z)
    {
        const Vector position = positionOf(getTransform_o2w());
        lookAt_w(Vector(F(r(D(position.x) + m_velocity_w.x)), F(r(D(position.y) + m_velocity_w.y)), F(r(D(position.z) + m_velocity_w.z))));
    }
    m_timeToImpact = F(r(D(m_timeToImpact) - elapsedTime));
}

float Missile::alter(float elapsedTime)
{
    const X87::Rounder r;

    // the target position follows the target: the targeted component of a ship, else the target's origin.  A ship whose component has no
    // position keeps the old target position.
    if (Object *const target = m_target.getPointer())
    {
        ClientObject *const targetClientObject = target->asClientObject();                     // vtable +0x40
        ShipObject *const targetShip = targetClientObject ? targetClientObject->asShipObject() : 0;   // vtable +0x74
        if (targetShip && m_targetComponent != static_cast<int>(ShipChassisSlotType::SCST_invalid))
        {
            Vector componentPosition_w(0.0f, 0.0f, 0.0f);
            if (targetShip->getShipObjectAttachments().getFirstComponentPosition_w(m_targetComponent, componentPosition_w))
                m_targetPosition_w = componentPosition_w;
        }
        else
            m_targetPosition_w = positionOf(target->getTransform_o2w());
    }

    switch (m_state)
    {
    case S_launch:
        {
            // the launch velocity blends into the homing velocity: f = 1 - launchTime / 2 (on the FPU stack)
            Vector homing(0.0f, 0.0f, 0.0f);
            float speed = 0.0f;
            computeVelocity(homing, speed);
            const double f = r(1.0 - r(D(m_launchTime) / cs_maximumLaunchTime));
            m_velocity_w.x = F(r(r(r(D(homing.x) - m_launchVelocity_w.x) * f) + m_launchVelocity_w.x));
            m_velocity_w.y = F(r(r(r(D(homing.y) - m_launchVelocity_w.y) * f) + m_launchVelocity_w.y));
            m_velocity_w.z = F(r(r(r(D(homing.z) - m_launchVelocity_w.z) * f) + m_launchVelocity_w.z));
            m_launchTime = F(r(D(m_launchTime) - elapsedTime));
            // test ah, 0x41; jp: tracking when the launch time is negative or zero
            if ((m_launchTime < 0.0f) != (m_launchTime == 0.0f))
                m_state = S_tracking;
        }
        break;

    case S_tracking:
        // fld elapsed; fcomp [timeToImpact]; test ah, 1; je: out of time (an unordered comparison sets C0 and keeps flying)
        if (isCloseToTarget() || elapsedTime >= m_timeToImpact)
        {
            removeTrail();
            playHitEffect();
            kill();                                       // vtable +0x18
            Object *const target = m_target.getPointer();
            if (target == ShipObject::getPlayerContainingShip())
                ClientShipTargeting::onPlayerShipHit(target);
            return Object::alter(elapsedTime);
        }
        {
            float speed = 0.0f;
            computeVelocity(m_velocity_w, speed);
            avoidObstacles(m_velocity_w, speed);
        }
        break;

    case S_noTarget:
        if (checkForCollision(elapsedTime))
        {
            removeTrail();
            playHitEffect();
            kill();
            return Object::alter(elapsedTime);
        }
        break;

    case S_countermeasured:
        {
            const Vector position = positionOf(getTransform_o2w());
            const float dx = F(r(D(m_targetPosition_w.x) - position.x));
            const double dy = r(D(m_targetPosition_w.y) - position.y);
            const double dz = r(D(m_targetPosition_w.z) - position.z);
            const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(D(dx) * dx));
            // test ah, 0x41; jnp: within 15 m (or exactly at it) the countermeasure took it; out of time as well
            const bool atCountermeasure = (distanceSquared < D(cs_countermeasureDistanceSquared)) != (distanceSquared == D(cs_countermeasureDistanceSquared));
            if (atCountermeasure || elapsedTime >= m_timeToImpact)
            {
                explode(false);
                return Object::alter(elapsedTime);
            }
            float speed = 0.0f;
            computeVelocity(m_velocity_w, speed);
            if (checkForCollision(elapsedTime))
            {
                explode(true);
                return Object::alter(elapsedTime);
            }
        }
        break;

    default:
        break;
    }

    moveAlongVelocity(elapsedTime);
    static_cast<void>(Object::alter(elapsedTime));        // fstp st(0): the base result is dropped
    return 0.0f;                                          // alter again next frame
}
