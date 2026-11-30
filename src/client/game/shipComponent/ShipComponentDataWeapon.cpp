// ShipComponentDataWeapon.cpp -- see ShipComponentDataWeapon.h.
#include "ShipComponentDataWeapon.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDataSource.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentDataWeapon::ShipComponentDataWeapon(const ShipComponentDescriptor &shipComponentDescriptor)
    : ClientShipComponentData(shipComponentDescriptor),
      m_weaponDamageMaximum(10.0f),
      m_weaponDamageMinimum(1.0f),
      m_weaponEffectivenessShields(0.5f),
      m_weaponEffectivenessArmor(0.5f),
      m_weaponEnergyPerShot(10.0f),
      m_weaponRefireRate(0.5f),
      m_weaponAmmoCurrent(0),
      m_weaponAmmoMaximum(0),
      m_weaponAmmoType(0)
{
}

ShipComponentDataWeapon::~ShipComponentDataWeapon()
{
}

bool ShipComponentDataWeapon::readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship)
{
    if (!ClientShipComponentData::readDataFromShip(chassisSlot, ship))
        return false;
    m_weaponDamageMaximum = ship.getWeaponDamageMaximum(chassisSlot);
    m_weaponDamageMinimum = ship.getWeaponDamageMinimum(chassisSlot);
    m_weaponEffectivenessShields = ship.getWeaponEffectivenessShields(chassisSlot);
    m_weaponEffectivenessArmor = ship.getWeaponEffectivenessArmor(chassisSlot);
    m_weaponEnergyPerShot = ship.getWeaponEnergyPerShot(chassisSlot);
    m_weaponRefireRate = ship.getWeaponRefireRate(chassisSlot);
    m_weaponAmmoCurrent = ship.getWeaponAmmoCurrent(chassisSlot);
    m_weaponAmmoMaximum = ship.getWeaponAmmoMaximum(chassisSlot);
    m_weaponAmmoType = ship.getWeaponAmmoType(chassisSlot);
    return true;
}

void ShipComponentDataWeapon::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    ShipComponentData::printDebugString(result, padding);

    char buf[1024];
    const std::string nPad = Unicode::wideToNarrow(padding) + "   ";
    std::snprintf(buf, sizeof(buf),
                  "%sDamage:                %f-%f\n"
                  "%sEffectivenessShields:  %f\n"
                  "%sEffectivenessArmor:    %f\n"
                  "%sEnergyPerShot:         %f\n"
                  "%sRefireRate:            %f\n"
                  "%sAmmo:                  (%lu) %d/%d\n",
                  nPad.c_str(), static_cast<double>(m_weaponDamageMaximum), static_cast<double>(m_weaponDamageMinimum),
                  nPad.c_str(), static_cast<double>(m_weaponEffectivenessShields),
                  nPad.c_str(), static_cast<double>(m_weaponEffectivenessArmor),
                  nPad.c_str(), static_cast<double>(m_weaponEnergyPerShot),
                  nPad.c_str(), static_cast<double>(m_weaponRefireRate),
                  nPad.c_str(), static_cast<unsigned long>(m_weaponAmmoType), m_weaponAmmoCurrent, m_weaponAmmoMaximum);
    result += Unicode::narrowToWide(buf);
}

void ShipComponentDataWeapon::getAttributes(AttributeVector &data) const
{
    ClientShipComponentData::getAttributes(data);

    char buffer[128];
    Unicode::String attrib;

    // "%.1f-%.1f" <minimum>-<maximum>  (the minimum is the first argument)
    std::snprintf(buffer, sizeof(buffer), "%.1f-%.1f", static_cast<double>(m_weaponDamageMinimum), static_cast<double>(m_weaponDamageMaximum));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_damage, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.3f", static_cast<double>(m_weaponEffectivenessShields));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_effectiveness_shields, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.3f", static_cast<double>(m_weaponEffectivenessArmor));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_effectiveness_armor, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_weaponEnergyPerShot));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_energy_per_shot, attrib));

    std::snprintf(buffer, sizeof(buffer), "%.3f", static_cast<double>(m_weaponRefireRate));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_refire_rate, attrib));

    if (m_weaponAmmoMaximum != 0)
    {
        std::snprintf(buffer, sizeof(buffer), "%d", m_weaponAmmoCurrent);                    // _itoa(value, buffer, 10)
        attrib = Unicode::narrowToWide(buffer);
        attrib += cm_slash;
        std::snprintf(buffer, sizeof(buffer), "%d", m_weaponAmmoMaximum);
        attrib += Unicode::narrowToWide(buffer);
        data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::weapon_ammo, attrib));
    }
}
