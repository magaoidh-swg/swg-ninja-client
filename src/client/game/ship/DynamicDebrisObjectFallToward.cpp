// DynamicDebrisObjectFallToward.cpp -- DynamicDebrisObject: the "fall toward" part of alter.  A piece drifting near a capital ship or a station is pulled
// toward that ship's long axis and explodes when it hits the ship; a piece that flies into the box of the player's ship bounces off it with a hit effect.
#include "DynamicDebrisObject.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "BoxExtent.h"
#include "ClientEffect.h"
#include "ClientEffectTemplateList.h"
#include "ClientObject.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "ContainerInterface.h"
#include "CrcStrings.h"
#include "Extent.h"
#include "Game.h"
#include "Random.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShipObject.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cmath>
#include <vector>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const char *const cs_hitDeathEffect = "clienteffect/combat_ship_hit_death.cef";
    const char *const cs_hitComponentEffect = "clienteffect/combat_ship_hit_component.cef";
    const int cs_capitalShipType = 0x20000002;                                             // the game object types a piece falls toward
    const int cs_stationType = 0x20000003;
    const float cs_farAway = 1.0e6f;
    const float cs_axisFraction = 0.45f;            // the line along the target's longest box axis: 90 % of it, around its center
    const float cs_steerAlignment = 0.3f;
    const float cs_steerRate = 0.3f;
    const float cs_minimumBounceSpeed = 10.0f;
    const float cs_bounceSpeedFactor = 1.2f;
    const float cs_explosionScaleRadius = 50.0f;
    const float cs_explosionScaleFactor = 0.02f;
    const float cs_spinRandomScale = 1.8626451e-09f;   // 2^-29: a draw gives [0, 4)

    std::vector<Object *> &queryResults()
    {
        static std::vector<Object *> s_results;
        return s_results;
    }

    Vector positionOf(const Object &object)
    {
        return object.getTransform_o2w().getPosition_p();
    }

    void playEffect(const char *name, const CellProperty *cell, const Vector &position, const Vector &up, float scale)
    {
        ClientEffect *const effect = ClientEffectTemplateList::createClientEffect(PersistentCrcString(name, true), cell, position, up);
        if (!effect)
            return;
        if (scale > 0.0f)
            effect->setUniformScale(scale);
        effect->execute();                                                                 // ClientEffect slot 1
        delete effect;
    }
}

void DynamicDebrisObject::findFallTowardObject()
{
    // (lifetime < 0) == (lifetime == 0): only a piece with time left looks (an unordered lifetime too)
    if ((m_lifetime < 0.0f) != (m_lifetime == 0.0f))
        return;
    m_fallTowardObject = 0;
    std::vector<Object *> &found = queryResults();
    found.clear();
    const X87::Rounder r;
    const Vector position = positionOf(*this);
    // fld y; fld x; fld z; (z*z + x*x) + y*y
    const double speed = r(std::sqrt(r(r(r(D(m_velocity.z) * m_velocity.z) + r(D(m_velocity.x) * m_velocity.x)) + r(D(m_velocity.y) * m_velocity.y))));
    const float range = F(r(r(speed * m_lifetime) * 0.5f));
    ClientWorld::findObjectsInRange(position, range, found);

    float best = cs_farAway;
    for (std::vector<Object *>::const_iterator it = found.begin(); it != found.end(); ++it)
    {
        if (!*it)
            continue;
        ClientObject *const candidate = (*it)->asClientObject();                          // Object slot 16
        if (!candidate || candidate->getKill())
            continue;
        const int type = candidate->getGameObjectType();
        if (type != cs_capitalShipType && type != cs_stationType)
            continue;
        const Vector p = positionOf(*candidate);
        const double dx = r(D(p.x) - position.x), dy = r(D(p.y) - position.y), dz = r(D(p.z) - position.z);
        // dx, dy, dz in registers; (dz*dz + dy*dy) + dx*dx, stored
        const float distanceSquared = F(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)));
        if (!(distanceSquared < best))
            continue;
        // behind the piece's motion counts twice as far ((dz*vz + dy*vy) + dx*vx)
        const double along = r(r(r(dz * m_velocity.z) + r(dy * m_velocity.y)) + r(dx * m_velocity.x));
        const float weighted = (along < 0.0) ? F(r(D(distanceSquared) + distanceSquared)) : distanceSquared;
        if (weighted < best)
        {
            best = weighted;
            if (m_fallTowardObject.getPointer() != candidate)
                m_fallTowardObject = candidate;
        }
    }
}

