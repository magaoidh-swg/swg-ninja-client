// SwgCuiDroidCommandHost.cpp -- see SwgCuiDroidCommandHost.h.
#include "SwgCuiDroidCommandHost.h"

#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiMediatorHost.h"
#include "Game.h"
#include "PlayerObject.h"

namespace
{
    SwgCuiDroidCommandHost *s_host = nullptr;

    SwgCuiDroidCommandHost &defaultHost()
    {
        static SwgCuiDroidCommandHost host;
        return host;
    }
}

void SwgCuiDroidCommandHost::unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }

void SwgCuiDroidCommandHost::setHost(SwgCuiDroidCommandHost *host) { s_host = host; }

SwgCuiDroidCommandHost &SwgCuiDroidCommandHost::get() { return s_host ? *s_host : defaultHost(); }

ClientObject *SwgCuiDroidCommandHost::getPlayerCreature() { return Game::getPlayerCreature(); }

ClientObject *SwgCuiDroidCommandHost::getPlayerBank()
{
    CreatureObject *const player = Game::getPlayerCreature();
    return player ? player->getObjectInSlot("bank") : nullptr;
}

// The host calls CreatureObject::getCommands / hasCommand on the player creature.
// Without a player creature (the original would call through NULL) the host answers the empty list / false.
const std::vector<std::string> &SwgCuiDroidCommandHost::getPlayerCommands()
{
    static const std::vector<std::string> s_none;
    const CreatureObject *const player = Game::getPlayerCreature();
    return player ? player->getCommands() : s_none;
}

bool SwgCuiDroidCommandHost::playerHasCommand(const std::string &commandName)
{
    const CreatureObject *const player = Game::getPlayerCreature();
    return player && player->hasCommand(commandName);
}

bool SwgCuiDroidCommandHost::sendProgramming(const Programming &)
{
    unimplemented("SwgCuiDroidCommandHost::sendProgramming (Controller::appendMessage, message 0x435 DroidCommandProgrammingMessage, GameNetwork::send)");
    return false;
}
