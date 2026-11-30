// TurretObject.h -- the rotating gun mount of a defensive installation (turret / minefield gun): an Object that turns toward its target at a limited yaw
// rate, tilts its barrel object (pitch) and, once the barrel points at the target, releases a projectile created from the weapon template.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_TURRETOBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_TURRETOBJECT_H

#include "Object.h"
#include "Transform.h"
#include "Watcher.h"

class CellProperty;
class ClientWeaponObjectTemplate;
class Vector;

class TurretObject : public Object
{
public:
    // the Projectile seam (the projectile is an Object in the original too: Projectile derives from Object)
    struct Externals
    {
        // ClientWeaponObjectTemplate::createProjectile (template, nonTracking, useRicochet); the turret fires a non-tracking projectile when it misses
        Object *(*createProjectile)(const ClientWeaponObjectTemplate &weaponTemplate, bool nonTracking, bool useRicochet);
        void (*projectileSetExpirationTime)(Object &projectile, float expirationTime);
        void (*projectileSetFacing)(Object &projectile, CellProperty *cell, const Vector &from_w, const Vector &to_w);
        void (*projectileSetSpeed)(Object &projectile, float speed);
        void (*projectileSetTarget)(Object &projectile, const Object *target);
    };
    static Externals &externals();

    static void install();
    static void remove();

    explicit TurretObject(float yawMaximumRadiansPerSecond);
    virtual ~TurretObject();

    virtual float alter(float elapsedTime);

    void setBarrel(Object *object, float pitchMinimumRadians, float pitchMaximumRadians, float pitchMaximumRadiansPerSecond);
    void setWeapon(const ClientWeaponObjectTemplate *weaponObjectTemplate, const Transform &muzzleTransform_o2p, float speed, float expirationTime);
    const Object *fire(const Object *target, bool hit);

    // accessors for the tests
    Object *getBarrel() { return m_barrel; }
    const Object *getProjectile() const { return m_projectile.getPointer(); }
    const Object *getTarget() const { return m_target.getPointer(); }

private:
    TurretObject();
    TurretObject(const TurretObject &);
    TurretObject &operator=(const TurretObject &);

    float m_yawMaximumRadiansPerSecond;                         // +0xa0
    Object *m_barrel;                                           // +0xa4
    float m_pitchMinimumRadians;                                // +0xa8
    float m_pitchMaximumRadians;                                // +0xac
    float m_pitchMaximumRadiansPerSecond;                       // +0xb0
    const ClientWeaponObjectTemplate *m_weaponObjectTemplate;   // +0xb4
    Transform m_muzzleTransform_o2p;                            // +0xb8
    float m_speed;                                              // +0xe8
    float m_expirationTime;                                     // +0xec
    Watcher<Object> m_projectile;                               // +0xf0
    ConstWatcher<Object> m_target;                              // +0xf8
    float m_debugFireTimerTime;                                 // +0x100 (Timer: 2.0f; only used by the _DEBUG debugFire code)
    float m_debugFireTimerValue;                                // +0x104
};

#endif
