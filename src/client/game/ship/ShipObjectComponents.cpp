// ShipObjectComponents.cpp -- ShipObject: the component accessors, setters, installation and the targetable slot bookkeeping.
//
#include "ShipObject.h"
#include "ShipObjectEffects.h"

#include "ClientObjectExternals.h"
#include "Fatal.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "ShipComponentData.h"
#include "ShipComponentDataManager.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentFlags.h"
#include "ShipComponentWeaponManager.h"
#include "ShipObjectExternals.h"
#include "SharedObjectTemplate.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    // Messages::LookAtTargetSlotChanged transceiver
    typedef MessageDispatch::Transceiver<int &, ShipObject::Messages::LookAtTargetSlotChanged> LookAtTargetSlotChangedTransceiver;
    LookAtTargetSlotChangedTransceiver &lookAtTargetSlotChangedTransceiver()
    {
        static LookAtTargetSlotChangedTransceiver *const t = new LookAtTargetSlotChangedTransceiver;
        return *t;
    }

    int s_lastLookAtTargetSlotRequest = 0;

    double r(double v) { X87::Rounder rounder; return rounder(v); }

    float clampFloat(float lo, float v, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // the target blip of the component the player is aiming at on another ship
    void enableTargetComponentAppearanceFromObjectId(const CachedNetworkId &objectId, int targetSlot);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// slot state

uint32_t ShipObject::getComponentCrc(int chassisSlot) const
{
    Archive::AutoDeltaMap<int, uint32_t, ShipObject>::const_iterator const it = m_componentCrc.find(chassisSlot);
    if (it != m_componentCrc.end())
        return it->second;
    return 0;
}

bool ShipObject::isSlotInstalled(int chassisSlot) const { return getComponentCrc(chassisSlot) != 0; }

bool ShipObject::isComponentDisabled(int chassisSlot) const { return (getComponentFlags(chassisSlot) & ShipComponentFlags::F_disabled) != 0; }
bool ShipObject::isComponentLowPower(int chassisSlot) const { return (getComponentFlags(chassisSlot) & ShipComponentFlags::F_lowPower) != 0; }
bool ShipObject::isComponentActive(int chassisSlot) const { return (getComponentFlags(chassisSlot) & ShipComponentFlags::F_active) != 0; }
bool ShipObject::isComponentDemolished(int chassisSlot) const { return (getComponentFlags(chassisSlot) & ShipComponentFlags::F_demolished) != 0; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// per slot attributes

#define SHIP_SLOT_FLOAT(name, member, defaultValue) \
    float ShipObject::name(int chassisSlot) const \
    { \
        FloatMap::const_iterator const it = member.find(chassisSlot); \
        if (it != member.end()) \
            return it->second; \
        return defaultValue; \
    }

SHIP_SLOT_FLOAT(getComponentArmorHitpointsMaximum, m_componentArmorHitpointsMaximum, 0.0f)
SHIP_SLOT_FLOAT(getComponentArmorHitpointsCurrent, m_componentArmorHitpointsCurrent, 0.0f)
SHIP_SLOT_FLOAT(getComponentEfficiencyGeneral, m_componentEfficiencyGeneral, 1.0f)
SHIP_SLOT_FLOAT(getComponentEfficiencyEnergy, m_componentEfficiencyEnergy, 1.0f)
SHIP_SLOT_FLOAT(getComponentEnergyMaintenanceRequirement, m_componentEnergyMaintenanceRequirement, 0.0f)
SHIP_SLOT_FLOAT(getComponentMass, m_componentMass, 0.0f)
SHIP_SLOT_FLOAT(getComponentHitpointsCurrent, m_componentHitpointsCurrent, 0.0f)
SHIP_SLOT_FLOAT(getComponentHitpointsMaximum, m_componentHitpointsMaximum, 0.0f)
SHIP_SLOT_FLOAT(getWeaponDamageMaximum, m_weaponDamageMaximum, 0.0f)
SHIP_SLOT_FLOAT(getWeaponDamageMinimum, m_weaponDamageMinimum, 0.0f)
SHIP_SLOT_FLOAT(getWeaponEffectivenessShields, m_weaponEffectivenessShields, 0.0f)
SHIP_SLOT_FLOAT(getWeaponEffectivenessArmor, m_weaponEffectivenessArmor, 0.0f)
SHIP_SLOT_FLOAT(getWeaponEnergyPerShot, m_weaponEnergyPerShot, 0.0f)
SHIP_SLOT_FLOAT(getWeaponRefireRate, m_weaponRefireRate, 0.0f)
SHIP_SLOT_FLOAT(getWeaponEfficiencyRefireRate, m_weaponEfficiencyRefireRate, 1.0f)

#undef SHIP_SLOT_FLOAT

int ShipObject::getComponentFlags(int chassisSlot) const
{
    IntMap::const_iterator const it = m_componentFlags.find(chassisSlot);
    if (it != m_componentFlags.end())
        return it->second;
    return 0;
}

int ShipObject::getWeaponAmmoCurrent(int chassisSlot) const
{
    IntMap::const_iterator const it = m_weaponAmmoCurrent.find(chassisSlot);
    if (it != m_weaponAmmoCurrent.end())
        return it->second;
    return 0;
}

int ShipObject::getWeaponAmmoMaximum(int chassisSlot) const
{
    IntMap::const_iterator const it = m_weaponAmmoMaximum.find(chassisSlot);
    if (it != m_weaponAmmoMaximum.end())
        return it->second;
    return 0;
}

int ShipObject::getWeaponAmmoType(int chassisSlot) const
{
    Archive::AutoDeltaPackedMap<int, uint32_t>::const_iterator const it = m_weaponAmmoType.find(chassisSlot);
    if (it != m_weaponAmmoType.end())
        return static_cast<int>(it->second);
    return -1;
}

// the overridden name, else the localized name of the shared object template of the component descriptor, else empty
Unicode::String ShipObject::getComponentName(int chassisSlot) const
{
    Archive::AutoDeltaPackedMap<int, Unicode::String>::const_iterator const it = m_componentNames.find(chassisSlot);
    if (it != m_componentNames.end() && !it->second.empty())
        return it->second;

    Unicode::String result;
    const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByCrc(getComponentCrc(chassisSlot));
    if (descriptor)
    {
        const ObjectTemplate *const objectTemplate = descriptor->getSharedObjectTemplate();
        if (objectTemplate)
        {
            const SharedObjectTemplate *const sharedTemplate = objectTemplate->asSharedObjectTemplate();
            if (sharedTemplate)
            {
                const TemplateStringId id = sharedTemplate->getObjectName();
                result = StringId(id.table, id.index).localize();
            }
        }
    }
    return result;
}

// the energy per shot divided by the energy efficiency (never below 0.1)
float ShipObject::getWeaponActualEnergyPerShot(int chassisSlot) const
{
    const float efficiency = getComponentEfficiencyEnergy(chassisSlot);
    const float clamped = (0.1f < efficiency) ? efficiency : 0.1f;   // std::max(0.1f, efficiency) as the compiler emitted it (an unordered efficiency gives 0.1)
    return static_cast<float>(r(static_cast<double>(getWeaponEnergyPerShot(chassisSlot)) / static_cast<double>(clamped)));
}

float ShipObject::getWeaponActualRefireRate(int chassisSlot) const
{
    if (!isSlotInstalled(chassisSlot))
        return 0.0f;
    const float efficiency = getWeaponEfficiencyRefireRate(chassisSlot);
    float clamped = efficiency;
    if (efficiency < 0.1f)
        clamped = 0.1f;
    else if (10.0f < efficiency)
        clamped = 10.0f;
    return static_cast<float>(r(static_cast<double>(getWeaponRefireRate(chassisSlot)) / static_cast<double>(clamped)));
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// shields / capacitor / engine / reactor / booster / droid interface: the value of the single component of the type (0 when it is not installed)

#define SHIP_SINGLE_FLOAT(name, slot, member) \
    float ShipObject::name() const \
    { \
        if (isSlotInstalled(ShipChassisSlotType::slot)) \
            return member.get(); \
        return 0.0f; \
    }

SHIP_SINGLE_FLOAT(getShieldHitpointsFrontCurrent, SCST_shield_0, m_shieldHitpointsFrontCurrent)
SHIP_SINGLE_FLOAT(getShieldHitpointsFrontMaximum, SCST_shield_0, m_shieldHitpointsFrontMaximum)
SHIP_SINGLE_FLOAT(getShieldHitpointsBackCurrent, SCST_shield_0, m_shieldHitpointsBackCurrent)
SHIP_SINGLE_FLOAT(getShieldHitpointsBackMaximum, SCST_shield_0, m_shieldHitpointsBackMaximum)
SHIP_SINGLE_FLOAT(getShieldRechargeRate, SCST_shield_0, m_shieldRechargeRate)
SHIP_SINGLE_FLOAT(getCapacitorEnergyCurrent, SCST_capacitor, m_capacitorEnergyCurrent)
SHIP_SINGLE_FLOAT(getCapacitorEnergyMaximum, SCST_capacitor, m_capacitorEnergyMaximum)
SHIP_SINGLE_FLOAT(getCapacitorEnergyRechargeRate, SCST_capacitor, m_capacitorEnergyRechargeRate)
SHIP_SINGLE_FLOAT(getEngineAccelerationRate, SCST_engine, m_engineAccelerationRate)
SHIP_SINGLE_FLOAT(getEngineDecelerationRate, SCST_engine, m_engineDecelerationRate)
SHIP_SINGLE_FLOAT(getEnginePitchAccelerationRate, SCST_engine, m_enginePitchAccelerationRate)
SHIP_SINGLE_FLOAT(getEngineYawAccelerationRate, SCST_engine, m_engineYawAccelerationRate)
SHIP_SINGLE_FLOAT(getEngineRollAccelerationRate, SCST_engine, m_engineRollAccelerationRate)
SHIP_SINGLE_FLOAT(getEnginePitchRateMaximum, SCST_engine, m_enginePitchRateMaximum)
SHIP_SINGLE_FLOAT(getEngineYawRateMaximum, SCST_engine, m_engineYawRateMaximum)
SHIP_SINGLE_FLOAT(getEngineRollRateMaximum, SCST_engine, m_engineRollRateMaximum)
SHIP_SINGLE_FLOAT(getEngineSpeedMaximum, SCST_engine, m_engineSpeedMaximum)
SHIP_SINGLE_FLOAT(getReactorEnergyGenerationRate, SCST_reactor, m_reactorEnergyGenerationRate)
SHIP_SINGLE_FLOAT(getBoosterEnergyCurrent, SCST_booster, m_boosterEnergyCurrent)
SHIP_SINGLE_FLOAT(getBoosterEnergyMaximum, SCST_booster, m_boosterEnergyMaximum)
SHIP_SINGLE_FLOAT(getBoosterEnergyRechargeRate, SCST_booster, m_boosterEnergyRechargeRate)
SHIP_SINGLE_FLOAT(getBoosterEnergyConsumptionRate, SCST_booster, m_boosterEnergyConsumptionRate)
SHIP_SINGLE_FLOAT(getBoosterAcceleration, SCST_booster, m_boosterAcceleration)
SHIP_SINGLE_FLOAT(getBoosterSpeedMaximum, SCST_booster, m_boosterSpeedMaximum)
SHIP_SINGLE_FLOAT(getDroidInterfaceCommandSpeed, SCST_droid_interface, m_droidInterfaceCommandSpeed)

#undef SHIP_SINGLE_FLOAT

// ---------------------------------------------------------------------------------------------------------------------------------------
// health summaries

// [0, 1] mean of the chassis and the installed component hit point ratios
float ShipObject::getOverallHealth() const
{
    float total = 0.0f;
    int count = 0;
    const float chassisMax = getMaximumChassisHitPoints();
    if (0.0f < chassisMax)
    {
        const float chassisCurrent = getCurrentChassisHitPoints();
        count = 1;
        total = static_cast<float>(r(static_cast<double>(chassisCurrent) / static_cast<double>(chassisMax)));
    }
    for (int slot = 0; slot != cms_numChassisSlots; ++slot)
    {
        if (isSlotInstalled(slot))
        {
            const float hpMax = getComponentHitpointsMaximum(slot);
            if (0.0f < hpMax)
            {
                const float hpCurrent = getComponentHitpointsCurrent(slot);
                ++count;
                total = static_cast<float>(r(r(static_cast<double>(hpCurrent) / static_cast<double>(hpMax)) + static_cast<double>(total)));
            }
        }
    }
    if (count < 1)
        return 0.0f;
    const double mean = r(static_cast<double>(total) / static_cast<double>(count));
    if (mean < 0.0)
        return 0.0f;
    if (1.0 < mean)
        return 1.0f;
    return static_cast<float>(mean);
}

// mean of the front and back shield ratios (a missing side counts as 0)
float ShipObject::getShieldHealth() const
{
    float front = 0.0f;
    const float frontMax = getShieldHitpointsFrontMaximum();
    if (frontMax != 0.0f)
        front = static_cast<float>(r(static_cast<double>(getShieldHitpointsFrontCurrent()) / static_cast<double>(frontMax)));
    const float backMax = getShieldHitpointsBackMaximum();
    double back = 0.0;
    if (backMax != 0.0f)
        back = r(static_cast<double>(getShieldHitpointsBackCurrent()) / static_cast<double>(backMax));
    return static_cast<float>(r(r(back + static_cast<double>(front)) * 0.5));
}

// mean of the ratios of the two armor slots that have armor
float ShipObject::getArmorHealth() const
{
    float total = 0.0f;
    int count = 0;
    const float armorMax0 = getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_0);
    if (armorMax0 != 0.0f)
    {
        total = static_cast<float>(r(static_cast<double>(getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_0)) / static_cast<double>(armorMax0)));
        ++count;
    }
    const float armorMax1 = getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_1);
    if (armorMax1 != 0.0f)
    {
        total = static_cast<float>(r(r(static_cast<double>(getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_1)) / static_cast<double>(armorMax1)) + static_cast<double>(total)));
        ++count;
    }
    if (count == 0)
        return 0.0f;
    return static_cast<float>(r(static_cast<double>(total) / static_cast<double>(count)));
}

