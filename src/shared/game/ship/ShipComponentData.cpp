// ShipComponentData.cpp -- see ShipComponentData.h.
#include "ShipComponentData.h"

#include "ShipComponentAttributes.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentFlags.h"
#include "ShipComponentType.h"
#include "UnicodeUtils.h"

#include <cstdio>

ShipComponentData::~ShipComponentData()
{
    m_descriptor = 0;
}

ShipComponentData::ShipComponentData(const ShipComponentDescriptor &shipComponentDescriptor)
    : m_descriptor(&shipComponentDescriptor),
      cm_slash(Unicode::narrowToWide("/")),
      cm_shipComponentCategory(ShipComponentAttributes::category),
      m_armorHitpointsCurrent(50.0f),
      m_armorHitpointsMaximum(50.0f),
      m_efficiencyGeneral(1.0f),
      m_efficiencyEnergy(1.0f),
      m_energyMaintenanceRequirement(0.0f),
      m_mass(0.0f),
      m_hitpointsCurrent(100.0f),
      m_hitpointsMaximum(100.0f),
      m_flags(ShipComponentFlags::F_lowPower),
      m_name(),
      m_creator()
{
}

void ShipComponentData::printDebugString(Unicode::String &result, const Unicode::String &padding) const
{
    if (!m_descriptor)
        return;

    char buf[2048];
    const std::string nPad = Unicode::wideToNarrow(padding);

    // The original keeps 1/efficiency in a float slot: (float)(1.0 / efficiency) evaluated at 53 bit precision (control word 0x27f), and
    // multiplies it into the energy requirement as a double (no rounding back to float).
    float oo_efficiencyEnergy = m_efficiencyEnergy;
    if (0.0f < oo_efficiencyEnergy)
        oo_efficiencyEnergy = static_cast<float>(1.0 / static_cast<double>(oo_efficiencyEnergy));

    const std::string nName = Unicode::wideToNarrow(m_name);
    std::snprintf(buf, sizeof(buf),
                  "%s\\#pcontrast2 Descriptor:\\#.\n"
                  "%s    Name: %s (%s), (%s) compat:[%s]\n"
                  "%sArmor: %f/%f, Hitpoints: %f/%f\n"
                  "%sEfficiency: gen: %f, energy: %f\n"
                  "%sEnergy Req: %f (%f)\n"
                  "%sMass: %f\n"
                  "%sFlags: %d\n"
                  "%s----------\n",
                  nPad.c_str(),
                  nPad.c_str(), m_descriptor->getName().getString(), nName.c_str(),
                  ShipComponentType::getNameFromType(m_descriptor->getComponentType()).c_str(),
                  m_descriptor->getCompatibility().getString(),
                  nPad.c_str(), static_cast<double>(m_armorHitpointsCurrent), static_cast<double>(m_armorHitpointsMaximum),
                  static_cast<double>(m_hitpointsCurrent), static_cast<double>(m_hitpointsMaximum),
                  nPad.c_str(), static_cast<double>(m_efficiencyGeneral), static_cast<double>(m_efficiencyEnergy),
                  nPad.c_str(), static_cast<double>(m_energyMaintenanceRequirement),
                  static_cast<double>(oo_efficiencyEnergy) * static_cast<double>(m_energyMaintenanceRequirement),
                  nPad.c_str(), static_cast<double>(m_mass),
                  nPad.c_str(), m_flags,
                  nPad.c_str());

    result += Unicode::narrowToWide(buf);
}

void ShipComponentData::getAttributes(AttributeVector &data) const
{
    char buffer[128];
    Unicode::String attrib;

    // armor "<current>/<maximum>"
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_armorHitpointsCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_armorHitpointsMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::armor, attrib));

    // hitpoints "<current>/<maximum>"
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_hitpointsCurrent));
    attrib = Unicode::narrowToWide(buffer);
    attrib += cm_slash;
    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_hitpointsMaximum));
    attrib += Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::hitpoints, attrib));

    if (m_efficiencyGeneral < 1.0f)
    {
        std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_efficiencyGeneral));
        attrib = Unicode::narrowToWide(buffer);
        data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::efficiency_general, attrib));
    }

    if (m_efficiencyEnergy < 1.0f)
    {
        std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_efficiencyEnergy));
        attrib = Unicode::narrowToWide(buffer);
        data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::efficiency_energy, attrib));
    }

    if (0.0f < m_energyMaintenanceRequirement)
    {
        std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_energyMaintenanceRequirement));
        attrib = Unicode::narrowToWide(buffer);
        data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::energy_required, attrib));
    }

    std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(m_mass));
    attrib = Unicode::narrowToWide(buffer);
    data.push_back(AttributePair(cm_shipComponentCategory + ShipComponentAttributes::mass, attrib));
}
