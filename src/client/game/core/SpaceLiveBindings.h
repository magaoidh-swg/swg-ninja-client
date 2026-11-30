// SpaceLiveBindings.h -- space against the live server: the bindings of the live path into space.  The offline flights (SpaceFlightReplay) build their ship
// locally; the server's path goes through these.
//
#ifndef SWG_CLIENT_GAME_CORE_SPACELIVEBINDINGS_H
#define SWG_CLIENT_GAME_CORE_SPACELIVEBINDINGS_H

#include "MessageQueue.h"

#include <string>

class CockpitCamera;
class Object;
class ShipObject;

namespace SpaceLiveBindings
{
    // what the bindings ask of the game; the defaults are the real functions (the tests replace them to stand in for the Game's player and scene)
    struct Services
    {
        ShipObject *(*getPlayerContainingShip)();                  // Game::getPlayerContainingShip (ShipObject::getPlayerContainingShip)
        ShipObject *(*getPlayerPilotedShip)();                     // Game::getPlayerPilotedShip (ShipObject::getPlayerPilotedShip)
        Object *(*getSceneCamera0)();                              // Game::ms_scene -> GroundScene::getCamera(0); NULL without a scene
        const std::string &(*getSceneId)();                        // Game::getSceneId
        void (*startHyperspace)(CockpitCamera *camera, ShipObject *ship);   // operator new(0x5c) + HyperspaceIoWin(camera, ship, S_enter, false)
    };
    Services &services();
    void resetServices();

    // PlayerMessageExternals::hooks().spaceMessage: 0x3fe / 0x42d / 0x42e / 0x42f here, every other space message goes on to the hook that was bound before install
    void handleSpaceMessage(int message, const MessageQueue::Data *data);

    // the GroundSceneExternals ship hooks
    void shipCreated(Object &object, bool hyperspace);
    void shipLeaveByHyperspace(Object &object);
    void shipSetKillableByDestructionSequence(Object &object, bool killable);
    bool isPlayerPilotedShip(const Object &object);

    // binds the space message hook (chained in front of the current one) and the GroundSceneExternals ship hooks; idempotent.  SetupClientGame::install calls it.
    void install();
    void remove();
    bool isInstalled();
}

#endif
