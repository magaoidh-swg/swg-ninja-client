// ShipWeaponBarrelDynamics.h -- Dynamics that recoils a ship weapon barrel along its local -z axis when fired and returns it to rest.
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_SHIPWEAPONBARRELDYNAMICS_H
#define SWG_CLIENT_GAME_DYNAMICS_SHIPWEAPONBARRELDYNAMICS_H

#include "Dynamics.h"
#include "Transform.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShipWeaponBarrelDynamics : public Dynamics
{
public:
    ShipWeaponBarrelDynamics(Object *owner, const Transform &defaultTransform, float maxRecoilDistance, float recoilRate, float recoilReturnRate);
    virtual ~ShipWeaponBarrelDynamics();
    virtual float alter(float time);
    void onFired();

private:
    ShipWeaponBarrelDynamics();
    ShipWeaponBarrelDynamics(const ShipWeaponBarrelDynamics &);
    ShipWeaponBarrelDynamics &operator=(const ShipWeaponBarrelDynamics &);

    Transform m_defaultTransform;   // +8
    float m_maxRecoilDistance;      // +0x38
    float m_recoilRate;             // +0x3c
    float m_recoilReturnRate;       // +0x40
    bool m_active;                  // +0x44
    float m_recoilDistance;         // +0x48
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipWeaponBarrelDynamics) == 0x4c, "ShipWeaponBarrelDynamics is 0x4c bytes");

#endif
