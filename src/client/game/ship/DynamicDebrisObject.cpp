// DynamicDebrisObject.cpp -- see DynamicDebrisObject.h.
#include "DynamicDebrisObject.h"

#include "AlterResult.h"
#include "AxialBox.h"
#include "DebugFlags.h"
#include "ShipObjectExternals.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cfloat>

namespace
{
    bool s_flagsRegistered = false;
    bool s_showTangibleExtent = false;
    bool s_showFallTowardFrame = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }

    // the compiler emitted copy of Transform::rotate_l2p the debris code calls: x' = (m02*z + m01*y) + x*m00, y' = (m12*z + m10*x) + m11*y
    // z' = (m22*z + m20*x) + m21*y, every product and sum rounded to the precision control, every component stored to a float
    Vector rotateL2P_4361f0(const Transform &t, const Vector &v)
    {
        const Transform::matrix_t &m = t.getMatrix();
        const double x = v.x, y = v.y, z = v.z;
        return Vector(static_cast<float>(r(r(r(static_cast<double>(m[0][2]) * z) + r(static_cast<double>(m[0][1]) * y)) + r(x * m[0][0]))),
                      static_cast<float>(r(r(r(static_cast<double>(m[1][2]) * z) + r(static_cast<double>(m[1][0]) * x)) + r(static_cast<double>(m[1][1]) * y))),
                      static_cast<float>(r(r(r(static_cast<double>(m[2][2]) * z) + r(static_cast<double>(m[2][0]) * x)) + r(static_cast<double>(m[2][1]) * y))));
    }

    void registerFlags()
    {
        if (!s_flagsRegistered)
        {
            s_flagsRegistered = true;
            DebugFlags::registerFlag(s_showTangibleExtent, "ClientObject/DynamicDebrisObject", "showTangibleExtent");
            DebugFlags::registerFlag(s_showFallTowardFrame, "ClientObject/DynamicDebrisObject", "showFallTowardFrame");
        }
    }
}

// the original creates the MemoryBlockManager "DynamicDebrisObject::memoryBlockManager" (element 0xd8); this code uses the global heap
void DynamicDebrisObject::install() {}
void DynamicDebrisObject::remove() {}

bool DynamicDebrisObject::getShowTangibleExtent()
{
    registerFlags();
    return s_showTangibleExtent;
}

bool DynamicDebrisObject::getShowFallTowardFrame()
{
    registerFlags();
    return s_showFallTowardFrame;
}

DynamicDebrisObject::DynamicDebrisObject() :
    Object(),
    m_velocity(0.0f, 0.0f, 0.0f),
    m_spinRates(0.0f, 0.0f, 0.0f),
    m_fallTowardFrame(0.0f, 0.0f, 0.0f),   // Vector::zero (static initialiser stores 0, 0, 0)
    m_insidePlayerShipBox(true),
    m_lifetime(10.0f),
    m_fallTowardObject(),
    m_infiniteLifetime(false)
{
    registerFlags();
}

DynamicDebrisObject::~DynamicDebrisObject() {}

void DynamicDebrisObject::setup(float lifetime, const Vector &velocity, const Vector &spinRates)
{
    m_lifetime = lifetime;
    m_velocity = velocity;
    m_spinRates = spinRates;
}

// moves the debris along its (rotated) velocity and spins it about the center of its extent; the lifetime counts down and the piece is
// removed (AlterResult::cms_kill, 3.4e38) when it runs out
float DynamicDebrisObject::alter(float elapsedTime)
{
    float alterResult = Object::alter(elapsedTime);

    if (!isChildObject())
    {
        const Transform::matrix_t &m = getTransform_o2w().getMatrix();
        // the velocity is taken through the columns of the world transform, then through the parent transform of the object.
        //   x = (m10 * vy + m20 * vz) + vx * m00,  y = (m11 * vy + m01 * vx) + m21 * vz,  z = (m12 * vy + m02 * vx) + m22 * vz (z is stored to a float),
        // each then multiplied by the elapsed time and stored
        const double vx = m_velocity.x, vy = m_velocity.y, vz = m_velocity.z;
        const double dt = elapsedTime;
        const double sx = r(r(r(static_cast<double>(m[1][0]) * vy) + r(static_cast<double>(m[2][0]) * vz)) + r(vx * m[0][0]));
        const double sy = r(r(r(static_cast<double>(m[1][1]) * vy) + r(static_cast<double>(m[0][1]) * vx)) + r(static_cast<double>(m[2][1]) * vz));
        const float sz = static_cast<float>(r(r(r(static_cast<double>(m[1][2]) * vy) + r(static_cast<double>(m[0][2]) * vx)) + r(static_cast<double>(m[2][2]) * vz)));
        const float dx = static_cast<float>(r(sx * dt));
        const float dy = static_cast<float>(r(sy * dt));
        const float dz = static_cast<float>(r(static_cast<double>(sz) * dt));
        move_p(rotateL2P_4361f0(getTransform_o2p(), Vector(dx, dy, dz)));               // rotated by the object-to-parent transform

        // spin about the center of the extent: yaw / pitch / roll, then move back so the center stays in place
        const AxialBox extent = getTangibleExtent();
        const Vector center = (extent.getMin() + extent.getMax()) / 2.0f;
        Transform t(getTransform_o2p());
        t.move_p(rotateL2P_4361f0(t, center));
        t.yaw_l(static_cast<float>(r(static_cast<double>(elapsedTime) * m_spinRates.x)));
        t.pitch_l(static_cast<float>(r(static_cast<double>(elapsedTime) * m_spinRates.y)));
        t.roll_l(static_cast<float>(r(static_cast<double>(elapsedTime) * m_spinRates.z)));
        t.move_p(rotateL2P_4361f0(t, Vector(-center.x, -center.y, -center.z)));
        setTransform_o2p(t);

        // a big ship in reach pulls the piece in (and it explodes on it); the player's ship knocks it away
        if (m_fallTowardObject.getPointer() == 0)
            findFallTowardObject();
        if (m_fallTowardObject.getPointer() != 0)
        {
            const float result = fallToward(elapsedTime);
            if (result == AlterResult::cms_kill)
                return result;
        }
        bounceOffPlayerShip();

        m_lifetime = static_cast<float>(r(static_cast<double>(m_lifetime) - static_cast<double>(elapsedTime)));
        if (!m_infiniteLifetime)
        {
            if (m_lifetime < 0.0f)
                return AlterResult::cms_kill;
            const int children = getNumberOfChildObjects();
            for (int i = 0; i < children; ++i)
            {
                Object *const child = getChildObject(i);
                DynamicDebrisObject *const debris = child ? dynamic_cast<DynamicDebrisObject *>(child) : 0;
                if (debris)
                    debris->m_lifetime = m_lifetime;
            }
        }
    }

    // the last second fades the pieces out: the remaining lifetime (0 when it ran out) divided by the 1 second fade time
    if (!m_infiniteLifetime && m_lifetime < 1.0f)
    {
        const float remaining = (m_lifetime <= 0.0f) ? 0.0f : m_lifetime;
        setAlpha(*this, static_cast<float>(r(static_cast<double>(remaining) / 1.0)));
    }
    AlterResult::incorporateAlterResult(alterResult, 0.0f);   // the debris is altered every frame
    return alterResult;
}
