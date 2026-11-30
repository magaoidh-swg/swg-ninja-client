// ShipProjectile.cpp -- see ShipProjectile.h for the layout.
#include "ShipProjectile.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "AxialBox.h"
#include "Audio.h"
#include "Camera.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientObject.h"
#include "ClientShipTargeting.h"
#include "ClientWorld.h"
#include "CollisionInfo.h"
#include "CreatureObject.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Game.h"
#include "GameMusicManager.h"
#include "ObjectAudioAdapter.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentFlags.h"
#include "ShipObject.h"
#include "SharedObjectTemplate.h"
#include "SpaceCombatExternals.h"
#include "TangibleObject.h"
#include "Volume.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    int s_numberOfInstances = 0;
    bool s_disableHitEffects = false;      // DebugFlags ClientGame/ShipProjectile disableHitEffects
    bool s_installed = false;

    const float cs_defaultTravelDistance = 128.0f;                   // 0x43000000
    const float cs_flyBySoundDistanceSquared = 50.0f * 50.0f;
    const float cs_shieldShellSize = 30.0f;
    const char *const cs_flyBySound = "sound/cbt_bolt_flyby.snd";
    const float cs_initialAppearanceAlter = 0.1f;                    // 0x3dcccccd

    // CollideParameters (setQuality): +0 quality (1 medium, 2 low: the extents only), +4 type (0 collidable); ClientWorld::collide hands the
    // pointer to the appearances' collide functions, which read exactly these two ints (the layout NebulaManagerClient and NonTrackingProjectile use)
    struct LocalCollideParameters
    {
        int quality;
        int type;
    };

    // tangible, not targetable tangible, child objects, no portal crossing (0x108c)
    const unsigned cs_collisionFlags = ClientWorld::CF_tangible | ClientWorld::CF_tangibleNotTargetable | ClientWorld::CF_childObjects | ClientWorld::CF_disablePortalCrossing;

    inline Vector positionOf(const Transform &t) { return Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]); }
    inline Vector frameKOf(const Transform &t) { return Vector(t.matrix[0][2], t.matrix[1][2], t.matrix[2][2]); }

    // v / 2 as v * (1 / 2): the reciprocal is exact
    inline Vector half(const Vector &v) { return Vector(F(D(v.x) * 0.5), F(D(v.y) * 0.5), F(D(v.z) * 0.5)); }
}

// ======================================================================================================================================

void ShipProjectile::install()
{
    // the original allocates the projectiles from a MemoryBlockManager of 0x148 byte elements; they come from the global heap here
    DebugFlags::registerFlag(s_disableHitEffects, "ClientGame/ShipProjectile", "disableHitEffects");
    if (!s_installed)
        ExitChain::add(&ShipProjectile::remove, "ShipProjectileNamespace::remove");
    s_installed = true;
}

void ShipProjectile::remove()
{
    s_installed = false;
}

int ShipProjectile::getNumberOfInstances() { return s_numberOfInstances; }
bool ShipProjectile::getDisableHitEffects() { return s_disableHitEffects; }
void ShipProjectile::setDisableHitEffects(bool disable) { s_disableHitEffects = disable; }
float ShipProjectile::getFlyBySoundDistanceSquared() { return cs_flyBySoundDistanceSquared; }

Object *ShipProjectile::getAttachmentRoot(Object *object)
{
    while (object->getAttachedTo())
        object = object->getAttachedTo();
    return object;
}

ShipProjectile::ShipProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *const missHitEffects[HT_count])
    : Projectile(appearanceTemplate, 0, 0),
      m_hitType(HT_other),
      m_hitCell(0),
      m_hitCellObject(),
      m_hitPoint_w(0.0f, 0.0f, 0.0f),
      m_hitNormal_w(0.0f, 0.0f, 0.0f),
      m_travelDistance(cs_defaultTravelDistance),
      m_ownerShip(),
      m_playFlyBySound(true),
      m_weaponIndex(-1),
      m_unused144(0)
{
    for (int i = 0; i < HT_count; ++i)
        m_missHitEffects[i] = missHitEffects[i];
    ++s_numberOfInstances;
    for (int i = 0; i < HT_count; ++i)
        if (m_missHitEffects[i])
            m_missHitEffects[i]->fetch();
    if (getAppearance())
        static_cast<void>(getAppearance()->alter(cs_initialAppearanceAlter));   // vtable +0x20 (slot 8)
}

