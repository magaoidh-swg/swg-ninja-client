// ShipDynamicsModel.cpp -- see ShipDynamicsModel.h.
#include "ShipDynamicsModel.h"

#include "ShipObjectInterface.h"
#include "UtilityDiag.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    bool s_clampMovementToZoneVolume = true;
    ShipDynamicsModel::MapWidthProvider s_mapWidthProvider = nullptr;
    bool s_reportedMissingProvider = false;
}

ShipDynamicsModel::ShipDynamicsModel()
    : m_yawRate(0.0f), m_pitchRate(0.0f), m_rollRate(0.0f), m_speed(0.0f), m_velocity(0.0f, 0.0f, 0.0f), m_transform()
{
}

ShipDynamicsModel::~ShipDynamicsModel() {}

bool ShipDynamicsModel::getClampMovementToZoneVolume() { return s_clampMovementToZoneVolume; }

void ShipDynamicsModel::setClampMovementToZoneVolume(bool clampMovement) { s_clampMovementToZoneVolume = clampMovement; }

void ShipDynamicsModel::setMapWidthProvider(MapWidthProvider provider) { s_mapWidthProvider = provider; }

void ShipDynamicsModel::makeStationary()
{
    m_yawRate = 0.0f;
    m_pitchRate = 0.0f;
    m_rollRate = 0.0f;
    m_speed = 0.0f;
    m_velocity = Vector(0.0f, 0.0f, 0.0f);
}

void ShipDynamicsModel::stop()
{
    m_speed = 0.0f;
    m_velocity = Vector(0.0f, 0.0f, 0.0f);
}

void ShipDynamicsModel::setVelocity(const Vector &velocity)
{
    m_velocity = velocity;
    const X87::Rounder r;
    // fsqrt of (x*x + z*z) + y*y (the loads are y, z, x)
    const double magnitudeSquared = r(r(r(static_cast<double>(m_velocity.x) * m_velocity.x) + r(static_cast<double>(m_velocity.z) * m_velocity.z)) +
                                      r(static_cast<double>(m_velocity.y) * m_velocity.y));
    m_speed = static_cast<float>(r(std::sqrt(magnitudeSquared)));
}

// the new rate is compared as an x87 register value (not as the float that is stored)
void ShipDynamicsModel::updateAxis(float &currentRate, float controlPosition, float maximumRate, float acceleration, float deceleration, float elapsedTime)
{
    const X87::Rounder r;
    const double desiredRate = r(static_cast<double>(controlPosition) * maximumRate);
    if (desiredRate > currentRate)
    {
        const double newRate = r(r(static_cast<double>(acceleration) * elapsedTime) + currentRate);
        currentRate = static_cast<float>(newRate);
        if (newRate > desiredRate)   // test ah,41h / jne: an unordered (NaN) compare keeps the new rate
            currentRate = static_cast<float>(desiredRate);
    }
    else if (desiredRate < currentRate)
    {
        const double newRate = r(static_cast<double>(currentRate) - r(static_cast<double>(deceleration) * elapsedTime));
        currentRate = static_cast<float>(newRate);
        if (newRate < desiredRate)
            currentRate = static_cast<float>(desiredRate);
    }
}

