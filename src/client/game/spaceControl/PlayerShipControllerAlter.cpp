// PlayerShipControllerAlter.cpp -- PlayerShipController::realAlter: the per frame input handling of the pilot.
//
// Order of the work:
//   1. the look-at component of the target ship is advanced when the targeted component was destroyed
//   2. the input map messages of the frame are folded into stick positions (yaw, pitch, roll), the throttle and the weapon fire flags
//   3. the virtual joystick (mouse in the dead zone box of the CuiIoWin) adds to the sticks
//   4. clamp, invert flags, autopilot / auto level decisions, the lock and the pilot state
//   5. CM_shipDynamicsYaw / Pitch / Roll are appended to the game queue for the cockpit camera
//   6. the dynamics model flies the ship (or, while docking, the ship eases onto the server model), the owner takes the model transform
//   7. weapons fire, the transform send timers run, the zone edge warning, the booster state
#include "PlayerShipController.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientShipObjectInterface.h"
#include "CollisionWorld.h"
#include "CreatureObject.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "PlayerControlExternals.h"
#include "Quaternion.h"
#include "ShipControlMath.h"
#include "ShipDynamicsModel.h"
#include "ShipObject.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "StringId.h"
#include "ClientStringIds.h"

#include <cmath>
#include <cstring>

namespace PlayerShipControllerInternal
{
    extern bool g_invertRoll;
    extern bool g_virtualJoystickEnabled;
    extern float g_deadZone;
    bool &invertPitch();
    bool dockingCondition(const ShipObject &ship);
}

namespace
{
    using ShipControlMath::r;

    float F(double v) { return static_cast<float>(v); }

    // a lerp as compiled: ((b - a) * t) + a
    float lerp(float a, float b, float t) { return F(r(r(r(static_cast<double>(b) - a) * t) + a)); }

    float clampSigned(float v)
    {
        if (v < -1.0f)
            return -1.0f;
        if (v > 1.0f)
            return 1.0f;
        return v;
    }
}

