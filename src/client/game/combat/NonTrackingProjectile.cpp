// NonTrackingProjectile.cpp -- see NonTrackingProjectile.h.
#include "NonTrackingProjectile.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "ExitChain.h"
#include "InstallTimer.h"
#include "SharedTangibleObjectTemplate.h"
#include "TangibleObject.h"
#include "TerrainObject.h"
#include "Transform.h"

#include <cmath>

namespace
{
    bool s_installed = false;                       // the pool pointer != 0

    const float    cs_range = 128.0f;               // 0x43000000: the ray length and the initial travel distance
    const unsigned cs_collisionFlags = 0xfd;        // terrain | tangible | not targetable | flora | interior objects | interior geometry | child objects

    // the CollideParameters::cms_default the original passes; ClientWorld::collide takes it as an opaque pointer (see WalkSeams)
    struct LocalCollideParameters { int quality; int type; };

    // the distances of in x87 extended precision (modelled in double): dz^2 + dy^2 + dx^2 and the square root stay extended; `roundX` stores dx as a float first
    // the per-frame distance; the hit distance keeps all three differences extended
    double distanceBetween(const Vector &a, const Vector &b, bool roundX)
    {
        const double dx = roundX ? static_cast<double>(a.x - b.x) : static_cast<double>(a.x) - static_cast<double>(b.x);
        const double dy = static_cast<double>(a.y) - static_cast<double>(b.y);
        const double dz = static_cast<double>(a.z) - static_cast<double>(b.z);
        return std::sqrt(dz * dz + dy * dy + dx * dx);
    }

    // the miss / hit effect at a point of a cell (createClientEffect, execute, delete)
    void playEffect(const ClientEffectTemplate *effectTemplate, const CellProperty *cell, const Vector &position, const Vector &up)
    {
        if (!effectTemplate)
            return;
        ClientEffect *const effect = effectTemplate->createClientEffect(cell, position, up);
        effect->execute();
        delete effect;
    }
}

void NonTrackingProjectile::install()
{
    InstallTimer const installTimer("NonTrackingProjectile::install");
    s_installed = true;      // the original creates the MemoryBlockManager of the projectiles here; they are allocated with plain new
    ExitChain::add(remove, "NonTrackingProjectileNamespace::remove", 0, false);
}

void NonTrackingProjectile::remove() { s_installed = false; }

bool NonTrackingProjectile::isInstalled() { return s_installed; }

NonTrackingProjectile::NonTrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fire, const ClientEffectTemplate *missHitNothing,
                                             const ClientEffectTemplate *const (&missEffects)[cms_effectCount])
    : Projectile(appearanceTemplate, fire, missHitNothing), m_needsCollision(true), m_hitType(HT_other), m_hitCellProperty(nullptr), m_hitCellObject(), m_hitPoint_w(), m_hitNormal_w(),
      m_travelDistance(cs_range), m_excludeObject(), m_unused134(0)
{
    for (int i = 0; i < cms_effectCount; ++i)
    {
        m_missEffects[i] = missEffects[i];
        if (m_missEffects[i])
            m_missEffects[i]->fetch();
    }
}

NonTrackingProjectile::~NonTrackingProjectile()
{
    for (int i = 0; i < cms_effectCount; ++i)
    {
        if (m_missEffects[i])
        {
            m_missEffects[i]->release();
            m_missEffects[i] = nullptr;
        }
    }
    m_hitCellProperty = nullptr;
}

void NonTrackingProjectile::setExcludeObject(const Object *excludeObject)
{
    m_excludeObject = const_cast<Object *>(excludeObject);
}

float NonTrackingProjectile::alter(float elapsedTime)
{
    if (Projectile::alter(elapsedTime) == AlterResult::cms_kill)
        return AlterResult::cms_kill;

    // the first frame: one ray along the k axis finds what the projectile will hit
    if (m_needsCollision && m_lastCellObject.getPointer())
    {
        m_needsCollision = false;
        const Vector k = getTransform_o2w().getLocalFrameK_p();
        const Vector end(k.x * cs_range + m_lastPosition_w.x, k.y * cs_range + m_lastPosition_w.y, k.z * cs_range + m_lastPosition_w.z);
        const LocalCollideParameters parameters = { 0, 0 };
        CollisionInfo result;
        if (ClientWorld::collide(m_lastCellProperty, m_lastPosition_w, end, &parameters, result, cs_collisionFlags, m_excludeObject.getPointer()))
        {
            if (dynamic_cast<const TerrainObject *>(result.m_object))
                m_hitType = HT_terrain;
            else if (const TangibleObject *const tangible = dynamic_cast<const TangibleObject *>(result.m_object))
            {
                if (const SharedTangibleObjectTemplate *const tangibleTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(tangible->getObjectTemplate()))
                {
                    switch (tangibleTemplate->getSurfaceType())
                    {
                    case 1: m_hitType = HT_metal; break;
                    case 2: m_hitType = HT_stone; break;
                    case 3: m_hitType = HT_wood; break;
                    default: m_hitType = HT_other; break;
                    }
                }
            }
            else
                m_hitType = HT_other;

            m_hitCellProperty = result.m_object->getParentCell();
            m_hitCellObject = &const_cast<CellProperty *>(m_hitCellProperty)->getOwner();
            m_hitPoint_w = result.m_point;
            m_hitNormal_w = result.m_normal;
            m_travelDistance = static_cast<float>(distanceBetween(m_hitPoint_w, m_lastPosition_w, false));
        }
    }

    // each frame the distance flown is counted off; at the end the miss effect of the hit surface plays at the hit point
    const Vector &position_w = getTransform_o2w().getPosition_p();
    const double remaining = static_cast<double>(m_travelDistance) - distanceBetween(position_w, m_lastPosition_w, true);
    m_travelDistance = static_cast<float>(remaining);                               // fst: the stored float; the test uses the extended value
    if (!(remaining <= 0.0))
        return 0.0f;

    if (const Object *const hitCellObject = m_hitCellObject.getPointer())
    {
        const Transform &cellTransform = hitCellObject->getTransform_o2w();
        const bool inWorld = m_hitCellProperty == CellProperty::getWorldCellProperty();
        const Vector point = inWorld ? m_hitPoint_w : cellTransform.rotateTranslate_p2l(m_hitPoint_w);
        const Vector normal = inWorld ? m_hitNormal_w : cellTransform.rotate_p2l(m_hitNormal_w);
        const ClientEffectTemplate *effectTemplate;
        switch (m_hitType)
        {
        case HT_terrain: effectTemplate = m_missEffects[1]; break;
        case HT_metal: effectTemplate = m_missEffects[3]; break;
        case HT_stone: effectTemplate = m_missEffects[4]; break;
        case HT_wood: effectTemplate = m_missEffects[5]; break;
        default: effectTemplate = m_missEffects[6]; break;
        }
        playEffect(effectTemplate, m_hitCellProperty, point, normal);
    }
    return AlterResult::cms_kill;
}
