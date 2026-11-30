// SwgCuiProviderHost.h -- what the container providers need from neighbours in other libraries.
//
// Every method has a default that logs UNIMPLEMENTED once and returns a neutral value (the sound and point of interest defaults call CuiSoundManager / CuiPoiManager);
// the application (cuiWidgets3d/bindings/CuiWidgets3dBindings.cpp) or a test installs a host with SwgCuiProviderHost::setHost.
// The original function behind every method is named.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUIPROVIDERHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUIPROVIDERHOST_H

#include "SwgCuiContainerProvider.h"

#include <string>
#include <vector>

class ClientObject;
class ClientWaypointObject;

class SwgCuiProviderHost
{
public:
    virtual ~SwgCuiProviderHost() {}

    virtual ClientObject *getClientPlayer();                                       // Game::getClientPlayer (the player object cast to ClientObject)
    virtual const std::string &getSceneId();                                       // Game::getSceneId
    // CuiInventoryState: the remembered order of the player's inventory objects
    virtual void getInventoryState(SwgCuiContainerProvider::ObjectWatcherVector &objects);
    virtual void setInventoryState(const SwgCuiContainerProvider::ObjectWatcherVector &objects);
    virtual void playUiSound(const std::string &name);                             // CuiSoundManager::play
    virtual const std::vector<ClientWaypointObject *> &getPoiData();               // CuiPoiManager::getData; the default asks the manager

    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(SwgCuiProviderHost *host);
    static SwgCuiProviderHost &get();              // the installed host, else the logging default
};

#endif