ShipProjectile::~ShipProjectile()
{
    --s_numberOfInstances;
    for (int i = 0; i < HT_count; ++i)
    {
        if (m_missHitEffects[i])
        {
            m_missHitEffects[i]->release();
            m_missHitEffects[i] = 0;
        }
    }
    m_hitCell = 0;
}

void ShipProjectile::setOwnerShip(ShipObject *ownerShip) { m_ownerShip = ownerShip; }
void ShipProjectile::setWeaponIndex(int weaponIndex) { m_weaponIndex = weaponIndex; }
void ShipProjectile::setTravelDistance(float travelDistance) { m_travelDistance = travelDistance; }

// a bolt that hit the player's ship tells the ship damage indicator where it came from
void ShipProjectile::notifyPlayerShipHit(const Object *hitObject) const
{
    if (!hitObject)
        return;
    const ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
    if (!playerShip || static_cast<const Object *>(playerShip) != hitObject)
        return;
    const ShipObject *const ownerShip = m_ownerShip.getPointer();
    const NetworkId attacker = ownerShip ? ownerShip->getNetworkId() : NetworkId::cms_invalid;
    const Vector position_w = positionOf(getTransform_o2w());
    SpaceCombatExternals::hooks().shipDamage(attacker, position_w, 0.0f, true);      // ShipDamageMessage (attacker, position, 0, 1)
}