// the overall health averaged with the shield sides and armor slots that exist, clamped to [0, 1]
float ShipObject::getOverallHealthWithShieldsAndArmor() const
{
    float total = getOverallHealth();
    int count = 1;
    const float frontMax = getShieldHitpointsFrontMaximum();
    if (frontMax != 0.0f)
    {
        total = static_cast<float>(r(r(static_cast<double>(getShieldHitpointsFrontCurrent()) / static_cast<double>(frontMax)) + static_cast<double>(total)));
        ++count;
    }
    const float backMax = getShieldHitpointsBackMaximum();
    if (backMax != 0.0f)
    {
        total = static_cast<float>(r(r(static_cast<double>(getShieldHitpointsBackCurrent()) / static_cast<double>(backMax)) + static_cast<double>(total)));
        ++count;
    }
    const float armorMax0 = getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_0);
    if (armorMax0 != 0.0f)
    {
        total = static_cast<float>(r(r(static_cast<double>(getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_0)) / static_cast<double>(armorMax0)) + static_cast<double>(total)));
        ++count;
    }
    // the last term stays in the x87 register: the sum is not rounded to a float before the division
    double sum = static_cast<double>(total);
    const float armorMax1 = getComponentArmorHitpointsMaximum(ShipChassisSlotType::SCST_armor_1);
    if (armorMax1 != 0.0f)
    {
        sum = r(r(static_cast<double>(getComponentArmorHitpointsCurrent(ShipChassisSlotType::SCST_armor_1)) / static_cast<double>(armorMax1)) + static_cast<double>(total));
        ++count;
    }
    const double mean = r(sum / static_cast<double>(count));
    if (mean < 0.0)
        return 0.0f;
    if (1.0 < mean)
        return 1.0f;
    return static_cast<float>(mean);
}

