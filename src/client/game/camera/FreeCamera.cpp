// FreeCamera.cpp -- see FreeCamera.h for the layout.
//
// Numerical fidelity: the original is x87 code; every statement below replays the evaluation order and the store points of the machine code
// (CameraMath.h, X87::Rounder).  Comparisons that the original makes with fcomp use the value still in the register; the min / max style
// selections replay the flag tests (`test ah,5` / `jp`: "less than, ordered").
#include "FreeCamera.h"
#include "CameraExternals.h"
#include "CameraMath.h"
#include "ConfigClientGame.h"

#include "CellProperty.h"
#include "MessageQueue.h"
#include "Object.h"

#include <cmath>
#include <cstddef>

using namespace CameraMath;

namespace
{
    const float kEpsilon = 0.001f;
    const float kSmoothing = 0.3f;
    const float kTen = 10.0f;
    const float kMaximumDistance = 8192.0f;
    const float kMinimumDollyDistance = 0.3f;
    const float kEighth = 0.125f;
    const float kDefaultMinimumDistance = 0.1f;

    // fcomp + fnstsw + test ah,5 + jp / jnp: "a < b" with a and b ordered
    inline bool less(double a, double b) { return a < b; }
}

// GameCamera, then the fields; the cell is the parent cell of the half built object (the world cell), and the portal
// crossing notification that RenderWorldCamera added is removed again so the camera moves through cells freely.
FreeCamera::FreeCamera()
: GameCamera(),
  m_inputQueue(nullptr),
  m_moveForward(false), m_moveBackward(false), m_strafeLeft(false), m_strafeRight(false),
  m_fast(false),
  m_target(),
  m_mode(0),
  m_position(0.0f, 0.0f, 0.0f),
  m_distance(0.0f),
  m_yaw(0.0f),
  m_pitch(0.0f),
  m_destinationPosition(0.0f, 0.0f, 0.0f),
  m_destinationDistance(0.0f),
  m_destinationYaw(0.0f),
  m_destinationPitch(0.0f),
  m_snapping(false),
  m_minimumDistance(kDefaultMinimumDistance),
  m_speed(0.0f),
  m_cell(getParentCell())
{
    CellProperty::removePortalCrossingNotification(*this);
}

// The queue pointer is cleared, the target watcher is detached, the cell pointer is cleared, then
// GameCamera::~GameCamera
FreeCamera::~FreeCamera()
{
    m_inputQueue = nullptr;
    m_target = static_cast<Object *>(nullptr);
    m_cell = nullptr;
}

// the camera position of the cell space as a world position (the world cell: unchanged)
Vector FreeCamera::getPosition_w() const
{
    if (m_cell == CellProperty::getWorldCellProperty())
        return m_position;
    return rotateTranslateL2P_53dda0(m_cell->getOwner().getTransform_o2w(), m_position);
}

// the inverse of getPosition_w (rotate_p2l of the difference to the cell translation, no rounding of the differences)
void FreeCamera::setPosition_w(const Vector &position)
{
    if (m_cell == CellProperty::getWorldCellProperty())
    {
        m_position = position;
        return;
    }
    X87::Rounder r;
    const float(&m)[3][4] = m_cell->getOwner().getTransform_o2w().matrix;
    const double a = r(D(position.x) - m[0][3]);
    const double b = r(D(position.y) - m[1][3]);
    const double c = r(D(position.z) - m[2][3]);
    m_position.x = F(r(r(r(c * m[2][0]) + r(b * m[1][0])) + r(a * m[0][0])));
    m_position.y = F(r(r(r(c * m[2][1]) + r(b * m[1][1])) + r(a * m[0][1])));
    m_position.z = F(r(r(r(c * m[2][2]) + r(b * m[1][2])) + r(a * m[0][2])));
}

