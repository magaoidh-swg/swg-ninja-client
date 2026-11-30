// ShipChassisWritable.cpp -- see ShipChassisWritable.h.
#include "ShipChassisWritable.h"

#include "ShipChassisSlot.h"
#include "UtilityDiag.h"

ShipChassisWritable::ChassisListChangedTransceiver &ShipChassisWritable::getChassisListChangedTransceiver()
{
    static ChassisListChangedTransceiver s_transceiver;
    return s_transceiver;
}

ShipChassisWritable::ChassisChangedTransceiver &ShipChassisWritable::getChassisChangedTransceiver()
{
    static ChassisChangedTransceiver s_transceiver;
    return s_transceiver;
}

ShipChassisWritable::ShipChassisWritable()
    : ShipChassis()
{
}

ShipChassisWritable::ShipChassisWritable(const ShipChassis &rhs, const std::string &name)
    : ShipChassis(rhs)
{
    ShipChassis::setName(PersistentCrcString(name.c_str(), true));          // through a PersistentCrcString(name, true) temporary
}

ShipChassisWritable::~ShipChassisWritable()
{
}

bool ShipChassisWritable::setName(const CrcString &name)
{
    if (!ShipChassis::setName(name))
        return false;
    if (findShipChassisByCrc(name.getCrc()) != 0)
        getChassisListChangedTransceiver().emitMessage(true);
    return true;
}

void ShipChassisWritable::addSlot(const ShipChassisSlot &slot)
{
    ShipChassis::addSlot(slot);
    notifyChanged();
}

void ShipChassisWritable::setSlotTargetable(int chassisSlot, bool targetable)
{
    ShipChassisSlot *slot = getSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot));
    if (!slot)
        UtilityDiag::warning("ShipChassisWritable::setSlotTargetable() invalid slot");
    else
        slot->setTargetable(targetable);
    ShipChassis::setSlotTargetable(chassisSlot, targetable);
    notifyChanged();
}

void ShipChassisWritable::setFlybySound(const std::string &flybySound)
{
    ShipChassis::setFlybySound(flybySound);
    notifyChanged();
}

ShipChassisSlot *ShipChassisWritable::getSlot(ShipChassisSlotType::Type shipChassisSlotType)
{
    return ShipChassis::getSlot(shipChassisSlotType);
}

bool ShipChassisWritable::addChassis(bool doSort)
{
    if (!ShipChassis::addChassis(doSort))
        return false;
    getChassisListChangedTransceiver().emitMessage(true);
    return true;
}

bool ShipChassisWritable::removeChassis()
{
    if (!ShipChassis::removeChassis())
        return false;
    getChassisListChangedTransceiver().emitMessage(true);
    return true;
}

bool ShipChassisWritable::canAcceptComponent(const ShipComponentDescriptor &shipComponentDescriptor) const
{
    const SlotVector &slots = getSlots();
    for (SlotVector::const_iterator it = slots.begin(); it != slots.end(); ++it)
        if (it->canAcceptComponent(shipComponentDescriptor))
            return true;
    return false;
}

void ShipChassisWritable::notifyChanged() const
{
    getChassisChangedTransceiver().emitMessage(*this);
}

void ShipChassisWritable::setWingOpenSpeedFactor(float wingOpenSpeedFactor)
{
    ShipChassis::setWingOpenSpeedFactor(wingOpenSpeedFactor);
    notifyChanged();
}

void ShipChassisWritable::setHitSoundGroup(const std::string &hitSoundGroup)
{
    ShipChassis::setHitSoundGroup(hitSoundGroup);
    notifyChanged();
}
