// GameNetworkExternals.h -- the seams between the GameNetwork hub / the client connection classes and the neighbouring libraries that are NOT part of this one
// (ConfigClientGame keys, Game / GroundScene, CrashReportInformation, the resource type / object attribute caches, TaskConnection, the controller message
// payload bridge).
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORKEXTERNALS_H
#define SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORKEXTERNALS_H

#include "MessageQueue.h"
#include "NetworkId.h"

#include <cstdint>
#include <string>

class ConfigFile;
class GameNetworkMessage;
class ObjControllerMessage;
class Vector;

// The [ClientGame] / [SharedNetworkMessages] keys GameNetwork and the connection classes read (ConfigClientGame::install).
struct GameNetworkConfig
{
    GameNetworkConfig()
        : loginClientId(), loginClientPassword(), taskConnectionAddress(), taskConnectionPort(0), lagRequestDelay(600000), lagReportThreshold(10000),
          anonymousCrashReports(true), allowCustomerContact(false), gameBitsToClear(0), networkVersion()
    {
    }

    std::string loginClientId;           // loginClientID ("")
    std::string loginClientPassword;     // loginClientPassword ("")
    std::string taskConnectionAddress;   // taskConnectionAddress ("")
    uint16_t taskConnectionPort;         // taskConnectionPort (0)
    int lagRequestDelay;                 // lagRequestDelay (600000 ms)
    int lagReportThreshold;              // lagReportThreshold (10000 ms)
    bool anonymousCrashReports;          // anonymousCrashReports (true)
    bool allowCustomerContact;           // allowCustomerContact (false)
    int gameBitsToClear;                 // gameBitsToClear (0)
    std::string networkVersion;          // [SharedNetworkMessages] version (the ClientIdMsg / LoginClientId version string; "" = the built in NetworkVersionId)

    // reads the keys from the [ClientGame] section (and [SharedNetworkMessages] version) of a loaded configuration, with the defaults
    static GameNetworkConfig fromConfigFile(const ConfigFile &config);
};

namespace GameNetworkExternals
{
    struct Hooks
    {
        // ---- configuration -----------------------------------------------------------------------------------------------------------
        // Where the ConfigClientGame values come from.  Default: a GameNetworkConfig with the defaults of ConfigClientGame::install.
        GameNetworkConfig config;
        // ConfigFile::getKeyInt("Station", "stationId", 0) (the GameNetwork constructor)
        int (*getConfiguredStationId)();

        // ---- game state ----------------------------------------------------------------------------------------------------------------
        // (Game::getSinglePlayer is ClientObjectExternals::hooks.getSinglePlayer: the "no connection server" warning of
        // GameNetwork::send is skipped in single player.)
        // GameNetwork::startScene, first half: when the current scene is a GroundScene (dynamic_cast of the scene to GroundScene): its
        // IoWin teardown and deleting destructor.  Returns whether there was one (GameNetwork then re-enables scene commands).  Default: false
        // (UNIMPLEMENTED when a scene command arrives).
        bool (*leaveGroundScene)();
        // GameNetwork::startScene, second half: new GroundScene(sceneName, characterId, templateName, startPosition, timeInSeconds, disableSnapshot)
        // and Game::setScene.  Returns false when the scene could not be created.  Default: UNIMPLEMENTED, false.
        bool (*createGroundScene)(const std::string &sceneName, const NetworkId &characterId, const std::string &templateName, const Vector &startPosition,
                                  float timeInSeconds, bool disableWorldSnapshot);
        // the controller message payload as a MessageQueue::Data for NetworkController::appendMessage.  Ownership passes to the
        // controller.  NULL when the payload has no queue form.  Default: UNIMPLEMENTED, NULL.
        MessageQueue::Data *(*makeControllerData)(const ObjControllerMessage &message);

        // caches cleared when the connection server connection opens -
        void (*clearResourceTypes)();       // ResourceTypeManager::clear
        void (*clearObjectAttributes)();    // ObjectAttributeManager::clear

        // ---- diagnostics -------------------------------------------------------------------------------------------------------------
        // CrashReportInformation::addDynamicText / removeDynamicText of the two status buffers "Cluster: ..." and "User: ..."
        // (GameNetwork::getClusterCrashText / getUserCrashText hand out the same buffers) and addStaticText ("Contact: %s\n", with a format)
        void (*addCrashDynamicText)(const char *buffer);
        void (*removeCrashDynamicText)(const char *buffer);
        void (*addCrashStaticText)(const char *text);

        // TaskConnection (constructor; calls its virtual send)
        // Creates the task connection to address:port.  Returns an opaque handle (NULL = could not).  Default: a TaskConnection.
        void *(*createTaskConnection)(const std::string &address, uint16_t port);
        void (*destroyTaskConnection)(void *handle);
        void (*sendTaskCommand)(void *handle, const GameNetworkMessage &command);
    };

    Hooks &hooks();
    void resetHooks();
    // log "UNIMPLEMENTED: <what>" once per distinct text (delegates to ClientObjectExternals::unimplemented)
    void unimplemented(const char *what);
}

#endif
