// SpaceManagersInstall.cpp -- see SpaceManagersInstall.h.
#include "SpaceManagersInstall.h"

#include "AutoCommManager.h"

#include "MissileManager.h"
#include "ProjectileManager.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"
#include "ShipWeaponGroupManager.h"

namespace
{
    void updateWeaponGroups() { ShipWeaponGroupManager::updateWeaponGroups(); }
    int getCurrentWeaponGroup(int groupType) { return ShipWeaponGroupManager::getCurrentGroup(static_cast<ShipWeaponGroupManager::GroupType>(groupType)); }
    int getWeaponIndexFromCurrentGroup(int groupType) { return ShipWeaponGroupManager::getWeaponIndexFromCurrentGroup(groupType); }
    int getMissileTypeIdFromCurrentGroup() { return ShipWeaponGroupManager::getMissileTypeIdFromCurrentGroup(); }
    void resetWeaponGroupDefaultsForShip(const NetworkId &shipId) { ShipWeaponGroupManager::resetDefaultsForShip(shipId, false); }
    void unregisterStation(ShipObject &ship) { AutoCommManager::unregisterStation(ship); }
    void createClientProjectile(ShipObject &ship, int weaponIndex, int projectileIndex, float speed, float timeToLive)
    {
        ProjectileManager::createClientProjectile(&ship, weaponIndex, projectileIndex, speed, timeToLive);
    }
}

void SpaceManagers::bindShipObjectExternals()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    h.updateWeaponGroups = &updateWeaponGroups;
    h.getCurrentWeaponGroup = &getCurrentWeaponGroup;
    h.getWeaponIndexFromCurrentGroup = &getWeaponIndexFromCurrentGroup;
    h.getMissileTypeIdFromCurrentGroup = &getMissileTypeIdFromCurrentGroup;
    h.resetWeaponGroupDefaultsForShip = &resetWeaponGroupDefaultsForShip;
    h.missileGetAcquisitionTime = &MissileManager::getTargetAcquisitionSeconds;
    h.missileGetAcquisitionAngleDegrees = &MissileManager::getTargetAcquisitionAngle;
    h.missileGetTimeToLive = &MissileManager::getTime;
    h.missileGetRange = &MissileManager::getRange;
    h.missileGetSpeed = &MissileManager::getSpeed;
    h.createClientProjectile = &createClientProjectile;
    // the station registration of ShipObject::endBaselines and ~ShipObject is AutoCommManager's
    h.shipStationRegister = &AutoCommManager::registerStation;
    h.shipStationRemove = &unregisterStation;
}
