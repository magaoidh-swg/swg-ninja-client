// PlayerShipController.cpp -- construction, installation, the messages, the throttle, the transform traffic and the public autopilot entry points of
// PlayerShipController (see PlayerShipController.h).  The per frame input handling is PlayerShipControllerAlter.cpp, the autopilot PlayerShipControllerAutopilot.cpp.
#include "PlayerShipController.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientShipObjectInterface.h"
#include "CollisionCallbackManager.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "Crc.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Game.h"
#include "GameNetwork.h"
#include "MessageQueueDataTransform.h"
#include "PlayerMessageData.h"
#include "ShipDynamicsModel.h"
#include "ShipMessages.h"
#include "ShipObject.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

namespace
{
    // the DebugFlags of the class
    bool s_debugReport = false;
    bool s_invertPitch = false;
    bool s_renderShipDynamicsModel = false;
    bool s_renderServerShipDynamicsModel = false;
    bool s_renderShipAppearanceExtent = false;
    bool s_renderShipTangibleExtent = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }

    const uint32_t C_docking = 0x10000;   // condition bit 16 (bit 0 of the third condition byte): the ship is docking
}

// shared with PlayerShipControllerAlter.cpp / Autopilot.cpp
namespace PlayerShipControllerInternal
{
    bool g_invertRoll = true;
    bool g_virtualJoystickEnabled = true;
    float g_deadZone = 4.0f;                 // [ClientGame/PlayerShipController] deadZone
    float g_autopilotSlowFactor = 0.0f;      // written by the static initialiser
    bool &invertPitch() { return s_invertPitch; }
    bool dockingCondition(const ShipObject &ship) { return ship.hasCondition(C_docking); }
}

// the InstallTimer only profiles
void PlayerShipController::install()
{
    DebugFlags::registerFlag(s_debugReport, "ClientGame/PlayerShipController", "debugReport");
    DebugFlags::registerFlag(s_invertPitch, "ClientGame/PlayerShipController", "invertPitch");
    DebugFlags::registerFlag(PlayerShipControllerInternal::g_invertRoll, "ClientGame/PlayerShipController", "invertRoll");
    DebugFlags::registerFlag(s_renderShipDynamicsModel, "ClientGame/PlayerShipController", "renderShipDynamicsModel");
    DebugFlags::registerFlag(s_renderServerShipDynamicsModel, "ClientGame/PlayerShipController", "renderServerShipDynamicsModel");
    DebugFlags::registerFlag(s_renderShipAppearanceExtent, "ClientGame/PlayerShipController", "renderShipAppearanceExtent");
    DebugFlags::registerFlag(s_renderShipTangibleExtent, "ClientGame/PlayerShipController", "renderShipTangibleExtent");
    DebugFlags::registerFlag(PlayerShipControllerInternal::g_virtualJoystickEnabled, "ClientGame/PlayerShipController", "virtualJoystickEnabled");
    PlayerShipControllerInternal::g_deadZone = SpaceControlExternals::hooks().configGetFloat("ClientGame/PlayerShipController", "deadZone", PlayerShipControllerInternal::g_deadZone);
    ExitChain::add(&PlayerShipController::remove, "PlayerShipController::remove");
}

void PlayerShipController::remove()
{
    DebugFlags::unregisterFlag(s_debugReport);
    DebugFlags::unregisterFlag(s_invertPitch);
    DebugFlags::unregisterFlag(PlayerShipControllerInternal::g_invertRoll);
    DebugFlags::unregisterFlag(s_renderShipDynamicsModel);
    DebugFlags::unregisterFlag(s_renderServerShipDynamicsModel);
    DebugFlags::unregisterFlag(s_renderShipAppearanceExtent);
    DebugFlags::unregisterFlag(s_renderShipTangibleExtent);
    DebugFlags::unregisterFlag(PlayerShipControllerInternal::g_virtualJoystickEnabled);
}

