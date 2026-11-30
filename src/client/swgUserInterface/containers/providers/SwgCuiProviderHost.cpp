// SwgCuiProviderHost.cpp -- see SwgCuiProviderHost.h.
#include "SwgCuiProviderHost.h"

#include "CuiPoiManager.h"
#include "CuiSoundManager.h"

#include <cstdio>
#include <set>

namespace
{
    SwgCuiProviderHost *s_host = nullptr;
}

void SwgCuiProviderHost::unimplemented(const char *what)
{
    static std::set<std::string> *const logged = new std::set<std::string>;
    const std::string text(what ? what : "");
    if (logged->insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void SwgCuiProviderHost::setHost(SwgCuiProviderHost *host) { s_host = host; }

SwgCuiProviderHost &SwgCuiProviderHost::get()
{
    static SwgCuiProviderHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

ClientObject *SwgCuiProviderHost::getClientPlayer()
{
    unimplemented("SwgCuiProviderHost::getClientPlayer (Game::getClientPlayer)");
    return nullptr;
}

const std::string &SwgCuiProviderHost::getSceneId()
{
    static const std::string empty;
    unimplemented("SwgCuiProviderHost::getSceneId (Game::getSceneId)");
    return empty;
}

void SwgCuiProviderHost::getInventoryState(SwgCuiContainerProvider::ObjectWatcherVector &)
{
    unimplemented("SwgCuiProviderHost::getInventoryState (CuiInventoryState)");
}

void SwgCuiProviderHost::setInventoryState(const SwgCuiContainerProvider::ObjectWatcherVector &)
{
    unimplemented("SwgCuiProviderHost::setInventoryState (CuiInventoryState)");
}

void SwgCuiProviderHost::playUiSound(const std::string &name)
{
    CuiSoundManager::play(name);
}

const std::vector<ClientWaypointObject *> &SwgCuiProviderHost::getPoiData()
{
    return CuiPoiManager::getData();
}
