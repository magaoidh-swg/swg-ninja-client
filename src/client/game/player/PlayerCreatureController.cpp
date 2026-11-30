// PlayerCreatureController.cpp -- see PlayerCreatureController.h.  The
// floating point expressions follow the original (x87, 53 bit precision control: intermediate results are doubles, every store to a float member rounds;
// the association order of the sums is the original's).
#include "PlayerCreatureController.h"

#include "AlterResult.h"
#include "CameraExternals.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ConfigClientGame.h"
#include "CreatureBuildingExternals.h"
#include "CreatureObject.h"
#include "LocalMachineOptionManager.h"
#include "MathCommon.h"
#include "MessageQueueDataTransform.h"
#include "ObjectExternals.h"
#include "PlayerControlExternals.h"
#include "PlayerMessageData.h"
#include "TangibleObject.h"
#include "VolumeContainer.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace
{
    using ObjectExternals::unimplemented;

    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    PlayerControlExternals::Hooks &playerHooks() { return PlayerControlExternals::hooks(); }

    // the statics of the module
    bool s_installed = false;
    bool s_runWhenMoving = true;           // the initial byte of the image is 1
    bool s_debugReport = false;
    bool s_debugPrintClosestObject = false;
    bool s_logTransformUpdates = false;
    bool s_renderServerTransform = false;
    bool s_logServerMovementData = false;
    bool s_forceSend = false;
    bool s_resendPending = false;
    float s_smoothedTurn = 0.0f;
    float s_idleResendInterval = 300.0f;
    float s_idleResendTimer = 0.0f;
    float s_burstResendInterval = 10.0f;
    float s_burstResendTimer = 0.0f;
    float s_periodicTimer = 0.0f;

    // the float constants of the image
    // pi is SharedMath::PI (the client reads its own copy of the float)
    const float k_degreesToRadians = 0.0055555557f;
    const float k_half = 0.5f;
    const float k_octagonSmallest = 0.25f;
    const float k_octagonMiddle = 0.34375f;
    const float k_one = 1.0f;
    const float k_lightHeightMargin = 0.1f;
    const float k_unitDistanceFar = 6.0f;
    const float k_unitDistanceNear = 1.5f;
    const float k_thresholdFar = 3.0f;
    const float k_thresholdNear = 0.5f;
    const float k_approachScaleNear = 0.3f;
    const float k_approachDistanceFactor = 0.8f;
    const float k_rightAngleDegrees = 90.0f;
    const float k_minusOne = -1.0f;
    const float k_cameraYawEpsilon = 0.001f;
    const float k_inputThreshold = 1e-05f;
    const float k_worldEdgeMargin = 512.0f;
    const float k_maxInputIdle = 2.0f;
    const float k_lightRangeRider = 16.0f;
    const float k_lightRangeWalker = 8.0f;
    const float k_lightLinearAttenuationRider = 0.05f;
    const float k_lightLinearAttenuationWalker = 0.1f;
    const float k_transformEpsilon = 0.001f;       // the two tolerances of the Transform comparison

    // compiled copy: the product of the rows of the transform with the vector
    Vector rowsTimes(const Transform &t, const Vector &v)
    {
        const double vx = d(v.x), vy = d(v.y), vz = d(v.z);
        Vector r;
        r.z = f((d(t.matrix[2][2]) * vz + d(t.matrix[2][0]) * vx) + d(t.matrix[2][1]) * vy);
        r.y = f((d(t.matrix[1][2]) * vz + d(t.matrix[1][0]) * vx) + d(t.matrix[1][1]) * vy);
        r.x = f((d(t.matrix[0][2]) * vz + d(t.matrix[0][1]) * vy) + vx * d(t.matrix[0][0]));
        return r;
    }

    Vector subtract(const Vector &a, const Vector &b)
    {
        return Vector(f(d(a.x) - d(b.x)), f(d(a.y) - d(b.y)), f(d(a.z) - d(b.z)));
    }

    CreatureObject *creatureOf(Object *object)
    {
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        return clientObject ? clientObject->asCreatureObject() : 0;
    }

    // the first entry of the defender list of a tangible object (0x2fc / 0x300 of the object), the invalid id when it is empty
    NetworkId firstDefender(Object *object)
    {
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : 0;
        if (tangible && !tangible->getDefenders().empty())
            return tangible->getDefenders().front();
        return NetworkId();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// statics

void PlayerCreatureController::install()
{
    s_runWhenMoving = ConfigClientGame::getRunWhenMoving();
    // the debug flags ClientGame/PlayerCreatureController (DebugFlags::registerFlag) are plain statics here
    s_debugReport = false;
    s_debugPrintClosestObject = false;
    s_logTransformUpdates = false;
    s_renderServerTransform = false;
    s_logServerMovementData = false;
    if (LocalMachineOptionManager::isInstalled())
        LocalMachineOptionManager::registerOption(s_runWhenMoving, "clientGame", "runWhenMoving");
    else
        unimplemented("PlayerCreatureController::install: LocalMachineOptionManager is not installed, the saved runWhenMoving option is not applied");
    s_installed = true;
}

void PlayerCreatureController::remove() { s_installed = false; }
bool PlayerCreatureController::isInstalled() { return s_installed; }

void PlayerCreatureController::setRunWhenMoving(bool run) { s_runWhenMoving = run; }
bool PlayerCreatureController::getRunWhenMoving() { return s_runWhenMoving; }

bool PlayerCreatureController::debugFlagReport() { return s_debugReport; }
bool PlayerCreatureController::debugFlagLogTransformUpdates() { return s_logTransformUpdates; }
void PlayerCreatureController::setDebugFlags(bool report, bool printClosestObject, bool logTransformUpdates, bool renderServerTransform, bool logServerMovementData)
{
    s_debugReport = report;
    s_debugPrintClosestObject = printClosestObject;
    s_logTransformUpdates = logTransformUpdates;
    s_renderServerTransform = renderServerTransform;
    s_logServerMovementData = logServerMovementData;
}

bool PlayerCreatureController::getForceSend() { return s_forceSend; }
void PlayerCreatureController::setForceSend(bool force) { s_forceSend = force; }
bool PlayerCreatureController::getResendPending() { return s_resendPending; }
void PlayerCreatureController::setResendPending(bool pending) { s_resendPending = pending; }
float PlayerCreatureController::getSmoothedTurn() { return s_smoothedTurn; }

void PlayerCreatureController::resetStaticState()
{
    s_runWhenMoving = true;
    s_forceSend = false;
    s_resendPending = false;
    s_smoothedTurn = 0.0f;
    s_idleResendInterval = 300.0f;
    s_idleResendTimer = 0.0f;
    s_burstResendInterval = 10.0f;
    s_burstResendTimer = 0.0f;
    s_periodicTimer = 0.0f;
}

void PlayerCreatureController::setStaticTimers(float smoothedTurn, float idleResendTimer, float burstResendTimer, float periodicTimer)
{
    s_smoothedTurn = smoothedTurn;
    s_idleResendTimer = idleResendTimer;
    s_burstResendTimer = burstResendTimer;
    s_periodicTimer = periodicTimer;
}

void PlayerCreatureController::getStaticTimers(float &smoothedTurn, float &idleResendTimer, float &burstResendTimer, float &periodicTimer)
{
    smoothedTurn = s_smoothedTurn;
    idleResendTimer = s_idleResendTimer;
    burstResendTimer = s_burstResendTimer;
    periodicTimer = s_periodicTimer;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction

PlayerCreatureController::PlayerCreatureController(Object *newOwner)
    : CreatureController(newOwner),
      m_unusedWord(0),
      m_cameraYaw(0.0f),
      m_moveRelativeToCamera(false),
      m_currentSpeed(0.0f),
      m_unreliableInterval(0.2f),            // 0x3e4ccccd
      m_unreliableTimer(0.0f),
      m_unreliableDue(false),
      m_lastSentTransform(),                 // identity
      m_reliableInterval(4.0f),              // 0x40800000
      m_reliableTimer(0.0f),
      m_reliableDue(false),
      m_lastReliableTransform(),
      m_targetCallback(0),
      m_targetCallbackData(0),
      m_callbackReferenceTarget(),
      m_target(),
      m_targetDirection(0.0f, 0.0f, 0.0f),
      m_autoRun(false),
      m_mouseControlState(0),
      m_light(0),
      m_unusedWatcher(),
      m_unusedTransform(Transform::identity),
      m_targetName(),
      m_inputActiveTime(0.0f),
      m_unscaledSpeed(0.0f),
      m_transformFrames(),
      m_transformSendFrame(false)
{
}

PlayerCreatureController::~PlayerCreatureController()
{
    if (m_light)
        playerHooks().destroyPlayerLight(m_light, false);   // the deleting destructor of the light
    m_light = 0;
}

// the accessors below are inline in the original

float PlayerCreatureController::getTransformSendSpeed() const { return m_currentSpeed; }
void PlayerCreatureController::slot15(float speed) { m_currentSpeed = speed; }
float PlayerCreatureController::getTargetSpeed() const { return m_unscaledSpeed; }

// a mounted player does not move itself
bool PlayerCreatureController::isMoving() const
{
    Object *const owner = const_cast<PlayerCreatureController *>(this)->getOwner();
    if (!owner)
        return true;
    CreatureObject *const creature = creatureOf(owner);
    if (!creature)
        return true;
    return !creature->getHasMount();
}

void PlayerCreatureController::setCameraYaw(float yaw, bool moveRelativeToCamera)
{
    const double difference = d(m_cameraYaw) - d(yaw);
    if (difference < -d(k_cameraYawEpsilon) || difference > d(k_cameraYawEpsilon))
    {
        m_cameraYaw = yaw;
        m_moveRelativeToCamera = moveRelativeToCamera;
    }
}

void PlayerCreatureController::setTargetChangedCallback(TargetCallback callback, void *data)
{
    m_targetCallback = callback;
    m_targetCallbackData = data;
    Object *const owner = getOwner();
    CreatureObject *const creature = creatureOf(owner);
    m_callbackReferenceTarget = creature ? creature->getLookAtTarget().getNetworkId() : NetworkId();   // the id at owner + 0x598
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// messages to the server

void PlayerCreatureController::sendDataTransform(const Transform &transform)
{
    m_lastSentTransform = transform;
    MessageQueueDataTransform *const data = new MessageQueueDataTransform(static_cast<uint32_t>(nextSequenceNumber()), transform, 0);
    appendMessage(0x71, 0.0f, data, 0x2b);
}

void PlayerCreatureController::sendTeleportAck(int sequence)
{
    appendMessage(0x13f, 0.0f, new MessageQueueDataIntResponse(sequence), 0x23);
}

void PlayerCreatureController::sendCommandQueueEnqueue(uint32_t sequenceId, uint32_t commandHash, const NetworkId &target, const Unicode::String &params)
{
    appendMessage(0x116, 0.0f, new MessageQueueCommandQueueEnqueue(sequenceId, commandHash, target, params), 0x23);
}

void PlayerCreatureController::sendCommandQueueRemove(uint32_t sequenceId)
{
    appendMessage(0x117, 0.0f, new MessageQueueCommandQueueRemove(sequenceId), 0x23);
}

// the server moved the player (or its mount): take the transform over and acknowledge the movement counter
void PlayerCreatureController::handleNetUpdateTransform(const MessageQueueDataTransform &message)
{
    m_unusedWord = static_cast<int>(message.getSyncStamp());
    Object *const owner = getOwner();
    if (owner)
    {
        Object *applied = owner;
        ClientController *controller = this;
        CreatureObject *const creature = creatureOf(owner);
        if (creature && creature->getHasMount())
        {
            Object *const mount = creature->getMountedCreature();
            if (mount && mount->getController())
            {
                if (CreatureController *const mountController = dynamic_cast<CreatureController *>(mount->getController()))
                {
                    applied = mount;
                    controller = mountController;
                }
            }
        }
        if (applied->isInitialized() && static_cast<int>(message.getSyncStamp()) >= 0)
        {
            controller->ClientController::handleNetUpdateTransform(message);   // not the virtual override
            playerHooks().serverTransformApplied(applied);
        }
    }
    sendTeleportAck(static_cast<int>(message.getSyncStamp()));
}

void PlayerCreatureController::handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message)
{
    m_unusedWord = static_cast<int>(message.getSyncStamp());
    Object *const owner = getOwner();
    if (owner)
    {
        Object *applied = owner;
        ClientController *controller = this;
        CreatureObject *const creature = creatureOf(owner);
        if (creature && creature->getHasMount())
        {
            Object *const mount = creature->getMountedCreature();
            if (mount && mount->getController())
            {
                if (CreatureController *const mountController = dynamic_cast<CreatureController *>(mount->getController()))
                {
                    applied = mount;
                    controller = mountController;
                }
            }
        }
        if (applied->isInitialized() && static_cast<int>(message.getSyncStamp()) >= 0)
        {
            controller->ClientController::handleNetUpdateTransformWithParent(message);
            playerHooks().serverTransformApplied(applied);
        }
    }
    sendTeleportAck(static_cast<int>(message.getSyncStamp()));
}

// PlayerCreatureController::handleMessage (the server message dispatcher) is in PlayerCreatureControllerMessages.cpp

// ---------------------------------------------------------------------------------------------------------------------------------------
// target

void PlayerCreatureController::setTarget(Object *target)
{
    Object *const oldTarget = m_target.getPointer();
    if (oldTarget != target && !m_targetName.empty())
        playerHooks().targetMessage(0, m_targetName);   // the previous target was lost

    if (oldTarget != target)
        m_target = target;   // drops the watch of the old object and watches the new one

    if (target)
    {
        const Vector targetPosition = target->getTransform_o2w().getPosition_p();
        m_targetDirection = getOwner()->getTransform_o2w().rotateTranslate_p2l(targetPosition);
        m_targetDirection.y = 0.0f;
        if (m_targetDirection.z < 0.0f)
            m_targetDirection.z = -m_targetDirection.z;
        m_targetDirection.normalize();
        ClientObject *const clientObject = target->asClientObject();
        if (clientObject)
            m_targetName = clientObject->getLocalizedName();
        else
            m_targetName.clear();
        playerHooks().targetMessage(1, m_targetName);   // a target was acquired
    }
    else
        m_targetName.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the light

void PlayerCreatureController::createLight()
{
    if (m_light)
        return;
    m_light = playerHooks().createPlayerLight();   // a Light (sizeof 0x128) of type 3 with the player light colour
    if (!m_light)
        return;
    playerHooks().setPlayerLightParameters(m_light, k_lightRangeWalker, k_lightLinearAttenuationWalker);   // range 8.0, linear attenuation 0.1
    m_light->addToWorld();
}

// the light block of realAlter
void PlayerCreatureController::updateLight(Object *owner, bool mounted)
{
    const float radius = owner->getAppearanceSphereRadius();
    const Vector local(0.0f, f(d(radius) + d(radius) + d(k_lightHeightMargin)), k_one);
    const Vector world = owner->getTransform_o2w().rotateTranslate_l2p(local);
    m_light->setParentCell(owner->getParentCell());
    m_light->setPosition_w(world);
    if (!mounted)
        playerHooks().setPlayerLightParameters(m_light, k_lightRangeWalker, k_lightLinearAttenuationWalker);
    else
        playerHooks().setPlayerLightParameters(m_light, k_lightRangeRider, k_lightLinearAttenuationRider);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// periodic

void PlayerCreatureController::periodicCheck(float time)
{
    const double sum = d(s_periodicTimer) + d(time);
    s_periodicTimer = f(sum);
    if (sum > 1.0)
    {
        s_periodicTimer = 0.0f;
        playerHooks().periodicPlayerUpdate(getOwner());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// movement helpers

double PlayerCreatureController::getSlopeSpeedFactor(Object *object)
{
    if (!object)
        return 0.0;
    CreatureObject *const creature = creatureOf(object);
    const bool onFloor = playerHooks().objectIsOnFloor(object);
    if (!object->isInWorldCell() || onFloor || !creature)
        return 1.0;
    const Transform &o2w = object->getTransform_o2w();
    const Vector position(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    float height = 0.0f;
    Vector normal(0.0f, 0.0f, 0.0f);
    if (!playerHooks().getTerrainHeightAndNormal(position, height, normal))
        return 1.0;
    const float threshold = f(-std::cos((d(k_rightAngleDegrees) - d(creature->getSlopeModAngle())) * d(SharedMath::PI) * d(k_degreesToRadians)));
    const float percent = creature->getSlopeModPercent();
    const Transform &t = object->getTransform_o2w();
    const double dot = (d(normal.z) * d(t.matrix[2][2]) + d(normal.y) * d(t.matrix[1][2])) + d(normal.x) * d(t.matrix[0][2]);
    if (dot < d(threshold))
        return ((dot - d(threshold)) / (d(k_minusOne) - d(threshold))) * (d(percent) - d(k_one)) + d(k_one);
    return 1.0;
}

void PlayerCreatureController::computeTargetApproach(float yaw, Object *owner, Object *target, Vector &out, Vector &targetDirection)
{
    // the two objects are fighting each other: the first defender of one is the other
    const bool inCombat = firstDefender(owner) == target->getNetworkId() || firstDefender(target) == owner->getNetworkId();
    Object *approached = target;
    if (!inCombat)
    {
        CreatureObject *const targetCreature = creatureOf(target);
        if (targetCreature && targetCreature->hasState(CreatureObject::S_ridingMount))
        {
            if (Object *const mount = targetCreature->getMountedCreature())
                approached = mount;
        }
    }

    Transform frame;   // identity
    frame.yaw_l(yaw);
    const float threshold = inCombat ? k_thresholdNear : k_thresholdFar;

    const Transform &ownerTransform = owner->getTransform_o2w();
    const Vector ownerPosition(ownerTransform.matrix[0][3], ownerTransform.matrix[1][3], ownerTransform.matrix[2][3]);
    const Transform &approachedTransform = approached->getTransform_o2w();
    const Vector approachedPosition(approachedTransform.matrix[0][3], approachedTransform.matrix[1][3], approachedTransform.matrix[2][3]);

    // the offset from the owner to the approached object in the yaw frame (the translation of the frame is zero)
    const double dxd = d(approachedPosition.x) - d(ownerPosition.x);
    const double dyd = d(approachedPosition.y) - d(ownerPosition.y);
    const double dzd = d(approachedPosition.z) - d(ownerPosition.z);
    const float dzf = f(dzd);                       // stored as a float
    const float dxf = f(dxd - d(frame.matrix[0][3]));   // stored as a float
    const double dy = dyd - d(frame.matrix[1][3]);
    const double dz = d(dzf) - d(frame.matrix[2][3]);
    const Transform &m = frame;
    const Vector local(f((d(m.matrix[2][0]) * dz + d(m.matrix[1][0]) * dy) + d(m.matrix[0][0]) * d(dxf)),
                       f((d(m.matrix[2][1]) * dz + d(m.matrix[1][1]) * dy) + d(m.matrix[0][1]) * d(dxf)),
                       f((d(m.matrix[2][2]) * dz + d(m.matrix[1][2]) * dy) + d(m.matrix[0][2]) * d(dxf)));

    // the octagonal distance approximation: sorted absolute components, smallest * 0.25 + middle * 0.34375 + largest
    float smallest = std::fabs(local.x);
    float middle = std::fabs(local.y);
    double largest = std::fabs(d(local.z));
    if (middle < smallest)
    {
        const float swap = smallest;
        smallest = middle;
        middle = swap;
    }
    if (largest < d(smallest))
    {
        const double swap = largest;
        largest = d(smallest);
        smallest = f(swap);
    }
    if (largest < d(middle))
    {
        const double swap = largest;
        largest = d(middle);
        middle = f(swap);
    }
    const float distanceApprox = f((d(middle) * d(k_octagonMiddle) + d(smallest) * d(k_octagonSmallest)) + largest);
    const double distanceToSurface = d(distanceApprox) - d(approached->getAppearanceSphereRadius());
    const float distance = f(distanceToSurface);
    if (!(distanceToSurface > d(threshold)) && !std::isnan(distanceToSurface))
    {
        out = Vector(0.0f, 0.0f, 0.0f);
        return;
    }

    float scale = 1.0f;
    const float limit = inCombat ? k_unitDistanceNear : k_unitDistanceFar;
    double wanted;
    if (distance > limit || std::isnan(distance))
        wanted = (d(limit) - d(threshold)) * d(k_half) + d(threshold);
    else
    {
        scale = k_approachScaleNear;
        wanted = d(threshold) * d(k_approachDistanceFactor);
    }
    const float wantedDistance = f(wanted);

    // the offset of the target direction in the world, scaled to the wanted distance
    const Vector worldDirection = rowsTimes(approachedTransform, targetDirection);
    const Vector scaled(f(d(worldDirection.x) * d(wantedDistance)), f(d(worldDirection.y) * d(wantedDistance)), f(d(worldDirection.z) * d(wantedDistance)));
    const Vector toApproached = subtract(approachedPosition, ownerPosition);
    const Vector toPoint = subtract(toApproached, scaled);
    out = frame.rotateTranslate_p2l(toPoint);
    out.normalize();
    out.x = f(d(scale) * d(out.x));
    out.y = f(d(scale) * d(out.y));
    out.z = f(d(scale) * d(out.z));
}

// the creature stays inside the map (a border of 512 m)
void PlayerCreatureController::clampToWorld(Object *mover)
{
    float width = 0.0f;
    if (!playerHooks().getTerrainMapWidth(width))
        return;
    const double half = d(width) * d(k_half);
    const float lowest = f(d(k_worldEdgeMargin) - half);
    const float highest = f(half - d(k_worldEdgeMargin));
    const Transform &o2w = mover->getTransform_o2w();
    float x = o2w.matrix[0][3];
    const float y = o2w.matrix[1][3];
    float z = o2w.matrix[2][3];
    bool changed = false;
    if (x > highest)
    {
        x = highest;
        changed = true;
    }
    if (x < lowest)
    {
        x = lowest;
        changed = true;
    }
    if (z > highest)
    {
        z = highest;
        changed = true;
    }
    if (z < lowest)
    {
        z = lowest;
        changed = true;
    }
    if (changed)
        mover->setPosition_w(Vector(x, y, z));
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// conclude: the transform updates for the server

void PlayerCreatureController::sendTransformUpdate(const Transform &transform, bool reliable, Object *cell)
{
    HighFrameRate::noteEvent(HighFrameRate::E_transformSent);   // the frame probe counts the send (nothing else)
    const NetworkId parentId = cell ? cell->getNetworkId() : NetworkId();
    sendNetUpdateTransform(transform, parentId, reliable);
}

void PlayerCreatureController::conclude()
{
    Object *const owner = getOwner();
    CreatureObject *const creature = creatureOf(owner);
    if (!owner->isInitialized() || (creature && creature->getSeatType() != 0))
    {
        NetworkController::conclude();
        return;
    }
    const NetworkId &ownerId = owner->getNetworkId();
    if (ownerId.getValue() == 0)
        return;   // returns without the base conclude

    // New code, no counterpart in the original: while the original's 30 frames a second are emulated, a DataTransform leaves
    // only on a frame in which realAlter's timers counted a frame of the original's pacing.  The original sends at most one a frame, so never two closer than its
    // frame of 1/30 s; above 30 frames a second a send that became due on its own (the first moving frame after the player stood with a timer due, a reliable one
    // that delayed the unreliable one) would otherwise follow the previous one a real frame later (8 ms at 120).  What is due stays due until such a frame; with
    // the pacing off the flag is never read
    if (HighFrameRate::isActive())
    {
        const bool sendFrame = m_transformSendFrame;
        m_transformSendFrame = false;
        if (!sendFrame)
        {
            NetworkController::conclude();
            return;
        }
    }

    bool reliableSend;
    if (!m_reliableDue && !s_forceSend)
    {
        reliableSend = false;
        if (!m_unreliableDue)
        {
            NetworkController::conclude();
            return;
        }
    }
    else
        reliableSend = true;

    // the transform to report: the creature's, or the mount's while it rides
    const Transform *transform;
    Object *cell;
    if (!(creature && creature->getHasMount()))
    {
        transform = &owner->getTransform_o2p();
        cell = owner->getAttachedTo();
    }
    else
    {
        Object *const mount = creature->getMountedCreature();
        transform = &mount->getTransform_o2p();
        cell = mount->getAttachedTo();
    }

    if (!reliableSend)
    {
        if (!transform->approximates(m_lastSentTransform, k_transformEpsilon, k_transformEpsilon) || s_forceSend)
        {
            m_unreliableDue = false;
            s_forceSend = false;
            m_lastSentTransform = *transform;
            sendTransformUpdate(*transform, false, cell);
        }
    }
    else
    {
        if (!transform->approximates(m_lastReliableTransform, k_transformEpsilon, k_transformEpsilon) || s_forceSend)
        {
            m_reliableDue = false;
            s_forceSend = false;
            m_lastReliableTransform = *transform;
            m_lastSentTransform = *transform;
            sendTransformUpdate(*transform, true, cell);
        }
    }
    NetworkController::conclude();
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// the frame

float PlayerCreatureController::realAlter(float time)
{
    Object *const owner = getOwner();
    CreatureObject *const ownerCreature = creatureOf(owner);
    if (!owner || !ownerCreature)
        return CreatureController::realAlter(time);

    playerHooks().refreshLookAtFlags(owner);
    periodicCheck(time);

    // ship seats (the ship and its turrets are found through the hooks): the seat object that receives the input messages
    Object *seatObject = 0;
    const int seatType = ownerCreature->getSeatType();
    if (seatType != 0)
    {
        if (Object *const ship = playerHooks().getShipOfPlayer())
        {
            seatObject = ship;
            if (seatType >= 4 && seatType <= 11)
                seatObject = playerHooks().findShipSeatObject(ship, seatType - 4);
        }
    }

    // the first pass over the messages: seat input and the light toggle
    MessageQueue *const queue = getMessageQueue();
    for (int i = 0; i < queue->getNumberOfMessages(); ++i)
    {
        int message = 0;
        float value = 0.0f;
        MessageQueue::Data *data = 0;
        uint32_t flags = 0;
        queue->getMessage(i, &message, &value, &data, &flags);
        if (seatObject)
            playerHooks().dispatchSeatMessage(message, seatObject, owner);
        if (message == MSG_toggleLight)
        {
            if (m_light)
            {
                playerHooks().destroyPlayerLight(m_light, true);   // removed from the world, then the deleting destructor
                m_light = 0;
            }
            else
                createLight();
        }
    }

    const bool mounted = ownerCreature->getHasMount();
    Object *const mover = mounted ? ownerCreature->getMountedCreature() : owner;
    if (!mover)
        return CreatureController::realAlter(time);
    CreatureObject *const moverCreature = creatureOf(mover);

    if (m_light)
        updateLight(owner, mounted);

    const bool canMove = ownerCreature->getSeatType() == 0;
    if (canMove)
    {
        if (m_target.getPointer())
        {
            const uint8_t targetPosture = creatureOf(m_target.getPointer()) ? creatureOf(m_target.getPointer())->getVisualPosture() : 0;
            if (targetPosture == CreatureObject::P_incapacitated || targetPosture == CreatureObject::P_dead)
                setTarget(0);
            else
                m_autoRun = false;
        }

        float inputX = 0.0f;   // strafe
        float inputY = 0.0f;
        float inputZ = 0.0f;   // forward
        bool run = s_runWhenMoving;
        float turnInput = 0.0f;
        if (m_autoRun)
            inputZ = 1.0f;
        const bool mouseLook = CameraExternals::hooks().preferencesIsTurnStrafe();
        const bool sceneSteersPlayer = playerHooks().groundSceneCameraSteersPlayer();

        for (int i = 0; i < queue->getNumberOfMessages(); ++i)
        {
            int message = 0;
            float value = 0.0f;
            MessageQueue::Data *data = 0;
            uint32_t flags = 0;
            queue->getMessage(i, &message, &value, &data, &flags);
            if (message == MSG_toggleRun)
            {
                run = !s_runWhenMoving;
                continue;
            }
            switch (message)
            {
            case MSG_axes:
            {
                const MessageQueueDataInputAxes *const axes = static_cast<const MessageQueueDataInputAxes *>(data);
                inputX = f(d(inputX) + d(axes->getStrafe()));
                inputZ = f(d(inputZ) + d(axes->getForward()));
                clearMessageAndData(i);
                delete data;
                break;
            }
            case MSG_strafeLeft:
                inputX = f(d(inputX) - d(k_one));
                break;
            case MSG_strafeRight:
                inputX = f(d(inputX) + d(k_one));
                break;
            case MSG_moveBackward:
                inputZ = f(d(inputZ) - d(k_one));
                break;
            case MSG_moveForward:
                inputZ = f(d(inputZ) + d(k_one));
                break;
            case MSG_mouseYaw:
                if (mouseLook)
                    queue->appendMessage(value <= 0.0f ? MSG_strafeLeft : MSG_strafeRight, 0.0f, 0u);   // seen next frame
                else if (!sceneSteersPlayer && !m_moveRelativeToCamera)
                    turnInput = f(d(value) + d(turnInput));
                break;
            case MSG_strafeAnalogA:
            case MSG_strafeAnalogB:
                inputX = f(d(inputX) + d(value));
                break;
            case MSG_toggleAutoRun:
                if (m_target.getPointer())
                    m_autoRun = false;
                else
                    m_autoRun = !m_autoRun;
                break;
            case MSG_mouseControlStart:
                m_autoRun = false;
                m_mouseControlState = PlayerControlExternals::hooks().gameCursorVisible() ? 2 : 1;
                break;
            case MSG_moveForwardAlt:
                if (m_mouseControlState == 2)
                {
                    if (!playerHooks().gameCursorVisible())
                        m_mouseControlState = 1;
                    int cursorX = 0;
                    int cursorY = 0;
                    playerHooks().getCursorPosition(cursorX, cursorY);
                    uint32_t width = 0;
                    uint32_t height = 0;
                    playerHooks().getScreenSize(width, height);
                    // the width / 2 is an unsigned 64 bit value in the original (fild qword)
                    const double offsetX = static_cast<double>(static_cast<int64_t>(cursorX)) - static_cast<double>(static_cast<uint64_t>(width >> 1));
                    const double offsetZ = static_cast<double>(static_cast<uint64_t>(height >> 1)) - static_cast<double>(static_cast<int64_t>(cursorY));
                    inputX = f(d(f(offsetX)) + d(inputX));
                    inputZ = f(offsetZ + d(inputZ));
                }
                else if (m_mouseControlState == 1)
                {
                    if (playerHooks().gameCursorVisible())
                        m_mouseControlState = 2;
                    inputZ = f(d(inputZ) + d(k_one));
                }
                break;
            case MSG_stopAutoRun:
                m_autoRun = false;
                break;
            default:
                break;
            }
        }

        // the input has been active for a while: let go of the target
        if (inputX == 0.0f && inputY == 0.0f && inputZ == 0.0f)
            m_inputActiveTime = 0.0f;
        else
        {
            const double sum = d(time) + d(m_inputActiveTime);
            m_inputActiveTime = f(sum);
            if (sum > d(k_maxInputIdle) && m_target.getPointer())
                setTarget(0);
        }

        if (m_autoRun)
        {
            switch (moverCreature ? moverCreature->getVisualPosture() : 0)
            {
            case 1:
            case 4:
            case 7:
            case 8:
            case 9:
            case 12:
            case 13:
            case 14:
                m_autoRun = false;
                m_currentSpeed = 0.0f;
                inputX = 0.0f;
                inputY = 0.0f;
                inputZ = 0.0f;
                break;
            default:
                break;
            }
        }

        // the turn
        const double turnRate = moverCreature ? moverCreature->getTurnRateExact(m_currentSpeed, false) : 0.0;
        const float maxTurn = f(d(SharedMath::PI) * turnRate * d(time) * d(k_degreesToRadians));
        const double scaledTurn = turnRate * d(turnInput);
        float turn = f(scaledTurn);
        const float negativeMax = -maxTurn;
        {
            const float *chosen = &turn;
            if (!(scaledTurn < d(maxTurn)))   // also taken for an unordered compare
                chosen = &maxTurn;
            if (!(negativeMax < *chosen))
                chosen = &negativeMax;
            turn = *chosen;
        }
        // the smoothing of the turn towards the previous one
        if ((turn > 0.0f && s_smoothedTurn >= 0.0f && s_smoothedTurn < turn) ||
            (turn < 0.0f && s_smoothedTurn <= 0.0f && turn < s_smoothedTurn))
            turn = f((d(turn) - d(s_smoothedTurn)) * d(time) + d(s_smoothedTurn));
        s_smoothedTurn = turn;

        if (!m_targetName.empty() && !m_target.getPointer())
            setTarget(0);

        Vector input(inputX, inputY, inputZ);
        if (!m_target.getPointer() || inputX != 0.0f || inputY != 0.0f || inputZ != 0.0f || turn != 0.0f)
        {
            input.normalize();
            if (m_moveRelativeToCamera)
                m_cameraYaw = f(std::atan2(d(input.x), d(input.z)) + d(m_cameraYaw));   // fpatan
        }
        else
            computeTargetApproach(m_cameraYaw, owner, m_target.getPointer(), input, m_targetDirection);
        inputX = input.x;
        inputY = input.y;
        inputZ = input.z;

        const float savedX = inputX;
        const float savedZ = inputZ;
        if ((m_hasTransitionTarget && turn != 0.0f) || inputX != 0.0f || inputZ != 0.0f)
            m_hasTransitionTarget = false;   // the animation transition target is dropped (its watcher belongs to the animation package)

        const float runSpeed = f(moverCreature ? moverCreature->getRunSpeedExact(false) : 0.0);
        const float walkSpeed = f(moverCreature ? moverCreature->getWalkSpeedExact(false) : 0.0);
        const double slope = getGroundFlag() ? d(k_one) : getSlopeSpeedFactor(mover);
        const double wantedBase = (run && 0.0f < runSpeed) ? d(runSpeed) : d(walkSpeed);
        const double length = std::sqrt((d(inputY) * d(inputY) + d(inputX) * d(inputX)) + d(inputZ) * d(inputZ));
        const double unscaled = length * wantedBase;
        m_unscaledSpeed = f(unscaled);
        const float targetSpeed = f(unscaled * slope);

        // accelerate / decelerate
        if (targetSpeed > m_currentSpeed)
        {
            // target speed above the current speed
            const double acceleration = moverCreature ? moverCreature->getAccelerationExact(m_currentSpeed, false) : 0.0;
            const double sum = acceleration * d(time) + d(m_currentSpeed);
            m_currentSpeed = f(sum);
            if (sum > d(targetSpeed))
                m_currentSpeed = targetSpeed;
        }
        else if (targetSpeed < m_currentSpeed)
        {
            const double deceleration = moverCreature ? moverCreature->getAccelerationExact(m_currentSpeed, false) : 0.0;
            const double sum = (-deceleration) * d(time) + d(m_currentSpeed);
            m_currentSpeed = f(sum);
            if (sum < d(targetSpeed))
                m_currentSpeed = targetSpeed;
        }

        const uint8_t moverPosture = moverCreature ? moverCreature->getVisualPosture() : 0;
        switch (moverPosture)
        {
        case 1:
        case 4:
        case 8:
        case 9:
        case 12:
            if (savedX != 0.0f || savedZ != 0.0f)
                updatePostureRequest();
            break;
        default:
            break;
        }
        if (getGroundFlag() && moverPosture == 2)
            updatePostureRequest();   // the original tests this twice; the second call finds the request already made

        // the heading of the walk direction: the three entry points of the original, forces the forward input of a
        // camera steered walker that is not mounted, does the rotation
        bool forceForward = false;
        bool rotate = false;
        if (!m_moveRelativeToCamera)
        {
            if (sceneSteersPlayer || m_currentSpeed > 0.0f)
            {
                if (sceneSteersPlayer && m_currentSpeed == 0.0f)
                    forceForward = true;
                rotate = true;
            }
        }
        else
        {
            forceForward = true;
            rotate = true;
        }
        if (forceForward && !mounted)
        {
            inputX = 0.0f;   // the unit z axis
            inputY = 0.0f;
            inputZ = 1.0f;
        }
        if (rotate)
        {
            const double lengthSquared = (d(inputY) * d(inputY) + d(inputX) * d(inputX)) + d(inputZ) * d(inputZ);
            if (std::sqrt(lengthSquared) > d(k_inputThreshold))
            {
                Transform frame;
                if (!playerHooks().getShipOfObject(mover))
                    frame.yaw_l(m_cameraYaw);
                else if (Object *const camera = playerHooks().getGameCamera())
                    frame = camera->getTransform_o2w();
                // the walk direction in the world (the sums as the original associates them)
                const double ix = d(inputX), iy = d(inputY), iz = d(inputZ);
                const float worldX = f((d(frame.matrix[0][1]) * iy + d(frame.matrix[0][0]) * ix) + d(frame.matrix[0][2]) * iz);
                const float worldY = f((d(frame.matrix[1][0]) * ix + d(frame.matrix[1][1]) * iy) + d(frame.matrix[1][2]) * iz);
                const float worldZ = f((d(frame.matrix[2][0]) * ix + d(frame.matrix[2][1]) * iy) + d(frame.matrix[2][2]) * iz);
                const Transform &moverTransform = mover->getTransform_o2w();
                const double first = (d(worldZ) * d(moverTransform.matrix[2][0]) + d(worldY) * d(moverTransform.matrix[1][0])) + d(worldX) * d(moverTransform.matrix[0][0]);
                const double second = (d(worldZ) * d(moverTransform.matrix[2][2]) + d(worldY) * d(moverTransform.matrix[1][2])) + d(worldX) * d(moverTransform.matrix[0][2]);
                const float angle = f(std::atan2(first, second));   // fpatan
                // clamp to +-maxTurn
                float result;
                if (angle < negativeMax)
                    result = negativeMax;
                else if (!(angle <= maxTurn) && !std::isnan(angle))
                    result = maxTurn;
                else
                    result = angle;
                if (result != 0.0f)
                    mover->yaw_o(result);
            }
        }

        // the turn input (keyboard / mouse) rotates the character as well
        if (turn != 0.0f && (!sceneSteersPlayer || m_currentSpeed == 0.0f))
            mover->yaw_o(turn);

        // an overfull inventory stops the player
        if (!playerHooks().inventoryOverloadFlag())
        {
            if (const ClientObject *const inventory = ownerCreature->getInventory())
            {
                if (const Property *const property = inventory->getVolumeContainerProperty())
                {
                    const VolumeContainer *const container = static_cast<const VolumeContainer *>(property);
                    const int current = container->getCurrentVolume();
                    const int capacity = container->getTotalVolume();
                    if (current >= capacity + playerHooks().inventoryOverloadMargin())
                        m_currentSpeed = 0.0f;
                }
            }
        }

        // the appearance learns the speed (the walk animation) (SkeletalAppearance2::setDesiredVelocity) with speed * the unit z axis
        if (mover->getAppearance())
            playerHooks().setAppearanceDesiredVelocity(mover, Vector(f(d(m_currentSpeed) * 0.0), f(d(m_currentSpeed) * 0.0), f(d(m_currentSpeed) * 1.0)));
    }

    CreatureController::realAlter(time);   // the result is dropped

    if (canMove)
    {
        if (mover->isInWorldCell())
            clampToWorld(mover);
    }

    if (canMove)
    {
        // the intended target changed: run the one shot callback
        if (m_targetCallback)
        {
            const NetworkId current = ownerCreature->getLookAtTarget().getNetworkId();
            if (current != m_callbackReferenceTarget && current != NetworkId())
            {
                TargetCallback const callback = m_targetCallback;
                void *const callbackData = m_targetCallbackData;
                callback(callbackData);
                m_targetCallback = 0;
                m_targetCallbackData = 0;
            }
        }

        // the timers of the DataTransform updates.  New code: they are fed with the frames of the original's 30 frames a second pacing (HighFrameRate.h; 0 on a
        // frame that ends none of them) -- the four timers are cleared, not reduced, when they fire, so their period is a whole number of frames.  The frames are
        // counted as the scheduler's milliseconds count them -- the original's alter time of a 1/30 s frame is 0.033 s, so the 0.2 s timer fires every 7 frames
        // (0.231 s) and the 4 s one every 122; 120 frames a second would make that 25 frames of 8 ms (0.208 s of real time).  [ClientImprovements] off: `time`
        bool originalFrameEnded = true;
        const float timerTime = m_transformFrames.step(time, originalFrameEnded);
        m_transformSendFrame = originalFrameEnded;   // the frame conclude may send in (read only while the pacing is on)
        const double unreliableSum = d(timerTime) + d(m_unreliableTimer);
        m_unreliableTimer = f(unreliableSum);
        if (unreliableSum >= d(m_unreliableInterval))
        {
            m_unreliableTimer = 0.0f;
            m_unreliableDue = true;
        }
        const double idleSum = d(s_idleResendTimer) + d(timerTime);
        s_idleResendTimer = f(idleSum);
        if (idleSum >= d(s_idleResendInterval))
        {
            s_idleResendTimer = 0.0f;
            m_unreliableDue = true;
            s_forceSend = true;
            m_reliableDue = true;
        }
        const double reliableSum = d(timerTime) + d(m_reliableTimer);
        m_reliableTimer = f(reliableSum);
        if (reliableSum >= d(m_reliableInterval))
        {
            m_reliableTimer = 0.0f;
            m_reliableDue = true;
        }
        if (s_resendPending)
        {
            if (m_unreliableDue || m_reliableDue)
                s_forceSend = true;
            const double burstSum = d(s_burstResendTimer) + d(timerTime);
            s_burstResendTimer = f(burstSum);
            if (burstSum >= d(s_burstResendInterval))
            {
                s_burstResendTimer = 0.0f;
                s_resendPending = false;
                m_unreliableDue = true;
                s_forceSend = true;
                m_reliableDue = true;
            }
        }
    }
    return 0.0f;
}
