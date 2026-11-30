// CreatureMountExternals.cpp -- default implementations of the mount / seat seams (see CreatureMountExternals.h).  Every default that stands for behaviour logs
// "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "CreatureMountExternals.h"

#include "ObjectExternals.h"

namespace
{
    using ObjectExternals::unimplemented;

    bool defaultIsSpaceScene() { return false; }
    Object *defaultGetSaddleObject(Object &)
    {
        unimplemented("CreatureMountExternals::getSaddleObject (SaddleManager::getSaddleObjectFromMount) is not bound: no saddle object is found on mounts");
        return 0;
    }
    const CrcString *defaultGetRiderPoseNameForMount(const CreatureObject &, int, int)
    {
        unimplemented("CreatureMountExternals::getRiderPoseNameForMount (SaddleManager) is not bound: riders get no rider pose");
        return 0;
    }
    const CrcString *defaultGetRiderPoseForSaddleAppearance(const CrcString &, int)
    {
        unimplemented("CreatureMountExternals::getRiderPoseForSaddleAppearance (SaddleManager) is not bound: ship seat riders get no rider pose");
        return 0;
    }
    void defaultAddDressingToMount(CreatureObject &)
    {
        unimplemented("CreatureMountExternals::addDressingToMount (SaddleManager) is not bound: the mount is not dressed");
    }
    Object *defaultAddRiderSaddleToMount(CreatureObject &)
    {
        unimplemented("CreatureMountExternals::addRiderSaddleToMount (SaddleManager) is not bound: the mount gets no saddle");
        return 0;
    }
    Object *defaultCreateHardpointObject(const CrcString &)
    {
        unimplemented("CreatureMountExternals::createHardpointObject (HardpointObject) is not bound: riders are not attached to mounts");
        return 0;
    }
    bool defaultIsHardpointObject(const Object &)
    {
        unimplemented("CreatureMountExternals::isHardpointObject (RTTI HardpointObject) is not bound: the rider's hardpoint object is not recognised");
        return false;
    }
    void defaultSitOnSaddle(Object &)
    {
        unimplemented("CreatureMountExternals::sitOnSaddle (GamePlaybackScript) is not bound: the rider's appearance scale is not reset");
    }
    void defaultStandFromSaddle(Object &)
    {
        unimplemented("CreatureMountExternals::standFromSaddle (GamePlaybackScript) is not bound: the rider's appearance scale is not restored");
    }
    TransformModifier *defaultCreateRiderSpineTransformModifier(const Vector &)
    {
        unimplemented("CreatureMountExternals::createRiderSpineTransformModifier (RiderSpineTransformModifier) is not bound: riders keep an unaligned spine");
        return 0;
    }
    void defaultShipPilotMounted(Object &, CreatureObject &)
    {
        unimplemented("CreatureMountExternals::shipPilotMounted (ShipObject::onShipPilotMounted) is not bound");
    }
    void defaultShipPilotDismounted(Object &)
    {
        unimplemented("CreatureMountExternals::shipPilotDismounted (ShipObject::onShipPilotDismounted) is not bound");
    }
    void defaultShipGunnerMounted(Object &, CreatureObject &, int)
    {
        unimplemented("CreatureMountExternals::shipGunnerMounted (ShipObject::onShipGunnerMounted) is not bound");
    }
    void defaultShipGunnerDismounted(Object &, CreatureObject &, int)
    {
        unimplemented("CreatureMountExternals::shipGunnerDismounted (ShipObject::onShipGunnerDismounted) is not bound");
    }
    void defaultSetGroundSceneCamera(int)
    {
        unimplemented("CreatureMountExternals::setGroundSceneCamera (GroundScene::setCurrentCamera) is not bound: the camera does not follow the seat");
    }

    CreatureMountExternals::Hooks makeDefaults()
    {
        CreatureMountExternals::Hooks h;
        h.isSpaceScene = &defaultIsSpaceScene;
        h.getSaddleObject = &defaultGetSaddleObject;
        h.getRiderPoseNameForMount = &defaultGetRiderPoseNameForMount;
        h.getRiderPoseForSaddleAppearance = &defaultGetRiderPoseForSaddleAppearance;
        h.addDressingToMount = &defaultAddDressingToMount;
        h.addRiderSaddleToMount = &defaultAddRiderSaddleToMount;
        h.createHardpointObject = &defaultCreateHardpointObject;
        h.isHardpointObject = &defaultIsHardpointObject;
        h.sitOnSaddle = &defaultSitOnSaddle;
        h.standFromSaddle = &defaultStandFromSaddle;
        h.createRiderSpineTransformModifier = &defaultCreateRiderSpineTransformModifier;
        h.shipPilotMounted = &defaultShipPilotMounted;
        h.shipPilotDismounted = &defaultShipPilotDismounted;
        h.shipGunnerMounted = &defaultShipGunnerMounted;
        h.shipGunnerDismounted = &defaultShipGunnerDismounted;
        h.setGroundSceneCamera = &defaultSetGroundSceneCamera;
        return h;
    }

    CreatureMountExternals::Hooks &storage()
    {
        static CreatureMountExternals::Hooks h = makeDefaults();
        return h;
    }
}

CreatureMountExternals::Hooks &CreatureMountExternals::hooks() { return storage(); }
void CreatureMountExternals::resetHooks() { storage() = makeDefaults(); }
