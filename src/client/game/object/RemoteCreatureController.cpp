// RemoteCreatureController.cpp -- see RemoteCreatureController.h.  The
// floating point expressions follow the original's x87 evaluation (53 bit precision control): intermediate results are doubles, every store to a float member rounds.
#include "RemoteCreatureController.h"

#include "AlterResult.h"
#include "CellProperty.h"
#include "CollisionWorld.h"
#include "ClientObject.h"
#include "CreatureBuildingExternals.h"
#include "CreatureControllerMath.h"
#include "CreatureObject.h"
#include "SkeletalAppearance2.h"
#include "Fatal.h"
#include "MessageQueueDataTransform.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"

#include <cmath>

namespace
{
    using ObjectExternals::unimplemented;
    using CreatureControllerMath::d;
    using CreatureControllerMath::f;

    bool s_disableDeadReckoning = false;     // "ClientGame/RemoteCreatureController" disableDeadReckoning
    bool s_logBadServerTransforms = false;
    bool s_logServerMovementData = false;
    bool s_installed = false;

    const float s_zero = 0.0f;
    const float s_three = 3.0f;
    const float s_quarter = 0.25f;
    const float s_half = 0.5f;
    const float s_four = 4.0f;
    const float s_two = 2.0f;
    const float s_one = 1.0f;
    const float s_tenth = 0.1f;
    const float s_pi = 3.1415927f;
    const float s_degreesToRadiansFactor = 0.0055555557f;
}

void RemoteCreatureController::install()
{
    s_disableDeadReckoning = false;
    s_logBadServerTransforms = false;
    s_logServerMovementData = false;
    s_installed = true;
}

void RemoteCreatureController::remove() { s_installed = false; }
void RemoteCreatureController::setDisableDeadReckoning(bool disable) { s_disableDeadReckoning = disable; }
bool RemoteCreatureController::getDisableDeadReckoning() { return s_disableDeadReckoning; }

RemoteCreatureController::RemoteCreatureController(Object *newOwner)
    : CreatureController(newOwner),
      m_lastCounter(0),
      m_serverCell(),
      m_serverTransform(Transform::identity),
      m_serverSpeed(0.0f),
      m_currentSpeed(0.0f),
      m_smoothedSpeed(0.0f),
      m_snapActive(false),
      m_snapDuration(0.0f),
      m_snapElapsed(0.0f),
      m_lastPosition(0.0f, 0.0f, 0.0f),
      m_lastMoveDistance(0.0f),
      m_stuckTime(0.0f),
      m_targetSpeed(0.0f)
{
    // +0x60 is the owner of the world cell property
    if (CellProperty *const worldCell = CellProperty::getWorldCellProperty())
        m_serverCell = &worldCell->getOwner();
}

RemoteCreatureController::~RemoteCreatureController() {}

float RemoteCreatureController::getTransformSendSpeed() const { return m_currentSpeed; }
float RemoteCreatureController::getTargetSpeed() const { return m_targetSpeed; }

// the snap window grows to the longer of the running one and the new one
void RemoteCreatureController::setServerSnapDuration(float seconds)
{
    if (m_snapActive)
    {
        // seconds < duration -> duration, otherwise (also unordered) seconds
        const float longest = seconds < m_snapDuration ? m_snapDuration : seconds;
        m_snapDuration = longest;
        return;
    }
    m_snapActive = true;
    m_snapDuration = seconds;
}

bool RemoteCreatureController::isMoving() const
{
    Object *const owner = const_cast<RemoteCreatureController *>(this)->getOwner();
    CreatureObject *const creature = owner && owner->asClientObject() ? owner->asClientObject()->asCreatureObject() : 0;
    if (owner && creature && creature->isPlayerMount())
        return true;
    // the skeletal animation of the owner reports root motion
    const bool animationMoving = isLocomotionBlockedByAction(false);
    if (!animationMoving && !(creature && creature->getUnknownFlag9a4()))   // owner + 0x9b0
        return false;
    return true;
}

// the owner's baseline transform is the first server transform
void RemoteCreatureController::endBaselines()
{
    Object *const owner = getOwner();
    setServerTransform(owner->getParentCell(), owner->getTransform_o2p(), 0.0f);   // the transform at +0x50
    ClientController::endBaselines();
}

void RemoteCreatureController::setServerTransform(CellProperty *cell, const Transform &transform, float speed)
{
    Object *const cellObject = cell ? &cell->getOwner() : 0;   // *(cell + 4)
    if (m_serverCell.getPointer() != cellObject)
        m_serverCell = cellObject;
    m_serverTransform = transform;
    m_serverSpeed = speed;   // +0x94
}