float ShipProjectile::alter(float elapsedTime)
{
    if (Projectile::alter(elapsedTime) == AlterResult::cms_kill)   // fcomp kill; test ah, 0x44; jp
        return AlterResult::cms_kill;

    const X87::Rounder r;

    // the distance travelled this frame ((dz * dz + dy * dy) + dx * dx of the unrounded differences, fsqrt, stored)
    const Vector position_w = positionOf(getTransform_o2w());
    float distance = 0.0f;
    {
        const double dx = r(D(position_w.x) - m_lastPosition_w.x);
        const double dy = r(D(position_w.y) - m_lastPosition_w.y);
        const double dz = r(D(position_w.z) - m_lastPosition_w.z);
        distance = F(r.sqrt(r.e(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)))).v);
    }

    // the swept segment: from the last position along K by that distance (the z product stays on the FPU stack, y and x are stored first)
    Vector end_w;
    {
        const Vector k = frameKOf(getTransform_o2w());
        const double kz = r(D(k.z) * distance);
        const float ky = F(r(D(k.y) * distance));
        const float kx = F(r(D(k.x) * distance));
        end_w = Vector(F(r(D(kx) + m_lastPosition_w.x)), F(r(D(ky) + m_lastPosition_w.y)), F(r(kz + m_lastPosition_w.z)));
    }

    // medium quality; a bolt not fired by the player's ship whose segment is outside the camera's frustum only tests the extents
    LocalCollideParameters collideParameters = { 1, 0 };
    ShipObject *const ownerShip = m_ownerShip.getPointer();
    if (ownerShip != ShipObject::getPlayerContainingShip())
    {
        const Camera *const camera = dynamic_cast<const Camera *>(Game::getCamera());
        if (camera)
        {
            const Transform &cameraTransform = camera->getTransform_o2w();
            const Vector end_c = cameraTransform.rotateTranslate_p2l(end_w);
            const Vector start_c = cameraTransform.rotateTranslate_p2l(m_lastPosition_w);
            if (!camera->getFrustumVolume().intersects(start_c, end_c))
                collideParameters.quality = 2;
        }
    }

    CollisionInfo collisionInfo;
    if (ClientWorld::collide(m_lastCellProperty, m_lastPosition_w, end_w, &collideParameters, collisionInfo, cs_collisionFlags, ownerShip))
    {
        Object *const hitObject = const_cast<Object *>(collisionInfo.m_object);
        Object *const root = hitObject ? getAttachmentRoot(hitObject) : 0;
        if (!hitObject || !root)
        {
            m_hitType = HT_other;
            return AlterResult::cms_kill;
        }

        float scale = 1.0f;
        m_hitCell = hitObject->getParentCell();
        m_hitCellObject = m_hitCell ? &m_hitCell->getOwner() : 0;                                // the cell's owner (CellProperty +4)
        m_hitPoint_w = collisionInfo.m_point;
        m_hitNormal_w = collisionInfo.m_normal;
        m_travelDistance = 0.0f;

        ClientObject *const rootClientObject = root->asClientObject();                          // vtable +0x40
        ShipObject *const ship = rootClientObject ? rootClientObject->asShipObject() : 0;       // vtable +0x74
        if (ship)
        {
            if (ownerShip && m_weaponIndex != -1)
                ownerShip->onWeaponHitTarget(m_weaponIndex, CachedNetworkId(*ship));

            bool friendlyFire = false;
            if (ownerShip && ownerShip == ShipObject::getPlayerContainingShip() && !ship->isAttackable())
            {
                m_hitType = HT_friendlyFire;
                friendlyFire = true;
            }

            if (!friendlyFire)
            {
                // a raised shield takes the hit: the front shield for a hit in front of the ship's center (local z >= 0), the back one behind it.  The hit
                // point is pulled back one unit along the bolt's K axis.
                const Vector hit_l = ship->getTransform_o2w().rotateTranslate_p2l(m_hitPoint_w);
                const int shieldSlot = static_cast<int>(ShipChassisSlotType::SCST_shield_0);
                if (!(hit_l.z < 0.0f || std::isnan(hit_l.z)) && (ship->getComponentFlags(shieldSlot) & ShipComponentFlags::F_shieldsFront) != 0)
                {
                    m_hitType = HT_shield;
                    const Vector k = frameKOf(getTransform_o2w());
                    m_hitPoint_w = Vector(F(r(D(m_hitPoint_w.x) - k.x)), F(r(D(m_hitPoint_w.y) - k.y)), F(r(D(m_hitPoint_w.z) - k.z)));
                }
                if (hit_l.z < 0.0f && (ship->getComponentFlags(shieldSlot) & ShipComponentFlags::F_shieldsBack) != 0)   // test ah, 5; jp: C0 alone
                {
                    m_hitType = HT_shield;
                    const Vector k = frameKOf(getTransform_o2w());
                    m_hitPoint_w = Vector(F(r(D(m_hitPoint_w.x) - k.x)), F(r(D(m_hitPoint_w.y) - k.y)), F(r(D(m_hitPoint_w.z) - k.z)));
                }

                if (m_hitType == HT_shield)
                {
                    // the effect is scaled to the ship's size: the half diagonal of the tangible extent / 30; a ship smaller than that gets the shield shell
                    // effect at its center with the half diagonal as the scale
                    const AxialBox box = ship->getTangibleExtent();
                    const Vector size(F(r(D(box.getMax().x) - box.getMin().x)), F(r(D(box.getMax().y) - box.getMin().y)), F(r(D(box.getMax().z) - box.getMin().z)));
                    const Vector halfSize = half(size);
                    const double halfDiagonal = r.sqrt(r.e(r(r(r(D(halfSize.x) * halfSize.x) + r(D(halfSize.z) * halfSize.z)) + r(D(halfSize.y) * halfSize.y)))).v;
                    if (halfDiagonal > D(cs_shieldShellSize))                                           // fcom; test ah, 0x41; jne
                        scale = F(r(halfDiagonal / cs_shieldShellSize));
                    else
                    {
                        scale = F(halfDiagonal);
                        m_hitType = HT_shieldShell;
                        const Vector sum(F(r(D(box.getMax().x) + box.getMin().x)), F(r(D(box.getMin().y) + box.getMax().y)), F(r(D(box.getMin().z) + box.getMax().z)));
                        m_hitPoint_w = ship->getTransform_o2w().rotateTranslate_l2p(half(sum));
                    }
                }
            }

            // the player's ship targets what it hit when it has no target; hits on / by the player start the combat music
            ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
            if (ownerShip && ownerShip == playerShip)
            {
                CreatureObject *const playerCreature = Game::getPlayerCreature();
                if (playerCreature && playerCreature->getLookAtTarget() == NetworkId::cms_invalid)     // +0x598
                    playerCreature->setLookAtTarget(CachedNetworkId(ship->getNetworkId()));
            }
            if (ship == ShipObject::getPlayerContainingShip() && m_ownerShip.getPointer())
                ClientShipTargeting::onPlayerShipHit(m_ownerShip.getPointer());
            if (ship == ShipObject::getPlayerContainingShip() && m_ownerShip.getPointer() && m_ownerShip->isEnemyFlagSet())
                GameMusicManager::startCombatMusic(m_ownerShip->getNetworkId());
            if (m_ownerShip.getPointer() == ShipObject::getPlayerContainingShip() && ship->isEnemyFlagSet())
                GameMusicManager::startCombatMusic(ship->getNetworkId());
        }

        // what the bolt hit decides the effect (the surface type of the root's template)
        if (m_hitType == HT_other)
        {
            if (const SharedObjectTemplate *const objectTemplate = dynamic_cast<const SharedObjectTemplate *>(root->getObjectTemplate()))
            {
                switch (objectTemplate->getSurfaceType())
                {
                case 1: m_hitType = HT_metal; break;
                case 2: m_hitType = HT_stone; break;
                case 4: m_hitType = HT_acid; break;
                case 5: m_hitType = HT_ice; break;
                case 6: m_hitType = HT_molten; break;
                case 7: m_hitType = HT_obsidian; break;
                default: m_hitType = HT_other; break;                                               // 3 (wood) and the rest
                }
            }
        }

        notifyPlayerShipHit(root);

        // the hit point and the normal in the space of the object that was hit
        const Transform &hitTransform = hitObject->getTransform_o2w();
        const Vector hitPoint_o = hitTransform.rotateTranslate_p2l(m_hitPoint_w);
        const float(*m)[4] = hitTransform.matrix;
        const Vector &n = m_hitNormal_w;
        const Vector hitNormal_o(F(r(r(r(D(m[1][0]) * n.y) + r(D(m[2][0]) * n.z)) + r(D(n.x) * m[0][0]))),
                                 F(r(r(r(D(m[1][1]) * n.y) + r(D(m[2][1]) * n.z)) + r(D(m[0][1]) * n.x))),
                                 F(r(r(r(D(m[1][2]) * n.y) + r(D(m[2][2]) * n.z)) + r(D(m[0][2]) * n.x))));

        const ClientEffectTemplate *effectTemplate = 0;
        switch (m_hitType)
        {
        case HT_metal: case HT_stone: case HT_acid: case HT_ice: case HT_molten: case HT_obsidian: case HT_shield: case HT_friendlyFire:
            effectTemplate = m_missHitEffects[m_hitType];
            break;
        case HT_shieldShell:
            // one shield shell effect per shield hit timer period of the ship
            if (ship && ship->isTimerShieldHitClientExpired())
            {
                ship->resetTimerShieldHitClient();
                effectTemplate = m_missHitEffects[HT_shieldShell];
            }
            break;
        default:
            effectTemplate = m_missHitEffects[HT_other];
            break;
        }

        if (effectTemplate && !s_disableHitEffects)
        {
            // the effect's frame: J along the normal, K perpendicular to it, I = normal x K; at the hit point
            const Vector k = Vector::perpendicular(hitNormal_o);
            const Vector i(F(r(r(D(hitNormal_o.y) * k.z) - r(D(hitNormal_o.z) * k.y))), F(r(r(D(hitNormal_o.z) * k.x) - r(D(hitNormal_o.x) * k.z))),
                           F(r(r(D(hitNormal_o.x) * k.y) - r(D(hitNormal_o.y) * k.x))));
            Transform effectTransform;                                                             // the identity, written out
            effectTransform.setLocalFrameIJK_p(i, hitNormal_o, k);
            effectTransform.setPosition_p(hitPoint_o);
            ClientEffect *const effect = effectTemplate->createClientEffect(hitObject, effectTransform);
            if (effect)
            {
                effect->setUniformScale(scale);
                effect->execute();
                delete effect;
            }
        }
        return AlterResult::cms_kill;
    }

    // nothing hit: a bolt passing within 50 m of the player's ship plays the fly-by sound once (the object to parent positions of both)
    if (m_playFlyBySound)
    {
        ShipObject *const playerShip = ShipObject::getPlayerContainingShip();
        if (playerShip && playerShip != ownerShip)
        {
            const Vector here = getPosition_p();
            const Vector there = playerShip->getPosition_p();
            const float dx = F(r(D(here.x) - there.x));
            const double dy = r(D(here.y) - there.y);
            const double dz = r(D(here.z) - there.z);
            const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(D(dx) * dx));
            if (distanceSquared < D(cs_flyBySoundDistanceSquared))                                  // test ah, 5; jp
            {
                static_cast<void>(Audio::attachSound(cs_flyBySound, ObjectAudio::adapterFor(this), nullptr));
                m_playFlyBySound = false;
            }
        }
    }

    // the bolt dies when it travelled its distance (zero or negative: fst; fcomp 0; test ah, 0x41; jp)
    const double remaining = r(D(m_travelDistance) - distance);
    m_travelDistance = F(remaining);
    if ((remaining < 0.0) != (remaining == 0.0))
        return AlterResult::cms_kill;
    return 0.0f;                                                                                   // alter again next frame
}