PlayerShipController::PlayerShipController(ShipObject *newOwner)
    : ShipController(newOwner),
      m_serverShipDynamicsModel(new ShipDynamicsModel),
      m_sendTransformTimer(0.2f),
      m_sendTransformThisFrame(false),
      m_sendReliableTransformTimer(4.0f),
      m_sendReliableTransformThisFrame(false),
      m_previousTransform_p(),
      m_throttlePosition(0.0f),
      m_throttleAcceleration(0.0f),
      m_throttleRepeatDelay(0.0f),
      m_virtualJoystickActive(PlayerShipControllerInternal::g_virtualJoystickEnabled),
      m_shipToFollow(),
      m_serverToClientLastSyncStamp(0),
      m_lockInputState(false),
      m_allowTransformsWhileLocked(false),
      m_sentFinalTransform(false),
      m_autopilotEngaged(false),
      m_autopilotMode(AM_rollLevel),
      m_autopilotTargetHeading(Vector::zero),
      m_autopilotTargetLocation(Vector::zero),
      m_autopilotFollowLocation(Vector::zero),
      m_autoLevelTimer(10.0f),
      m_inFormation(false),
      m_lastJoystickThrottlePosition(-1.0f),
      m_shipThatLastShotPlayer(),
      m_swapRollYawAxes(false),
      m_nearZoneEdge(false),
      m_throttleDeltaSliderPosition(0.0f),
      m_throttleDeltaAxisPosition(0.0f),
      m_sentAutoPilotEngagedMessage(false),
      m_boosterWasActive(false)
{
    // New code, no counterpart in the original: the throttle repeat's pacing counts the frames of the original's pacing from here, so the first alter steps as
    // the original's code path does (OriginalSchedulerFrames' first step only takes the scheduler's count)
    bool ended = false;
    static_cast<void>(m_throttleFrames.step(0.0f, ended));
}

PlayerShipController::~PlayerShipController()
{
    delete m_serverShipDynamicsModel;
}

// send the transform the frame decided on
void PlayerShipController::conclude()
{
    ShipObject *const ship = getShipOwner();
    if (ship && ship->isInitialized())
    {
        const NetworkId &id = ship->getNetworkId();
        if (id != NetworkId::cms_invalid && (m_sendReliableTransformThisFrame || m_sendTransformThisFrame))
        {
            const Transform transform = ship->getTransform_o2p();
            bool send = true;
            if (!m_sendReliableTransformThisFrame)
                send = transform != m_previousTransform_p;   // operator!=: a standing ship sends nothing
            if (send)
            {
                m_previousTransform_p = transform;
                sendTransform(m_sendReliableTransformThisFrame);
            }
        }
    }
    ClientController::conclude();
}

// the server corrected the position of the ship after a collision
void PlayerShipController::receiveTransform(const ShipUpdateTransformCollisionMessage &message)
{
    ShipObject *const ship = getShipOwner();
    const Transform &modelTransform = m_shipDynamicsModel->getTransform();
    const float clientX = modelTransform.getMatrix()[0][3];
    const float clientY = modelTransform.getMatrix()[1][3];
    const float clientZ = modelTransform.getMatrix()[2][3];
    const Transform &serverTransform = message.getTransform();
    const float serverX = serverTransform.getMatrix()[0][3];
    const float serverY = serverTransform.getMatrix()[1][3];
    const float serverZ = serverTransform.getMatrix()[2][3];
    const float radius = ship->getAppearanceSphereRadius();
    const Vector serverVelocity(message.getVelocity().x, message.getVelocity().y, message.getVelocity().z);

    m_serverShipDynamicsModel->setTransform(serverTransform);
    m_serverShipDynamicsModel->setVelocity(serverVelocity);

    const double dx = r(static_cast<double>(clientX) - serverX);
    const double dy = r(static_cast<double>(clientY) - serverY);
    const double dz = r(static_cast<double>(clientZ) - serverZ);
    const double radiusSquared = r(static_cast<double>(radius) * radius);
    const double distanceSquared = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));   // (dz*dz + dy*dy) + dx*dx
    if (radiusSquared < distanceSquared)
    {
        m_shipDynamicsModel->setTransform(serverTransform);
        m_shipDynamicsModel->setVelocity(serverVelocity);
        ship->setTransform_o2p(m_shipDynamicsModel->getTransform());
        if (CollisionProperty *const collisionProperty = ship->getCollisionProperty())
            collisionProperty->storePosition();
    }
}

// while the ship is docking the server flies it and the client only mirrors the server model
void PlayerShipController::receiveTransform(const ShipUpdateTransformMessage &message)
{
    ShipObject *const ship = getShipOwner();
    if (PlayerShipControllerInternal::dockingCondition(*ship))
    {
        const uint32_t syncStampLong = message.getSyncStampLong();
        if (m_serverToClientLastSyncStamp != 0
            && static_cast<int>(GameNetwork::syncStampLongDeltaTime(static_cast<int>(m_serverToClientLastSyncStamp), static_cast<int>(syncStampLong))) < 1)
            return;
        m_serverToClientLastSyncStamp = syncStampLong;
        m_shipDynamicsModel->setTransform(message.getTransform());
        m_shipDynamicsModel->setVelocity(message.getVelocity());
    }
}

