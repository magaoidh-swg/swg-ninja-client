// ShipComponentDataTargetingStation.cpp -- see ShipComponentDataTargetingStation.h.
#include "ShipComponentDataTargetingStation.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataTargetingStation::ShipComponentDataTargetingStation(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor)
{
}

ShipComponentDataTargetingStation::~ShipComponentDataTargetingStation()
{
}

bool ShipComponentDataTargetingStation::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    return ClientShipComponentData::readDataFromShip(chassisSlot, ship);
}

void ShipComponentDataTargetingStation::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);
    // The original then appends narrowToWide(buf) of a 1024 byte stack buffer it never wrote (uninitialised); nothing is appended here.
}

void ShipComponentDataTargetingStation::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);
}