void RemoteCreatureController::snapToServerTransform(Object *cellObject, const Transform &transform)
{
    m_stuckTime = 0.0f;
    if (!cellObject)
        return;
    Object *const owner = getOwner();
    CellProperty *const cell = cellObject->getCellProperty();
    if (owner->getParentCell() != cell)
        owner->setParentCell(cell);                              // vtable +0x34
    CellProperty::setPortalTransitionsEnabled(false);
    owner->setTransform_o2p(transform);                          // the 12 floats into +0x50, vtable +0x58 with the old position
    CellProperty::setPortalTransitionsEnabled(true);
    const Transform &o2w = owner->getTransform_o2w();
    m_lastPosition = Vector(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
    m_lastMoveDistance = 0.0f;
    CollisionWorld::objectWarped(owner);   // the collision world follows the snap (a collision property that is in the world is told it was warped)
}

void RemoteCreatureController::teleport(const Transform &transformInWorld)
{
    setServerTransform(CellProperty::getWorldCellProperty(), transformInWorld, m_serverSpeed);   // this, world cell, transform, +0x94
    setServerSnapDuration(0.5f);                                                                  // vtable +0x34 (0x3f000000)
}

// DataTransform (the world)
void RemoteCreatureController::handleNetUpdateTransform(const MessageQueueDataTransform &message)
{
    // the first message member is the movement counter (see ClientController.h)
    if (m_lastCounter < static_cast<int>(message.getSyncStamp()))
    {
        m_lastCounter = static_cast<int>(message.getSyncStamp());
        if (!(m_serverTransform == message.getTransform()))
        {
            Transform t = message.getTransform();
            if (t.matrix[0][1] != Vector::unitY.x || t.matrix[1][1] != Vector::unitY.y || t.matrix[2][1] != Vector::unitY.z)
                CreatureControllerMath::rebuildFrameServer(t, Vector::unitY);
            setServerTransform(CellProperty::getWorldCellProperty(), t, 0.0f);
        }
    }
}

// DataTransformWithParent (a cell of a building)
void RemoteCreatureController::handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message)
{
    if (m_lastCounter < static_cast<int>(message.getSyncStamp()))
    {
        m_lastCounter = static_cast<int>(message.getSyncStamp());
        if (!(m_serverTransform == message.getTransform()))
        {
            if (Object *const cellObject = NetworkIdManager::getObjectById(message.getParent()))
            {
                Transform t = message.getTransform();
                if (t.matrix[0][1] != Vector::unitY.x || t.matrix[1][1] != Vector::unitY.y || t.matrix[2][1] != Vector::unitY.z)
                    CreatureControllerMath::rebuildFrameServer(t, Vector::unitY);
                if (CellProperty *const cell = cellObject->getCellProperty())
                    setServerTransform(cell, t, 0.0f);
            }
        }
    }
}