// the server moved the ship (teleport): take the transform over and acknowledge the movement counter
void PlayerShipController::handleNetUpdateTransform(const MessageQueueDataTransform &message)
{
    const int sequence = static_cast<int>(message.getSyncStamp());   // +4 of the message
    Object *const owner = getOwner();
    if (owner && owner->isInitialized() && sequence >= 0)
    {
        if (owner->getAttachedTo())
            owner->setParentCell(CellProperty::getWorldCellProperty());
        CellProperty::setPortalTransitionsEnabled(false);
        owner->setTransform_o2p(message.getTransform());
        CellProperty::setPortalTransitionsEnabled(true);
        CollisionWorld::objectWarped(owner);
        m_shipDynamicsModel->setTransform(message.getTransform());
        m_shipDynamicsModel->makeStationary();
        m_serverShipDynamicsModel->setTransform(message.getTransform());
        m_serverShipDynamicsModel->makeStationary();
    }
    appendMessage(SpaceControllerMessage::CM_teleportAck, 0.0f, new MessageQueueDataIntResponse(sequence), SpaceControllerFlags::sendTeleportAck);
}

void PlayerShipController::handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &) {}

void PlayerShipController::handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags)
{
    using namespace SpaceControllerMessage;
    if (message == CM_shipDamageMessage)
    {
        // the damage message is relayed when there is a player and the attacker id is valid
        if (Game::getPlayer() && data)
        {
            // the original's queue data is always the MessageQueueGenericValueType<ShipDamageMessage> of its unpack (the default value, then the unpack
            // reads the attacker and the four raw values; the local hit byte +0x18 stays 0) and it reads the value at +8 without a test.  In this
            // client the network delivers the unpacked wire value instead (ControllerWireBridge::makeQueueData wraps ShipDamageMessageData in a
            // MessageQueueWirePayload), so the same value is built from it; a message queued in process keeps the original's class
            ShipDamageMessage fromWire;
            const ShipDamageMessage *damage = 0;
            if (const ShipDamageMessageData *const wire = MessageQueueWirePayload::payloadOf<ShipDamageMessageData>(data))
            {
                fromWire.attacker = NetworkId(static_cast<NetworkId::NetworkIdType>(wire->ship));
                fromWire.values[0] = wire->value0;                                                 // four raw 32 bit reads
                fromWire.values[1] = wire->value1;
                fromWire.values[2] = wire->value2;
                fromWire.values[3] = wire->value3;
                damage = &fromWire;
            }
            else if (const MessageQueueGenericValueType<ShipDamageMessage> *const queued = dynamic_cast<const MessageQueueGenericValueType<ShipDamageMessage> *>(data))
                damage = &queued->getValue();
            if (damage && damage->attacker != NetworkId::cms_invalid)
                SpaceControlExternals::hooks().shipDamageMessage(damage->attacker, damage);
        }
        return;
    }
    if (message == CM_addIgnoreIntersect || message == CM_removeIgnoreIntersect)
    {
        // the original static_casts the queue data to MessageQueueGenericValueType<NetworkId> (the class of its unpack, pack) and reads the id at +8
        // after a NULL test.  The network of this client delivers the unpacked wire value (ControllerWireBridge::makeQueueData wraps NetworkIdData in a
        // MessageQueueWirePayload), so the id is read from it first (a static_cast would read the wrapper as the id); a message queued in process keeps the
        // original's class and cast
        NetworkId other;
        bool haveId = false;
        if (const NetworkIdData *const wire = MessageQueueWirePayload::payloadOf<NetworkIdData>(data))
        {
            other = NetworkId(static_cast<NetworkId::NetworkIdType>(wire->networkId));
            haveId = true;
        }
        else if (data && !dynamic_cast<const MessageQueueWirePayload *>(data))
        {
            other = static_cast<const MessageQueueGenericValueType<NetworkId> *>(data)->getValue();
            haveId = true;
        }
        if (haveId)
        {
            if (message == CM_addIgnoreIntersect)
                CollisionCallbackManager::addIgnoreIntersect(getOwner()->getNetworkId(), other);
            else
                CollisionCallbackManager::removeIgnoreIntersect(getOwner()->getNetworkId(), other);
        }
        return;
    }
    ShipController::handleMessage(message, value, data, flags);
}

// the booster pins the throttle to full
float PlayerShipController::getThrottlePosition() const
{
    const ShipObject *const ship = const_cast<PlayerShipController *>(this)->getShipOwner();
    if (ship && ship->isBoosterActive())
        return 1.0f;
    return m_throttlePosition;
}

