// SpaceLaunchBindings.cpp -- see SpaceLaunchBindings.h.
#include "SpaceLaunchBindings.h"

#include "ClientObject.h"
#include "ClientWorld.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CreatureObject.h"
#include "Game.h"
#include "Object.h"
#include "X87Precision.h"

#include <memory>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
}

// the x87 sequence: dz, dy, dx are subtracted in that order, then dx * dx + dy * dy, then + dz * dz
double SpaceLaunchBindings::squaredDistance(const Vector &player_w, const Vector &object_w)
{
    const X87::Rounder r;
    const double dz = r(D(player_w.z) - object_w.z);
    const double dy = r(D(player_w.y) - object_w.y);
    const double dx = r(D(player_w.x) - object_w.x);
    return r(r(r(dx * dx) + r(dy * dy)) + r(dz * dz));
}

Object *SpaceLaunchBindings::selectClosestSpaceTerminal(const Vector &player_w, const std::vector<Object *> &candidates)
{
    Object *best = nullptr;
    for (std::vector<Object *>::const_iterator i = candidates.begin(); i != candidates.end(); ++i)
    {
        Object *const object = *i;
        if (!object)
            continue;
        ClientObject *const clientObject = object->asClientObject();
        if (!clientObject || clientObject->getGameObjectType() != cms_gameObjectTypeSpaceTerminal)     // game object type 0x400b
            continue;
        if (best)
        {
            const float bestDistance = static_cast<float>(squaredDistance(player_w, best->getPosition_w()));   // the best's square is stored as a float
            const double candidateDistance = squaredDistance(player_w, object->getPosition_w());               // the candidate's stays at full precision
            if (!(candidateDistance < D(bestDistance)))                                                        // the best stays unless the candidate is strictly smaller
                continue;
        }
        best = object;
    }
    return best;
}

SwgCuiToolbarHost::Services::SpaceTerminalSearch SpaceLaunchBindings::findClosestSpaceTerminal(float range, NetworkId &terminal)
{
    // the search centre is the player creature's world position (the original dereferences it without a test; no creature means no player either)
    CreatureObject *const creature = Game::getPlayerCreature();
    if (!creature)
        return SwgCuiToolbarHost::Services::STS_noPlayer;
    ClientWorld::ObjectVector objects;
    ClientWorld::findObjectsInRange(creature->getPosition_w(), range, objects);
    Object *const player = Game::getPlayer();
    if (!player)
        return SwgCuiToolbarHost::Services::STS_noPlayer;                                               // straight to the end
    Object *const closest = selectClosestSpaceTerminal(player->getPosition_w(), objects);
    if (!closest)
        return SwgCuiToolbarHost::Services::STS_none;
    terminal = closest->getNetworkId();
    return SwgCuiToolbarHost::Services::STS_found;
}

// MessageQueueGenericValueType<NetworkId> (vtable: the NetworkId at +8) -- on the wire the id alone (ControllerPayloadTable 0x41C, pack)
void SpaceLaunchBindings::appendSpaceTerminalRequest(Controller &controller, const NetworkId &terminal)
{
    std::shared_ptr<NetworkIdData> data(new NetworkIdData(cms_spaceTerminalRequestMessage));
    data->networkId = terminal.getValue();
    controller.appendMessage(cms_spaceTerminalRequestMessage, 0.0f, new MessageQueueWirePayload(cms_spaceTerminalRequestMessage, data), cms_spaceTerminalRequestFlags);
}

// the controller of Game::getPlayer; nothing is sent without a controller
void SpaceLaunchBindings::sendSpaceTerminalRequest(const NetworkId &terminal)
{
    Object *const player = Game::getPlayer();
    Controller *const controller = player ? player->getController() : nullptr;
    if (controller)
        appendSpaceTerminalRequest(*controller, terminal);
}

void SpaceLaunchBindings::install()
{
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    services.findClosestSpaceTerminal = &findClosestSpaceTerminal;
    services.sendSpaceTerminalRequest = &sendSpaceTerminalRequest;
}