float ShipObject::getShipTotalComponentEnergyRequirement() const
{
    float total = 0.0f;
    for (int slot = 0; slot != cms_numChassisSlots; ++slot)
        if (isSlotInstalled(slot))
            total = static_cast<float>(r(static_cast<double>(getComponentEnergyMaintenanceRequirement(slot)) + static_cast<double>(total)));
    return total;
}

// the efficiency of the component plus the nebula effect of its kind (slot 0 reactor, 1 engine, 2 shield), clamped to [0.1, 10]
float ShipObject::computeActualComponentEfficiencyGeneral(int chassisSlot) const
{
    const float efficiency = getComponentEfficiencyGeneral(chassisSlot);
    float nebulaEffect = 0.0f;
    if (chassisSlot == 0)
        nebulaEffect = m_nebulaEffectReactor;
    else if (chassisSlot == 1)
        nebulaEffect = m_nebulaEffectEngine;
    else if (chassisSlot == 2)
        nebulaEffect = m_nebulaEffectShields;
    const double sum = r(static_cast<double>(nebulaEffect) + static_cast<double>(efficiency));
    if (sum < static_cast<double>(0.1f))   // the float constant = 0.1f
        return 0.1f;
    if (10.0 < sum)
        return 10.0f;
    return static_cast<float>(sum);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// weapon projectile data by weapon index

int ShipObject::getProjectileIndexForWeapon(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const uint32_t crc = getComponentCrc(weaponIndex + ShipChassisSlotType::SCST_weapon_first);
        if (crc != 0)
            return ShipComponentWeaponManager::getProjectileIndex(crc);
    }
    return -1;
}

