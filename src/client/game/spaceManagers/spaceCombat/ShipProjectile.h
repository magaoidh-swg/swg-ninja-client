// ShipProjectile.h -- the bolt of a ship weapon: a Projectile (src/client/game/combat) that sweeps the segment it travelled each frame through the client
// world, and on a hit picks the hit effect by what it hit (the surface of the template, a raised front / back shield, friendly fire), tells the firing ship
// and the user interface about it and dies; a bolt that passes close by the player's ship plays the fly-by sound once.
//
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPPROJECTILE_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SHIPPROJECTILE_H

#include "Projectile.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CellProperty;
class ClientEffectTemplate;
class ShipObject;

class ShipProjectile : public Projectile
{
public:
    enum HitType
    {
        HT_other = 0,
        HT_metal = 1,
        HT_stone = 2,
        HT_acid = 3,
        HT_ice = 4,
        HT_molten = 5,
        HT_obsidian = 6,
        HT_shield = 7,
        HT_shieldShell = 8,
        HT_friendlyFire = 9,
        HT_count
    };

    static void install();
    static void remove();
    static int getNumberOfInstances();
    static bool getDisableHitEffects();
    static void setDisableHitEffects(bool disable);
    static float getFlyBySoundDistanceSquared();

    // Projectile(appearance, no fire effect, no miss effect); the templates are fetched; the appearance is altered once by 0.1 s
    ShipProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *const missHitEffects[HT_count]);
    virtual ~ShipProjectile();

    virtual float alter(float elapsedTime);

    void setOwnerShip(ShipObject *ownerShip);
    void setWeaponIndex(int weaponIndex);
    void setTravelDistance(float travelDistance);

    // test / diagnostics support
    ShipObject *getOwnerShip() const { return m_ownerShip.getPointer(); }
    int getWeaponIndex() const { return m_weaponIndex; }
    float getTravelDistance() const { return m_travelDistance; }
    int getHitType() const { return m_hitType; }
    const Vector &getHitPoint_w() const { return m_hitPoint_w; }
    const Vector &getHitNormal_w() const { return m_hitNormal_w; }
    bool getPlayFlyBySound() const { return m_playFlyBySound; }
    const ClientEffectTemplate *getMissHitEffect(int hitType) const { return (hitType >= 0 && hitType < HT_count) ? m_missHitEffects[hitType] : 0; }

    // the object at the top of the attachment chain (Object +0x34)
    static Object *getAttachmentRoot(Object *object);

private:
    ShipProjectile(const ShipProjectile &);
    ShipProjectile &operator=(const ShipProjectile &);

    void notifyPlayerShipHit(const Object *hitObject) const;

    const ClientEffectTemplate *m_missHitEffects[HT_count];    // +0xe0
    int m_hitType;                                             // +0x108
    const CellProperty *m_hitCell;                             // +0x10c
    ConstWatcher<Object> m_hitCellObject;                      // +0x110
    Vector m_hitPoint_w;                                       // +0x118
    Vector m_hitNormal_w;                                      // +0x124
    float m_travelDistance;                                    // +0x130
    Watcher<ShipObject> m_ownerShip;                           // +0x134
    bool m_playFlyBySound;                                     // +0x13c
    int m_weaponIndex;                                         // +0x140
    unsigned m_unused144;                                      // +0x144 (not written)
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipProjectile) == 0x148, "ShipProjectile is 0x148 bytes (the element size of its MemoryBlockManager)");

#endif
