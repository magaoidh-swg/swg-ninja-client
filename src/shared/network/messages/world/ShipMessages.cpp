// ShipMessages.cpp -- see ShipMessages.h.
#include "ShipMessages.h"

#include <cmath>

// ---- ShipUpdateTransformMessage -----------------------------------------------------------------------------------------
// ctor, __thiscall ret 0x1C. Member construction order: shipId, PackedTransform::set(transform)
// PackedVelocity::set(velocity), then yaw, pitch and roll rate (clamp helper + __ftol), syncStampLong.
ShipUpdateTransformMessage::ShipUpdateTransformMessage(uint16_t shipId, const Transform &transform, const Vector &velocity, float yawRate, float pitchRate,
                                                       float rollRate, uint32_t syncStampLong)
    : GameNetworkMessage("ShipUpdateTransformMessage"), m_shipId(shipId), m_syncStampLong(syncStampLong)
{
    m_transform.set(PackedTransform(transform));
    m_velocity.set(PackedVelocity(velocity));
    PackedRotationRate r;
    r.set(yawRate);
    m_yawRate.set(r.value);
    r.set(pitchRate);
    m_pitchRate.set(r.value);
    r.set(rollRate);
    m_rollRate.set(r.value);
    init();
}

void ShipUpdateTransformMessage::init()
{
    addVariable(m_shipId);
    addVariable(m_transform);
    addVariable(m_velocity);
    addVariable(m_yawRate);
    addVariable(m_pitchRate);
    addVariable(m_rollRate);
    addVariable(m_syncStampLong);
}

// ---- CreateProjectileMessage -----------------------------------------------------------------------------------------------
// ctor, ret 0x18. The three int parameters are stored as their low byte (MOV AL / CL / DL).
CreateProjectileMessage::CreateProjectileMessage(uint16_t shipId, int32_t weaponIndex, int32_t projectileIndex, int32_t targetedComponent,
                                                 const Transform &transform_p, uint32_t syncStampLong)
    : GameNetworkMessage("CreateProjectileMessage"),
      m_shipId(shipId),
      m_weaponIndex(static_cast<int8_t>(weaponIndex)),
      m_projectileIndex(static_cast<int8_t>(projectileIndex)),
      m_targetedComponent(static_cast<int8_t>(targetedComponent)),
      m_syncStampLong(syncStampLong)
{
    // start position: translation x, y, z (offsets +0x0C, +0x1C, +0x2C)
    m_startPosition.set(PackedPosition(Vector(transform_p.matrix[0][3], transform_p.matrix[1][3], transform_p.matrix[2][3])));
    // direction: K frame (+0x08, +0x18, +0x28) each multiplied by the float 7800.0 in 53-bit precision and stored as a float
    const double s = 7800.0;
    const Vector dir(static_cast<float>(static_cast<double>(transform_p.matrix[0][2]) * s), static_cast<float>(static_cast<double>(transform_p.matrix[1][2]) * s),
                     static_cast<float>(static_cast<double>(transform_p.matrix[2][2]) * s));
    m_direction.set(PackedPosition(dir));
    init();
}

void CreateProjectileMessage::init()
{
    addVariable(m_shipId);
    addVariable(m_weaponIndex);
    addVariable(m_projectileIndex);
    addVariable(m_targetedComponent);
    addVariable(m_startPosition);
    addVariable(m_direction);
    addVariable(m_syncStampLong);
}

// frame (I, J, K) = (P x d, P, d) with d the normalized decoded direction and P = Vector::perpendicular(d)
// the cross products are evaluated in 53-bit precision and stored as floats.
Transform CreateProjectileMessage::getTransform_p() const
{
    const Vector p = m_startPosition.get().get();
    Vector d = m_direction.get().get();
    d.normalize();
    const Vector P = Vector::perpendicular(d);
    const double dx = d.x, dy = d.y, dz = d.z;
    const float a = static_cast<float>(dz * P.y - dy * P.z);
    const float b = static_cast<float>(dx * P.z - dz * P.x);
    const float c = static_cast<float>(dy * P.x - dx * P.y);
    Transform t(Transform::IF_none);
    t.matrix[0][0] = a;   t.matrix[0][1] = P.x; t.matrix[0][2] = d.x; t.matrix[0][3] = p.x;
    t.matrix[1][0] = b;   t.matrix[1][1] = P.y; t.matrix[1][2] = d.y; t.matrix[1][3] = p.y;
    t.matrix[2][0] = c;   t.matrix[2][1] = P.z; t.matrix[2][2] = d.z; t.matrix[2][3] = p.z;
    return t;
}
