// ShipMessages.h -- space / ship / missile / projectile server->client messages.
//
// Every class is a GameNetworkMessage: wire = u16 memberCount (incl. the type member), u32 type (Crc of the message name),
// the members in addVariable order. Each class has a value constructor and a ReadIterator constructor (which calls
// AutoByteStream::unpack). Member offsets are inside the original object (type member at +0x30/+0x34,
// first real member at +0x38). Offsets, order and widths are those of the original.
//
//   DestroyShipMessage  +0x38 NetworkId shipId, +0x48 float severity
//   DestroyShipComponentMessage  NetworkId shipId, int32 chassisSlot (+0x48), float severity (+0x50)
//   CreateNebulaLightningMessage  NebulaLightningData (+0x38)
//   HyperspaceMessage  NetworkId ownerId
//   ShipUpdateTransformCollisionMessage  NetworkId (+0x38), Transform (+0x48), Vector velocity (+0x7C), uint32 syncStampLong (+0x8C)
//   ShipUpdateTransformMessage  uint16 shipId (+0x38),
//                            PackedTransform (+0x40), PackedVelocity (+0x50), 3 x int8 yaw/pitch/roll rate (+0x58/+0x60/+0x68), uint32 syncStampLong (+0x70)
//   UpdateMissileMessage  int32 missileId, NetworkId shipId, int32 countermeasureType, int32 updateType
//   CreateMissileMessage  int32 missileId, NetworkId source, NetworkId target, Vector sourceLocation,
//                            Vector targetLocation, int32 impactTime, missileTypeId, weaponId, targetComponent
//   CreateProjectileMessage  uint16 shipId, int8 weaponIndex, projectileIndex, targetedComponent,
//                            PackedPosition start (position of the transform), PackedPosition direction (K frame x 7800.0), uint32 syncStampLong
#ifndef SWG_NETWORKMESSAGES_WORLD_SHIPMESSAGES_H
#define SWG_NETWORKMESSAGES_WORLD_SHIPMESSAGES_H

#include "WorldMessageTypes.h"

#define SWG_WORLDMSG_UNPACK_CTOR(Class, Name)                              \
    explicit Class(Archive::ReadIterator &source) : GameNetworkMessage(Name) \
    {                                                                      \
        init();                                                            \
        unpack(source);                                                    \
    }

class DestroyShipMessage : public GameNetworkMessage
{
public:
    DestroyShipMessage(int64_t shipId, float severity) : GameNetworkMessage("DestroyShipMessage"), m_shipId(shipId), m_severity(severity) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(DestroyShipMessage, "DestroyShipMessage")
    int64_t getShipId() const { return m_shipId.get(); }
    float getSeverity() const { return m_severity.get(); }

private:
    void init()
    {
        addVariable(m_shipId);
        addVariable(m_severity);
    }
    Archive::AutoVariable<int64_t> m_shipId;
    Archive::AutoVariable<float> m_severity;
};

class DestroyShipComponentMessage : public GameNetworkMessage
{
public:
    DestroyShipComponentMessage(int64_t shipId, int32_t chassisSlot, float severity)
        : GameNetworkMessage("DestroyShipComponentMessage"), m_shipId(shipId), m_chassisSlot(chassisSlot), m_severity(severity) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(DestroyShipComponentMessage, "DestroyShipComponentMessage")
    int64_t getShipId() const { return m_shipId.get(); }
    int32_t getChassisSlot() const { return m_chassisSlot.get(); }
    float getSeverity() const { return m_severity.get(); }

private:
    void init()
    {
        addVariable(m_shipId);
        addVariable(m_chassisSlot);
        addVariable(m_severity);
    }
    Archive::AutoVariable<int64_t> m_shipId;
    Archive::AutoVariable<int32_t> m_chassisSlot;
    Archive::AutoVariable<float> m_severity;
};

class CreateNebulaLightningMessage : public GameNetworkMessage
{
public:
    explicit CreateNebulaLightningMessage(const NebulaLightningData &data) : GameNetworkMessage("CreateNebulaLightningMessage"), m_data(data) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(CreateNebulaLightningMessage, "CreateNebulaLightningMessage")
    const NebulaLightningData &getNebulaLightningData() const { return m_data.get(); }

private:
    void init() { addVariable(m_data); }
    Archive::AutoVariable<NebulaLightningData> m_data;
};

