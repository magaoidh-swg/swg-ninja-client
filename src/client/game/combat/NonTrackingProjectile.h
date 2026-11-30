// NonTrackingProjectile.h -- a projectile that flies straight along its facing: the first frame casts one ray 128 m ahead to find what it will hit, later frames count
// the distance down and, at the end, play the miss effect of the surface it hit (terrain, creature, metal, stone, wood, other) at the hit point.
//
#ifndef SWG_CLIENT_GAME_COMBAT_NONTRACKINGPROJECTILE_H
#define SWG_CLIENT_GAME_COMBAT_NONTRACKINGPROJECTILE_H

#include "Projectile.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class NonTrackingProjectile : public Projectile
{
public:
    enum HitType { HT_terrain = 0, HT_metal = 1, HT_stone = 2, HT_wood = 3, HT_other = 4 };
    enum { cms_effectCount = 7 };                                   // water, terrain, creature, metal, stone, wood, other

    static void install();
    static void remove();
    static bool isInstalled();

    NonTrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fire, const ClientEffectTemplate *missHitNothing,
                          const ClientEffectTemplate *const (&missEffects)[cms_effectCount]);
    virtual ~NonTrackingProjectile();

    virtual float alter(float elapsedTime);

    void setExcludeObject(const Object *excludeObject);             // inlined into the template update: the watcher at +0x12c

    // test support
    int   getHitType() const { return m_hitType; }
    float getTravelDistance() const { return m_travelDistance; }
    const Vector &getHitPoint_w() const { return m_hitPoint_w; }
    const Vector &getHitNormal_w() const { return m_hitNormal_w; }
    bool  getNeedsCollision() const { return m_needsCollision; }

private:
    NonTrackingProjectile(const NonTrackingProjectile &);
    NonTrackingProjectile &operator=(const NonTrackingProjectile &);

    const ClientEffectTemplate *m_missEffects[cms_effectCount];     // +0xe0
    bool                        m_needsCollision;                   // +0xfc
    int                         m_hitType;                          // +0x100
    const CellProperty         *m_hitCellProperty;                  // +0x104
    Watcher<Object>             m_hitCellObject;                    // +0x108
    Vector                      m_hitPoint_w;                       // +0x110
    Vector                      m_hitNormal_w;                      // +0x11c
    float                       m_travelDistance;                   // +0x128
    Watcher<Object>             m_excludeObject;                    // +0x12c
    unsigned                    m_unused134;                        // +0x134
};

SWG_ORIGINAL_LAYOUT(sizeof(NonTrackingProjectile) == 0x138, "NonTrackingProjectile is 0x138 bytes (MemoryBlockManager element size)");

#endif