// missiles use the missile table of their ammo type, everything else the weapon table of the component
float ShipObject::getWeaponRange(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
        const uint32_t crc = getComponentCrc(slot);
        if (crc != 0)
        {
            if (isMissile(weaponIndex))
            {
                ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                if (!h.missileGetRange)
                {
                    ShipObjectExternals::unimplemented("MissileManager::getRange");
                    return 0.0f;
                }
                return h.missileGetRange(getWeaponAmmoType(slot));
            }
            return ShipComponentWeaponManager::getRange(crc);
        }
    }
    return 0.0f;
}

float ShipObject::getWeaponProjectileSpeed(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
        const uint32_t crc = getComponentCrc(slot);
        if (crc != 0)
        {
            if (isMissile(weaponIndex))
            {
                ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                if (!h.missileGetSpeed)
                {
                    ShipObjectExternals::unimplemented("MissileManager::getSpeed");
                    return 0.0f;
                }
                return h.missileGetSpeed(getWeaponAmmoType(slot));
            }
            return ShipComponentWeaponManager::getProjectileSpeed(crc);
        }
    }
    return 0.0f;
}

// the seconds a projectile of the weapon lives: range / speed (0 for a weapon that does not move), the missile table time for missiles
float ShipObject::computeWeaponProjectileTimeToLive(int weaponIndex) const
{
    if (-1 < weaponIndex && weaponIndex < cms_numWeaponIndices)
    {
        const int slot = weaponIndex + ShipChassisSlotType::SCST_weapon_first;
        const uint32_t crc = getComponentCrc(slot);
        if (crc != 0)
        {
            if (isMissile(weaponIndex))
            {
                ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
                if (!h.missileGetTimeToLive)
                {
                    ShipObjectExternals::unimplemented("MissileManager::getTimeToLive");
                    return 0.0f;
                }
                return h.missileGetTimeToLive(getWeaponAmmoType(slot));
            }
            const float range = ShipComponentWeaponManager::getRange(crc);
            const float speed = ShipComponentWeaponManager::getProjectileSpeed(crc);
            // a speed above zero (or unordered) divides, zero / negative returns 0
            if (speed > 0.0f || speed != speed)
                return static_cast<float>(r(static_cast<double>(range) / static_cast<double>(speed)));
            return 0.0f;
        }
    }
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// client side setters

// a zero crc removes the component (erase), anything else sets / inserts it (the map callbacks update the attachments)
void ShipObject::clientSetComponentCrc(int chassisSlot, uint32_t componentCrc)
{
    if (componentCrc == 0)
        m_componentCrc.erase(chassisSlot);
    else
        m_componentCrc.set(chassisSlot, componentCrc);
}

bool ShipObject::clientSetComponentFlags(int chassisSlot, int flags)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    m_componentFlags.set(chassisSlot, flags);
    return true;
}

