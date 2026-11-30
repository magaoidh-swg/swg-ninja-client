// ShipWeaponStatus.h -- the per weapon bookkeeping of ShipObject: the turret / refire status (ShipObject::m_shipWeaponStatusMap) and the missile
// acquisition status (ShipObject::m_missleUpdateData[100]).
//

//   MissileUpdate (12 bytes, constructor, array of 100 allocated with operator new(0x4b0) at +0xd68)
//     +0 Timer missileTargetAcquisitionTimer {expire, time}   +8 bool acquired   +9 bool acquiring   +10 bool hasMissiles
#ifndef SWG_CLIENT_GAME_SHIP_SHIPWEAPONSTATUS_H
#define SWG_CLIENT_GAME_SHIP_SHIPWEAPONSTATUS_H

#include "CachedNetworkId.h"
#include "ShipTimer.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct ShipWeaponStatus
{
    ShipWeaponStatus()
        : playerControlled(false), turretTarget(), refireTimer(), turretOrientationSet(false), turretYaw(0.0f), turretPitch(0.0f)
    {
    }

    bool playerControlled;           // +0x00
    CachedNetworkId turretTarget;    // +0x08
    ShipTimer refireTimer;           // +0x18
    bool turretOrientationSet;       // +0x20
    float turretYaw;                 // +0x24
    float turretPitch;               // +0x28
};   // copy constructor copies exactly these members; sizeof 0x30 (the CachedNetworkId carries a 64 bit id, 8 byte aligned)

struct ShipMissileUpdate
{
    ShipMissileUpdate() : missileTargetAcquisitionTimer(), acquired(false), acquiring(false), hasMissiles(false) {}

    ShipTimer missileTargetAcquisitionTimer;   // +0
    bool acquired;                             // +8
    bool acquiring;                            // +9
    bool hasMissiles;                          // +10
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipMissileUpdate) == 0xc, "ShipMissileUpdate must be 12 bytes (new[0x4b0] / 100)");

#endif