float DynamicDebrisObject::fallToward(float elapsedTime)
{
    Object *const target = m_fallTowardObject.getPointer();
    if (!target)
        return 0.0f;
    const Appearance *const targetAppearance = target->getAppearance();                   // +0x28
    if (!targetAppearance)
        return 0.0f;

    const X87::Rounder r;
    const Vector position = positionOf(*this);
    Vector direction = m_velocity;
    direction.normalize();
    const Vector center = getAppearanceSphereCenter_w();

    // the segment the piece covered this step (from where its center was to its front), in the target's space
    // t * v.y and t * v.x are stored as floats, t * v.z stays in the register
    const Vector previous(F(r(D(center.x) - D(F(r(D(elapsedTime) * m_velocity.x))))), F(r(D(center.y) - D(F(r(D(elapsedTime) * m_velocity.y))))),
                          F(r(D(center.z) - r(D(elapsedTime) * m_velocity.z))));
    const Vector start_t = target->getTransform_o2w().rotateTranslate_p2l(previous);
    const double radius = getAppearanceSphereRadius();
    // the three products direction * radius are stored as floats
    const Vector front(F(r(D(center.x) + D(F(r(D(direction.x) * radius))))), F(r(D(center.y) + D(F(r(D(direction.y) * radius))))),
                       F(r(D(center.z) + D(F(r(D(direction.z) * radius))))));
    const Vector end_t = target->getTransform_o2w().rotateTranslate_p2l(front);

    CollisionInfo info;
    const CollideParameters parameters(0, 0);                                              // CollideParameters::cms_default
    if (!targetAppearance->collide(start_t, end_t, &parameters, &info))                    // Appearance slot 3
    {
        // no hit yet: steer toward the nearest point of the target's long axis when the piece is roughly heading there
        const BoxExtent *const box = dynamic_cast<const BoxExtent *>(targetAppearance->getExtent());   // Appearance slot 5
        if (box)
        {
            // the x size stays in the register (sizes y / z are stored), and so does the axis length s
            const double sizeX = r(D(box->getMax().x) - box->getMin().x);
            const float sizeY = F(r(D(box->getMax().y) - box->getMin().y));
            const float sizeZ = F(r(D(box->getMax().z) - box->getMin().z));
            Vector axis;
            if (sizeY < sizeX && sizeZ < sizeX)
            {
                const double s = r(sizeX * cs_axisFraction);
                axis = Vector(F(r(D(Vector::unitX.x) * s)), F(r(D(Vector::unitX.y) * s)), F(r(D(Vector::unitX.z) * s)));
            }
            else if (sizeY < sizeZ && sizeX < sizeZ)
            {
                const double s = r(D(sizeZ) * cs_axisFraction);
                axis = Vector(F(r(D(Vector::unitZ.x) * s)), F(r(D(Vector::unitZ.y) * s)), F(r(D(Vector::unitZ.z) * s)));
            }
            else
            {
                const double s = r(D(sizeY) * cs_axisFraction);
                axis = Vector(F(r(D(Vector::unitY.x) * s)), F(r(D(Vector::unitY.y) * s)), F(r(D(Vector::unitY.z) * s)));
            }
            const Vector boxCenter = box->getCenter();                                     // BoxExtent slot 14
            const Vector lineStart = target->getTransform_o2w().rotateTranslate_l2p(
                Vector(F(r(D(boxCenter.x) - axis.x)), F(r(D(boxCenter.y) - axis.y)), F(r(D(boxCenter.z) - axis.z))));
            const Vector lineEnd = target->getTransform_o2w().rotateTranslate_l2p(
                Vector(F(r(D(axis.x) + boxCenter.x)), F(r(D(axis.y) + boxCenter.y)), F(r(D(axis.z) + boxCenter.z))));
            // lifetime * 0.25 and its product with v.x stay in registers, the y / z products are stored
            const double lookAhead = r(D(m_lifetime) * 0.25f);
            const Vector ahead(F(r(D(position.x) + r(lookAhead * m_velocity.x))), F(r(D(position.y) + D(F(r(lookAhead * m_velocity.y))))),
                               F(r(D(position.z) + D(F(r(lookAhead * m_velocity.z))))));
            const Vector closest = ahead.findClosestPointOnLineSegment(lineStart, lineEnd);
            Vector toward(F(r(D(closest.x) - position.x)), F(r(D(closest.y) - position.y)), F(r(D(closest.z) - position.z)));
            // (dir.y * toward.y + toward.x * dir.x) + dir.z * toward.z
            if (r(r(r(D(direction.y) * toward.y) + r(D(toward.x) * direction.x)) + r(D(direction.z) * toward.z)) > cs_steerAlignment)
            {
                toward.normalize();
                // fld y; fld z; fld x; (x*x + z*z) + y*y
                const double speed = r(std::sqrt(r(r(r(D(m_velocity.x) * m_velocity.x) + r(D(m_velocity.z) * m_velocity.z)) + r(D(m_velocity.y) * m_velocity.y))));
                const float wantX = F(r(D(toward.x) * speed));
                const float wantY = F(r(D(toward.y) * speed));
                const double wantZ = r(speed * toward.z);
                // fld 1.0; fcomp blend; test ah, 5; jnp: 1 below the blend takes 1 (an unordered blend is kept)
                float blend = F(r(D(elapsedTime) * cs_steerRate));
                if (1.0f < blend)
                    blend = 1.0f;
                m_velocity = Vector(F(r(r(r(D(wantX) - m_velocity.x) * blend) + m_velocity.x)), F(r(r(r(D(wantY) - m_velocity.y) * blend) + m_velocity.y)),
                                    F(r(r(r(wantZ - m_velocity.z) * blend) + m_velocity.z)));
            }
        }
        return 0.0f;
    }

    // the piece hits the ship: an explosion at the piece (scaled up for a big piece) and the component hit effect at the hit point
    const AxialBox box = getTangibleExtent();
    const float inverse = F(r(1.0 / 2.0));
    const Vector boxCenter(F(r(D(inverse) * F(r(D(box.getMin().x) + box.getMax().x)))), F(r(D(inverse) * F(r(D(box.getMin().y) + box.getMax().y)))),
                           F(r(D(inverse) * F(r(D(box.getMin().z) + box.getMax().z)))));
    const Transform &o2p = getTransform_o2p();
    const Vector explosionPosition = o2p.rotateTranslate_l2p(boxCenter);
    const Vector up = o2p.getLocalFrameK_p();
    const Vector half(F(r(D(inverse) * F(r(D(box.getMax().x) - box.getMin().x)))), F(r(D(inverse) * F(r(D(box.getMax().y) - box.getMin().y)))),
                      F(r(D(inverse) * F(r(D(box.getMax().z) - box.getMin().z)))));
    const double size = r(std::sqrt(r(r(r(D(half.z) * half.z) + r(D(half.x) * half.x)) + r(D(half.y) * half.y))));   // (z*z + x*x) + y*y
    playEffect(cs_hitDeathEffect, getParentCell(), explosionPosition, up, (cs_explosionScaleRadius < size) ? F(r(size * cs_explosionScaleFactor)) : 0.0f);
    // (the hit point is in the target's space; the original hands it over as it is, in the piece's cell)
    playEffect(cs_hitComponentEffect, getParentCell(), info.m_point, o2p.getLocalFrameK_p(), 0.0f);
    return AlterResult::cms_kill;
}