bool ShipObject::clientSetComponentDisabled(int chassisSlot, bool disabled)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    const int flags = getComponentFlags(chassisSlot);
    return clientSetComponentFlags(chassisSlot, disabled ? (flags | ShipComponentFlags::F_disabled) : (flags & ~ShipComponentFlags::F_disabled));
}

bool ShipObject::clientSetComponentLowPower(int chassisSlot, bool lowPower)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    const int flags = getComponentFlags(chassisSlot);
    return clientSetComponentFlags(chassisSlot, lowPower ? (flags | ShipComponentFlags::F_lowPower) : (flags & ~ShipComponentFlags::F_lowPower));
}

bool ShipObject::clientSetComponentActive(int chassisSlot, bool active)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    const int flags = getComponentFlags(chassisSlot);
    return clientSetComponentFlags(chassisSlot, active ? (flags | ShipComponentFlags::F_active) : (flags & ~ShipComponentFlags::F_active));
}

// current first, then maximum (the order of the two AutoDelta commands)
bool ShipObject::clientSetComponentHitPoints(int chassisSlot, float cur, float max)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    m_componentHitpointsCurrent.set(chassisSlot, cur);
    m_componentHitpointsMaximum.set(chassisSlot, max);
    return true;
}

bool ShipObject::clientSetComponentArmorHitPoints(int chassisSlot, float cur, float max)
{
    if (!isSlotInstalled(chassisSlot))
        return false;
    m_componentArmorHitpointsCurrent.set(chassisSlot, cur);
    m_componentArmorHitpointsMaximum.set(chassisSlot, max);
    return true;
}

