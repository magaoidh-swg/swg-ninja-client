// ShipObjectExternals.cpp -- default (conservative, logging) implementations of the seams declared in ShipObjectExternals.h.
#include "ShipObjectExternals.h"

#include "ClientObjectExternals.h"

#include <cfloat>

namespace
{
    using ShipObjectExternals::unimplemented;

    Controller *d_createRemoteShipController(ShipObject &) { unimplemented("RemoteShipController: the ship gets no controller"); return 0; }
    Controller *d_createPlayerShipController(ShipObject &) { unimplemented("PlayerShipController: the ship gets no controller"); return 0; }
    Controller *d_createPlayerShipTurretController(Object &) { unimplemented("PlayerShipTurretController"); return 0; }
    float d_controllerGetCurrentSpeed(const Controller &) { unimplemented("ShipController::getCurrentSpeed (vtable +0x30)"); return 0.0f; }
    bool d_controllerGetVelocity_p(const Controller &, Vector &) { unimplemented("ShipController::getVelocity_p"); return false; }
    bool d_controllerGetServerPredictedTransform_o2w(const Controller &, Transform &) { unimplemented("ShipController::getServerPredictedTransform_o2w"); return false; }
    bool d_controllerGetServerTransform_p(const Controller &, Transform &) { unimplemented("RemoteShipController::getServerTransform_p"); return false; }
    void d_controllerSetLookAtTarget(Controller &, const NetworkId &) { unimplemented("ShipController::setLookAtTarget"); }
    void d_controllerSetLookAtTargetSlot(Controller &, int) { unimplemented("ShipController::setLookAtTargetSlot"); }
    void d_controllerEnterByHyperspace(Controller &) { unimplemented("RemoteShipController::enterByHyperspace"); }
    void d_controllerLeaveByHyperspace(Controller &) { unimplemented("RemoteShipController::leaveByHyperspace"); }
    void d_controllerSetAuthoritative(Controller &, bool) { unimplemented("Controller::setAuthoritative"); }
    bool d_controllerIs(const Controller &) { return false; }
    void d_controllerSetShipDynamicsModelTransform(Controller &, const Transform &) { unimplemented("ShipController::setShipDynamicsModelTransform"); }

    void d_setPlayerCollision(Object &, bool) { unimplemented("CollisionProperty::setPlayer"); }
    void d_updateWeaponGroups() { unimplemented("ShipWeaponGroupManager::updateWeaponGroups"); }
    int d_getCurrentWeaponGroup(int) { unimplemented("ShipWeaponGroupManager::getCurrentWeaponGroup"); return -1; }
    int d_getWeaponIndexFromCurrentGroup(int) { unimplemented("ShipWeaponGroupManager::getWeaponIndexFromCurrentGroup"); return -1; }
    int d_getMissileTypeIdFromCurrentGroup() { unimplemented("ShipWeaponGroupManager::getMissileTypeIdFromCurrentGroup"); return -1; }
    void d_resetWeaponGroupDefaultsForShip(const NetworkId &) { unimplemented("ShipWeaponGroupManager::resetDefaultsForShip"); }
    void d_setCurrentCamera(int) { unimplemented("GroundScene::setCurrentCamera"); }
    void d_flyByCameraSetShip(const ShipObject &) { unimplemented("FlyByCamera::setShip"); }

    void d_playSound(const char *) { unimplemented("Audio::playSound"); }
    void d_sendSystemMessage(const Unicode::String &) { unimplemented("CuiSystemMessageManager::sendFakeSystemMessage"); }
    void d_playNegativeUiSound() { unimplemented("CuiSoundManager::play(negative)"); }
    void d_playComponentEffect(ShipObject &, int) { unimplemented("ShipComponentPowerEffectsManagerClient"); }
    void d_nebulaPlayer(int) { unimplemented("NebulaManagerClient::handlePlayerEnter / Exit"); }
    void d_attachZoneMapObject(ShipObject &, CellProperty &, const Transform &, float) { unimplemented("ZoneMapObject cockpit display"); }

