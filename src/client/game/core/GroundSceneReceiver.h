// GroundSceneReceiver.h -- the MessageDispatch receiver of a GroundScene for the messages whose handlers are branches of GroundScene::receiveMessage and are not
// part of the object stream store (GroundSceneMessages): the environment, the pvp status, the music override, the container open request and the logout.
//
#ifndef SWG_CLIENT_GAME_CORE_GROUNDSCENERECEIVER_H
#define SWG_CLIENT_GAME_CORE_GROUNDSCENERECEIVER_H

#include "Receiver.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class ClientObject;
class Vector;

class GroundSceneReceiver : public MessageDispatch::Receiver
{
public:
    // The collaborators of the branches that live in packages core does not link (the application binds them; unbound: logged once as UNIMPLEMENTED)
    struct Services
    {
        // CuiInventoryManager::handleItemOpen(object, slotName, 0, 0, true, 1)
        std::function<void(ClientObject &object, const std::string &slotName)> openContainer;
        // Os::openURL(url) (LaunchBrowserMessage); unset: Os::openURL itself (which does nothing while the desktop is automated)
        std::function<void(const std::string &url)> openUrl;
    };
    static Services &services();

    // The branches of GroundScene::receiveMessage that act on state of the scene itself
    struct SceneBranches
    {
        std::function<void()> serverSceneReady;                                  // CmdSceneReady (GroundScene::onServerSceneReady)
        std::function<void(const std::vector<Vector> &)> createClientPath;     // CreateClientPathMessage (GroundScene::createClientPath)
        std::function<void()> destroyClientPath;                                 // DestroyClientPathMessage (GroundScene::destroyClientPath)
    };

    // `setServerTimeOffset` receives the value the ServerTimeMessage handler stores in GroundScene +0xc0 (GroundScene::setServerTimeOffset)
    // `newbieTutorialRequest` receives the request string of a NewbieTutorialRequest
    explicit GroundSceneReceiver(const std::function<void(int)> &setServerTimeOffset,
                                 const std::function<void(const std::string &)> &newbieTutorialRequest = std::function<void(const std::string &)>(),
                                 const SceneBranches &branches = SceneBranches());   // makes the connectToMessage calls of GroundScene's init
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // the time of day (a fraction of the cycle) the ServerTimeMessage handler hands to TerrainObject::setTime: fmod(galactic time, cycle) stored as a float, divided
    // by the cycle (float).  Pure, for the tests.
    static float computeTimeOfDay(int64_t galacticTime, float environmentCycleTime);

private:
    std::function<void(int)> m_setServerTimeOffset;
    std::function<void(const std::string &)> m_newbieTutorialRequest;
    SceneBranches m_branches;
};

#endif
