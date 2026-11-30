// PlayerShipControllerAutopilot.cpp -- the autopilot of PlayerShipController: roll level, fully level, turn to a heading, fly to a location, follow a ship.
//
// The floating point sequences of doAutopilot, doAutopilotRollLevel, doAutopilotTurnToHeading and the helpers keep the x87 evaluation order of the original:
// values the original keeps in
// registers stay doubles (X87::Rounder rounds every operation to the control word's precision), values it stores are rounded to float at the same points.
#include "PlayerShipController.h"

#include "Appearance.h"
#include "ClientObject.h"
#include "ClientStringIds.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "ShipControlMath.h"
#include "ShipDynamicsModel.h"
#include "ShipObject.h"
#include "SpaceControlExternals.h"
#include "Sphere.h"
#include "StringId.h"

#include <cmath>

namespace PlayerShipControllerInternal
{
    extern float g_autopilotSlowFactor;
}

namespace
{
    using ShipControlMath::r;
    float F(double v) { return static_cast<float>(v); }

    // the StringIds of the space_interaction table (the second table the object file's static initialisers build)
    const StringId &autopilotEngagedStringId()
    {
        static const StringId id("space/space_interaction", "autopilot_engaged");
        return id;
    }

    const StringId &autopilotDisengagedStringId()
    {
        static const StringId id("space/space_interaction", "autopilot_disengaged");
        return id;
    }
}

void PlayerShipController::cancelAutopilot()
{
    if (m_autopilotEngaged && m_sentAutoPilotEngagedMessage)
        SpaceControlExternals::hooks().sendSystemMessage(SpaceControlExternals::SM_autopilotDisengaged, autopilotDisengagedStringId().localize());
    m_sentAutoPilotEngagedMessage = false;
    m_autopilotEngaged = false;
}

// the first engagement of a non roll level mode announces itself; the cursor is recentred unless the pointer is toggled on
void PlayerShipController::internalEngageAutopilot(int mode)
{
    if (!m_autopilotEngaged && mode != 0)
    {
        SpaceControlExternals::hooks().sendSystemMessage(SpaceControlExternals::SM_autopilotEngaged, autopilotEngagedStringId().localize());
        m_sentAutoPilotEngagedMessage = true;
    }
    m_autopilotEngaged = true;
    m_autopilotMode = mode;
    if (!CuiManager::getPointerToggledOn())
    {
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        {
            UIPoint center(0, 0);
            ioWin->getScreenCenter(center);
            ioWin->warpCursor(center.x, center.y);
        }
    }
}

void PlayerShipController::internalEngageAutopilotRollLevel()
{
    internalEngageAutopilot(AM_rollLevel);
}

void PlayerShipController::internalEngageAutopilotFullyLevel()
{
    if (getShipOwner())
        internalEngageAutopilot(AM_fullyLevel);
}

void PlayerShipController::internalEngageAutopilotToLocation(const Vector &target)
{
    if (getShipOwner())
    {
        m_autopilotTargetLocation = target;
        internalEngageAutopilot(AM_toLocation);
    }
}

void PlayerShipController::internalEngageAutopilotToDirection(const Vector &direction)
{
    if (getShipOwner())
    {
        m_autopilotTargetHeading = direction;
        internalEngageAutopilot(AM_toHeading);
    }
}

// only a ship that is not flagged as an enemy can be followed
void PlayerShipController::internalEngageAutopilotFollow(ShipObject &target)
{
    if (!target.isEnemyFlagSet())
    {
        m_shipToFollow = CachedNetworkId(target);
        internalEngageAutopilot(AM_follow);
    }
}

ShipObject *PlayerShipController::getShipToFollow() const
{
    Object *const object = m_shipToFollow.getObject();
    if (!object)
        return 0;
    ClientObject *const clientObject = object->asClientObject();
    ShipObject *const ship = clientObject ? clientObject->asShipObject() : 0;   // vtable +0x74
    if (ship && ship->isEnemyFlagSet())
        return 0;
    return ship;
}