class HyperspaceMessage : public GameNetworkMessage
{
public:
    explicit HyperspaceMessage(int64_t ownerId) : GameNetworkMessage("HyperspaceMessage"), m_ownerId(ownerId) { init(); }
    SWG_WORLDMSG_UNPACK_CTOR(HyperspaceMessage, "HyperspaceMessage")
    int64_t getOwnerId() const { return m_ownerId.get(); }

private:
    void init() { addVariable(m_ownerId); }
    Archive::AutoVariable<int64_t> m_ownerId;
};

class ShipUpdateTransformCollisionMessage : public GameNetworkMessage
{
public:
    ShipUpdateTransformCollisionMessage(int64_t networkId, const Transform &transform, const NetworkVector &velocity, uint32_t syncStampLong)
        : GameNetworkMessage("ShipUpdateTransformCollisionMessage"), m_networkId(networkId), m_transform(WireTransform(transform)), m_velocity(velocity),
          m_syncStampLong(syncStampLong)
    {
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(ShipUpdateTransformCollisionMessage, "ShipUpdateTransformCollisionMessage")
    int64_t getNetworkId() const { return m_networkId.get(); }
    const Transform &getTransform() const { return m_transform.get().transform; }
    const NetworkVector &getVelocity() const { return m_velocity.get(); }
    uint32_t getSyncStampLong() const { return m_syncStampLong.get(); }

private:
    void init()
    {
        addVariable(m_networkId);
        addVariable(m_transform);
        addVariable(m_velocity);
        addVariable(m_syncStampLong);
    }
    Archive::AutoVariable<int64_t> m_networkId;
    Archive::AutoVariable<WireTransform> m_transform;
    Archive::AutoVariable<NetworkVector> m_velocity;
    Archive::AutoVariable<uint32_t> m_syncStampLong;
};

class ShipUpdateTransformMessage : public GameNetworkMessage
{
public:
    // the transform, velocity and rotation rates are compressed in the constructor
    ShipUpdateTransformMessage(uint16_t shipId, const Transform &transform, const Vector &velocity, float yawRate, float pitchRate, float rollRate,
                               uint32_t syncStampLong);
    SWG_WORLDMSG_UNPACK_CTOR(ShipUpdateTransformMessage, "ShipUpdateTransformMessage")
    uint16_t getShipId() const { return m_shipId.get(); }
    Transform getTransform() const { return m_transform.get().get(); }
    Vector getVelocity() const { return m_velocity.get().get(); }
    float getYawRate() const { return rate(m_yawRate); }
    float getPitchRate() const { return rate(m_pitchRate); }
    float getRollRate() const { return rate(m_rollRate); }
    uint32_t getSyncStampLong() const { return m_syncStampLong.get(); }
    const PackedTransform &getPackedTransform() const { return m_transform.get(); }
    const PackedVelocity &getPackedVelocity() const { return m_velocity.get(); }
    int8_t getPackedYawRate() const { return m_yawRate.get(); }
    int8_t getPackedPitchRate() const { return m_pitchRate.get(); }
    int8_t getPackedRollRate() const { return m_rollRate.get(); }

private:
    static float rate(const Archive::AutoVariable<int8_t> &v)
    {
        PackedRotationRate r;
        r.value = v.get();
        return r.get();
    }
    void init();
    Archive::AutoVariable<uint16_t> m_shipId;
    Archive::AutoVariable<PackedTransform> m_transform;
    Archive::AutoVariable<PackedVelocity> m_velocity;
    Archive::AutoVariable<int8_t> m_yawRate;
    Archive::AutoVariable<int8_t> m_pitchRate;
    Archive::AutoVariable<int8_t> m_rollRate;
    Archive::AutoVariable<uint32_t> m_syncStampLong;
};

class UpdateMissileMessage : public GameNetworkMessage
{
public:
    // the update types by the jump table of the scene receiver: 0 miss, 1 hit, 2 countermeasured, 3 the
    // countermeasure failed
    enum UpdateType { UT_miss, UT_hit, UT_countermeasured, UT_countermeasureFailed };
    UpdateMissileMessage(int32_t missileId, int64_t shipId, int32_t countermeasureType, int32_t updateType)
        : GameNetworkMessage("UpdateMissileMessage"), m_missileId(missileId), m_shipId(shipId), m_countermeasureType(countermeasureType), m_updateType(updateType)
    {
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(UpdateMissileMessage, "UpdateMissileMessage")
    int32_t getMissileId() const { return m_missileId.get(); }
    int64_t getShipId() const { return m_shipId.get(); }
    int32_t getCountermeasureType() const { return m_countermeasureType.get(); }
    int32_t getUpdateType() const { return m_updateType.get(); }

private:
    void init()
    {
        addVariable(m_missileId);
        addVariable(m_shipId);
        addVariable(m_countermeasureType);
        addVariable(m_updateType);
    }
    Archive::AutoVariable<int32_t> m_missileId;
    Archive::AutoVariable<int64_t> m_shipId;
    Archive::AutoVariable<int32_t> m_countermeasureType;
    Archive::AutoVariable<int32_t> m_updateType;
};

class CreateMissileMessage : public GameNetworkMessage
{
public:
    CreateMissileMessage(int32_t missileId, int64_t source, int64_t target, const NetworkVector &sourceLocation, const NetworkVector &targetLocation,
                         int32_t impactTime, int32_t missileTypeId, int32_t weaponId, int32_t targetComponent)
        : GameNetworkMessage("CreateMissileMessage"), m_missileId(missileId), m_source(source), m_target(target), m_sourceLocation(sourceLocation),
          m_targetLocation(targetLocation), m_impactTime(impactTime), m_missileTypeId(missileTypeId), m_weaponId(weaponId), m_targetComponent(targetComponent)
    {
        init();
    }
    SWG_WORLDMSG_UNPACK_CTOR(CreateMissileMessage, "CreateMissileMessage")
    int32_t getMissileId() const { return m_missileId.get(); }
    int64_t getSource() const { return m_source.get(); }
    int64_t getTarget() const { return m_target.get(); }
    const NetworkVector &getSourceLocation() const { return m_sourceLocation.get(); }
    const NetworkVector &getTargetLocation() const { return m_targetLocation.get(); }
    int32_t getImpactTime() const { return m_impactTime.get(); }
    int32_t getMissileTypeId() const { return m_missileTypeId.get(); }
    int32_t getWeaponId() const { return m_weaponId.get(); }
    int32_t getTargetComponent() const { return m_targetComponent.get(); }

private:
    void init()
    {
        addVariable(m_missileId);
        addVariable(m_source);
        addVariable(m_target);
        addVariable(m_sourceLocation);
        addVariable(m_targetLocation);
        addVariable(m_impactTime);
        addVariable(m_missileTypeId);
        addVariable(m_weaponId);
        addVariable(m_targetComponent);
    }
    Archive::AutoVariable<int32_t> m_missileId;
    Archive::AutoVariable<int64_t> m_source;
    Archive::AutoVariable<int64_t> m_target;
    Archive::AutoVariable<NetworkVector> m_sourceLocation;
    Archive::AutoVariable<NetworkVector> m_targetLocation;
    Archive::AutoVariable<int32_t> m_impactTime;
    Archive::AutoVariable<int32_t> m_missileTypeId;
    Archive::AutoVariable<int32_t> m_weaponId;
    Archive::AutoVariable<int32_t> m_targetComponent;
};

class CreateProjectileMessage : public GameNetworkMessage
{
public:
    // start = transform translation, direction = K frame (matrix[0][2], [1][2], [2][2]) * 7800.0, both PackedPosition
    CreateProjectileMessage(uint16_t shipId, int32_t weaponIndex, int32_t projectileIndex, int32_t targetedComponent, const Transform &transform_p,
                            uint32_t syncStampLong);
    SWG_WORLDMSG_UNPACK_CTOR(CreateProjectileMessage, "CreateProjectileMessage")
    uint16_t getShipId() const { return m_shipId.get(); }
    int32_t getWeaponIndex() const { return m_weaponIndex.get(); }
    int32_t getProjectileIndex() const { return m_projectileIndex.get(); }      // +0x4c; the scene receiver passes it to createServerProjectile
    int32_t getTargetedComponent() const { return m_targetedComponent.get(); }
    uint32_t getSyncStampLong() const { return m_syncStampLong.get(); }
    const PackedPosition &getStartPosition() const { return m_startPosition.get(); }
    const PackedPosition &getDirection() const { return m_direction.get(); }
    Transform getTransform_p() const;

private:
    void init();
    Archive::AutoVariable<uint16_t> m_shipId;
    Archive::AutoVariable<int8_t> m_weaponIndex;
    Archive::AutoVariable<int8_t> m_projectileIndex;
    Archive::AutoVariable<int8_t> m_targetedComponent;
    Archive::AutoVariable<PackedPosition> m_startPosition;
    Archive::AutoVariable<PackedPosition> m_direction;
    Archive::AutoVariable<uint32_t> m_syncStampLong;
};

#endif
