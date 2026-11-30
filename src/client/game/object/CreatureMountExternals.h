// CreatureMountExternals.h -- the seams between the creature mount / seat transitions of CreatureObject and the packages
// that sit ABOVE the object library (mount saddle tables, playback scripts, ships, the ground scene cameras, the client object / hardpoint objects).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATUREMOUNTEXTERNALS_H
#define SWG_CLIENT_GAME_OBJECT_CREATUREMOUNTEXTERNALS_H

class CrcString;
class CreatureObject;
class Object;
class TransformModifier;
class Vector;

namespace CreatureMountExternals
{
    struct Hooks
    {
        // Game::isSpace (set from the scene id by Game::setScene).  Default: false (the flag is zero before a scene exists).
        bool (*isSpaceScene)();
        // SaddleManager::getSaddleObjectFromMount -- the "saddle" HardpointObject child (or the non hardpoint saddle of a vehicle) of a mount.  Default: NULL, logs.
        Object *(*getSaddleObject)(Object &mount);
        // SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex.  Default: NULL, logs.
        const CrcString *(*getRiderPoseNameForMount)(const CreatureObject &mount, int seatingCapacity, int riderSeatIndex);
        // SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex (the ship seats).  Default: NULL, logs.
        const CrcString *(*getRiderPoseForSaddleAppearance)(const CrcString &saddleAppearanceName, int riderSeatIndex);
        // SaddleManager::addDressingToMount / addRiderSaddleToMount (a creature becomes mountable).  Default: log.
        void (*addDressingToMount)(CreatureObject &mount);
        Object *(*addRiderSaddleToMount)(CreatureObject &mount);
        // new HardpointObject(hardpointName); the caller owns the object (it becomes a child of the mount's saddle).  Default: NULL, logs.
        Object *(*createHardpointObject)(const CrcString &hardpointName);
        // dynamic_cast<HardpointObject *>.  Default: false, logs.
        bool (*isHardpointObject)(const Object &object);
        // GamePlaybackScript::sitOnSaddle / standFromSaddle (the rider's appearance scale is 1 while seated, the creature's scale factor again after).  Default: log.
        void (*sitOnSaddle)(Object &rider);
        void (*standFromSaddle)(Object &rider);
        // new RiderSpineTransformModifier(direction) (0x14 bytes, operator new); the caller hands it to SkeletalAppearance2::addTransformModifier.  Default: NULL, logs.
        TransformModifier *(*createRiderSpineTransformModifier)(const Vector &alignedTargetDirection);
        // ShipObject::onShipPilotMounted / onShipPilotDismounted / onShipGunnerMounted / onShipGunnerDismounted (ship objects are
        // passed as Object *: the ship is the ClientObject whose asShipObject() is non zero).  Default: log.
        void (*shipPilotMounted)(Object &ship, CreatureObject &pilot);
        void (*shipPilotDismounted)(Object &ship);
        void (*shipGunnerMounted)(Object &ship, CreatureObject &gunner, int weaponIndex);
        void (*shipGunnerDismounted)(Object &ship, CreatureObject &gunner, int weaponIndex);
        // GroundScene::setCurrentCamera(index) on the current scene (0 cockpit, 1 gunner, 2 free chase).  Default: log.
        void (*setGroundSceneCamera)(int index);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