void ShipDynamicsModel::modelTransform(Transform &transform, Vector &velocity, float elapsedTime, float yawRate, float pitchRate, float rollRate, float speed, float slideDampener)
{
    const X87::Rounder r;
    auto mulf = [&r](float a, float b) { return static_cast<float>(r(static_cast<double>(a) * b)); };

    transform.yaw_l(mulf(elapsedTime, yawRate));
    transform.pitch_l(mulf(elapsedTime, pitchRate));
    transform.roll_l(mulf(elapsedTime, rollRate));

    const Vector k = transform.getLocalFrameK_p();
    if (slideDampener == 0.0f)
    {
        // no sliding at all: the velocity points along k
        velocity = Vector(mulf(k.x, speed), mulf(k.y, speed), mulf(k.z, speed));
    }
    else
    {
        const Vector v1(mulf(k.x, speed), mulf(k.y, speed), mulf(k.z, speed));
        const Vector v2(mulf(v1.x, slideDampener), mulf(v1.y, slideDampener), mulf(v1.z, slideDampener));
        const Vector v3(mulf(v2.x, elapsedTime), mulf(v2.y, elapsedTime), mulf(v2.z, elapsedTime));
        // x: fadd / fst -- the sum stays in st0 and the magnitude below squares that register value, not the stored float (differs at PC_53);
        // y and z are stored with fstp and reloaded
        const double xRegister = r(static_cast<double>(v3.x) + velocity.x);
        velocity.x = static_cast<float>(xRegister);
        velocity.y = static_cast<float>(r(static_cast<double>(v3.y) + velocity.y));
        velocity.z = static_cast<float>(r(static_cast<double>(v3.z) + velocity.z));

        // ((y*y) + (z*z)) + (x*x) kept in registers, compared with speed*speed
        const double magnitudeSquared = r(r(r(static_cast<double>(velocity.y) * velocity.y) + r(static_cast<double>(velocity.z) * velocity.z)) + r(xRegister * xRegister));
        const double speedSquared = r(static_cast<double>(speed) * speed);
        if (speedSquared < magnitudeSquared)
        {
            velocity.normalize();
            velocity.x = mulf(speed, velocity.x);
            velocity.y = mulf(speed, velocity.y);
            velocity.z = mulf(speed, velocity.z);
        }
    }

    // new position = position + velocity * elapsedTime
    const Vector position = transform.getPosition_p();
    const Vector step(mulf(elapsedTime, velocity.x), mulf(elapsedTime, velocity.y), mulf(elapsedTime, velocity.z));
    float x = static_cast<float>(r(static_cast<double>(step.x) + position.x));
    float y = static_cast<float>(r(static_cast<double>(step.y) + position.y));
    float z = static_cast<float>(r(static_cast<double>(step.z) + position.z));

    if (s_clampMovementToZoneVolume)
    {
        if (s_mapWidthProvider)
        {
            // half = width * 0.5; minimum = (float)(192 - half) (stored), maximum = half - 192 (kept as a register value)
            const double half = r(static_cast<double>(s_mapWidthProvider()) * 0.5f);
            const float minimum = static_cast<float>(r(192.0 - half));
            const double maximum = r(half - 192.0);
            auto clampCoordinate = [&](float &v) {
                if (v < minimum)
                    v = minimum;
                else if (v > maximum)
                    v = static_cast<float>(maximum);
            };
            clampCoordinate(x);
            clampCoordinate(y);
            clampCoordinate(z);
        }
        else if (!s_reportedMissingProvider)
        {
            s_reportedMissingProvider = true;
            UtilityDiag::unimplemented("ShipDynamicsModel zone clamp: no terrain map width provider registered (TerrainObject::getMapWidthInMeters)");
        }
    }
    transform.setPosition_p(x, y, z);
}

void ShipDynamicsModel::model(float elapsedTime, float yawPosition, float pitchPosition, float rollPosition, float throttlePosition, const ShipObjectInterface &shipObjectInterface)
{
    if (elapsedTime <= 0.0f)   // test ah,41h / jnp: returns for < 0 and == 0 only, an unordered (NaN) time runs the model
        return;
    updateAxis(m_yawRate, yawPosition, shipObjectInterface.getMaximumYaw(), shipObjectInterface.getYawAcceleration(), shipObjectInterface.getYawAcceleration(), elapsedTime);
    updateAxis(m_pitchRate, pitchPosition, shipObjectInterface.getMaximumPitch(), shipObjectInterface.getPitchAcceleration(), shipObjectInterface.getPitchAcceleration(), elapsedTime);
    updateAxis(m_rollRate, rollPosition, shipObjectInterface.getMaximumRoll(), shipObjectInterface.getRollAcceleration(), shipObjectInterface.getRollAcceleration(), elapsedTime);
    updateAxis(m_speed, throttlePosition, shipObjectInterface.getMaximumSpeed(), shipObjectInterface.getSpeedAcceleration(), shipObjectInterface.getSpeedDeceleration(), elapsedTime);
    predict(elapsedTime, shipObjectInterface);
}

void ShipDynamicsModel::predict(float elapsedTime, const ShipObjectInterface &shipObjectInterface)
{
    if (elapsedTime <= 0.0f)   // test ah,41h / jnp, as in model
        return;
    modelTransform(m_transform, m_velocity, elapsedTime, m_yawRate, m_pitchRate, m_rollRate, m_speed, shipObjectInterface.getSlideDampener());
}

void ShipDynamicsModel::getApproximateFutureTransform(Transform &transform, Vector &velocity, float elapsedTime, const ShipObjectInterface &shipObjectInterface) const
{
    transform = m_transform;
    velocity = m_velocity;
    float remaining = elapsedTime;
    while (remaining > 0.0f)
    {
        const float slice = (remaining > 0.1f) ? 0.1f : remaining;   // 0x3dcccccd
        modelTransform(transform, velocity, slice, m_yawRate, m_pitchRate, m_rollRate, m_speed, shipObjectInterface.getSlideDampener());
        const X87::Rounder r;
        remaining = static_cast<float>(r(static_cast<double>(remaining) - slice));
    }
}
