// SpaceManagersInstall.h -- binds the space combat managers to the seams of the neighbouring libraries that expect them.
//
// The ship object (src/client/game/ship) reaches the weapon group manager, the missile manager and the projectile manager through ShipObjectExternals::hooks().  The original calls
// them directly; this reconstruction connects them here.  The binding is explicit (not a static initialiser) so a test or the game core decides when it is made.
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACEMANAGERSINSTALL_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACEMANAGERSINSTALL_H

namespace SpaceManagers
{
    // ShipObjectExternals::hooks():
    //   updateWeaponGroups := ShipWeaponGroupManager::updateWeaponGroups  getCurrentWeaponGroup := getCurrentGroup
    //   getWeaponIndexFromCurrentGroup  getMissileTypeIdFromCurrentGroup  resetWeaponGroupDefaultsForShip := resetDefaultsForShip(id, false)
    //   missileGetAcquisitionTime / AngleDegrees / TimeToLive / Range / Speed := MissileManager::getTargetAcquisitionSeconds ... getSpeed
    //   createClientProjectile := ProjectileManager::createClientProjectile
    void bindShipObjectExternals();
}

#endif
