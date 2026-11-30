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
    m_armorHitpointsMaximum = ship.getComponentArmorHitpointsMaximum(chassisSlot);
    m_armorHitpointsCurrent = ship.getComponentArmorHitpointsCurrent(chassisSlot);
    m_efficiencyGeneral = ship.getComponentEfficiencyGeneral(chassisSlot);
    m_efficiencyEnergy = ship.getComponentEfficiencyEnergy(chassisSlot);
    m_energyMaintenanceRequirement = ship.getComponentEnergyMaintenanceRequirement(chassisSlot);
    m_mass = ship.getComponentMass(chassisSlot);
    m_hitpointsCurrent = ship.getComponentHitpointsCurrent(chassisSlot);
    m_hitpointsMaximum = ship.getComponentHitpointsMaximum(chassisSlot);
    m_flags = ship.getComponentFlags(chassisSlot);
    m_name = ship.getComponentName(chassisSlot);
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
