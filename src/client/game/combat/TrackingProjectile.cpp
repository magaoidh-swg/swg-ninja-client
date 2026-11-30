// TrackingProjectile.cpp -- see TrackingProjectile.h.
#include "TrackingProjectile.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "CreatureObject.h"
#include "ExitChain.h"
#include "InstallTimer.h"
#include "SharedTangibleObjectTemplate.h"
#include "SimpleDynamics.h"
#include "TangibleObject.h"
#include "Transform.h"

#include <cmath>

namespace
{
    bool s_installed = false;                       // the pool pointer != 0

    const float cs_hitRadius = 2.0f;                // the projectile hits once it is within this distance of the target point

    // the hit effect slot: 0 creature, 1 metal, 2 stone, 3 wood, 4 other (the jump table and the fall-)
    int hitEffectIndexFor(const Object *target)
    {
        if (dynamic_cast<const CreatureObject *>(target))
            return 0;
        if (const TangibleObject *const tangible = dynamic_cast<const TangibleObject *>(target))
            if (const SharedTangibleObjectTemplate *const tangibleTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(tangible->getObjectTemplate()))
            {
                const int surface = tangibleTemplate->getSurfaceType();
                if (surface == 1 || surface == 2 || surface == 3)
                    return surface;
            }
        return 4;
    }
}

void TrackingProjectile::install()
{
    InstallTimer const installTimer("TrackingProjectile::install");
    s_installed = true;      // the original creates the MemoryBlockManager of the projectiles here; they are allocated with plain new
    ExitChain::add(remove, "TrackingProjectileNamespace::remove", 0, false);
}

void TrackingProjectile::remove() { s_installed = false; }

bool TrackingProjectile::isInstalled() { return s_installed; }

TrackingProjectile::TrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fire, const ClientEffectTemplate *missHitNothing,
                                       const ClientEffectTemplate *const (&hitEffects)[cms_effectCount])
    : Projectile(appearanceTemplate, fire, missHitNothing), m_firstAlter(true), m_startPosition()
{
    for (int i = 0; i < cms_effectCount; ++i)
    {
        m_hitEffects[i] = hitEffects[i];
        if (m_hitEffects[i])
            m_hitEffects[i]->fetch();
    }
}

TrackingProjectile::~TrackingProjectile()
{
    for (int i = 0; i < cms_effectCount; ++i)
    {
        if (m_hitEffects[i])
        {
            m_hitEffects[i]->release();
            m_hitEffects[i] = nullptr;
        }
    }
}

float TrackingProjectile::alter(float elapsedTime)
{
    const Object *const target = getTarget();
    if (!target)
        return AlterResult::cms_kill;

    // aim at the target: its appearance sphere centre (its position without an appearance)
    const Vector targetPosition_w = target->getAppearance() ? target->getAppearanceSphereCenter_w() : target->getTransform_o2w().getPosition_p();
    const Vector position_w = getTransform_o2w().getPosition_p();
    Vector direction(targetPosition_w.x - position_w.x, targetPosition_w.y - position_w.y, targetPosition_w.z - position_w.z);
    // x87: dx and dz are stored as floats, dy stays in extended precision; dx^2 + dy^2 + dz^2, the square root and the subtraction of 2.0 are
    // extended, only the result is stored as a float (modelled in double)
    const double dyExtended = static_cast<double>(targetPosition_w.y) - static_cast<double>(position_w.y);
    const float distanceToHit = static_cast<float>(std::sqrt(static_cast<double>(direction.x) * direction.x + dyExtended * dyExtended + static_cast<double>(direction.z) * direction.z) -
                                                   static_cast<double>(cs_hitRadius));
    direction.normalize();
    const float speed = getSpeed();
    static_cast<SimpleDynamics *>(getDynamics())->setCurrentVelocity_w(Vector(direction.x * speed, direction.y * speed, direction.z * speed));

    if (Projectile::alter(elapsedTime) == AlterResult::cms_kill)
        return AlterResult::cms_kill;

    if (m_firstAlter)
    {
        m_startPosition = m_lastPosition_w;
        m_firstAlter = false;
    }

    const Vector now_w = getTransform_o2w().getPosition_p();
    // x87: dx is stored as a float, dy and dz stay extended; dz^2 + dy^2 + dx^2, the square root, the difference and its test against 0 are extended
    const double movedX = static_cast<double>(now_w.x - m_lastPosition_w.x);
    const double movedY = static_cast<double>(now_w.y) - static_cast<double>(m_lastPosition_w.y);
    const double movedZ = static_cast<double>(now_w.z) - static_cast<double>(m_lastPosition_w.z);
    const double moved = std::sqrt(movedZ * movedZ + movedY * movedY + movedX * movedX);
    const double remaining = static_cast<double>(distanceToHit) - moved;
    if (!(remaining <= 0.0))
        return 0.0f;

    // arrived: the hit effect of what the target is, at the projectile's position
    if (const ClientEffectTemplate *const effectTemplate = m_hitEffects[hitEffectIndexFor(target)])
    {
        ClientEffect *const effect = effectTemplate->createClientEffect(getParentCell(), getPosition_p(), Vector::unitY);
        effect->execute();
        delete effect;
    }
    return AlterResult::cms_kill;
}