float PlayerShipController::realAlter(float time)
{
    using namespace SpaceControllerMessage;
    SpaceControlExternals::Hooks &hooks = SpaceControlExternals::hooks();
    SpaceControlExternals::Preferences &prefs = SpaceControlExternals::preferences();

    ShipObject *const ship = getShipOwner();
    if (!ship)
        return ClientController::realAlter(time);

    // ---- 1. a destroyed component of the targeted ship: advance to the next targetable slot of the target
    const int lookAtSlot = ship->getPilotLookAtTargetSlot();
    if (lookAtSlot != 0x70)
    {
        Object *const targetObject = ship->getPilotLookAtTarget().getObject();
        if (targetObject && targetObject->asClientObject() && targetObject->asClientObject()->asShipObject())
        {
            ShipObject *const targetShip = targetObject->asClientObject()->asShipObject();
            if (targetShip->isComponentDemolished(lookAtSlot))
                ship->setPilotLookAtTargetSlot(targetShip->getNextValidTargetableSlot(static_cast<ShipChassisSlotType::Type>(lookAtSlot)));
        }
    }

    // ---- 2. the messages
    bool fireWeapon[100];
    std::memset(fireWeapon, 0, sizeof(fireWeapon));
    beginThrottleRepeat(time);

    float yawStick = 0.0f;
    float pitchStick = 0.0f;
    float rollStick = 0.0f;
    float yawJoystick = 0.0f;
    float pitchJoystick = 0.0f;
    float rollJoystick = 0.0f;
    bool cameraLock = false;
    bool decay = true;           // the throttle repeat acceleration decays unless a throttle change message arrived
    bool throttleChanged = false;
    bool swapAxes = false;
    bool fireAll = false;
    bool autopilotOffRequested = false;

    if (!PlayerShipControllerInternal::g_virtualJoystickEnabled)
        m_virtualJoystickActive = false;
    const bool wasVirtualJoystickActive = m_virtualJoystickActive;

    // dead zone in [0, 0.5], sensitivity exponent reciprocal in [0.1, 10]
    const float deadZone = SpaceControlExternals::getJoystickDeadZone();
    const float oneOverSensitivity = F(r(1.0 / r(SpaceControlExternals::getJoystickSensitivity())));
    const bool joystickInverted = prefs.joystickInverted;

    MessageQueue *const queue = hooks.getGameMessageQueue();
    const int count = queue ? queue->getNumberOfMessages() : 0;
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        MessageQueue::Data *data = 0;
        queue->getMessage(i, &message, &value, &data, 0);

        bool checkVirtualJoystick = false;
        switch (message)
        {
        case CM_shipFireWeaponAll:
            fireAll = true;
            break;
        case CM_shipFireWeapon0 + 0: case CM_shipFireWeapon0 + 1: case CM_shipFireWeapon0 + 2: case CM_shipFireWeapon0 + 3:
        case CM_shipFireWeapon0 + 4: case CM_shipFireWeapon0 + 5: case CM_shipFireWeapon0 + 6: case CM_shipFireWeapon0 + 7:
            fireWeapon[message - CM_shipFireWeapon0] = true;
            break;
        case CM_yaw:
        {
            value = F(ShipControlMath::axisCurve(value, oneOverSensitivity, deadZone));
            if (m_swapRollYawAxes)
                rollJoystick = value;
            else
                yawJoystick = value;
            checkVirtualJoystick = true;
            break;
        }
        case CM_pitch:
        {
            value = F(ShipControlMath::axisCurve(value, oneOverSensitivity, deadZone));
            if (!joystickInverted)
                value = -value;
            pitchJoystick = value;
            checkVirtualJoystick = true;
            break;
        }
        case CM_roll:
        {
            value = F(ShipControlMath::axisCurve(value, oneOverSensitivity, deadZone));
            if (m_swapRollYawAxes)
                yawJoystick = value;
            else
                rollJoystick = value;
            checkVirtualJoystick = true;
            break;
        }
        case CM_cameraYawMouse:
        case CM_yawButton:
            yawStick = F(r(static_cast<double>(value) + yawStick));
            break;
        case CM_cameraPitchMouse:
        case CM_pitchButton:
            pitchStick = F(r(static_cast<double>(value) + pitchStick));
            break;
        case CM_rollButton:
            rollStick = F(r(static_cast<double>(value) + rollStick));
            break;
        case CM_cameraLock:
            cameraLock = true;
            break;
        case CM_shipThrottleChangeStart:
            m_throttleRepeatDelay = 0.2f;
            m_throttleAcceleration = 0.0f;
            setThrottlePosition(F(r(r(static_cast<double>(value) * 0.05) + m_throttlePosition)), true);
            decay = false;
            break;
        case CM_shipThrottleChange:
            throttleChanged = true;
            if (m_throttleRepeatDelay <= 0.0f)
            {
                throttleRepeatChange(value);
                decay = false;
            }
            break;
        case CM_shipThrottleSetSlider:
            setThrottlePositionFromJoystick(value, false);
            break;
        case CM_shipThrottleSetAxis:
            setThrottlePositionFromJoystick(F(r(r(1.0 - value) * 0.5)), false);
            break;
        case CM_setThrottlePosition:
            setThrottlePosition(value, true);
            break;
        case CM_swapRollYawAxes:
            swapAxes = true;
            break;
        case CM_shipThrottleDeltaAxis:
            m_throttleDeltaAxisPosition = F(ShipControlMath::axisCurve(value, oneOverSensitivity, deadZone));
            break;
        case CM_shipThrottleDeltaSlider:
        {
            const float centred = F(r(r(static_cast<double>(value) + value) - 1.0));
            m_throttleDeltaSliderPosition = centred;
            m_throttleDeltaSliderPosition = F(ShipControlMath::axisCurve(centred, 1.0f, deadZone));
            break;
        }
        default:
            break;
        }

        if (checkVirtualJoystick && (value < -0.5f || value > 0.5f))
            m_virtualJoystickActive = false;   // a real stick has taken over from the mouse
    }

    // the throttle delta axes (slider / stick) run the throttle while they are off center
    if (m_throttleDeltaSliderPosition <= -0.05f || 0.05f <= m_throttleDeltaSliderPosition)
        setThrottlePosition(F(r(r(static_cast<double>(time) * m_throttleDeltaSliderPosition) + m_throttlePosition)), true);
    else if (m_throttleDeltaAxisPosition <= -0.05f || 0.05f <= m_throttleDeltaAxisPosition)
        setThrottlePosition(F(r(r(static_cast<double>(time) * m_throttleDeltaAxisPosition) + m_throttlePosition)), true);

    m_swapRollYawAxes = swapAxes;

    if (decay)
        decayThrottleRepeat(time);

    // ---- 3. the camera lock and the mouse as virtual joystick
    if (cameraLock)
        autopilotOffRequested = true;
    if (SpaceControlExternals::getPilotMouseModeAutomatic() == SpaceControlExternals::PMM_cockpitCamera)
    {
        autopilotOffRequested = true;
        m_virtualJoystickActive = false;
    }
    else if (autopilotOffRequested)
        m_virtualJoystickActive = false;
    if (cameraLock)
    {
        yawJoystick = 0.0f;
        pitchJoystick = 0.0f;
        rollJoystick = 0.0f;
    }

    const int deadZoneSize = CuiIoWin::getDeadZoneSizeUsable();
    if (!autopilotOffRequested && !CuiManager::getPointerInputActive() && deadZoneSize > 0)
    {
        CuiIoWin *const ioWin = CuiManager::getIoWin();
        if (ioWin)
        {
            UIPoint cursor(0, 0);
            ioWin->getCursorLocation(cursor);
            UIPoint center(0, 0);
            ioWin->getScreenCenter(center);
            if (wasVirtualJoystickActive && !m_virtualJoystickActive)
            {
                ioWin->warpCursor(center.x, center.y);
            }
            else if (PlayerShipControllerInternal::g_virtualJoystickEnabled)
            {
                if (center.x != cursor.x || center.y != cursor.y)
                {
                    m_virtualJoystickActive = true;
                    if (!wasVirtualJoystickActive)
                    {
                        ioWin->warpCursor(center.x, center.y);
                    }
                    else
                    {
                        // the cursor offset from the center inside the dead zone box, scaled so the box edge is full deflection
                        const float curveDeadZone = F(r(PlayerShipControllerInternal::g_deadZone / static_cast<double>(deadZoneSize)));
                        const int half = (deadZoneSize + (deadZoneSize < 0 ? 1 : 0)) >> 1;
                        const int divisor = half > 1 ? half : 1;
                        const float reciprocal = F(r(1.0 / static_cast<double>(divisor)));
                        const int dx = cursor.x - center.x;
                        if (std::fabs(static_cast<double>(dx)) > PlayerShipControllerInternal::g_deadZone)
                        {
                            const float scaled = F(r(static_cast<double>(dx) * reciprocal));
                            yawStick = F(r(ShipControlMath::axisCurve(scaled, 1.0f, curveDeadZone) + yawStick));
                        }
                        const int dy = cursor.y - center.y;
                        if (std::fabs(static_cast<double>(dy)) > PlayerShipControllerInternal::g_deadZone)
                        {
                            const float scaled = F(r(static_cast<double>(dy) * reciprocal));
                            pitchStick = F(r(ShipControlMath::axisCurve(scaled, 1.0f, curveDeadZone) + pitchStick));
                        }
                    }
                }
            }
        }
    }

    // ---- 4. add the joystick, clamp, invert
    yawStick = F(r(static_cast<double>(yawJoystick) + yawStick));
    pitchStick = F(r(static_cast<double>(pitchJoystick) + pitchStick));
    rollStick = F(r(static_cast<double>(rollJoystick) + rollStick));
    yawStick = clampSigned(yawStick);
    pitchStick = clampSigned(pitchStick);
    rollStick = clampSigned(rollStick);
    if (PlayerShipControllerInternal::invertPitch())
        pitchStick = -pitchStick;
    if (PlayerShipControllerInternal::g_invertRoll)
        rollStick = -rollStick;

    // a stick pushed hard, a throttle change or the booster cancel the autopilot / auto level
    const bool boosterNow = ship->isBoosterActive();
    if (std::fabs(yawStick) >= 0.25f || std::fabs(pitchStick) >= 0.25f || std::fabs(rollStick) >= 0.25f || throttleChanged || (!m_boosterWasActive && boosterNow))
    {
        m_autoLevelTimer.setElapsedTime(0.0f);
        cancelAutopilot();
    }
    else if (m_autopilotEngaged)
    {
        doAutopilot(yawStick, pitchStick, rollStick, m_throttlePosition);
    }
    else if (prefs.shipAutolevel)
    {
        if (!m_lockInputState)
        {
            if (std::fabs(yawStick) < 1.1754944e-38f && std::fabs(pitchStick) < 1.1754944e-38f && std::fabs(rollStick) < 1.1754944e-38f)
            {
                const float elapsed = F(r(static_cast<double>(time) + m_autoLevelTimer.getElapsedTime()));
                m_autoLevelTimer.setElapsedTime(elapsed);
                if (elapsed >= m_autoLevelTimer.getExpireTime())
                {
                    m_autoLevelTimer.setElapsedTime(0.0f);
                    internalEngageAutopilotRollLevel();
                }
            }
        }
    }

    if (m_lockInputState && !m_autopilotEngaged)
    {
        yawStick = 0.0f;
        pitchStick = 0.0f;
        rollStick = 0.0f;
    }

    // ---- no pilot / a frozen pilot: no input at all
    CreatureObject *const pilot = ship->getPilot();
    if (!pilot || pilot->hasState(CreatureObject::S_frozen))
    {
        yawStick = 0.0f;
        pitchStick = 0.0f;
        rollStick = 0.0f;
        setThrottlePosition(0.0f, true);
    }

    // ---- 5. the cockpit camera and the HUD read the final sticks next frame
    if (queue)
    {
        queue->appendMessage(CM_shipDynamicsYaw, yawStick, static_cast<uint32_t>(0));
        queue->appendMessage(CM_shipDynamicsPitch, pitchStick, static_cast<uint32_t>(0));
        queue->appendMessage(CM_shipDynamicsRoll, rollStick, static_cast<uint32_t>(0));
    }

    int cameraMode = 0;
    if (hooks.getGroundSceneCameraMode(cameraMode) && cameraMode != 0)
        setThrottlePosition(0.0f, false);

    // ---- 6. fly
    if (!PlayerShipControllerInternal::dockingCondition(*ship))
    {
        {
            const ClientShipObjectInterface shipObjectInterface(ship);
            m_shipDynamicsModel->model(time, yawStick, pitchStick, rollStick, getThrottlePosition(), shipObjectInterface);
        }
        m_serverShipDynamicsModel->setTransform(m_shipDynamicsModel->getTransform());
        m_serverShipDynamicsModel->setVelocity(m_shipDynamicsModel->getVelocity());
        m_serverShipDynamicsModel->setYawRate(m_shipDynamicsModel->getYawRate());
        m_serverShipDynamicsModel->setPitchRate(m_shipDynamicsModel->getPitchRate());
        m_serverShipDynamicsModel->setRollRate(m_shipDynamicsModel->getRollRate());
        {
            const ClientShipObjectInterface shipObjectInterface(ship);
            m_serverShipDynamicsModel->predict(time, shipObjectInterface);
        }
    }
    else
    {
        // docking: the server flies the ship, the client ship eases onto the server model
        const Transform &serverTransform = m_serverShipDynamicsModel->getTransform();
        if (!ship->getTransform_o2p().approximates(serverTransform, 0.001f, 0.001f))
        {
            const CellProperty *const cell = ship->getParentCell();
            const float (*const sm)[4] = serverTransform.getMatrix();
            const float serverX = sm[0][3];
            const float serverY = sm[1][3];
            const float serverZ = sm[2][3];
            const Transform &cellToWorld = cell->getOwner().getTransform_o2w();
            const float (*const cm)[4] = cellToWorld.getMatrix();
            const float worldZ = F(r(r(r(r(static_cast<double>(serverX) * cm[2][0]) + r(static_cast<double>(serverY) * cm[2][1])) + r(static_cast<double>(serverZ) * cm[2][2])) + cm[2][3]));
            const float worldY = F(r(r(r(r(static_cast<double>(serverX) * cm[1][0]) + r(static_cast<double>(serverY) * cm[1][1])) + r(static_cast<double>(serverZ) * cm[1][2])) + cm[1][3]));
            // the x row is summed (y * m01 + z * m02) + x * m00 in the compiled code, unlike the z and y rows
            const float worldX = F(r(r(r(r(static_cast<double>(serverY) * cm[0][1]) + r(static_cast<double>(serverZ) * cm[0][2])) + r(static_cast<double>(serverX) * cm[0][0])) + cm[0][3]));
            const Transform &shipToWorld = ship->getTransform_o2w();
            const float clientZ = shipToWorld.getMatrix()[2][3];
            const float clientY = shipToWorld.getMatrix()[1][3];
            const float clientX = shipToWorld.getMatrix()[0][3];

            float t = F(r(static_cast<double>(time) + time));
            if (0.0f <= t)
            {
                if (1.0f < t)
                    t = 1.0f;
            }
            else
                t = 0.0f;
            Transform blended;
            const Quaternion startOrientation(ship->getTransform_o2p());
            const Quaternion endOrientation(serverTransform);
            // the second clamp of the compiled code reads the unclamped doubled time again
            float t2 = F(r(static_cast<double>(time) + time));
            if (0.0f <= t2)
            {
                if (1.0f < t2)
                    t2 = 1.0f;
            }
            else
                t2 = 0.0f;
            const Quaternion orientation(startOrientation.slerp(endOrientation, t2));
            orientation.getTransform(&blended);
            blended.reorthonormalize();
            blended.getMatrix()[0][3] = lerp(clientX, worldX, t);
            blended.getMatrix()[1][3] = lerp(clientY, worldY, t);
            blended.getMatrix()[2][3] = lerp(clientZ, worldZ, t);
            m_shipDynamicsModel->setTransform(blended);
            m_shipDynamicsModel->makeStationary();
            CollisionWorld::objectWarped(ship);
        }
    }

    ship->setTransform_o2p(m_shipDynamicsModel->getTransform());

    // ---- 7. weapons, send timers, zone edge, booster
    for (int i = 0; i < 100; ++i)
    {
        if ((fireAll || fireWeapon[i]) && !ship->isTurret(i))
            ship->fireWeapon(i);
    }

    // New code, no counterpart in the original: ShipTimer::updateZero clears the timer when it fires, so the 0.2 s / 4 s periods are whole numbers of frames; fed
    // with the frames of the original's 30 frames a second pacing, as the scheduler's milliseconds count them (33 ms a frame, the original's alter time of a
    // 1/30 s frame), they keep the original's rhythm at any frame rate.  [ClientImprovements] off: `time` itself
    bool originalFrameEnded = true;
    const float sendTimerTime = m_transformFrames.step(time, originalFrameEnded);
    static_cast<void>(originalFrameEnded);
    m_sendTransformThisFrame = m_sendTransformTimer.updateZero(sendTimerTime);
    m_sendReliableTransformThisFrame = m_sendReliableTransformTimer.updateZero(sendTimerTime);

    const Transform &shipToWorld = ship->getTransform_o2w();
    const float shipX = shipToWorld.getMatrix()[0][3];
    const float shipY = shipToWorld.getMatrix()[1][3];
    const float shipZ = shipToWorld.getMatrix()[2][3];
    float mapWidth = 0.0f;
    if (PlayerControlExternals::hooks().getTerrainMapWidth(mapWidth))
    {
        const double half = r(static_cast<double>(mapWidth) * 0.5);
        const float limit = F(r(half - 500.0));
        const float resetLimit = F(r(half - 1000.0));
        if (!m_nearZoneEdge)
        {
            if (limit < std::fabs(shipX) || limit < std::fabs(shipY) || limit < std::fabs(shipZ))
            {
                m_nearZoneEdge = true;
                hooks.sendSystemMessage(SpaceControlExternals::SM_zoneEdgeWarning, ClientStringIds::near_zone_edge().localize());
            }
        }
        else if (std::fabs(shipX) < resetLimit && std::fabs(shipY) < resetLimit && std::fabs(shipZ) < resetLimit)
            m_nearZoneEdge = false;
    }

    m_boosterWasActive = ship->isBoosterActive();
    return ClientController::realAlter(time);
}