    bool d_hasClientDataFile(const ClientObject &) { return false; }
    void d_clientDataFileApply(TangibleObject &) { unimplemented("ClientDataFile::apply"); }
    void d_clientDataFileApplyDamage(TangibleObject &, bool, float, float) { unimplemented("ClientDataFile::applyDamage"); }
    void d_clientDataFileApplyOnOff(TangibleObject &, bool) { unimplemented("ClientDataFile::applyOnOff"); }
    void d_clientDataFileApplyGlows(TangibleObject &, bool) { unimplemented("ClientDataFile::applyGlows"); }
    bool d_clientDataFileProcessBreakpoints(const ClientObject &, float, std::vector<Plane> &) { return false; }
    void d_clientDataFilePlayDestructionEffect(ClientObject &) { unimplemented("ClientDataFile::playDestructionEffect"); }
    bool d_clientDataFileHasDestructionSequence(const ClientObject &) { return false; }

    void d_shipStation(ShipObject &) { unimplemented("ShipStation registration"); }
    void d_applyInteriorLayout(ShipObject &) { unimplemented("ClientShipObjectTemplate::applyInteriorLayout"); }
    void d_addRenderWorldNotifications(Object &) { unimplemented("RenderWorld::addObjectNotifications"); }
    void d_shipWeaponBarrelFired(Object &) { unimplemented("ShipWeaponBarrelDynamics::onFired over the object tree"); }

    float d_missileGetAcquisitionTime(int) { unimplemented("MissileManager::getTargetAcquisitionSeconds"); return 0.0f; }
    float d_missileGetAcquisitionAngleDegrees(int) { unimplemented("MissileManager::getTargetAcquisitionAngle"); return 0.0f; }
    float d_missileGetTimeToLive(int) { unimplemented("MissileManager::getTimeToLive"); return 0.0f; }
    float d_missileGetRange(int) { unimplemented("MissileManager::getRange"); return 0.0f; }
    float d_missileGetSpeed(int) { unimplemented("MissileManager::getSpeed"); return 0.0f; }

    void d_createClientProjectile(ShipObject &, int, int, float, float) { unimplemented("ProjectileManager::createClientProjectile"); }
    float d_getShipDebrisLifespan() { return 10.0f; }
    int d_getShipDestroyDetailBias() { return 0; }
    int d_getCapshipDestroyDetailBias() { return 1; }                                      // s_capshipDestroyDetailBias's initial value
    bool d_startDestructionSequence(ShipObject &, float) { unimplemented("ShipObjectDestruction sequence: the ship is destroyed at once"); return false; }
    bool d_splitObjectIntoDebris(const ShipObject &, Object &, const std::vector<Plane> &, std::vector<Object *> *) { unimplemented("DynamicMeshAppearance splitting into debris"); return false; }

