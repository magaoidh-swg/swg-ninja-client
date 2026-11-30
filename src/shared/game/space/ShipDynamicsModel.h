// ShipDynamicsModel.h -- the flight model of a ship: yaw / pitch / roll rates and the speed approach the stick positions at the ship's
// acceleration, the transform advances along its local k axis.
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPDYNAMICSMODEL_H
#define SWG_SHARED_GAME_SPACE_SHIPDYNAMICSMODEL_H

#include "Transform.h"
#include "Vector.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class ShipObjectInterface;

class ShipDynamicsModel
{
public:
    typedef float (*MapWidthProvider)();   // TerrainObject::getConstInstance()->getMapWidthInMeters()

    ShipDynamicsModel();
    ~ShipDynamicsModel();

    static bool getClampMovementToZoneVolume();
    static void setClampMovementToZoneVolume(bool clampMovement);
    static void setMapWidthProvider(MapWidthProvider provider);

    void makeStationary();
    void stop();             // inlined by the callers in the binary (speed = 0, velocity = 0)

    void model(float elapsedTime, float yawPosition, float pitchPosition, float rollPosition, float throttlePosition, const ShipObjectInterface &shipObjectInterface);
    void predict(float elapsedTime, const ShipObjectInterface &shipObjectInterface);

    const Transform &getTransform() const { return m_transform; }
    void setTransform(const Transform &transform) { m_transform = transform; }
    const Vector &getVelocity() const { return m_velocity; }
    float getSpeed() const { return m_speed; }
    void setVelocity(const Vector &velocity);
    float getYawRate() const { return m_yawRate; }
    void setYawRate(float yawRate) { m_yawRate = yawRate; }
    float getPitchRate() const { return m_pitchRate; }
    void setPitchRate(float pitchRate) { m_pitchRate = pitchRate; }
    float getRollRate() const { return m_rollRate; }
    void setRollRate(float rollRate) { m_rollRate = rollRate; }

    void getApproximateFutureTransform(Transform &transform, Vector &velocity, float elapsedTime, const ShipObjectInterface &shipObjectInterface) const;

    // exposed for the tests
    static void updateAxis(float &currentRate, float controlPosition, float maximumRate, float acceleration, float deceleration, float elapsedTime);
    static void modelTransform(Transform &transform, Vector &velocity, float elapsedTime, float yawRate, float pitchRate, float rollRate, float speed, float slideDampener);

private:
    ShipDynamicsModel(const ShipDynamicsModel &);
    ShipDynamicsModel &operator=(const ShipDynamicsModel &);

    float m_yawRate;
    float m_pitchRate;
    float m_rollRate;
    float m_speed;
    Vector m_velocity;
    Transform m_transform;
};

SWG_ORIGINAL_LAYOUT(sizeof(ShipDynamicsModel) == 0x4c, "ShipDynamicsModel is 0x4c bytes");

#endif
