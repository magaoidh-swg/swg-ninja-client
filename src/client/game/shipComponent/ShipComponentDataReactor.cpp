// ShipComponentDataReactor.cpp -- see ShipComponentDataReactor.h.
#include "ShipComponentDataReactor.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataReactor::ShipComponentDataReactor(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_energyGenerationRate(0.0f)
{
}

ShipComponentDataReactor::~ShipComponentDataReactor()
{
}

bool ShipComponentDataReactor::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_energyGenerationRate = ship.getReactorEnergyGenerationRate();
    return true;
}

void ShipComponentDataReactor::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sEnergyGenerationRate: %f (%f)\n",
                  nPad.c_str(), static_cast<double>(m_energyGenerationRate), static_cast<double>(m_energyGenerationRate) * static_cast<double>(m_efficiencyGeneral));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataReactor::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_energyGenerationRate));
    attrib = Unicode::narrowToWide(buffer);
    // the original pushes this entry WITHOUT the "ship_component." category prefix (it passes the bare name string)
    data.push_back(AttributePair(ShipComponentAttributes::reactor_generation_rate, attrib));
}
