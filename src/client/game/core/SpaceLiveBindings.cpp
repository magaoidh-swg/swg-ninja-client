// SpaceLiveBindings.cpp -- see SpaceLiveBindings.h.
#include "SpaceLiveBindings.h"

#include "ClientObject.h"
#include "CockpitCamera.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "Game.h"
#include "GroundScene.h"
#include "GroundSceneMessages.h"
#include "HyperspaceIoWin.h"
#include "HyperspaceManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "PlayerMessageExternals.h"
#include "PlayerShipController.h"
#include "SharedShipObjectTemplate.h"
#include "ShipObject.h"
#include "Transform.h"
#include "Vector.h"

namespace
{
    bool s_installed = false;
    void (*s_previousSpaceMessage)(int message, const MessageQueue::Data *data) = nullptr;
    // the GroundSceneExternals hooks bound before install (restored by remove)
    GroundSceneExternals::Hooks s_previousSceneHooks;

    // ---- the defaults of the services ----------------------------------------------------------------------------------------------------------------------
    ShipObject *defaultGetPlayerContainingShip() { return ShipObject::getPlayerContainingShip(); }
    ShipObject *defaultGetPlayerPilotedShip() { return ShipObject::getPlayerPilotedShip(); }

    // camera 0 of the scene.  The original calls the GroundScene accessor on the scene with no type test (the scene of the network game is always a GroundScene);
    // here a scene of another class answers no camera.
    Object *defaultGetSceneCamera0()
    {
        GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
        return scene ? scene->getCamera(GroundScene::CI_cockpit) : nullptr;
    }

    const std::string &defaultGetSceneId() { return Game::getSceneId(); }

    // a new HyperspaceIoWin(camera, ship, S_enter, false); the io window opens itself and the IoWinManager owns it
    void defaultStartHyperspace(CockpitCamera *camera, ShipObject *ship)
    {
        static_cast<void>(new HyperspaceIoWin(camera, ship, HyperspaceIoWin::S_enter, false));
    }

    SpaceLiveBindings::Services makeDefaults()
    {
        SpaceLiveBindings::Services s;
        s.getPlayerContainingShip = &defaultGetPlayerContainingShip;
        s.getPlayerPilotedShip = &defaultGetPlayerPilotedShip;
        s.getSceneCamera0 = &defaultGetSceneCamera0;
        s.getSceneId = &defaultGetSceneId;
        s.startHyperspace = &defaultStartHyperspace;
        return s;
    }

    // the ShipObject of an object (Object vtable +0x78 in the original; NULL for every other object)
    ShipObject *asShip(Object &object)
    {
        ClientObject *const clientObject = object.asClientObject();
        return clientObject ? clientObject->asShipObject() : nullptr;
    }

    // dynamic_cast<PlayerShipController *> of the controller of the ship the player is in (+0x2c)
    PlayerShipController *containingShipController()
    {
        ShipObject *const ship = SpaceLiveBindings::services().getPlayerContainingShip();
        return ship ? dynamic_cast<PlayerShipController *>(ship->getController()) : nullptr;
    }

    void aboutToHyperspace()
    {
        ShipObject *const ship = SpaceLiveBindings::services().getPlayerContainingShip();
        if (!ship)
            return;
        Object *const camera = SpaceLiveBindings::services().getSceneCamera0();
        if (!camera)
            return;
        // camera 0 of the GroundScene is the CockpitCamera; the original hands it over with no cast
        SpaceLiveBindings::services().startHyperspace(static_cast<CockpitCamera *>(camera), ship);         // camera, ship, S_enter, false
    }

    void orientShipToPointAndLockPlayerInput(const MessageQueue::Data *data)
    {
        ShipObject *const ship = SpaceLiveBindings::services().getPlayerContainingShip();
        if (!ship)
            return;
        const StringAndVectorData *const point = MessageQueueWirePayload::payloadOf<StringAndVectorData>(data);
        if (!point)
            return;
        const Vector shipPosition_w = ship->getTransform_o2w().getPosition_p();
        const Vector direction = HyperspaceManager::getDirectionToHyperspacePoint_w(SpaceLiveBindings::services().getSceneId(), shipPosition_w, point->text,
                                                                                   Vector(point->x, point->y, point->z));
        PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(ship->getController());     // the controller is at +0x2c
        if (!controller)
            return;
        controller->setThrottlePosition(0.0f, true);
        controller->lockInputState(true, false);
        controller->engageAutopilotToDirection(direction);
    }
}