void PlayerShipController::setThrottlePosition(float throttlePosition, bool stopAutopilot)
{
    if (!m_lockInputState)
    {
        if (0.0f <= throttlePosition)
        {
            if (1.0f < throttlePosition)
                throttlePosition = 1.0f;
        }
        else
            throttlePosition = 0.0f;
        m_throttlePosition = throttlePosition;
        if (throttlePosition < 0.01f)
            m_throttlePosition = 0.0f;
        if (stopAutopilot)
            cancelAutopilot();
    }
}

void PlayerShipController::setThrottlePositionFromJoystick(float joystickThrottlePosition, bool forceOverride)
{
    if (!m_lockInputState
        && (forceOverride || joystickThrottlePosition <= static_cast<float>(r(static_cast<double>(m_lastJoystickThrottlePosition) - 0.01f))
            || static_cast<float>(r(static_cast<double>(m_lastJoystickThrottlePosition) + 0.01f)) <= joystickThrottlePosition))
    {
        m_lastJoystickThrottlePosition = joystickThrottlePosition;
        setThrottlePosition(joystickThrottlePosition, true);
    }
}

// the ShipUpdateTransformMessage of the client model
void PlayerShipController::sendTransform(bool reliable)
{
    HighFrameRate::noteEvent(HighFrameRate::E_transformSent);   // the frame probe (SWG_FRAME_PROBE: a count; nothing else)
    ShipObject *const ship = getShipOwner();
    if (PlayerShipControllerInternal::dockingCondition(*ship))
        return;

    if (m_lockInputState)
    {
        if (!m_allowTransformsWhileLocked)
        {
            if (m_sentFinalTransform)
                return;
            m_sentFinalTransform = true;
        }
    }

    const float rollRate = m_lockInputState ? 0.0f : m_shipDynamicsModel->getRollRate();
    const float pitchRate = m_lockInputState ? 0.0f : m_shipDynamicsModel->getPitchRate();
    const float yawRate = m_lockInputState ? 0.0f : m_shipDynamicsModel->getYawRate();
    const Vector velocity = m_lockInputState ? Vector::zero : m_shipDynamicsModel->getVelocity();

    const ShipUpdateTransformMessage message(0, m_shipDynamicsModel->getTransform(), velocity, yawRate, pitchRate, rollRate, GameNetwork::getServerSyncStampLong());
    SpaceControlExternals::hooks().sendNetworkMessage(message, reliable);

    m_serverShipDynamicsModel->setTransform(m_shipDynamicsModel->getTransform());
    m_serverShipDynamicsModel->setVelocity(m_shipDynamicsModel->getVelocity());
}

void PlayerShipController::lockInputState(bool lock, bool allowTransforms)
{
    m_lockInputState = lock;
    m_allowTransformsWhileLocked = allowTransforms;
    if (!lock)
        m_sentFinalTransform = false;
}

// the public entry points cancel the running autopilot first
void PlayerShipController::engageAutopilotRollLevel()
{
    cancelAutopilot();
    internalEngageAutopilotRollLevel();
}

void PlayerShipController::engageAutopilotFullyLevel()
{
    cancelAutopilot();
    internalEngageAutopilotFullyLevel();
}

void PlayerShipController::engageAutopilotToLocation(const Vector &target)
{
    cancelAutopilot();
    turnOffBooster();
    internalEngageAutopilotToLocation(target);
}

void PlayerShipController::engageAutopilotToDirection(const Vector &direction)
{
    cancelAutopilot();
    internalEngageAutopilotToDirection(direction);
}

void PlayerShipController::engageAutopilotFollow(ShipObject &target)
{
    cancelAutopilot();
    turnOffBooster();
    internalEngageAutopilotFollow(target);
}

// set the throttle to the speed of the target
void PlayerShipController::matchSpeed(const ShipObject &target)
{
    ShipObject *const ship = getShipOwner();
    if (ship)
    {
        const float maximumSpeed = ship->getShipActualSpeedMaximum();
        if (maximumSpeed > 0.0f)
            setThrottlePosition(static_cast<float>(r(static_cast<double>(target.getCurrentSpeed()) / maximumSpeed)), false);
    }
}

// the "boosterOff" command when the booster is on
void PlayerShipController::turnOffBooster() const
{
    static uint32_t s_boosterOffCrc = 0;
    static bool s_crcInitialised = false;
    if (!s_crcInitialised)
    {
        s_crcInitialised = true;
        s_boosterOffCrc = Crc::normalizeAndCalculate("boosterOff");
    }
    const ShipObject *const ship = const_cast<PlayerShipController *>(this)->getShipOwner();
    if (ship && ship->isBoosterActive())
        ClientCommandQueue::enqueueCommand(s_boosterOffCrc, NetworkId::cms_invalid, Unicode::String(), false, 0);
}
