// ShipComponentDataBridge.cpp -- see ShipComponentDataBridge.h.
#include "ShipComponentDataBridge.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataBridge::ShipComponentDataBridge(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor)
{
}

ShipComponentDataBridge::~ShipComponentDataBridge()
{
}

bool ShipComponentDataBridge::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    return ClientShipComponentData::readDataFromShip(chassisSlot, ship);
}

void ShipComponentDataBridge::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ClientShipComponentData::printDebugString(result, padding);                              // its "Armor has no special properties." text is part of the output
    // The original then appends narrowToWide(buf) of a 1024 byte stack buffer it never wrote (uninitialised); nothing is appended here.
}

void ShipComponentDataBridge::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);
}
