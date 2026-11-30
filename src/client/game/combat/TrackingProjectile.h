// TrackingProjectile.h -- a projectile that homes in on its target object: every frame it points its velocity at the target (the appearance sphere centre) and when it
// has come within two metres of it plays the hit effect for what the target is (creature, metal, stone, wood, other) at its own position.
//
#ifndef SWG_CLIENT_GAME_COMBAT_TRACKINGPROJECTILE_H
#define SWG_CLIENT_GAME_COMBAT_TRACKINGPROJECTILE_H

#include "Projectile.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class TrackingProjectile : public Projectile
{
public:
    enum { cms_effectCount = 5 };                                   // creature, metal, stone, wood, other

    static void install();
    static void remove();
    static bool isInstalled();

    TrackingProjectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fire, const ClientEffectTemplate *missHitNothing,
                       const ClientEffectTemplate *const (&hitEffects)[cms_effectCount]);
    virtual ~TrackingProjectile();

    virtual float alter(float elapsedTime);

    // test support
    const Vector &getStartPosition() const { return m_startPosition; }

private:
    TrackingProjectile(const TrackingProjectile &);
    TrackingProjectile &operator=(const TrackingProjectile &);

    const ClientEffectTemplate *m_hitEffects[cms_effectCount];      // +0xe0
    bool                        m_firstAlter;                       // +0xf4
    Vector                      m_startPosition;                    // +0xf8
};

SWG_ORIGINAL_LAYOUT(sizeof(TrackingProjectile) == 0x104, "TrackingProjectile ends at +0x104 (the constructor writes up to +0x100)");

#endif
