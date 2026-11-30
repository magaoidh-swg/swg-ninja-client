// ShipComponentDataShield.cpp -- see ShipComponentDataShield.h.
#include "ShipComponentDataShield.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataShield::ShipComponentDataShield(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_shieldHitpointsFrontCurrent(0.0f),
      m_shieldHitpointsFrontMaximum(0.0f),
      m_shieldHitpointsBackCurrent(0.0f),
      m_shieldHitpointsBackMaximum(0.0f),
      m_shieldRechargeRate(0.0f)
{
}

ShipComponentDataShield::~ShipComponentDataShield()
{
}

bool ShipComponentDataShield::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_shieldHitpointsFrontCurrent = ship.getShieldHitpointsFrontCurrent();
    m_shieldHitpointsFrontMaximum = ship.getShieldHitpointsFrontMaximum();
    m_shieldHitpointsBackCurrent = ship.getShieldHitpointsBackCurrent();
    m_shieldHitpointsBackMaximum = ship.getShieldHitpointsBackMaximum();
    m_shieldRechargeRate = ship.getShieldRechargeRate();
    return true;
}

void ShipComponentDataShield::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sShieldHitpointsFront:  %f / %f\n"
                  "%sShieldHitpointsBack:   %f / %f\n"
                  "%sShieldRechargeRate:    %f (%f)\n",
                  nPad.c_str(), static_cast<double>(m_shieldHitpointsFrontCurrent), static_cast<double>(m_shieldHitpointsFrontMaximum),
                  nPad.c_str(), static_cast<double>(m_shieldHitpointsBackCurrent), static_cast<double>(m_shieldHitpointsBackMaximum),
                  nPad.c_str(), static_cast<double>(m_shieldRechargeRate), static_cast<double>(m_shieldRechargeRate) * static_cast<double>(m_efficiencyGeneral));
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataShield::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_shieldHitpointsFrontCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_shieldHitpointsFrontMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::shield_hitpoints_front, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_shieldHitpointsBackCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_shieldHitpointsBackMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::shield_hitpoints_back, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.2f", static_cast<double>(m_shieldRechargeRate));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::shield_recharge_rate, attrib));
}
