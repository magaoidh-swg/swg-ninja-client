// ShipComponentDataHangar.cpp -- see ShipComponentDataHangar.h.
#include "ShipComponentDataHangar.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataHangar::ShipComponentDataHangar(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor)
{
}

ShipComponentDataHangar::~ShipComponentDataHangar()
{
}

bool ShipComponentDataHangar::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    return ClientShipComponentData::readDataFromShip(chassisSlot, ship);
}

void ShipComponentDataHangar::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);
    // The original then appends narrowToWide(buf) of a 1024 byte stack buffer it never wrote (uninitialised); nothing is appended here.
}

void ShipComponentDataHangar::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);
}
