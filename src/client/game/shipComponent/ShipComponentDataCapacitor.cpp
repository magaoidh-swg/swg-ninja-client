// ShipComponentDataCapacitor.cpp -- see ShipComponentDataCapacitor.h.
#include "ShipComponentDataCapacitor.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataCapacitor::ShipComponentDataCapacitor(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_capacitorEnergyCurrent(0.0f),
      m_capacitorEnergyMaximum(0.0f),
      m_capacitorEnergyRechargeRate(0.0f)
{
}

ShipComponentDataCapacitor::~ShipComponentDataCapacitor()
{
}

bool ShipComponentDataCapacitor::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_capacitorEnergyCurrent = ship.getCapacitorEnergyCurrent();
    m_capacitorEnergyMaximum = ship.getCapacitorEnergyMaximum();
    m_capacitorEnergyRechargeRate = ship.getCapacitorEnergyRechargeRate();
    return true;
}

void ShipComponentDataCapacitor::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sCapacitorEnergyCurrent:  %f\n"
                  "%sCapacitorEnergyMaximum:  %f\n"
                  "%sCapacitorEnergyRechargeRate:  %f\n",
                  nPad.c_str(), static_cast<double>(m_capacitorEnergyCurrent),
                  nPad.c_str(), static_cast<double>(m_capacitorEnergyMaximum),
                  nPad.c_str(), static_cast<double>(m_capacitorEnergyRechargeRate));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataCapacitor::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_capacitorEnergyCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_capacitorEnergyMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::capacitor_energy, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_capacitorEnergyRechargeRate));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::capacitor_energy_recharge_rate, attrib));
}
