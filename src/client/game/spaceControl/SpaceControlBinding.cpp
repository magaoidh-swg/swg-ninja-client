// SpaceControlBinding.cpp -- see SpaceControlBinding.h.
#include "SpaceControlBinding.h"

#include "ClientObject.h"
#include "ClientShipTargeting.h"
#include "CreatureObject.h"
#include "DroidProgramSizeManager.h"
#include "PlayerControlExternals.h"
#include "NetworkController.h"
#include "PlayerShipController.h"
#include "PlayerShipTurretController.h"
#include "RemoteShipController.h"
#include "ShipComponentPowerEffectsManagerClient.h"
#include "ShipController.h"
#include "ShipHitEffectsManagerClient.h"
#include "ShipObject.h"
#include "ShipObjectExternals.h"

namespace
{
    Controller *createRemoteShipController(ShipObject &ship) { return new RemoteShipController(&ship); }
    Controller *createPlayerShipController(ShipObject &ship) { return new PlayerShipController(&ship); }
    Controller *createPlayerShipTurretController(Object &turret) { return new PlayerShipTurretController(&turret); }

    float controllerGetCurrentSpeed(const Controller &controller)
    {
        const ShipController *const shipController = ShipController::fromController(&controller);
        return shipController ? shipController->getCurrentSpeed() : 0.0f;
    }

    bool controllerGetVelocity_p(const Controller &controller, Vector &velocity)
    {
        const ShipController *const shipController = ShipController::fromController(&controller);
        if (!shipController)
            return false;
        velocity = shipController->getVelocity_p();
        return true;
    }

    bool controllerGetServerPredictedTransform_o2w(const Controller &controller, Transform &transform)
    {
        const ShipController *const shipController = ShipController::fromController(&controller);
        if (!shipController)
            return false;
        transform = shipController->getServerPredictedTransform_o2w();
        return true;
    }

    bool controllerGetServerTransform_p(const Controller &controller, Transform &transform)
    {
        const RemoteShipController *const remote = dynamic_cast<const RemoteShipController *>(&controller);
        if (!remote)
            return false;
        transform = remote->getServerTransform_p();
        return true;
    }

    void controllerSetLookAtTarget(Controller &controller, const NetworkId &target)
    {
        if (ShipController *const shipController = ShipController::fromController(&controller))
            shipController->setLookAtTarget(target);
    }

    void controllerSetLookAtTargetSlot(Controller &controller, int slot)
    {
        if (ShipController *const shipController = ShipController::fromController(&controller))
            shipController->setLookAtTargetSlot(static_cast<ShipChassisSlotType::Type>(slot));
    }

    void controllerEnterByHyperspace(Controller &controller)
    {
        if (RemoteShipController *const remote = dynamic_cast<RemoteShipController *>(&controller))
            remote->enterByHyperspace();
    }

    void controllerLeaveByHyperspace(Controller &controller)
    {
        if (RemoteShipController *const remote = dynamic_cast<RemoteShipController *>(&controller))
            remote->leaveByHyperspace();
    }

    void controllerSetAuthoritative(Controller &controller, bool authoritative)
    {
        if (NetworkController *const networkController = dynamic_cast<NetworkController *>(&controller))
            networkController->setAuthoritative(authoritative);
    }

    bool controllerIsRemoteShipController(const Controller &controller) { return dynamic_cast<const RemoteShipController *>(&controller) != 0; }
    bool controllerIsShipController(const Controller &controller) { return ShipController::fromController(&controller) != 0; }
    bool controllerIsPlayerShipController(const Controller &controller) { return dynamic_cast<const PlayerShipController *>(&controller) != 0; }

    bool playerShipControllerIsInputStateLocked(const Controller &controller)
    {
        const PlayerShipController *const player = dynamic_cast<const PlayerShipController *>(&controller);
        return player && player->isInputStateLocked();
    }

    void controllerSetShipDynamicsModelTransform(Controller &controller, const Transform &transform)
    {
        if (ShipController *const shipController = ShipController::fromController(&controller))
            shipController->setShipDynamicsModelTransform(transform);
    }

    // PlayerControlExternals::dispatchSeatMessage -> the space target message dispatcher
    void dispatchSeatMessage(int message, Object *seatObject, Object *player)
    {
        ClientObject *const clientObject = player ? player->asClientObject() : 0;
        ClientShipTargeting::handleSpaceTargetMessage(message, seatObject, clientObject ? clientObject->asCreatureObject() : 0);
    }

    void playDisableEffect(ShipObject &ship, int chassisSlot) { ShipComponentPowerEffectsManagerClient::playDisableEffect(ship, chassisSlot); }
    void playEnableEffect(ShipObject &ship, int chassisSlot) { ShipComponentPowerEffectsManagerClient::playEnableEffect(ship, chassisSlot); }
}

void SpaceControl::bindShipObjectHooks()
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    h.createRemoteShipController = &createRemoteShipController;
    h.createPlayerShipController = &createPlayerShipController;
    h.createPlayerShipTurretController = &createPlayerShipTurretController;
    h.controllerGetCurrentSpeed = &controllerGetCurrentSpeed;
    h.controllerGetVelocity_p = &controllerGetVelocity_p;
    h.controllerGetServerPredictedTransform_o2w = &controllerGetServerPredictedTransform_o2w;
    h.controllerGetServerTransform_p = &controllerGetServerTransform_p;
    h.controllerSetLookAtTarget = &controllerSetLookAtTarget;
    h.controllerSetLookAtTargetSlot = &controllerSetLookAtTargetSlot;
    h.controllerEnterByHyperspace = &controllerEnterByHyperspace;
    h.controllerLeaveByHyperspace = &controllerLeaveByHyperspace;
    h.controllerSetAuthoritative = &controllerSetAuthoritative;
    h.controllerIsRemoteShipController = &controllerIsRemoteShipController;
    h.controllerIsShipController = &controllerIsShipController;
    h.controllerIsPlayerShipController = &controllerIsPlayerShipController;
    h.playerShipControllerIsInputStateLocked = &playerShipControllerIsInputStateLocked;
    h.controllerSetShipDynamicsModelTransform = &controllerSetShipDynamicsModelTransform;
    h.playDisableEffect = &playDisableEffect;
    h.playEnableEffect = &playEnableEffect;
    PlayerControlExternals::hooks().dispatchSeatMessage = &dispatchSeatMessage;
    // flyByCameraSetShip is not bound here: the FlyByCamera instance belongs to the GroundScene, so SetupClientGame (src/client/game/core) binds it;
    // FlyByCamera::setTarget is the callee
}

void SpaceControl::install()
{
    ShipController::install();
    RemoteShipController::install();
    PlayerShipController::install();
    PlayerShipTurretController::install();
    ShipComponentPowerEffectsManagerClient::install();
    ShipHitEffectsManagerClient::install();
    DroidProgramSizeManager::install();
}