// bring the roll to zero (ShipControlMath::rollLevel).  Returns true when the ship is level (also when the angle is degenerate).
bool PlayerShipController::doAutopilotRollLevel(float &rollPosition)
{
    ShipObject *const ship = getShipOwner();
    return ShipControlMath::rollLevel(ship->getTransform_o2w().getMatrix(), m_shipDynamicsModel->getRollRate(), ship->getShipActualRollAccelerationRate(),
                                       ship->getShipActualRollRateMaximum(), rollPosition);
}

// turn the nose to m_autopilotTargetHeading (ShipControlMath::turnToHeading).  Returns |yaw error| + |pitch error|.
double PlayerShipController::doAutopilotTurnToHeading(float &pitchPosition, float &yawPosition)
{
    ShipObject *const ship = getShipOwner();
    return ShipControlMath::turnToHeading(ship->getTransform_o2w().getMatrix(), m_autopilotTargetHeading, m_shipDynamicsModel->getPitchRate(),
                                           ship->getShipActualPitchAccelerationRate(), ship->getShipActualPitchRateMaximum(),
                                           m_shipDynamicsModel->getYawRate(), ship->getShipActualYawAccelerationRate(), ship->getShipActualYawRateMaximum(),
                                           pitchPosition, yawPosition);
}