    void setDefaults(ShipObjectExternals::Hooks &h)
    {
        h.createRemoteShipController = &d_createRemoteShipController;
        h.createPlayerShipController = &d_createPlayerShipController;
        h.createPlayerShipTurretController = &d_createPlayerShipTurretController;
        h.controllerGetCurrentSpeed = &d_controllerGetCurrentSpeed;
        h.controllerGetVelocity_p = &d_controllerGetVelocity_p;
        h.controllerGetServerPredictedTransform_o2w = &d_controllerGetServerPredictedTransform_o2w;
        h.controllerGetServerTransform_p = &d_controllerGetServerTransform_p;
        h.controllerSetLookAtTarget = &d_controllerSetLookAtTarget;
        h.controllerSetLookAtTargetSlot = &d_controllerSetLookAtTargetSlot;
        h.controllerEnterByHyperspace = &d_controllerEnterByHyperspace;
        h.controllerLeaveByHyperspace = &d_controllerLeaveByHyperspace;
        h.controllerSetAuthoritative = &d_controllerSetAuthoritative;
        h.controllerIsRemoteShipController = &d_controllerIs;
        h.controllerIsShipController = &d_controllerIs;
        h.controllerIsPlayerShipController = &d_controllerIs;
        h.playerShipControllerIsInputStateLocked = &d_controllerIs;
        h.controllerSetShipDynamicsModelTransform = &d_controllerSetShipDynamicsModelTransform;
        h.setPlayerCollision = &d_setPlayerCollision;
        h.updateWeaponGroups = &d_updateWeaponGroups;
        h.getCurrentWeaponGroup = &d_getCurrentWeaponGroup;
        h.getWeaponIndexFromCurrentGroup = &d_getWeaponIndexFromCurrentGroup;
        h.getMissileTypeIdFromCurrentGroup = &d_getMissileTypeIdFromCurrentGroup;
        h.resetWeaponGroupDefaultsForShip = &d_resetWeaponGroupDefaultsForShip;
        h.setCurrentCamera = &d_setCurrentCamera;
        h.flyByCameraSetShip = &d_flyByCameraSetShip;
        h.playSound = &d_playSound;
        h.sendSystemMessage = &d_sendSystemMessage;
        h.playNegativeUiSound = &d_playNegativeUiSound;
        h.playDisableEffect = &d_playComponentEffect;
        h.playEnableEffect = &d_playComponentEffect;
        h.nebulaPlayerEnter = &d_nebulaPlayer;
        h.nebulaPlayerExit = &d_nebulaPlayer;
        h.attachZoneMapObject = &d_attachZoneMapObject;
        h.hasClientDataFile = &d_hasClientDataFile;
        h.clientDataFileApply = &d_clientDataFileApply;
        h.clientDataFileApplyDamage = &d_clientDataFileApplyDamage;
        h.clientDataFileApplyOnOff = &d_clientDataFileApplyOnOff;
        h.clientDataFileApplyGlows = &d_clientDataFileApplyGlows;
        h.clientDataFileProcessBreakpoints = &d_clientDataFileProcessBreakpoints;
        h.clientDataFilePlayDestructionEffect = &d_clientDataFilePlayDestructionEffect;
        h.clientDataFileHasDestructionSequence = &d_clientDataFileHasDestructionSequence;
        h.shipStationRemove = &d_shipStation;
        h.shipStationRegister = &d_shipStation;
        h.applyInteriorLayout = &d_applyInteriorLayout;
        h.addRenderWorldNotifications = &d_addRenderWorldNotifications;
        h.shipWeaponBarrelFired = &d_shipWeaponBarrelFired;
        h.missileGetAcquisitionTime = &d_missileGetAcquisitionTime;
        h.missileGetAcquisitionAngleDegrees = &d_missileGetAcquisitionAngleDegrees;
        h.missileGetTimeToLive = &d_missileGetTimeToLive;
        h.missileGetRange = &d_missileGetRange;
        h.missileGetSpeed = &d_missileGetSpeed;
        h.createClientProjectile = &d_createClientProjectile;
        h.getShipDebrisLifespan = &d_getShipDebrisLifespan;
        h.getShipDestroyDetailBias = &d_getShipDestroyDetailBias;
        h.getCapshipDestroyDetailBias = &d_getCapshipDestroyDetailBias;
        h.startDestructionSequence = &d_startDestructionSequence;
        h.splitObjectIntoDebris = &d_splitObjectIntoDebris;
    }

    ShipObjectExternals::Hooks &storage()
    {
        static ShipObjectExternals::Hooks s_hooks;
        static bool s_initialized = false;
        if (!s_initialized)
        {
            s_initialized = true;
            setDefaults(s_hooks);
        }
        return s_hooks;
    }
}

namespace ShipObjectExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { setDefaults(storage()); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
}
