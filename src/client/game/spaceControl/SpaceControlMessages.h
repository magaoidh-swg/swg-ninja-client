// SpaceControlMessages.h -- the controller message ids and the MessageQueue payload classes of the space controllers.
//
//
// Payload classes (RTTI of the dynamic_cast targets in ShipController::handleMessage)
//   MessageQueueGenericValueType<NebulaLightningHitData>  (+4: u16 lightningId, i8 side, float damage)  -> NebulaManagerClient::handleServerHit
//   MessageQueueGenericValueType<EnvironmentalHitData>  (+4: int nebulaId, i8 side, float damage)  -> NebulaManagerClient::handleServerEnvironmentalDamage
//   MessageQueueShipHit  (+4 Vector up_w, +0x10 int type, +0x14 float integrity, +0x18 float previousIntegrity; constructors, vtable)
//                                                                                                          ShipHitEffectsManagerClient::handleShipHit
//   MessageQueueGenericValueType<int>  (the 0x3fa look-at-component message the controller creates: constructor vtable, +4 the slot)
// The object sizes follow the original layouts (a vptr and the members in the original order).
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLMESSAGES_H
#define SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLMESSAGES_H

#include "MessageQueue.h"
#include "NebulaHitData.h"
#include "NetworkId.h"
#include "Vector.h"

#include <cstdint>

namespace SpaceControllerMessage
{
    // 2005 ids (see above)
    enum
    {
        CM_yaw = 0x57,
        CM_pitch = 0x58,
        CM_roll = 0x59,
        CM_cameraYawMouse = 0x5a,
        CM_cameraPitchMouse = 0x5b,
        CM_cameraZoom = 0x5c,
        CM_cameraLock = 0x5d,
        CM_clientLookAtTarget = 0x126,
        CM_teleportAck = 0x13f,
        CM_shipDynamicsYaw = 0x3e9,
        CM_shipDynamicsPitch = 0x3ea,
        CM_shipDynamicsRoll = 0x3eb,
        CM_shipFireWeaponAll = 0x3ec,
        CM_shipFireWeapon0 = 0x3ed,
        CM_shipFireWeapon7 = 0x3f4,
        CM_shipDamageMessage = 0x3f5,
        CM_lightningHitShip = 0x3f8,
        CM_environmentHitShip = 0x3f9,
        CM_clientLookAtTargetComponent = 0x3fa,
        CM_shipThrottleChangeStart = 0x402,
        CM_shipThrottleChange = 0x403,
        CM_shipThrottleSetSlider = 0x404,
        CM_yawButton = 0x405,
        CM_pitchButton = 0x406,
        CM_rollButton = 0x407,
        CM_shipThrottleSetAxis = 0x408,
        CM_addIgnoreIntersect = 0x412,
        CM_removeIgnoreIntersect = 0x413,
        CM_joystickPovDirection = 0x418,
        CM_joystickPovCenter = 0x419,
        CM_setThrottlePosition = 0x41e,
        CM_swapRollYawAxes = 0x42b,
        CM_rearView = 0x42c,
        CM_spaceShipHit = 0x432,
        CM_shipThrottleDeltaAxis = 0x433,
        CM_shipThrottleDeltaSlider = 0x434
    };
}

// the message flag combinations the controllers append with (GameControllerMessageFlags: SEND 0x01? -- the retail value of "send reliable to the server" is 0x83)
namespace SpaceControllerFlags
{
    const uint32_t sendReliableToServer = 0x83;
    const uint32_t sendTeleportAck = 0x23;
}

// MessageQueueGenericValueType<T>: a message holding exactly one value (+4)
template <class T>
class MessageQueueGenericValueType : public MessageQueue::Data
{
public:
    explicit MessageQueueGenericValueType(const T &value) : m_value(value) {}
    virtual ~MessageQueueGenericValueType() {}
    const T &getValue() const { return m_value; }

private:
    T m_value;   // +4
};

// NebulaLightningHitData / EnvironmentalHitData: src/shared/network/messages/world/NebulaHitData.h (one definition shared with spaceVisuals)

// the 0x3f5 ShipDamageMessage payload (MessageQueueGenericValueType<ShipDamageMessage>, the value starts at +8: NetworkId + four raw 32 bit values, see
// ControllerPayloads.h id 0x3F5)
struct ShipDamageMessage
{
    NetworkId attacker;
    uint32_t values[4];          // 8: the position x, y, z and the damage (stores them raw)
    // 0x18: the "local hit" byte (param 4): 1 only for the client's own projectile hits on the player's ship (ShipProjectile)
    // the network unpack leaves it 0 (train 3 integration)
    bool localHit;
    ShipDamageMessage() : localHit(false) { values[0] = values[1] = values[2] = values[3] = 0; }
};

class MessageQueueShipHit : public MessageQueue::Data
{
public:
    // up (0, 0, 0), type 0, both integrities 1
    MessageQueueShipHit() : up_w(0.0f, 0.0f, 0.0f), type(0), integrity(1.0f), previousIntegrity(1.0f) {}
    MessageQueueShipHit(const Vector &up, int hitType, float newIntegrity, float oldIntegrity)
        : up_w(up), type(hitType), integrity(newIntegrity), previousIntegrity(oldIntegrity) {}
    virtual ~MessageQueueShipHit() {}

    Vector up_w;             // +4
    int type;                // +0x10  a ShipHitEffectsManager::HitType
    float integrity;         // +0x14
    float previousIntegrity; // +0x18
};

#endif
