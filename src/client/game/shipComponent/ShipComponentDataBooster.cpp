// ShipComponentDataBooster.cpp -- see ShipComponentDataBooster.h.
#include "ShipComponentDataBooster.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataBooster::ShipComponentDataBooster(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_boosterEnergyCurrent(100.0f),
      m_boosterEnergyMaximum(100.0f),
      m_boosterEnergyRechargeRate(20.0f),
      m_boosterEnergyConsumptionRate(20.0f),
      m_boosterAcceleration(5.0f),
      m_boosterSpeedMaximum(10.0f)
{
}

ShipComponentDataBooster::~ShipComponentDataBooster()
{
}

bool ShipComponentDataBooster::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_boosterEnergyCurrent = ship.getBoosterEnergyCurrent();
    m_boosterEnergyMaximum = ship.getBoosterEnergyMaximum();
    m_boosterEnergyRechargeRate = ship.getBoosterEnergyRechargeRate();
    m_boosterEnergyConsumptionRate = ship.getBoosterEnergyConsumptionRate();
    m_boosterAcceleration = ship.getBoosterAcceleration();
    m_boosterSpeedMaximum = ship.getBoosterSpeedMaximum();
    return true;
}

void ShipComponentDataBooster::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sboosterEnergyCurrent: %f\n"
                  "%sboosterEnergyMaximum: %f\n"
                  "%sboosterEnergyRechargeRate: %f\n"
                  "%sboosterEnergyConsumptionRate: %f\n"
                  "%sboosterAcceleration: %f\n"
                  "%sboosterSpeedMaximum: %f\n",
                  nPad.c_str(), static_cast<double>(m_boosterEnergyCurrent),
                  nPad.c_str(), static_cast<double>(m_boosterEnergyMaximum),
                  nPad.c_str(), static_cast<double>(m_boosterEnergyRechargeRate),
                  nPad.c_str(), static_cast<double>(m_boosterEnergyConsumptionRate),
                  nPad.c_str(), static_cast<double>(m_boosterAcceleration),
                  nPad.c_str(), static_cast<double>(m_boosterSpeedMaximum));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataBooster::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterEnergyCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterEnergyMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::booster_energy, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterEnergyRechargeRate));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::booster_energy_recharge_rate, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterEnergyConsumptionRate));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::booster_energy_consumption_rate, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterAcceleration));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::booster_acceleration, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_boosterSpeedMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::booster_speed_maximum, attrib));
}