// six floats (position, distance, yaw, pitch) into +0x278; the position is converted from world to cell space like setPosition_w
void FreeCamera::setDestination_w(const float *destination, int)
{
    if (m_cell == CellProperty::getWorldCellProperty())
    {
        m_destinationPosition.x = destination[0];
        m_destinationPosition.y = destination[1];
        m_destinationPosition.z = destination[2];
        m_destinationDistance = destination[3];
        m_destinationYaw = destination[4];
        m_destinationPitch = destination[5];
        return;
    }
    X87::Rounder r;
    const float(&m)[3][4] = m_cell->getOwner().getTransform_o2w().matrix;
    const double a = r(D(destination[0]) - m[0][3]);
    const double b = r(D(destination[1]) - m[1][3]);
    const double c = r(D(destination[2]) - m[2][3]);
    const float x = F(r(r(r(c * m[2][0]) + r(b * m[1][0])) + r(a * m[0][0])));
    const float y = F(r(r(r(c * m[2][1]) + r(b * m[1][1])) + r(a * m[0][1])));
    const float z = F(r(r(r(c * m[2][2]) + r(b * m[1][2])) + r(a * m[0][2])));
    m_destinationDistance = destination[3];
    m_destinationYaw = destination[4];
    m_destinationPitch = destination[5];
    m_destinationPosition.x = x;
    m_destinationPosition.y = y;
    m_destinationPosition.z = z;
}

// the destination as six floats with the position in world space
void FreeCamera::getDestination_w(float *destination) const
{
    if (m_cell == CellProperty::getWorldCellProperty())
    {
        destination[0] = m_destinationPosition.x;
        destination[1] = m_destinationPosition.y;
        destination[2] = m_destinationPosition.z;
        destination[3] = m_destinationDistance;
        destination[4] = m_destinationYaw;
        destination[5] = m_destinationPitch;
        return;
    }
    const Vector world = rotateTranslateL2P_53dda0(m_cell->getOwner().getTransform_o2w(), m_destinationPosition);
    destination[0] = world.x;
    destination[1] = world.y;
    destination[2] = world.z;
    destination[3] = m_destinationDistance;
    destination[4] = m_destinationYaw;
    destination[5] = m_destinationPitch;
}

// slot 12.  Deactivating moves the camera back into the world cell.  Activating a camera that has a target puts it into the
// target's cell, frames the target (yaw from the target's k axis, pitch pi/4, distance twice the appearance radius) and snaps the camera behind it.
void FreeCamera::setActive(bool active)
{
    if (!active)
    {
        setCell(CellProperty::getWorldCellProperty());
        Object::setActive(active);
        return;
    }

    if (!isActive() && m_target.getPointer())
    {
        const Object *root = m_target.getPointer()->getRootParent();
        CellProperty *myCell = getParentCell();
        CellProperty *targetCell = root->getParentCell();
        if (myCell != targetCell)
            setCell(targetCell);
        m_snapping = false;

        const Transform &t = root->getTransform_o2w();
        const Vector k(t.matrix[0][2], t.matrix[1][2], t.matrix[2][2]);
        m_yaw = x87Atan2(k.x, k.z);                                       // fld x; fld z; fpatan; fstp
        m_pitch = kQuarterPi;
        const float radius = root->getAppearanceSphereRadius();
        X87::Rounder r;

        resetRotateTranslate_o2p();                                      // position read, identity, rotations = 0, slot 22

        // offset = (2 * unitY) * radius + position of the root (o2p translation), rotated by the (identity) transform, moved by
        const float up[3] = { F(r(2.0 * D(Vector::unitY.x))), F(r(2.0 * D(Vector::unitY.y))), F(r(2.0 * D(Vector::unitY.z))) };
        const Vector rootPosition = root->getTransform_o2p().getPosition_p();
        const Vector offset(F(r(D(up[0]) * radius)), F(r(D(up[1]) * radius)), F(r(D(up[2]) * radius)));
        const Vector sum(F(r(D(offset.x) + rootPosition.x)), F(r(D(offset.y) + rootPosition.y)), F(r(D(offset.z) + rootPosition.z)));
        move_p(rotateL2P_4361f0(getTransform_o2p(), sum));

        if (m_yaw != 0.0f)
            yaw_o(m_yaw);
        if (m_pitch != 0.0f)
            pitch_o(m_pitch);

        const Vector back(-Vector::unitZ.x, -Vector::unitZ.y, -Vector::unitZ.z);
        const Vector doubled(F(r(D(back.x) + D(back.x))), F(r(D(back.y) + D(back.y))), F(r(D(back.z) + D(back.z))));
        const Vector scaled(F(r(D(doubled.x) * radius)), F(r(D(doubled.y) * radius)), F(r(D(doubled.z) * radius)));
        move_p(rotateL2P_4361f0(getTransform_o2p(), scaled));

        const Vector position = getTransform_o2p().getPosition_p();
        const float diameter = F(r(D(radius) + D(radius)));
        m_position = position;
        m_distance = less(D(kDefaultMinimumDistance), D(diameter)) ? diameter : kDefaultMinimumDistance;
    }
    Object::setActive(active);
}