void ShipObject::clientSetChassisComponentMassMaximum(float massMaximum) { m_chassisComponentMassMaximum.set(massMaximum); }
void ShipObject::clientSetChassisComponentMassCurrent(float massCurrent) { m_chassisComponentMassCurrent.set(massCurrent); }
void ShipObject::clientPurgeComponent(int chassisSlot) { clientSetComponentCrc(chassisSlot, 0); }

// installs the component data into an empty compatible slot of the chassis of the ship
bool ShipObject::clientInstallComponentFromData(int chassisSlot, ShipComponentData &shipComponentData)
{
    const ShipChassis *const shipChassis = ShipChassis::findShipChassisByCrc(getChassisType());
    if (!shipChassis)
    {
        Warning("Ship [%s] chassis [%d] is invalid for installing component [%s]", getNetworkId().getValueString().c_str(), static_cast<int>(getChassisType()),
                shipComponentData.getDescriptor().getName().getString());
        return false;
    }

    if (isSlotInstalled(chassisSlot))
    {
        Warning("Ship [%s] chassis [%s] slot [%s] is already filled, cannot install [%s]", getNetworkId().getValueString().c_str(), shipChassis->getName().getString(),
                ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(chassisSlot)).c_str(), shipComponentData.getDescriptor().getName().getString());
        return false;
    }

    const ShipChassisSlot *const slot = shipChassis->getSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot));
    if (!slot)
    {
        Warning("Ship [%s] chassis [%s] does not support slot [%s] for installing component [%s]", getNetworkId().getValueString().c_str(), shipChassis->getName().getString(),
                ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(chassisSlot)).c_str(), shipComponentData.getDescriptor().getName().getString());
        return false;
    }

    if (!slot->canAcceptComponent(shipComponentData.getDescriptor()))
    {
        Warning("Component [%s], compat [%s] cannot be installed in ship [%s] chassis [%s], slot [%s], compats [%s].", shipComponentData.getDescriptor().getName().getString(),
                shipComponentData.getDescriptor().getCompatibility().getString(), getNetworkId().getValueString().c_str(), shipChassis->getName().getString(),
                ShipChassisSlotType::getNameFromType(static_cast<ShipChassisSlotType::Type>(chassisSlot)).c_str(), slot->getCompatibilityString().c_str());
        return false;
    }

    clientSetComponentCrc(chassisSlot, shipComponentData.getDescriptor().getCrc());
    shipComponentData.writeDataToShip(chassisSlot, *this);
    return true;
}

