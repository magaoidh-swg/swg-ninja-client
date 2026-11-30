// ShipComponentDataDroidInterface.cpp -- see ShipComponentDataDroidInterface.h.
#include "ShipComponentDataDroidInterface.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataDroidInterface::ShipComponentDataDroidInterface(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_droidInterfaceCommandSpeed(0.0f)
{
}

ShipComponentDataDroidInterface::~ShipComponentDataDroidInterface()
{
}

bool ShipComponentDataDroidInterface::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_droidInterfaceCommandSpeed = ship.getDroidInterfaceCommandSpeed();
    return true;
}

void ShipComponentDataDroidInterface::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sDroidInterfaceCommandSpeed: %f\n",
                  nPad.c_str(), static_cast<double>(m_droidInterfaceCommandSpeed));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataDroidInterface::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_droidInterfaceCommandSpeed));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::droidinterface_speed, attrib));
}
