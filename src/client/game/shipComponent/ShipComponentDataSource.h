// ShipComponentDataSource.h -- the ShipObject accessors that ClientShipComponentData and its subclasses read in readDataFromShip.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATASOURCE_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATASOURCE_H

#include "Unicode.h"

class ShipComponentDataSource
{
public:
    virtual ~ShipComponentDataSource() {}

    // ClientShipComponentData::readDataFromShip
    virtual float getComponentArmorHitpointsMaximum(int slot) const = 0;
    virtual float getComponentArmorHitpointsCurrent(int slot) const = 0;
    virtual float getComponentEfficiencyGeneral(int slot) const = 0;
    virtual float getComponentEfficiencyEnergy(int slot) const = 0;
    virtual float getComponentEnergyMaintenanceRequirement(int slot) const = 0;
    virtual float getComponentMass(int slot) const = 0;
    virtual float getComponentHitpointsCurrent(int slot) const = 0;
    virtual float getComponentHitpointsMaximum(int slot) const = 0;
    virtual int getComponentFlags(int slot) const = 0;
    virtual Unicode::String getComponentName(int slot) const = 0;

    // ShipComponentDataShield (family)
    virtual float getShieldHitpointsFrontCurrent() const = 0;
    virtual float getShieldHitpointsFrontMaximum() const = 0;
    virtual float getShieldHitpointsBackCurrent() const = 0;
    virtual float getShieldHitpointsBackMaximum() const = 0;
    virtual float getShieldRechargeRate() const = 0;

    // ShipComponentDataCapacitor
    virtual float getCapacitorEnergyCurrent() const = 0;
    virtual float getCapacitorEnergyMaximum() const = 0;
    virtual float getCapacitorEnergyRechargeRate() const = 0;

    // ShipComponentDataEngine
    virtual float getEngineAccelerationRate() const = 0;
    virtual float getEngineDecelerationRate() const = 0;
    virtual float getEnginePitchAccelerationRate() const = 0;
    virtual float getEngineYawAccelerationRate() const = 0;
    virtual float getEngineRollAccelerationRate() const = 0;
    virtual float getEnginePitchRateMaximum() const = 0;
    virtual float getEngineYawRateMaximum() const = 0;
    virtual float getEngineRollRateMaximum() const = 0;
    virtual float getEngineSpeedMaximum() const = 0;

    // ShipComponentDataReactor
    virtual float getReactorEnergyGenerationRate() const = 0;

    // ShipComponentDataBooster
    virtual float getBoosterEnergyCurrent() const = 0;
    virtual float getBoosterEnergyMaximum() const = 0;
    virtual float getBoosterEnergyRechargeRate() const = 0;
    virtual float getBoosterEnergyConsumptionRate() const = 0;
    virtual float getBoosterAcceleration() const = 0;
    virtual float getBoosterSpeedMaximum() const = 0;

    // ShipComponentDataDroidInterface
    virtual float getDroidInterfaceCommandSpeed() const = 0;

    // ShipComponentDataWeapon
    virtual float getWeaponDamageMaximum(int slot) const = 0;
    virtual float getWeaponDamageMinimum(int slot) const = 0;
    virtual float getWeaponEffectivenessShields(int slot) const = 0;
    virtual float getWeaponEffectivenessArmor(int slot) const = 0;
    virtual float getWeaponEnergyPerShot(int slot) const = 0;
    virtual float getWeaponRefireRate(int slot) const = 0;
    virtual int getWeaponAmmoCurrent(int slot) const = 0;
    virtual int getWeaponAmmoMaximum(int slot) const = 0;
    virtual unsigned int getWeaponAmmoType(int slot) const = 0;
};

#endif