float RemoteCreatureController::realAlter(float time)
{
    Object *const owner = getOwner();
    if (!owner)
        return CreatureController::realAlter(time);
    CreatureObject *const creature = owner->asClientObject() ? owner->asClientObject()->asCreatureObject() : 0;
    if (!creature)
        return CreatureController::realAlter(time);

    // riders and pets of the local player are moved by the mount / the player
    if (!creature->isPlayerMount() && !creature->hasState(CreatureObject::S_ridingMount) && creature->getSeatType() == 0)
    {
        if (m_snapActive)
        {
            // a snap window (after a teleport): dead and incapacitated creatures follow the server transform
            const Vector server = CreatureControllerMath::worldPosition(m_serverCell.getPointer(), m_serverTransform);
            const Transform &o2w = owner->getTransform_o2w();
            const Vector current(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);
            const uint8_t posture = creature->getVisualPosture();   // owner + 0x3d4
            bool snap = false;
            if (posture == CreatureObject::P_incapacitated)
                snap = true;
            else if (posture == CreatureObject::P_dead)
            {
                if (server.x != current.x || server.y != current.y || server.z != current.z)
                    snap = true;
                else if (Object *const serverCell = m_serverCell.getPointer())
                {
                    if (owner->getParentCell() != serverCell->getCellProperty())
                        snap = true;
                }
            }
            if (snap)
                snapToServerTransform(m_serverCell.getPointer(), m_serverTransform);

            // fld time; fadd elapsed; fst elapsed; fcomp duration -- the comparison uses the unrounded sum, not the stored float
            const double elapsed = d(time) + d(m_snapElapsed);
            m_snapElapsed = f(elapsed);
            if (elapsed >= d(m_snapDuration))   // test ah, 1 / jne: "below" and unordered keep the window open
            {
                m_snapElapsed = 0.0f;
                m_snapActive = false;
            }
        }
        else if (s_disableDeadReckoning)
            snapToServerTransform(m_serverCell.getPointer(), m_serverTransform);
        else if (!isLocomotionBlockedByAction(true))
        {
            const Vector server = CreatureControllerMath::worldPosition(m_serverCell.getPointer(), m_serverTransform);
            const Transform &o2w = owner->getTransform_o2w();
            const Vector current(o2w.matrix[0][3], o2w.matrix[1][3], o2w.matrix[2][3]);

            // a copy of Vector::magnitudeBetweenSquared: ((dz * dz) + dy * dy) + dx * dx in extended precision
            const double dx3 = d(current.x) - d(server.x);
            const double dy3 = d(current.y) - d(server.y);
            const double dz3 = d(current.z) - d(server.z);
            const double distanceSquared = (dz3 * dz3 + dy3 * dy3) + dx3 * dx3;
            const float distance3d = f(std::sqrt(distanceSquared));                         // [ebp-0x20]

            const float dxf = f(d(current.x) - d(server.x));
            const double dzd = d(current.z) - d(server.z);
            const float horizontal = f(std::sqrt(dzd * dzd + d(dxf) * d(dxf)));               // [ebp-4]

            const float walkSpeed = f(creature->getWalkSpeedExact(false));
            const double runExact = creature->getRunSpeedExact(false);
            const float runSpeed = f(runExact);                                                // [ebp-8]
            const float limitA = f(runExact * d(s_three) + d(m_currentSpeed));                 // [ebp-0xc] = run * 3 + speed
            const float warpTolerance = creature->getWarpTolerance();
            const float snapLimit = warpTolerance < limitA ? limitA : warpTolerance;           // the larger of both ([ebp-0xc])

            m_targetSpeed = s_zero;
            if (creature->getUnknownFlag9a4())
                m_targetSpeed = s_zero;
            else if (horizontal < s_quarter)
                m_targetSpeed = s_zero;
            else if (horizontal < walkSpeed)
            {
                const float walkAgain = f(creature->getWalkSpeedExact(false));
                m_targetSpeed = walkAgain < horizontal ? walkAgain : horizontal;
            }
            else if (horizontal < runSpeed)
                m_targetSpeed = runSpeed;
            else if (d(snapLimit) + d(snapLimit) <= d(horizontal))
                snapToServerTransform(m_serverCell.getPointer(), m_serverTransform);          // too far away: teleport
            else
            {
                const float fourRun = f(d(runSpeed) * d(s_four));
                m_targetSpeed = fourRun < horizontal ? fourRun : horizontal;
            }

            // stuck detection
            if (m_targetSpeed > s_zero && m_lastMoveDistance > s_zero)
            {
                const Transform &now = owner->getTransform_o2w();
                const double nx = d(now.matrix[0][3]) - d(m_lastPosition.x);
                const double ny = d(now.matrix[1][3]) - d(m_lastPosition.y);
                const double nz = d(now.matrix[2][3]) - d(m_lastPosition.z);
                const double expected = d(m_lastMoveDistance) * d(s_tenth);
                const double movedSquared = (nz * nz + ny * ny) + nx * nx;
                if (expected * expected <= movedSquared)
                    m_stuckTime = 0.0f;
                else if (m_stuckTime <= s_half)
                    m_stuckTime = f(d(time) + d(m_stuckTime));
                else
                    snapToServerTransform(m_serverCell.getPointer(), m_serverTransform);
            }
            if (m_targetSpeed == s_zero && m_serverCell.getPointer())
            {
                if (owner->getParentCell() != m_serverCell.getPointer()->getCellProperty())
                    snapToServerTransform(m_serverCell.getPointer(), m_serverTransform);
            }

            // speed ramp
            if (m_targetSpeed > m_currentSpeed)
            {
                const float ratio = f(d(s_two) * (d(horizontal) / d(snapLimit)));
                const float picked = ratio < s_two ? ratio : s_two;
                const float factor = s_one < picked ? picked : s_one;
                const double acceleration = creature->getAccelerationExact(m_currentSpeed, false);
                const double sum = acceleration * d(factor) * d(time) + d(m_currentSpeed);
                m_currentSpeed = f(sum);
                if (sum > d(m_targetSpeed))
                    m_currentSpeed = m_targetSpeed;
            }
            else if (m_targetSpeed < m_currentSpeed)
            {
                const double acceleration = creature->getAccelerationExact(m_currentSpeed, false);
                const double sum = -acceleration * d(time) + d(m_currentSpeed);
                m_currentSpeed = f(sum);
                if (sum < d(m_targetSpeed))
                    m_currentSpeed = m_targetSpeed;
            }

            const float previousSpeed = m_currentSpeed;
            m_serverSpeed = previousSpeed;   // +0x94
            const float smoothedBefore = m_smoothedSpeed;
            m_smoothedSpeed = f((d(m_currentSpeed) - d(smoothedBefore)) * d(s_four) * d(time) + d(smoothedBefore));
            const float low = previousSpeed < m_smoothedSpeed ? previousSpeed : m_smoothedSpeed;
            m_smoothedSpeed = s_zero < low ? low : s_zero;

            if (SkeletalAppearance2 *const skeletal = getSkeletalAppearance())
            {
                // the desired velocity of the skeletal appearance is the smoothed speed along the z axis (zero for an owner with the flag at +0x9b0)
                const float speed = creature->getUnknownFlag9a4() ? 0.0f : m_smoothedSpeed;
                skeletal->setDesiredVelocity(Vector(f(d(Vector::unitZ.x) * d(speed)), f(d(Vector::unitZ.y) * d(speed)), f(d(speed) * d(Vector::unitZ.z))));
            }

            // the movement vector in the creature's own frame
            const Vector toServer(f(d(server.x) - d(current.x)), f(d(server.y) - d(current.y)), f(d(server.z) - d(current.z)));
            Vector local = CreatureControllerMath::rotateP2L(owner->getTransform_o2w(), toServer);
            const double step = d(time) * d(m_currentSpeed);
            if (step <= d(distance3d))
            {
                local.normalize();
                local = Vector(f(d(local.x) * step), f(d(local.y) * step), f(d(local.z) * step));
            }

            const Transform &o2wNow = owner->getTransform_o2w();
            m_lastPosition = Vector(o2wNow.matrix[0][3], o2wNow.matrix[1][3], o2wNow.matrix[2][3]);
            m_lastMoveDistance = f(std::sqrt((d(local.x) * d(local.x) + d(local.z) * d(local.z)) + d(local.y) * d(local.y)));

            if (!creature->getUnknownFlag9a4())
            {
                const Transform &o2p = owner->getTransform_o2p();
                const Vector inParent(f((d(local.z) * d(o2p.matrix[0][2]) + d(local.y) * d(o2p.matrix[0][1])) + d(local.x) * d(o2p.matrix[0][0])),
                                      f((d(local.x) * d(o2p.matrix[1][0]) + d(local.z) * d(o2p.matrix[1][2])) + d(local.y) * d(o2p.matrix[1][1])),
                                      f((d(local.x) * d(o2p.matrix[2][0]) + d(local.z) * d(o2p.matrix[2][2])) + d(local.y) * d(o2p.matrix[2][1])));
                owner->move_p(inParent);
            }

            if (!m_hasTransitionTarget && !creature->getUnknownFlag9a4())
            {
                // turn towards the direction the server transform faces
                const double turnRate = creature->getTurnRateExact(m_currentSpeed, false);
                const float maxTurn = f(turnRate * d(s_pi) * d(time) * d(s_degreesToRadiansFactor));            // [ebp-8]
                const Vector facing = CreatureControllerMath::worldDirection(m_serverCell.getPointer(), m_serverTransform);
                const double targetX = d(server.x) + d(facing.x);
                const double targetY = d(server.y) + d(facing.y);
                const float targetZ = f(d(server.z) + d(facing.z));
                const Vector delta(f(targetX - d(current.x)), f(targetY - d(current.y)), f(d(targetZ) - d(current.z)));
                const Transform &frame = owner->getTransform_o2w();
                const double a = (d(delta.z) * d(frame.matrix[2][0]) + d(delta.y) * d(frame.matrix[1][0])) + d(delta.x) * d(frame.matrix[0][0]);
                const double b = (d(delta.z) * d(frame.matrix[2][2]) + d(delta.y) * d(frame.matrix[1][2])) + d(delta.x) * d(frame.matrix[0][2]);
                const float yaw = f(std::atan2(a, b));                                                            // fpatan
                // yaw < -max -> -max; otherwise max when yaw > max, else yaw (an unordered yaw stays as it is)
                float turn = -maxTurn;
                if (!(yaw < -maxTurn))
                    turn = yaw > maxTurn ? maxTurn : yaw;
                if (turn != 0.0f)
                    owner->yaw_o(turn);   // rotation counter, vtable +0x54
            }
        }
    }

    CreatureController::realAlter(time);   // its result is dropped
    return 0.0f;                           // alter again next frame
}