// installs a component by crc with the default data of its type (the component data object is created and destroyed here)
bool ShipObject::clientPseudoInstallComponent(int chassisSlot, uint32_t componentCrc)
{
    const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByCrc(componentCrc);
    if (!descriptor)
    {
        Warning("Invalid component name");
        return false;
    }
    ShipComponentData *const data = ShipComponentDataManager::create(*descriptor);
    if (!data)
    {
        Warning("ShipObject::pseudoInstallComponent invalid descriptor");
        return false;
    }
    const bool result = clientInstallComponentFromData(chassisSlot, *data);
    delete data;
    return result;
}

// the component data object of the installed component filled from the ship
ShipComponentData *ShipObject::clientCreateShipComponentData(int chassisSlot) const
{
    const uint32_t crc = getComponentCrc(chassisSlot);
    if (!crc)
        return 0;
    const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorByCrc(crc);
    if (!descriptor)
    {
        Warning("ShipObject::createShipComponentData failed for slot [%d] because component crc [%d] could not map to a component descriptor", chassisSlot, static_cast<int>(crc));
        return 0;
    }
    ShipComponentData *const data = ShipComponentDataManager::create(*descriptor);
    if (!data)
    {
        Warning("ShipObject::createShipComponentData failed for slot [%d] ship Component data could not be constructed", chassisSlot);
        return 0;
    }
    ShipObjectDataSource const source(*this);
    if (!data->readDataFromShip(chassisSlot, source))
        Warning("ShipObject::createShipComponentData failed for read data from the ship");
    return data;
}

ShipComponentData *ShipObject::createShipComponentData(int chassisSlot) const { return clientCreateShipComponentData(chassisSlot); }

// ---------------------------------------------------------------------------------------------------------------------------------------
// targetable slots / look at target slot

// the pilot's own requests are remembered and forwarded to the controller; the slot is then set locally
void ShipObject::setPilotLookAtTargetSlot(ShipChassisSlotType::Type slot)
{
    if (getPlayerPilotedShip() == this)
    {
        s_lastLookAtTargetSlotRequest = static_cast<int>(slot);
        if (getController())
        {
            ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
            if (h.controllerSetLookAtTargetSlot)
                h.controllerSetLookAtTargetSlot(*getController(), static_cast<int>(slot));
            else
                ShipObjectExternals::unimplemented("ShipController::setLookAtTargetSlot");
        }
    }
    m_pilotLookAtTargetSlot.set(static_cast<int>(slot));
}

bool ShipObject::getSlotTargetable(ShipChassisSlotType::Type slot) const { return m_targetableSlotBitfield.get().testBit(static_cast<int>(slot)); }

void ShipObject::setSlotTargetable(ShipChassisSlotType::Type slot)
{
    ShipBitArray copy(m_targetableSlotBitfield.get());
    copy.setBit(static_cast<int>(slot));
    if (copy != m_targetableSlotBitfield.get())
        m_targetableSlotBitfield.set(copy);
}

void ShipObject::clearSlotTargetable(ShipChassisSlotType::Type slot)
{
    ShipBitArray copy(m_targetableSlotBitfield.get());
    copy.clearBit(static_cast<int>(slot));
    if (copy != m_targetableSlotBitfield.get())
        m_targetableSlotBitfield.set(copy);
}

// targetable, installed and not disabled
bool ShipObject::isValidTargetableSlot(ShipChassisSlotType::Type slot) const
{
    if (!getSlotTargetable(slot))
        return false;
    if (!isSlotInstalled(slot))
        return false;
    return !isComponentDisabled(slot);
}

ShipChassisSlotType::Type ShipObject::getNextValidTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const
{
    if (currentlyTargetedSlotType != ShipChassisSlotType::SCST_weapon_last)
    {
        int slot = (currentlyTargetedSlotType == ShipChassisSlotType::SCST_num_types) ? 0 : static_cast<int>(currentlyTargetedSlotType) + 1;
        for (; slot < cms_numChassisSlots; ++slot)
            if (isValidTargetableSlot(static_cast<ShipChassisSlotType::Type>(slot)))
                return static_cast<ShipChassisSlotType::Type>(slot);
    }
    return ShipChassisSlotType::SCST_num_types;
}

