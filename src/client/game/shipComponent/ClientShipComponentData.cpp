// ClientShipComponentData.cpp -- see ClientShipComponentData.h.
#include "ClientShipComponentData.h"

#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

ClientShipComponentData::ClientShipComponentData(const ShipComponentDescriptor &shipComponentDescriptor)
    : ShipComponentData(shipComponentDescriptor)
{
}

ClientShipComponentData::~ClientShipComponentData()
{
}

bool ClientShipComponentData::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    m_armorHitpointsMaximum = ship.getComponentArmorHitpointsMaximum(chassisSlot);          // +0x28
    m_armorHitpointsCurrent = ship.getComponentArmorHitpointsCurrent(chassisSlot);          // +0x24
    m_efficiencyGeneral = ship.getComponentEfficiencyGeneral(chassisSlot);                  // +0x2c
    m_efficiencyEnergy = ship.getComponentEfficiencyEnergy(chassisSlot);                    // +0x30
    m_energyMaintenanceRequirement = ship.getComponentEnergyMaintenanceRequirement(chassisSlot);   // +0x34
    m_mass = ship.getComponentMass(chassisSlot);                                            // +0x38
    m_hitpointsCurrent = ship.getComponentHitpointsCurrent(chassisSlot);                    // +0x3c
    m_hitpointsMaximum = ship.getComponentHitpointsMaximum(chassisSlot);                    // +0x40
    m_flags = ship.getComponentFlags(chassisSlot);                                          // +0x44
    m_name = ship.getComponentName(chassisSlot);                                            // +0x48
    return true;
}

void ClientShipComponentData::writeDataToShip(int, ShipObject &) const
{
}

bool ClientShipComponentData::readDataFromComponent(const TangibleObject &)
{
    return true;
}

void ClientShipComponentData::writeDataToComponent(TangibleObject &) const
{
}

void ClientShipComponentData::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);
    result += padding + Unicode::narrowToWide("Armor has no special properties.\n");
}

void ClientShipComponentData::getAttributes(AttributeVector &data) const
{
    ShipComponentData::getAttributes(data);
}
