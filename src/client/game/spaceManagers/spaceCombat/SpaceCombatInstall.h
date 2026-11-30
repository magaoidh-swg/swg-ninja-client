// SpaceCombatInstall.h -- the install of the space network / combat library and the bindings of the seams the space managers
// (SpaceManagersExternals) left for the objects of this library.
//
// install() (call it where SetupClientGame installs the space managers, after SpaceManagers::bindShipObjectExternals):
//   ShipProjectile::install (the original installs it in SetupClientGame's template block) and SpaceDeath::install (between
//   ShipTargetAppearanceManager::install and NebulaManagerClient::install), then the SpaceManagersExternals hooks
//     createMissile / missileAddNotificationsAndAddToWorld  operator new 0x120 + Missile; RenderWorld::addObjectNotifications, the
//                                                            intangible notification, addToWorld (vtable +8)
//     missileHitTarget / missileMissTarget / missileCountermeasured / missileGetTargetObject
//     missileCountermeasuredWithoutTarget (MissileManager: the missile has no target object)
//     createCountermeasure / countermeasureAddToWorld / deleteCountermeasure  operator new 0xb0 + Countermeasure / vtable +8 / vtable 0
//     createShipProjectile  ProjectileManager createProjectile: operator new 0x148 + ShipProjectile, setExpirationTime
//                             the inline setTransform_o2p, setSpeed, setOwnerShip, setTravelDistance, setWeaponIndex
//                             addToWorld (vtable +8)
//   then the ClientDataFile seams of ShipObjectExternals (bindShipObjectClientDataFile)
// The scene receiver of the space messages (SpaceSceneReceiver) belongs to the GroundScene: GroundScene::init creates it, its destructor deletes it.
#ifndef SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACECOMBATINSTALL_H
#define SWG_CLIENT_GAME_SPACEMANAGERS_SPACECOMBAT_SPACECOMBATINSTALL_H

namespace SpaceCombatInstall
{
    void install();
    // the SpaceManagersExternals bindings alone (tests)
    void bindSpaceManagersExternals();
    // the ClientDataFile seams of ShipObjectExternals (the destruction effect, the destruction sequence test, the breakpoints
    // apply, applyDamage, applyOnOff, applyGlows): ClientObject::getClientData and the member, as the original
    // calls them at each ShipObject site
    void bindShipObjectClientDataFile();
    // ShipObjectExternals splitObjectIntoDebris (ShipDebrisSplit); startDestructionSequence (ShipObjectDestruction)
    void bindShipObjectDestruction();
    bool isInstalled();
}

#endif