SpaceLiveBindings::Services &SpaceLiveBindings::services()
{
    static Services s_services = makeDefaults();
    return s_services;
}

void SpaceLiveBindings::resetServices() { services() = makeDefaults(); }

void SpaceLiveBindings::handleSpaceMessage(int message, const MessageQueue::Data *data)
{
    switch (message)
    {
    case 0x3fe:                                                                                             // AboutToHyperspace
        aboutToHyperspace();
        return;
    case 0x42d:                                                                                             // HyperspaceOrientShipToPointAndLockPlayerInput
        orientShipToPointAndLockPlayerInput(data);
        return;
    case 0x42e:                                                                                             // LockPlayerShipInputOnClient
        if (PlayerShipController *const controller = containingShipController())
            controller->lockInputState(true, false);
        return;
    case 0x42f:                                                                                             // UnlockPlayerShipInputOnClient
        if (PlayerShipController *const controller = containingShipController())
            controller->lockInputState(false, false);
        return;
    default:
        break;
    }
    if (s_previousSpaceMessage)
        s_previousSpaceMessage(message, data);
}

void SpaceLiveBindings::shipCreated(Object &object, bool hyperspace)
{
    ShipObject *const ship = asShip(object);                                                                // vtable +0x78
    if (!ship || ship == services().getPlayerContainingShip())
        return;
    const SharedShipObjectTemplate *const shipTemplate = dynamic_cast<const SharedShipObjectTemplate *>(ship->getObjectTemplate());   // the template is at +0x10
    if ((shipTemplate && shipTemplate->getPlayerControlled()) || hyperspace)                                 // the template's player controlled flag, or the hyperspace byte of the create
        ship->onEnterByHyperspace();
}

void SpaceLiveBindings::shipLeaveByHyperspace(Object &object)
{
    if (ShipObject *const ship = asShip(object))
        ship->onLeaveByHyperspace();
}

void SpaceLiveBindings::shipSetKillableByDestructionSequence(Object &object, bool killable)
{
    if (ShipObject *const ship = asShip(object))
        ship->setShipKillableByDestructionSequence(killable);
}

bool SpaceLiveBindings::isPlayerPilotedShip(const Object &object)
{
    return static_cast<const Object *>(services().getPlayerPilotedShip()) == &object;
}

void SpaceLiveBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;
    PlayerMessageExternals::Hooks &messages = PlayerMessageExternals::hooks();
    s_previousSpaceMessage = messages.spaceMessage;
    messages.spaceMessage = &handleSpaceMessage;

    GroundSceneExternals::Hooks &scene = GroundSceneExternals::hooks();
    s_previousSceneHooks = scene;
    scene.shipCreated = &shipCreated;
    scene.shipLeaveByHyperspace = &shipLeaveByHyperspace;
    scene.shipSetKillableByDestructionSequence = &shipSetKillableByDestructionSequence;
    scene.isPlayerPilotedShip = &isPlayerPilotedShip;
}

void SpaceLiveBindings::remove()
{
    if (!s_installed)
        return;
    s_installed = false;
    if (PlayerMessageExternals::hooks().spaceMessage == &handleSpaceMessage)
        PlayerMessageExternals::hooks().spaceMessage = s_previousSpaceMessage;
    s_previousSpaceMessage = nullptr;
    // the four ship hooks of the scene go back to what was bound before install, each only if it is still this binding's
    GroundSceneExternals::Hooks &scene = GroundSceneExternals::hooks();
    if (scene.shipCreated == &shipCreated)
        scene.shipCreated = s_previousSceneHooks.shipCreated;
    if (scene.shipLeaveByHyperspace == &shipLeaveByHyperspace)
        scene.shipLeaveByHyperspace = s_previousSceneHooks.shipLeaveByHyperspace;
    if (scene.shipSetKillableByDestructionSequence == &shipSetKillableByDestructionSequence)
        scene.shipSetKillableByDestructionSequence = s_previousSceneHooks.shipSetKillableByDestructionSequence;
    if (scene.isPlayerPilotedShip == &isPlayerPilotedShip)
        scene.isPlayerPilotedShip = s_previousSceneHooks.isPlayerPilotedShip;
}

bool SpaceLiveBindings::isInstalled() { return s_installed; }
