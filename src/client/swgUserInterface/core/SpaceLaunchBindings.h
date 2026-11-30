// SpaceLaunchBindings.h -- the two seams of the "shipChoose" action (SwgCuiHudActionGround::performAction) bound to
// the game.  Unbound, the ship terminal of a starport opens nothing: the action only logs its UNIMPLEMENTED line to stderr.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SPACELAUNCHBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SPACELAUNCHBINDINGS_H

#include "NetworkId.h"
#include "SwgCuiToolbarHost.h"
#include "Vector.h"

#include <vector>

class Controller;
class Object;

namespace SpaceLaunchBindings
{
    const int cms_gameObjectTypeSpaceTerminal = 0x400b;           // GOT_terminal_space (the compare)
    const int cms_spaceTerminalRequestMessage = 0x41c;            // CM_spaceTerminalRequest (SpaceTerminalRequest in the controller payload table)
    const unsigned cms_spaceTerminalRequestFlags = 0x83;          // the push

    // the candidate loop: the nearest space terminal of `candidates` to `player_w` (NULL when there is none)
    Object *selectClosestSpaceTerminal(const Vector &player_w, const std::vector<Object *> &candidates);
    // the squared distance of the loop, (dx * dx + dy * dy) + dz * dz rounded as the x87 rounds it (X87::Rounder); exposed for the tests
    double squaredDistance(const Vector &player_w, const Vector &object_w);

    // SwgCuiToolbarHost::Services::findClosestSpaceTerminal: the search of on the real ClientWorld and Game
    SwgCuiToolbarHost::Services::SpaceTerminalSearch findClosestSpaceTerminal(float range, NetworkId &terminal);
    // SwgCuiToolbarHost::Services::sendSpaceTerminalRequest: on Game::getPlayer's controller
    void sendSpaceTerminalRequest(const NetworkId &terminal);
    // the same request on a given controller (what sendSpaceTerminalRequest calls; the tests hand their own controller)
    void appendSpaceTerminalRequest(Controller &controller, const NetworkId &terminal);

    // binds both seams into SwgCuiToolbarHost::services() (GroundHudBindings::bindToolbarHost calls it)
    void install();
}

#endif