// the throttle key's repeat (part; three steps so that alterThrottleRepeatForTesting runs the same code)

// the top of the message section: the repeat delay counts down by the alter time.  New code: while the original's pacing is emulated the repeat steps of this
// alter are due only when a frame of the original's 30 frames a second pacing ended (OriginalSchedulerFrames, 33 ms each), with that frame's time; otherwise
// every alter, with its own time (the original's code)
void PlayerShipController::beginThrottleRepeat(float time)
{
    m_throttleRepeatDelay = F(r(static_cast<double>(m_throttleRepeatDelay) - time));
    bool ended = true;
    const float stepTime = m_throttleFrames.step(time, ended);
    m_throttleStepDue = ended;
    m_throttleStepTime = HighFrameRate::isActive() ? stepTime : time;
}

// case CM_shipThrottleChange (0x403) once the repeat delay ran out: the repeat acceleration grows by 0.015 * time (at least 0.002, at most 0.7; mirrored for a
// negative value) and is added to the throttle.  New code: nothing, while the original's pacing is emulated, in an alter in which no frame of that pacing ended
// (the caller still keeps the acceleration from decaying, as the original's one message a frame did)
void PlayerShipController::throttleRepeatChange(float value)
{
    if (!m_throttleStepDue)
        return;
    const float time = m_throttleStepTime;
    float acceleration;
    if (0.0f <= value)
    {
        acceleration = F(r(r(static_cast<double>(time) * 0.015f) + m_throttleAcceleration));
        if (0.002f <= acceleration)
        {
            if (0.7f < acceleration)
                acceleration = 0.7f;
        }
        else
            acceleration = 0.002f;
    }
    else
    {
        const float lowered = F(r(static_cast<double>(m_throttleAcceleration) - r(static_cast<double>(time) * 0.015f)));
        acceleration = -0.7f;
        if (-0.7f <= lowered)
        {
            acceleration = lowered;
            if (-0.002f < lowered)
                acceleration = -0.002f;
        }
    }
    m_throttleAcceleration = acceleration;
    setThrottlePosition(F(r(static_cast<double>(m_throttlePosition) + m_throttleAcceleration)), true);
}

