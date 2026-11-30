// GameNetworkBindings.cpp -- see GameNetworkBindings.h.
#include "GameNetworkBindings.h"

#include "ClientGameNetworkConnection.h"
#include "ConfigFile.h"
#include "ControllerWireBridge.h"
#include "DatapadExternals.h"
#include "DebugHeapCheck.h"
#include "Game.h"
#include "GameMessageRouter.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GroundSceneMessages.h"
#include "GroundScene.h"
#include "InputActivityManager.h"
#include "Log.h"
#include "NetworkHandler.h"
#include "RuntimeProbe.h"
#include "ObjectAttributeManager.h"
#include "SetupSharedNetwork.h"
#include "WalkSeams.h"

namespace
{
    bool s_installed = false;
    const ConfigFile *s_config = 0;

    // ConfigFile::getKeyInt("Station", "stationId", 0) read by the GameNetwork constructor
    int configuredStationId() { return s_config ? s_config->getKeyInt("Station", "stationId", 0, 0) : 0; }

    // connection server opened: the attribute cache is dropped
    void clearObjectAttributes()
    {
        if (ObjectAttributeManager::isInstalled())
            ObjectAttributeManager::reset();
    }

    // the payload of a received ObjControllerMessage as the queue data the controller takes
    MessageQueue::Data *makeControllerData(const ObjControllerMessage &message) { return ControllerWireBridge::makeQueueData(message); }

    // ControllerWireBridge's sink: ClientController::sendControllerMessage hands the built message to GameNetwork::send
    void sendControllerMessage(const ObjControllerMessage &message, bool reliable) { GameNetwork::send(message, reliable); }

    // InputActivityManager's Host: the connection server test and GameNetwork::send
    class InputActivityHost : public InputActivityManager::Host
    {
    public:
        virtual bool hasConnectionServerConnection() { return GameNetwork::getConnectionServerConnection() != 0; }
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) { GameNetwork::send(message, reliable); }
    };
    InputActivityHost s_inputActivityHost;

    // the sink of GameMessageRouter: the object stream store of one connection server session
    class LiveWorldSink : public WorldSink
    {
    public:
        virtual void handleMessage(const uint8_t *data, size_t size) { m_store.handleMessage(data, size); }   // never throws
        virtual std::vector<std::string> handledNames() const { return m_store.handledNames(); }
        virtual std::vector<std::string> parseOnlyNames() const { return m_store.parseOnlyNames(); }
        GroundSceneMessages m_store;
    };
    WorldSink *makeWorldSink() { return new LiveWorldSink; }

    // GroundScene::init connects the original object-stream receiver.
    // Between scenes it is not listening, including after logout while another
    // connection is opening. In particular, no object can register a building
    // footprint with the terrain after the old terrain has been destroyed.
    bool hasGroundScene() { return dynamic_cast<GroundScene *>(Game::getScene()) != 0; }

    // the time of the last leaveGroundScene (diagnostics)
    double s_lastLeaveMs = 0.0;
    double s_lastResetWorldMs = 0.0;
}

void GameNetworkBindings::install(const ConfigFile &config)
{
    if (s_installed)
        return;
    s_config = &config;

    // WinMain: SetupSharedNetwork::install with the client setup data (clock sync delay 45000)
    if (!SetupSharedNetwork::isInstalled())
    {
        SetupSharedNetwork::SetupData data;
        SetupSharedNetwork::getDefaultClientSetupData(data);
        SetupSharedNetwork::install(config, data);
    }

    GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
    hooks.config = GameNetworkConfig::fromConfigFile(config);
    hooks.getConfiguredStationId = &configuredStationId;
    hooks.clearObjectAttributes = &clearObjectAttributes;
    hooks.makeControllerData = &makeControllerData;
    // The hooks left on their defaults: leaveGroundScene / createGroundScene (the application binds them: it owns the file system and the CUI), clearResourceTypes,
    // the crash report text hooks (UNIMPLEMENTED when reached; the task connection hooks are the real TaskConnection)

    NetworkHandler::install();
    ClientGameNetworkConnection::install();
    GameNetwork::install();
    // the configured login id and password were the GameNetwork's initial user name and password; the seam copies are dropped
    hooks.config.loginClientId.assign(hooks.config.loginClientId.size(), '\0');
    hooks.config.loginClientId.clear();
    hooks.config.loginClientPassword.assign(hooks.config.loginClientPassword.size(), '\0');
    hooks.config.loginClientPassword.clear();

    GameMessageRouter::install(&makeWorldSink);     // the object stream (GroundScene::receiveMessage) over MessageDispatch
    // This sink also dispatches chat, permissions and other manager messages,
    // whose original listeners do not belong to GroundScene; do not gate them.
    GameMessageRouter::setWorldActivePredicate(&hasGroundScene, GameMessageRouter::sceneObjectMessageNames());

    // GameNetwork::send seams
    DatapadExternals::hooks().sendGameMessage = &GameNetwork::send;
    WalkSeams::bindNetwork(&sendControllerMessage, &GameNetwork::getServerSyncStampLong);
    InputActivityManager::setHost(&s_inputActivityHost);
    if (!InputActivityManager::isInstalled())
        InputActivityManager::install();

    s_installed = true;
}

bool GameNetworkBindings::isInstalled() { return s_installed; }

GroundSceneMessages *GameNetworkBindings::world()
{
    LiveWorldSink *const sink = dynamic_cast<LiveWorldSink *>(GameMessageRouter::world());
    return sink ? &sink->m_store : 0;
}

// the first half: dynamic_cast<GroundScene *>(Game::getScene), IoWin::close, the deleting destructor, setAcceptSceneCommand(true)
// done by GameNetwork::startScene from the result
bool GameNetworkBindings::leaveGroundScene()
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (!scene)
        return false;
    const double start = RuntimeProbe::wallClockMilliseconds();                                               // the stall of a scene change is measured (diagnostics)
    RuntimeProbe::checkpoint("before the scene teardown");
    RuntimeProbe::beginProfile("scene teardown (GameNetwork::startScene: ~GroundScene + the object stream store reset)");
    DebugHeapCheck::beginTeardown("GameNetwork::startScene: the old ground scene");   // SWG_DEBUG_HEAP_CHECK only
    scene->close();      // off the IoWinManager stack (a quit scene would delete itself here; a scene that was quit is no longer the game's scene)
    delete scene;        // ~GroundScene: Game::setScene(0), the player, the cameras, ClientWorld::remove
    DebugHeapCheck::endTeardown("GameNetwork::startScene: the old ground scene");
    const double deleted = RuntimeProbe::wallClockMilliseconds();
    if (GameMessageRouter::isInstalled())
        GameMessageRouter::resetWorld();   // reconstruction: the store's records and pending (not yet in the world) objects belong to the scene that is gone
    const double end = RuntimeProbe::wallClockMilliseconds();
    RuntimeProbe::endProfile();
    s_lastLeaveMs = end - start;
    s_lastResetWorldMs = end - deleted;
    Log::write("GameNetwork::startScene: the old ground scene was left in %.0f ms (~GroundScene %.0f ms, the object stream store reset %.0f ms)", end - start,
               deleted - start, end - deleted);
    return true;
}

double GameNetworkBindings::getLastLeaveMilliseconds() { return s_lastLeaveMs; }
double GameNetworkBindings::getLastResetWorldMilliseconds() { return s_lastResetWorldMs; }
