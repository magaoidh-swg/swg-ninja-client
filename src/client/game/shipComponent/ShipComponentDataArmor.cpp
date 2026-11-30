// ShipComponentDataArmor.cpp -- see ShipComponentDataArmor.h.
#include "ShipComponentDataArmor.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataArmor::ShipComponentDataArmor(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor)
{
}

ShipComponentDataArmor::~ShipComponentDataArmor()
{
}

bool ShipComponentDataArmor::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    return ClientShipComponentData::readDataFromShip(chassisSlot, ship);
}

void ShipComponentDataArmor::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);
    result += padding + Unicode::narrowToWide("Armor has no special properties.\n");
}

void ShipComponentDataArmor::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);
}