ShipChassisSlotType::Type ShipObject::getPreviousValidTargetableSlot(ShipChassisSlotType::Type currentlyTargetedSlotType) const
{
    if (currentlyTargetedSlotType != ShipChassisSlotType::SCST_first)
    {
        int slot = (currentlyTargetedSlotType == ShipChassisSlotType::SCST_num_types) ? cms_numChassisSlots - 1 : static_cast<int>(currentlyTargetedSlotType) - 1;
        for (; -1 < slot; --slot)
            if (isValidTargetableSlot(static_cast<ShipChassisSlotType::Type>(slot)))
                return static_cast<ShipChassisSlotType::Type>(slot);
    }
    return ShipChassisSlotType::SCST_num_types;
}

// after the look at target (or its targetable slots) changed, keeps the targeted component slot valid
void ShipObject::updateTargetedSlot()
{
    Object *const targeted = getPilotLookAtTarget().getObject();
    ClientObject *const targetedClient = targeted ? targeted->asClientObject() : 0;
    ShipObject *const targetShip = targetedClient ? targetedClient->asShipObject() : 0;
    if (targetShip)
    {
        const ShipChassisSlotType::Type current = getPilotLookAtTargetSlot();
        if (current != ShipChassisSlotType::SCST_num_types && !targetShip->isValidTargetableSlot(current))
            setPilotLookAtTargetSlot(targetShip->getNextValidTargetableSlot(current));
        return;
    }
    setPilotLookAtTargetSlot(ShipChassisSlotType::SCST_num_types);
}

// LookAtTargetSlotChanged callback
void ShipObject::Callbacks::LookAtTargetSlotChanged::modified(ShipObject &target, const int & /*oldValue*/, const int &value, bool /*isLocal*/) const
{
    int v = value;
    if (s_lastLookAtTargetSlotRequest == v)
        lookAtTargetSlotChangedTransceiver().emitMessage(v);
    else
        target.setPilotLookAtTargetSlot(static_cast<ShipChassisSlotType::Type>(s_lastLookAtTargetSlotRequest));

    if (&target == getPlayerPilotedShip())
        enableTargetComponentAppearanceFromObjectId(target.getPilotLookAtTarget(), value);
}

// TargetableSlotBitfieldChanged callback
void ShipObject::Callbacks::TargetableSlotBitfieldChanged::modified(ShipObject &target, const ShipBitArray & /*oldValue*/, const ShipBitArray & /*value*/, bool /*isLocal*/) const
{
    // if the player is targeting the ship whose targetable slots changed, update the player's targeted slot
    ShipObject *const playerShip = getPlayerPilotedShip();
    if (playerShip)
    {
        Object *const targeted = playerShip->getPilotLookAtTarget().getObject();
        ClientObject *const targetedClient = targeted ? targeted->asClientObject() : 0;
        ShipObject *const targetedShip = targetedClient ? targetedClient->asShipObject() : 0;
        if (targetedShip == &target)
            playerShip->updateTargetedSlot();
    }
}

namespace
{
    // ShipObjectEffects::setTargetAppearanceSlot / setTargetAppearanceActive(true) / setTargetAcquiredActive(false) / setTargetAcquiringActive(false, 0)
    void enableTargetComponentAppearanceFromObjectId(const CachedNetworkId &objectId, int targetSlot)
    {
        Object *const object = objectId.getObject();
        ClientObject *const client = object ? object->asClientObject() : 0;
        ShipObject *const ship = client ? client->asShipObject() : 0;
        if (ship)
        {
            ship->getShipObjectEffects().setTargetAppearanceSlot(targetSlot);
            ship->getShipObjectEffects().setTargetAppearanceActive(true);
            ship->getShipObjectEffects().setTargetAcquiredActive(false);
            ship->getShipObjectEffects().setTargetAcquiringActive(false, 0.0f);
        }
    }
}