void PlayerShipController::doAutopilot(float &yawPosition, float &pitchPosition, float &rollPosition, float &throttlePosition)
{
    ShipObject *const ship = getShipOwner();
    if (!ship)
        return;

    SpaceControlExternals::Hooks &hooks = SpaceControlExternals::hooks();

    // look ahead (10 s of the current velocity): an obstacle stops the autopilot (not in follow mode or while only levelling)
    if (m_autopilotMode != AM_rollLevel && m_autopilotMode != AM_follow)
    {
        const Vector &velocity = m_shipDynamicsModel->getVelocity();
        const float aheadZ = F(r(static_cast<double>(velocity.z) * 10.0));
        const float aheadY = F(r(static_cast<double>(velocity.y) * 10.0));
        const float aheadX = F(r(static_cast<double>(velocity.x) * 10.0));
        const Transform &shipToWorld = ship->getTransform_o2w();
        const Vector position(shipToWorld.getMatrix()[0][3], shipToWorld.getMatrix()[1][3], shipToWorld.getMatrix()[2][3]);
        const Vector end(F(r(static_cast<double>(position.x) + aheadX)), F(r(static_cast<double>(position.y) + aheadY)), F(r(static_cast<double>(position.z) + aheadZ)));
        Vector blockedAt(0.0f, 0.0f, 0.0f);
        if (hooks.collisionSweepBlocked(*ship, m_shipDynamicsModel->getVelocity(), end, blockedAt))
        {
            cancelAutopilot();
            throttlePosition = 0.0f;
            hooks.sendSystemMessage(SpaceControlExternals::SM_autopilotCollision, ClientStringIds::autopilot_obstacle().localize());
            return;
        }
    }

    switch (m_autopilotMode)
    {
    case AM_rollLevel:
        if (doAutopilotRollLevel(rollPosition))
            cancelAutopilot();
        break;

    case AM_fullyLevel:
    {
        // the heading is the ship's own forward axis flattened onto the horizon
        const float (*const m)[4] = ship->getTransform_o2w().getMatrix();
        m_autopilotTargetHeading.x = m[0][2];
        m_autopilotTargetHeading.y = m[1][2];
        m_autopilotTargetHeading.z = m[2][2];
        m_autopilotTargetHeading.y = 0.0f;
        if (!m_autopilotTargetHeading.normalize())
            m_autopilotTargetHeading = Vector::unitZ;
    }
    // fall through
    case AM_toHeading:
        doAutopilotRollLevel(rollPosition);
        if (doAutopilotTurnToHeading(pitchPosition, yawPosition) < 0.05)
            internalEngageAutopilotRollLevel();
        break;

    case AM_toLocation:
    {
        const Transform &shipToWorld = ship->getTransform_o2w();
        const Vector position(shipToWorld.getMatrix()[0][3], shipToWorld.getMatrix()[1][3], shipToWorld.getMatrix()[2][3]);
        m_autopilotTargetHeading.x = F(r(static_cast<double>(m_autopilotTargetLocation.x) - position.x));
        m_autopilotTargetHeading.y = F(r(static_cast<double>(m_autopilotTargetLocation.y) - position.y));
        m_autopilotTargetHeading.z = F(r(static_cast<double>(m_autopilotTargetLocation.z) - position.z));

        const float angle = F(doAutopilotTurnToHeading(pitchPosition, yawPosition));
        if (angle < 0.05f)
            doAutopilotRollLevel(rollPosition);

        const float distance = F(ShipControlMath::approximateLength(std::fabs(m_autopilotTargetHeading.x), std::fabs(m_autopilotTargetHeading.y),
                                                                     std::fabs(m_autopilotTargetHeading.z)));
        if (5.0f <= distance)
        {
            const Vector &velocity = m_shipDynamicsModel->getVelocity();
            const double speed = ShipControlMath::approximateLength(std::fabs(velocity.x), std::fabs(velocity.y), std::fabs(velocity.z));
            const double command = ShipControlMath::axisCommand(0.0f, distance, F(speed), ship->getShipActualDecelerationRate(), ship->getShipActualSpeedMaximum());
            const float commandFloat = F(command);
            throttlePosition = (0.0f < commandFloat) ? commandFloat : 0.0f;
        }
        else
        {
            throttlePosition = 0.0f;
            internalEngageAutopilotRollLevel();
        }

        if (angle <= 0.05f)
            return;
        // slow down while the nose is far off the target: fewer than 50 m to go only halves the loss
        const float reduction = (distance < 50.0f) ? 1.0f : 0.5f;
        const float threshold = PlayerShipControllerInternal::g_autopilotSlowFactor;
        if (angle <= threshold)
            throttlePosition = F(r(r(1.0 - r(r(static_cast<double>(angle) / threshold) * reduction)) * throttlePosition));
        else
            throttlePosition = F(r(static_cast<double>(throttlePosition) - r(reduction * static_cast<double>(throttlePosition))));
        return;
    }

    case AM_follow:
    {
        ShipObject *const target = getShipToFollow();
        if (!target)
        {
            cancelAutopilot();
            return;
        }
        const float maximumSpeed = ship->getShipActualSpeedMaximum();
        if (maximumSpeed > 0.0f)
            setThrottlePosition(F(r(static_cast<double>(target->getCurrentSpeed()) / maximumSpeed)), false);

        const float ownX = ship->getTransform_o2p().getMatrix()[0][3];
        const float ownY = ship->getTransform_o2p().getMatrix()[1][3];
        const float ownZ = ship->getTransform_o2p().getMatrix()[2][3];
        const float targetX = target->getTransform_o2p().getMatrix()[0][3];
        const float targetY = target->getTransform_o2p().getMatrix()[1][3];
        const float targetZ = target->getTransform_o2p().getMatrix()[2][3];
        const double dx = r(static_cast<double>(targetX) - ownX);
        const double dy = r(static_cast<double>(targetY) - ownY);
        const double dz = r(static_cast<double>(targetZ) - ownZ);
        float distance = F(std::sqrt(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx))));
        if (const Appearance *const targetAppearance = target->getAppearance())
            distance = F(r(static_cast<double>(distance) - targetAppearance->getSphere()->getRadius()));   // vtable +8, +0xc
        if (const Appearance *const ownAppearance = ship->getAppearance())
            distance = F(r(static_cast<double>(distance) - ownAppearance->getSphere()->getRadius()));
        const double outer = r(50.0 + 10.0);
        const double inner = r(50.0 - 10.0);
        if (outer < distance)
            setThrottlePosition(1.0f, false);
        else if (inner > distance)
            setThrottlePosition(0.0f, false);

        m_autopilotTargetHeading.x = F(r(static_cast<double>(targetX) - ownX));
        m_autopilotTargetHeading.y = F(r(static_cast<double>(targetY) - ownY));
        m_autopilotTargetHeading.z = F(r(static_cast<double>(targetZ) - ownZ));
        doAutopilotTurnToHeading(pitchPosition, yawPosition);
        return;
    }

    default:
        return;
    }
}
