// PlayerShipTurretController.cpp -- see PlayerShipTurretController.h.
#include "PlayerShipTurretController.h"

#include "CreatureObject.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Game.h"
#include "MessageQueue.h"
#include "ShipObject.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

namespace
{
    bool s_invertPitch = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }
}

void PlayerShipTurretController::install()
{
    DebugFlags::registerFlag(s_invertPitch, "ClientGame/PlayerShipTurretController", "invertPitch");
    ExitChain::add(&PlayerShipTurretController::remove, "PlayerShipTurretController::remove");
}

void PlayerShipTurretController::remove()
{
    DebugFlags::unregisterFlag(s_invertPitch);
}

PlayerShipTurretController::PlayerShipTurretController(Object *owner)
    : ClientController(owner), m_yaw(0.0f), m_pitch(0.0f)
{
}

PlayerShipTurretController::~PlayerShipTurretController()
{
}

// the seat types 4 .. 11 are the gunner stations of weapons 0 .. 7
int PlayerShipTurretController::getWeaponIndexForGunnerStation(int seatType)
{
    return (seatType < 4 || seatType > 0xb) ? -1 : seatType - 4;
}

float PlayerShipTurretController::realAlter(float elapsedTime)
{
    using namespace SpaceControllerMessage;

    float yawMod = 0.0f;
    float pitchMod = 0.0f;
    bool firing = false;

    CreatureObject *const playerCreature = Game::getPlayerCreature();
    MessageQueue *const queue = SpaceControlExternals::hooks().getGameMessageQueue();

    const bool joystickInverted = SpaceControlExternals::preferences().joystickInverted;
    const int count = queue ? queue->getNumberOfMessages() : 0;
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        MessageQueue::Data *data = 0;
        uint32_t flags = 0;
        queue->getMessage(i, &message, &value, &data, &flags);

        switch (message)
        {
        case CM_cameraPitchMouse:
            pitchMod = static_cast<float>(r(static_cast<double>(value) + pitchMod));
            break;
        case CM_cameraYawMouse:
            yawMod = static_cast<float>(r(static_cast<double>(value) + yawMod));
            break;
        case CM_yaw:
        case CM_yawButton:
            yawMod = static_cast<float>(r(r(static_cast<double>(value) * elapsedTime) + yawMod));
            break;
        case CM_pitch:
        case CM_pitchButton:
            if (!joystickInverted)
                pitchMod = static_cast<float>(r(static_cast<double>(pitchMod) - r(static_cast<double>(value) * elapsedTime)));
            else
                pitchMod = static_cast<float>(r(r(static_cast<double>(value) * elapsedTime) + pitchMod));
            break;
        default:
            if (message >= CM_shipFireWeaponAll && message <= CM_shipFireWeapon7)
                firing = true;
            break;
        }
    }

    const float appliedPitch = s_invertPitch ? -pitchMod : pitchMod;
    m_yaw = static_cast<float>(r(static_cast<double>(yawMod) + m_yaw));
    m_pitch = static_cast<float>(r(static_cast<double>(appliedPitch) + m_pitch));

    // orient the turret (m_yaw / m_pitch are clamped to the turret limits), then fire
    const int weaponIndex = playerCreature ? getWeaponIndexForGunnerStation(playerCreature->getSeatType()) : -1;
    ShipObject *const ship = playerCreature ? ShipObject::getContainingShip(*playerCreature) : 0;
    if (ship)
    {
        ship->orientShipTurret(weaponIndex, m_yaw, m_pitch);
        if (firing && weaponIndex != -1)
            ship->fireWeapon(weaponIndex);
    }

    return ClientController::realAlter(elapsedTime);
}