void DynamicDebrisObject::bounceOffPlayerShip()
{
    Object *const player = Game::getPlayer();
    if (!player)
        return;
    Object *const ship = ContainerInterface::getTopmostContainer(player, false);
    if (!ship)
        return;
    const X87::Rounder r;
    const BoxExtent shipBox(ship->getTangibleExtent());
    Vector direction = m_velocity;
    direction.normalize();
    const Vector center_s = ship->getTransform_o2w().rotateTranslate_p2l(getAppearanceSphereCenter_w());
    Vector normal(0.0f, 0.0f, 0.0f);
    float time = 0.0f;
    if (!shipBox.intersect(m_fallTowardFrame, center_s, &normal, &time))                  // from the last position to this one
    {
        m_flag = false;
        m_fallTowardFrame = center_s;
        return;
    }
    if (!m_flag)
    {
        // the first step inside: the point of entry, the hit effect, and the piece leaves along the reflection with a new random spin
        const Vector hit_s(F(r(r(r(D(center_s.x) - m_fallTowardFrame.x) * time) + m_fallTowardFrame.x)), F(r(r(r(D(center_s.y) - m_fallTowardFrame.y) * time) + m_fallTowardFrame.y)),
                           F(r(r(r(D(center_s.z) - m_fallTowardFrame.z) * time) + m_fallTowardFrame.z)));
        const Transform &o2p = getTransform_o2p();
        playEffect(cs_hitComponentEffect, getParentCell(), positionOf(*this), o2p.getLocalFrameK_p(), 0.0f);
        m_fallTowardObject = 0;

        Vector hit_p = ship->getTransform_o2w().rotateTranslate_l2p(hit_s);
        if (Object *const parent = getAttachedTo())                                         // +0x34
            hit_p = parent->getTransform_o2w().rotateTranslate_p2l(hit_p);
        setPosition_p(hit_p);

        const Vector incoming(F(r(D(m_fallTowardFrame.x) - hit_s.x)), F(r(D(m_fallTowardFrame.y) - hit_s.y)), F(r(D(m_fallTowardFrame.z) - hit_s.z)));
        // fadd st0, st0, passed to as a float; the products normal * twice are stored, then subtracts
        const float twice = F(r(r(r(r(D(incoming.z) * normal.z) + r(D(incoming.y) * normal.y)) + r(D(incoming.x) * normal.x)) * 2.0));
        Vector reflected(F(r(D(F(r(D(twice) * normal.x))) - incoming.x)), F(r(D(F(r(D(twice) * normal.y))) - incoming.y)),
                         F(r(D(F(r(D(twice) * normal.z))) - incoming.z)));
        reflected.normalize();

        // the new speed: 1.2 times the ship's (a ship) or the piece's own, at least 10
        float speed;
        ClientObject *const clientShip = ship->asClientObject();
        ShipObject *const shipObject = clientShip ? clientShip->asShipObject() : 0;         // ClientObject slot 30
        if (shipObject)
            speed = F(r(D(shipObject->getCurrentSpeed()) * cs_bounceSpeedFactor));
        else
            // fld x; fld y; fld z; (z*z + y*y) + x*x
            speed = F(r(r(std::sqrt(r(r(r(D(m_velocity.z) * m_velocity.z) + r(D(m_velocity.y) * m_velocity.y)) + r(D(m_velocity.x) * m_velocity.x)))) * cs_bounceSpeedFactor));
        // fld 10; fcomp speed; test ah, 5; jnp: the speed when 10 is below it, else 10 (an unordered speed too)
        if (!(cs_minimumBounceSpeed < speed))
            speed = cs_minimumBounceSpeed;
        m_velocity = Vector(F(r(D(speed) * reflected.x)), F(r(D(reflected.y) * speed)), F(r(D(reflected.z) * speed)));

        // three draws in [-2, 2): pitch first, then yaw, then roll
        const float pitch = F(r(r(r.mul(static_cast<double>(Random::random()), cs_spinRandomScale)) - 2.0f));
        const float yaw = F(r(r(r.mul(static_cast<double>(Random::random()), cs_spinRandomScale)) - 2.0f));
        const float roll = F(r(r(r.mul(static_cast<double>(Random::random()), cs_spinRandomScale)) - 2.0f));
        m_spinRates = Vector(yaw, pitch, roll);
    }
    m_flag = true;
    m_fallTowardFrame = center_s;
}