// Switching the mode moves the position by the distance along the camera forward axis: to the orbit mode away from the camera
// position (+), back to the free mode (-).
void FreeCamera::setMode(int mode)
{
    if (mode == m_mode)
        return;
    X87::Rounder r;
    const float distance = m_distance;
    m_mode = mode;
    const Vector scaled(F(r(D(Vector::unitZ.x) * distance)), F(r(D(Vector::unitZ.y) * distance)), F(r(D(Vector::unitZ.z) * distance)));
    const float(&m)[3][4] = getTransform_o2w().matrix;
    if (mode == 1)
    {
        const Vector v = rotateL2P_inline(getTransform_o2w(), scaled);
        m_position.x = F(r(D(v.x) + D(m_position.x)));
        m_position.y = F(r(D(v.y) + D(m_position.y)));
        m_position.z = F(r(D(v.z) + D(m_position.z)));
        return;
    }
    // x and y of the product stay unrounded on the x87 stack, z is stored
    const double vx = r(r(r(D(scaled.z) * m[0][2]) + r(D(scaled.y) * m[0][1])) + r(D(scaled.x) * m[0][0]));
    const double vy = r(r(r(D(scaled.z) * m[1][2]) + r(D(scaled.y) * m[1][1])) + r(D(scaled.x) * m[1][0]));
    const float vz = F(r(r(r(D(scaled.z) * m[2][2]) + r(D(scaled.y) * m[2][1])) + r(D(scaled.x) * m[2][0])));
    m_position.x = F(r(D(m_position.x) - vx));
    m_position.y = F(r(D(m_position.y) - vy));
    m_position.z = F(r(D(m_position.z) - D(vz)));
}

// The camera moves to another cell: position and destination are re-expressed in the new cell (rotateTranslate_l2p of the old cell
// transform, rotateTranslate_p2l of the new one), the yaws are corrected by the difference of the cell orientations (two fpatan
// see CameraMath.h), the cell pointer is replaced and the virtual setParentCell (slot 13) is called.
void FreeCamera::setCell(CellProperty *cell)
{
    const Transform &oldTransform = m_cell->getOwner().getTransform_o2w();
    const Transform &newTransform = cell->getOwner().getTransform_o2w();

    const Vector world = rotateTranslateL2P_53dda0(oldTransform, m_position);
    m_position = rotateTranslateP2L_429520(newTransform, world);

    m_yaw = x87YawCorrection(m_yaw, newTransform.matrix[0][2], newTransform.matrix[2][2], oldTransform.matrix[0][2], oldTransform.matrix[2][2]);

    const Vector destinationWorld = rotateTranslateL2P_53dda0(m_cell->getOwner().getTransform_o2w(), m_destinationPosition);
    m_destinationPosition = rotateTranslateP2L_429520(cell->getOwner().getTransform_o2w(), destinationWorld);

    const float oldKx = m_cell->getOwner().getTransform_o2w().matrix[0][2];
    const float oldKz = m_cell->getOwner().getTransform_o2w().matrix[2][2];
    const Transform &newTransform2 = cell->getOwner().getTransform_o2w();
    m_cell = cell;
    m_destinationYaw = x87YawCorrection(m_destinationYaw, newTransform2.matrix[0][2], newTransform2.matrix[2][2], oldKx, oldKz);

    setParentCell(cell);                                                 // slot 13 (+0x34)
}

