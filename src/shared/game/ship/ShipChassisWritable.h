// ShipChassisWritable.h -- editor (tool) variant of ShipChassis that notifies listeners about every change.  Created by
// ShipChassis::load when setUseWritableChassis(true) was called.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCHASSISWRITABLE_H
#define SWG_SHARED_GAME_SHIP_SHIPCHASSISWRITABLE_H

#include "ShipChassis.h"
#include "Transceiver.h"

class ShipComponentDescriptor;

class ShipChassisWritable : public ShipChassis
{
public:
    class Messages
    {
    public:
        struct ChassisListChanged;
        struct ChassisChanged
        {
            typedef ShipChassisWritable Payload;
        };
    };

    typedef MessageDispatch::Transceiver<const bool &, Messages::ChassisListChanged> ChassisListChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ShipChassisWritable &, Messages::ChassisChanged> ChassisChangedTransceiver;

    static ChassisListChangedTransceiver &getChassisListChangedTransceiver();
    static ChassisChangedTransceiver &getChassisChangedTransceiver();

    ShipChassisWritable();
    ShipChassisWritable(const ShipChassis &rhs, const std::string &name);
    virtual ~ShipChassisWritable();

    virtual bool setName(const CrcString &name);
    virtual void addSlot(const ShipChassisSlot &slot);
    virtual void setSlotTargetable(int chassisSlot, bool targetable);
    virtual void setFlybySound(const std::string &flybySound);
    virtual void setWingOpenSpeedFactor(float wingOpenSpeedFactor);
    ShipChassisSlot *getSlot(ShipChassisSlotType::Type shipChassisSlotType);
    using ShipChassis::getSlot;
    virtual bool addChassis(bool doSort);
    virtual bool removeChassis();
    bool canAcceptComponent(const ShipComponentDescriptor &shipComponentDescriptor) const;
    void notifyChanged() const;
    virtual void setHitSoundGroup(const std::string &hitSoundGroup);

private:
    ShipChassisWritable(const ShipChassisWritable &);
    ShipChassisWritable &operator=(const ShipChassisWritable &);
};

#endif
