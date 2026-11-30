// SunTrackingObject.cpp -- see SunTrackingObject.h.
#include "SunTrackingObject.h"

#include "AlterResult.h"
#include "X87Precision.h"

#include <cmath>

static_assert(sizeof(SunTrackingObject) == 0xb8, "SunTrackingObject: members at +0xa0..+0xb4 (vtable)");

namespace
{
    SunTrackingObject::DirectionSource s_directionSource = nullptr;
    const float s_cmsAlterNextFrame = 0.0f;
    const Vector s_noDirection(0.0f, 0.0f, 0.0f);

    const Vector &getDirection()
    {
        return s_directionSource ? s_directionSource() : s_noDirection;
    }

    // the compiler emitted copy of Transform::rotate_p2l(Vector) the tracking object calls on getTransform_o2w.  Every x87 operation rounds to the
    // precision control; the rows are summed (m22*z + m02*x) + m12*y, (m21*z + m01*x) + m11*y and (m20*z + m10*y) + m00*x (not the order of Transform::rotate_p2l).
    Vector rotate_w2o_571cb0(const Object &object, const Vector &v)
    {
        const float(*m)[4] = object.getTransform_o2w().matrix;
        const X87::Rounder r;
        const double x = v.x, y = v.y, z = v.z;
        const float rz = static_cast<float>(r(r(r(static_cast<double>(m[2][2]) * z) + r(static_cast<double>(m[0][2]) * x)) + r(static_cast<double>(m[1][2]) * y)));
        const float ry = static_cast<float>(r(r(r(static_cast<double>(m[2][1]) * z) + r(static_cast<double>(m[0][1]) * x)) + r(static_cast<double>(m[1][1]) * y)));
        const float rx = static_cast<float>(r(r(r(static_cast<double>(m[2][0]) * z) + r(static_cast<double>(m[1][0]) * y)) + r(static_cast<double>(m[0][0]) * x)));
        return Vector(rx, ry, rz);
    }

    // clamp(-max, value, max) as the x87 compare sequence of evaluates it: fcomp value, -max / test ah, 5 / jnp: value < -max -> -max
    // then fcomp value, max / test ah, 0x41 / jne: value < max, value == max or unordered -> value; only value > max -> max.  An unordered (NaN) value is
    // returned unchanged, not clamped to max.
    float clampSymmetric(float const maximum, float const value)
    {
        float const lower = -maximum;
        if (value < lower)
            return lower;
        if (value > maximum)
            return maximum;
        return value;
    }
}

void SunTrackingObject::setDirectionSource(DirectionSource source) { s_directionSource = source; }
SunTrackingObject::DirectionSource SunTrackingObject::getDirectionSource() { return s_directionSource; }

SunTrackingObject::SunTrackingObject(float const yawMaximumRadiansPerSecond) :
    Object(),
    m_yawMaximumRadiansPerSecond(yawMaximumRadiansPerSecond),
    m_barrel(nullptr),
    m_pitchMinimumRadians(0.0f),
    m_pitchMaximumRadians(0.0f),
    m_pitchMaximumRadiansPerSecond(0.0f),
    m_on(true)
{
}

SunTrackingObject::~SunTrackingObject()
{
    if (m_barrel)
    {
        m_barrel->detachFromObjectKeepCell();
        delete m_barrel;
    }
}

void SunTrackingObject::setBarrel(Object *const object, float const pitchMinimumRadians, float const pitchMaximumRadians, float const pitchMaximumRadiansPerSecond)
{
    delete m_barrel;
    m_barrel = object;
    m_pitchMinimumRadians = pitchMinimumRadians;
    m_pitchMaximumRadians = pitchMaximumRadians;
    m_pitchMaximumRadiansPerSecond = pitchMaximumRadiansPerSecond;
}

void SunTrackingObject::setState(bool const on)
{
    m_on = on;
}

float SunTrackingObject::x87Theta(float x, float z)
{
    float result = 0.0f;
#if defined(_M_IX86)
    __asm
    {
        fld dword ptr [x]
        fld dword ptr [z]
        fpatan
        fstp dword ptr [result]
    }
#else
    result = static_cast<float>(std::atan2(static_cast<double>(x), static_cast<double>(z)));
#endif
    return result;
}

float SunTrackingObject::x87Phi(float x, float y, float z)
{
    float result = 0.0f;
#if defined(_M_IX86)
    // y, sqrt(z*z + x*x) (products in extended precision), fpatan
    __asm
    {
        fld dword ptr [y]
        fchs
        fld dword ptr [z]
        fmul dword ptr [z]
        fld dword ptr [x]
        fmul dword ptr [x]
        faddp st(1), st(0)
        fsqrt
        fpatan
        fstp dword ptr [result]
    }
#else
    result = static_cast<float>(std::atan2(-static_cast<double>(y), std::sqrt(static_cast<double>(z) * z + static_cast<double>(x) * x)));
#endif
    return result;
}

float SunTrackingObject::alter(float const elapsedTime)
{
    float const result = Object::alter(elapsedTime);
    if (result == AlterResult::cms_kill)
        return AlterResult::cms_kill;

    if (!m_on)
        return s_cmsAlterNextFrame;

    Vector const &directionToSun_w = getDirection();

    //-- base face target
    {
        Vector const facing_o = rotate_w2o_571cb0(*this, directionToSun_w);
        if (facing_o.x != 0.0f || facing_o.y != 0.0f || facing_o.z != 0.0f)
        {
            float const maximumYawThisFrame = elapsedTime * m_yawMaximumRadiansPerSecond;
            float const yaw = clampSymmetric(maximumYawThisFrame, x87Theta(facing_o.x, facing_o.z));
            if (yaw != 0.0f)
                yaw_o(yaw);
        }
    }

    //-- barrel face target
    if (m_barrel)
    {
        Vector const facing_o = rotate_w2o_571cb0(*m_barrel, directionToSun_w);
        if (facing_o.x != 0.0f || facing_o.y != 0.0f || facing_o.z != 0.0f)
        {
            float const maximumPitchThisFrame = elapsedTime * m_pitchMaximumRadiansPerSecond;
            float const pitch = clampSymmetric(maximumPitchThisFrame, x87Phi(facing_o.x, facing_o.y, facing_o.z));
            if (pitch != 0.0f)
                m_barrel->pitch_o(pitch);
        }
    }

    return s_cmsAlterNextFrame;
}
