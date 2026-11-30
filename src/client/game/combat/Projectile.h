// Projectile.h -- the base class of the ground projectiles (blaster bolts, rockets, thrown things): an Object with a ProjectileDynamics that flies along its
// k axis at a speed until it hits (the subclasses decide when) or its time to live runs out, with a fire effect at the muzzle and a "missed everything" effect.
//
#ifndef SWG_CLIENT_GAME_COMBAT_PROJECTILE_H
#define SWG_CLIENT_GAME_COMBAT_PROJECTILE_H

#include "Object.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class CellProperty;
class ClientEffectTemplate;

class Projectile : public Object
{
public:
    Projectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fireClientEffectTemplate, const ClientEffectTemplate *missHitNothingClientEffectTemplate);
    virtual ~Projectile();

    virtual float alter(float elapsedTime);

    void setFacing(const CellProperty *startCell, const Vector &startPosition_w, const Vector &endPosition_w);
    void setExpirationTime(float expirationTime);
    void setSpeed(float speed);
    float getSpeed() const { return m_speed; }
    void setTarget(const Object *target);
    const Object *getTarget() const { return m_target.getPointer(); }

    // test support
    float getExpirationTime() const { return m_expirationTime; }
    float getElapsedTime() const { return m_elapsedTime; }
    bool  getCreatedFireClientEffect() const { return m_createdFireClientEffect; }
    const Vector &getLastPosition_w() const { return m_lastPosition_w; }

protected:
    Watcher<Object>             m_lastCellObject;                   // +0xa0
    const CellProperty         *m_lastCellProperty;                 // +0xa8
    Vector                      m_lastPosition_w;                   // +0xac

private:
    Projectile(const Projectile &);
    Projectile &operator=(const Projectile &);

    Watcher<Object>             m_target;                           // +0xb8
    float                       m_speed;                            // +0xc0
    bool                        m_firstAlter;                       // +0xc4
    float                       m_expirationTime;                   // +0xc8
    float                       m_elapsedTime;                      // +0xcc
    bool                        m_createdFireClientEffect;          // +0xd0
    const ClientEffectTemplate *m_fireClientEffectTemplate;         // +0xd4
    const ClientEffectTemplate *m_missHitNothingClientEffectTemplate;   // +0xd8
    unsigned                    m_unusedDc;                         // +0xdc (not touched by the original constructor)
};

SWG_ORIGINAL_LAYOUT(sizeof(Projectile) == 0xe0, "Projectile is 0xe0 bytes (the members of NonTracking / TrackingProjectile start at +0xe0)");

#endif