float FreeCamera::alter(float elapsedTime)
{
    if (!isActive())
        return 0.0f;

    X87::Rounder r;

    // minimum distances: destination distance := max(destination, minimum), distance := max(distance, minimum)
    m_destinationDistance = less(D(m_minimumDistance), D(m_destinationDistance)) ? m_destinationDistance : m_minimumDistance;
    m_distance = less(D(m_minimumDistance), D(m_distance)) ? m_distance : m_minimumDistance;

    if (m_snapping)
    {
        // glide towards the destination
        int settled = 0;
        const double wrapped = wrapAngle_6dba20(m_destinationYaw);
        const float wrappedYaw = F(wrapped);
        m_destinationYaw = wrappedYaw;                                   // fst [ebp-8] / fstp [+0x288]

        // pitch limits: fchs pi; fcom [+0x28c]; test ah,0x41; jne: "-pi <= pitch or unordered" keeps the value (then pi is the upper limit)
        {
            const bool lowerKept = (-D(kPi) <= D(m_destinationPitch)) || std::isnan(m_destinationPitch);
            if (!lowerKept)
                m_destinationPitch = -kPi;
            else if (D(kPi) < D(m_destinationPitch))
                m_destinationPitch = kPi;
        }

        const double a = r(D(m_position.x) - D(m_destinationPosition.x));
        const double b = r(D(m_position.y) - D(m_destinationPosition.y));
        const double c = r(D(m_position.z) - D(m_destinationPosition.z));
        const double distanceSquared = r(r(r(c * c) + r(b * b)) + r(a * a));
        if (less(distanceSquared, D(kEpsilon)))                          // close enough: snap
        {
            m_position = m_destinationPosition;
            ++settled;
        }
        else
        {
            const float x = F(r(r(r(D(m_destinationPosition.x) - D(m_position.x)) * D(kSmoothing)) + D(m_position.x)));
            const float y = F(r(r(r(D(m_destinationPosition.y) - D(m_position.y)) * D(kSmoothing)) + D(m_position.y)));
            const float z = F(r(r(r(D(m_destinationPosition.z) - D(m_position.z)) * D(kSmoothing)) + D(m_position.z)));
            m_position = Vector(x, y, z);
        }

        // pitch
        {
            const double d = std::fabs(r(D(m_pitch) - D(m_destinationPitch)));
            if (D(kEpsilon) > d)
            {
                m_pitch = m_destinationPitch;
                ++settled;
            }
            else
                m_pitch = F(r(r(r(D(m_destinationPitch) - D(m_pitch)) * D(kSmoothing)) + D(m_pitch)));
        }

        // yaw
        {
            const double difference = angleDifference_6db9e0(wrappedYaw, m_yaw);
            if (D(kEpsilon) > std::fabs(difference))
            {
                m_yaw = wrappedYaw;
                ++settled;
            }
            else
                m_yaw = F(r(r(D(kSmoothing) * difference) + D(m_yaw)));
        }

        // distance
        {
            const double d = std::fabs(r(D(m_distance) - D(m_destinationDistance)));
            if (D(kEpsilon) > d)
            {
                m_distance = m_destinationDistance;
                ++settled;
            }
            else
                m_distance = F(r(r(r(D(m_destinationDistance) - D(m_distance)) * D(kSmoothing)) + D(m_distance)));
        }

        if (settled == 4)
            m_snapping = false;
    }

    m_yaw = F(wrapAngle_6dba20(m_yaw));
    {
        const bool lowerKept = (-D(kPi) <= D(m_pitch)) || std::isnan(m_pitch);
        if (!lowerKept)
            m_pitch = -kPi;
        else if (D(kPi) < D(m_pitch))
            m_pitch = kPi;
    }

    m_moveForward = m_moveBackward = m_strafeLeft = m_strafeRight = false;    // 0x24c dword := 0
    m_fast = false;                                                       // 0x250

    // ---- input messages ----
    const int count = m_inputQueue->getNumberOfMessages();
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_inputQueue->getMessage(i, &message, &value, static_cast<uint32_t *>(nullptr));
        m_snapping = false;

        switch (message)
        {
        case MSG_moveForward:
        case MSG_moveForwardAlt:
            m_moveForward = true;
            break;
        case MSG_strafeLeft:
            m_strafeLeft = true;
            break;
        case MSG_strafeRight:
            m_strafeRight = true;
            break;
        case MSG_moveBackward:
            m_moveBackward = true;
            break;
        case MSG_yaw:
            setMode(0);
            m_yaw = F(r(D(value) + D(m_yaw)));
            break;
        case MSG_pitch:
            setMode(0);
            m_pitch = F(r(D(value) + D(m_pitch)));
            break;
        case MSG_fast:
            m_fast = true;
            break;
        case MSG_orbitYaw:
            setMode(1);
            m_yaw = F(r(D(value) + D(m_yaw)));
            break;
        case MSG_orbitPitch:
            setMode(1);
            m_pitch = F(r(D(value) + D(m_pitch)));
            break;
        case MSG_slideX:
        case MSG_slideY:
        {
            setMode(1);
            const Vector &unit = (message == MSG_slideX) ? Vector::unitX : Vector::unitY;
            const float scale = less(D(kTen), D(m_distance)) ? m_distance : kTen;
            const Vector v(F(r(D(unit.x) * value)), F(r(D(unit.y) * value)), F(r(D(unit.z) * value)));
            const Vector rotated = rotateL2P_4361f0(getTransform_o2p(), v);
            // the x product stays on the stack, y and z are stored
            const double px = r(D(rotated.x) * scale);
            const float py = F(r(D(rotated.y) * scale));
            const float pz = F(r(D(rotated.z) * scale));
            m_position.x = F(r(px + D(m_position.x)));
            m_position.y = F(r(D(py) + D(m_position.y)));
            m_position.z = F(r(D(pz) + D(m_position.z)));
            break;
        }
        case MSG_dolly:
        {
            setMode(1);
            const float low = less(0.0, D(m_distance)) ? m_distance : 0.0f;
            m_distance = low;
            const float high = less(D(kTen), D(m_distance)) ? m_distance : kTen;
            const double stepped = r(r(r(std::sqrt(D(high))) * value) + D(low));
            const float candidate = F(stepped);
            const float limited = less(D(kMaximumDistance), D(candidate)) ? kMaximumDistance : candidate;
            m_distance = limited;
            if (less(D(limited), D(kMinimumDollyDistance)))
            {
                const float deficit = F(r(D(kMinimumDollyDistance) - D(limited)));
                // the k axis of the o2p transform (+0x58, +0x68, +0x78)
                const Transform &t = getTransform_o2p();
                const double x = r(D(t.matrix[0][2]) * deficit);
                const double y = r(D(t.matrix[1][2]) * deficit);
                const float z = F(r(D(t.matrix[2][2]) * deficit));
                m_position.x = F(r(x + D(m_position.x)));
                m_position.y = F(r(y + D(m_position.y)));
                m_position.z = F(r(D(z) + D(m_position.z)));
            }
            break;
        }
        case MSG_moveWorldX:
            setMode(0);
            m_position.x = F(r(D(value) + D(m_position.x)));
            break;
        case MSG_moveWorldY:
            setMode(0);
            m_position.y = F(r(D(value) + D(m_position.y)));
            break;
        case MSG_moveWorldZ:
            setMode(0);
            m_position.z = F(r(D(value) + D(m_position.z)));
            break;
        default:
            break;
        }
    }

    // ---- free mode movement ----
    const float fast = ConfigClientGame::getFreeCameraSpeedFast();
    const float slow = ConfigClientGame::getFreeCameraSpeedSlow();
    if (m_mode == 0)
    {
        if (!m_fast)
            m_speed = slow;
        else
        {
            const double t = r(r(D(fast) * D(elapsedTime)) + D(m_speed));
            const float stored = F(t);
            m_speed = less(t, D(fast)) ? stored : fast;
        }
        const float step = F(r(D(elapsedTime) * D(m_speed)));

        // moves along an axis of this camera's world transform, expressed in the cell space of the cell owner
        struct Mover
        {
            static void apply(FreeCamera &camera, Vector &position, const Vector &local)
            {
                const Vector world = rotateL2P_4361f0(camera.getTransform_o2w(), local);
                const Vector inCell = rotateP2L_571cb0(camera.m_cell->getOwner().getTransform_o2w(), world);
                X87::Rounder rr;
                position.x = F(rr(D(inCell.x) + D(position.x)));
                position.y = F(rr(D(inCell.y) + D(position.y)));
                position.z = F(rr(D(inCell.z) + D(position.z)));
            }
        };

        if (m_moveForward)
            Mover::apply(*this, m_position, Vector(F(r(D(Vector::unitZ.x) * step)), F(r(D(Vector::unitZ.y) * step)), F(r(D(Vector::unitZ.z) * step))));
        if (m_moveBackward)
        {
            const float nz = -Vector::unitZ.z;
            const Vector local(F(r(D(-Vector::unitZ.x) * step)), F(r(D(-Vector::unitZ.y) * step)), F(r(D(nz) * step)));
            Mover::apply(*this, m_position, local);
        }
        if (m_strafeLeft)
        {
            const float nz = -Vector::unitX.z;
            const Vector local(F(r(D(-Vector::unitX.x) * step)), F(r(D(-Vector::unitX.y) * step)), F(r(D(nz) * step)));
            Mover::apply(*this, m_position, local);
        }
        if (m_strafeRight)
        {
            // computed inline in the original: rotate_l2p of the camera transform, then the transposed rotation of the cell transform
            const Vector local(F(r(D(Vector::unitX.x) * step)), F(r(D(Vector::unitX.y) * step)), F(r(D(Vector::unitX.z) * step)));
            const Vector world = rotateL2P_inline(getTransform_o2w(), local);
            const Vector inCell = rotateP2L_inline(m_cell->getOwner().getTransform_o2w(), world);
            m_position.x = F(r(D(inCell.x) + D(m_position.x)));
            m_position.y = F(r(D(inCell.y) + D(m_position.y)));
            m_position.z = F(r(D(inCell.z) + D(m_position.z)));
        }
    }

    // ---- yaw limits ----
    if (kPi < m_yaw)
        m_yaw = F(r(D(m_yaw) - r(D(kPi) + D(kPi))));                     // fld pi; fadd st,st; fsubr [yaw]
    if (!(-D(kPi) <= D(m_yaw) || std::isnan(m_yaw)))
        m_yaw = F(r(r(D(kPi) + D(kPi)) + D(m_yaw)));                     // fld pi; fadd st,st; fadd [yaw]

    // ---- the transform: rebuilt from position, yaw, pitch ----
    const float limit = F(r(D(kHalfPi) * D(kEighth)));
    const float upper = F(r(D(kHalfPi) - D(limit)));
    const double lower = r(D(limit) - D(kHalfPi));

    resetRotateTranslate_o2p();
    move_p(rotateL2P_4361f0(getTransform_o2p(), m_position));

    // pitch limits: the lower limit is stored unrounded-then-float, the upper limit is a float
    if (lower > D(m_pitch))
        m_pitch = F(lower);
    else if (!(m_pitch <= upper || std::isnan(m_pitch)))
        m_pitch = upper;

    if (m_yaw != 0.0f)
        yaw_o(m_yaw);
    if (m_pitch != 0.0f)
        pitch_o(m_pitch);

    if (m_mode == 1)
    {
        const float(&m)[3][4] = getTransform_o2p().matrix;
        const double nd = -D(m_distance);
        const float x = F(r(r(r(D(m[0][1]) + D(m[0][0])) * 0.0) + r(nd * m[0][2])));
        const float y = F(r(r(r(D(m[1][1]) + D(m[1][0])) * 0.0) + r(nd * m[1][2])));
        const float z = F(r(r(r(D(m[2][1]) + D(m[2][0])) * 0.0) + r(nd * m[2][2])));
        move_p(Vector(x, y, z));
    }

    return GameCamera::alter(elapsedTime);
}