// no throttle change message in this alter: the repeat acceleration relaxes to zero by the alter time (a rule of time, the same at every frame rate)
void PlayerShipController::decayThrottleRepeat(float time)
{
    float acceleration;
    if (m_throttleAcceleration <= 0.0f)
    {
        m_throttleAcceleration = F(r(static_cast<double>(time) + m_throttleAcceleration));
        acceleration = -0.7f;
        if (-0.7f <= m_throttleAcceleration)
            acceleration = (m_throttleAcceleration <= 0.0f) ? m_throttleAcceleration : 0.0f;
    }
    else
    {
        m_throttleAcceleration = F(r(static_cast<double>(m_throttleAcceleration) - time));
        if (0.0f <= m_throttleAcceleration)
            acceleration = (m_throttleAcceleration <= 0.7f) ? m_throttleAcceleration : 0.7f;
        else
            acceleration = 0.0f;
    }
    m_throttleAcceleration = acceleration;
}

void PlayerShipController::alterThrottleRepeatForTesting(float time, int changes, float value)
{
    beginThrottleRepeat(time);
    bool decay = true;
    for (int i = 0; i < changes; ++i)
        if (m_throttleRepeatDelay <= 0.0f)
        {
            throttleRepeatChange(value);
            decay = false;
        }
    if (decay)
        decayThrottleRepeat(time);
}
