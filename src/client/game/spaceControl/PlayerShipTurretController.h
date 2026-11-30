// PlayerShipTurretController.h -- the controller of the turret object a gunner sits in: the mouse / keys / joystick turn the turret and the fire commands shoot
// the weapon of the gunner station.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_PLAYERSHIPTURRETCONTROLLER_H
#define SWG_CLIENT_GAME_SPACECONTROL_PLAYERSHIPTURRETCONTROLLER_H

#include "ClientController.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PlayerShipTurretController : public ClientController
{
public:
    static void install();
    static void remove();

    explicit PlayerShipTurretController(Object *owner);
    virtual ~PlayerShipTurretController();

    float getYaw() const { return m_yaw; }
    float getPitch() const { return m_pitch; }
    void setYawAndPitch(float yaw, float pitch) { m_yaw = yaw; m_pitch = pitch; }

    // weapon index of the gunner station (seat type 4..11 -> 0..7), -1 otherwise
    static int getWeaponIndexForGunnerStation(int seatType);

protected:
    virtual float realAlter(float elapsedTime);

private:
    PlayerShipTurretController(const PlayerShipTurretController &);
    PlayerShipTurretController &operator=(const PlayerShipTurretController &);

    float m_yaw;     // +0x14
    float m_pitch;   // +0x18
};

SWG_ORIGINAL_LAYOUT(sizeof(PlayerShipTurretController) == 0x1c, "PlayerShipTurretController is 0x1c bytes (operator new 0x1c)");

#endif
