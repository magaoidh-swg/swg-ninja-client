// see Game.h
#include "DebugFlags.h"
#include "Game.h"
#include "NebulaManagerClient.h"

#include "Appearance.h"
#include "AsynchronousLoader.h"
#include "AsynchronousLoaderBindings.h"
#include "Audio.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CharacterLodManager.h"
#include "ClientCombatPlaybackManager.h"
#include "ClientCommandQueue.h"
#include "ClientCommandTables.h"
#include "CommandCppFuncs.h"
#include "ClientEffectManager.h"
#include "CellObject.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientRegionManager.h"
#include "ClientTerrainArrayPools.h"
#include "ResourceIconBinding.h"
#include "CoreDiag.h"
#include "CrashReportInformation.h"
#include "ConfigClientGame.h"
#include "CreatureObject.h"
#include "DraftSchematicManager.h"
#include "LocalMachineOptionManager.h"
#include "Emitter.h"
#include "GameNetwork.h"
#include "GameMemoryLimit.h"
#include "GameScheduler.h"
#include "LocalizationManager.h"
#include "LogicalAnimationTableTemplateList.h"
#include "MemoryManager.h"
#include "Message.h"
#include "MoodManagerClient.h"
#include "ObjectAudioAdapter.h"
#include "ShadowManager.h"
#include "ObjectAttributeManager.h"
#include "ObjectTemplateList.h"
#include "PlanetMapManagerClient.h"
#include "QuestJournalManager.h"
#include "QuestManager.h"
#include "PlayerCommandQueueHost.h"
#include "PlayerObject.h"
#include "PreloadedAssetHost.h"
#include "PreloadedAssetManager.h"
#include "MusicExternals.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"
#include "GroundScene.h"
#include "SkeletalAppearance2.h"
#include "TangibleObject.h"
#include "TextureRendererManager.h"
#include "Clock.h"
#include "ExitChain.h"
#include "ConfigFile.h"
#include "FileName.h"
#include "Fatal.h"
#include "IoWinManager.h"
#include "Log.h"
#include "NetworkScene.h"
#include "Object.h"
#include "Os.h"
#include "Report.h"
#include "RuntimeProbe.h"
#include "Scene.h"
#include "TerrainObject.h"
#include "clientGraphics/Graphics.h"

#include <cstring>

namespace
{
    Scene *s_scene = nullptr;
    bool s_singlePlayer = false;
    float s_networkTimer = 0.0f;
    const float kNetworkUpdateInterval = 0.05f;
    int s_installArgument = 0;
    bool s_done = false;
    Game::GameOptionChangedCallback s_gameOptionChangedCallback = nullptr;
    float s_spaceRadarRange = 2048.0f;
    bool s_installed = false;
    bool s_cleanupTimerEnabled = false;
    float s_cleanupTimer = 0.0f;                 // the seconds waited since the timer was started
    const float kCleanupTimerLimit = 30.0f;
    // the player path of the previous scene (stored by setScene)
    std::string s_lastLoginId;
    std::string s_lastClusterName;
    NetworkId s_lastNetworkId;
    int s_hudSceneType = 3;
    uint32_t s_gameFeatureBits = 0;
    uint32_t s_subscriptionFeatureBits = 0;
    int s_frameNumber = 0;
    void (*s_networkStatisticsUpdate)(float) = nullptr;   // CombatHud::NetStats::update, in the UI library
    float s_elapsedTime = 0.0f;                  // the seconds the game loop has run
    int s_sceneChangedCount = 0;
    std::string s_sceneId;
    std::string s_nonInstanceSceneId;
    Game::Hooks s_hooks = { nullptr, nullptr, nullptr, nullptr, nullptr };
    bool s_space = false;
    bool s_profanityFiltered = true;
    bool s_profanityOptionRegistered = false;    // the CurrentUserOption registration of Game::install is done once per process
    // the debug flag garbageCollectNextFrame (the bytes-allocated history and the numbers of the preload report line are below)
    bool s_garbageCollectNextFrame = false;
    // the other debug flags of Game::install (nothing here reads them; they only take their value from the configuration file, as in the original)
    bool s_reportNetworkTraffic = false;
    bool s_verifyGuardPatterns = false;
    bool s_verifyFreePatterns = false;
    bool s_useSpaceHudOnly = false;
    int s_garbageCollections = 0;
    unsigned long s_bytesAllocatedHistory[5] = { 0, 0, 0, 0, 0 };
    double s_lastPreloadSeconds = 0.0;
    double s_lastPreloadMegabytes = 0.0;
    // the Game emitter of the SCENE_CHANGED announcement (created by Game::install, released by Game::remove)
    MessageDispatch::Emitter *s_emitter = nullptr;

    bool isCellAccessAllowedHook(const CellProperty &cell) { return Game::isCellAccessAllowed(cell); }

    void removeMoodManagerClient() { MoodManagerClient::remove(); }
    void removeObjectAttributeManager() { ObjectAttributeManager::remove(); }
    void removePlanetMapManagerClient() { PlanetMapManagerClient::remove(); }
    void removeClientRegionManager() { ClientRegionManager::remove(); }
    void removeQuestJournalManager() { QuestJournalManager::remove(); }

    // brightness / contrast / gamma per scene kind, ground and space (Game::install reads the
    // [Graphics] options and falls back to the defaults: brightness 1.1 ground / 1.0 space, contrast 1.3 / 1.0, gamma 1.0)
    float s_groundBrightness = 1.1f, s_groundContrast = 1.3f, s_groundGamma = 1.0f;
    float s_spaceBrightness = 1.0f, s_spaceContrast = 1.0f, s_spaceGamma = 1.0f;

    const char *const kSetSceneWarnings[5] = { "Game::setScene with null terrain", "Game::setScene with null terrain appearance",
                                               "Game::setScene with null terrain appearance template", "Game::setScene with null terrain appearance template name",
                                               "Game::setScene with empty sceneId" };
    // the CRT's _strnicmp (the C locale path: A .. Z are folded to lower case) of "space_" and the first six characters of the id
    bool sceneIdIsSpace(const std::string &id)
    {
        const char *a = "space_";
        const char *b = id.c_str();
        for (int n = 6; n > 0; --n, ++a, ++b)
        {
            unsigned char ca = static_cast<unsigned char>(*a), cb = static_cast<unsigned char>(*b);
            if (ca == 0 || cb == 0)
                return ca == cb;
            if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca + 0x20);
            if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb + 0x20);
            if (ca != cb)
                return false;
        }
        return true;
    }

    // SkeletalAppearance2's "an attached wearable was destroyed" callback: dynamic_cast<TangibleObject *>(object) -> vtable +0x9c
    // (TangibleObject::doPostContainerChangeProcessing, slot 39)
    void containsDestroyedAttachmentWearable(Object &object)
    {
        if (TangibleObject *const tangible = dynamic_cast<TangibleObject *>(&object))
            tangible->doPostContainerChangeProcessing();
    }

    // DraftSchematicManager's Host: the Game / CreatureObject / PlayerObject / ClientCommandQueue calls of the manager
    struct DraftSchematicsChanged;                                          // tag of DraftSchematicManager::Messages::Changed (Transceiver)

    class GameDraftSchematicHost : public DraftSchematicManager::Host
    {
    public:
        const void *getPlayerCreature() override { return Game::getPlayerCreature(); }
        // dynamic_cast<CreatureObject *>(Game::getPlayer) -> getPlayerObject
        const void *getPlayerObject() override
        {
            CreatureObject *const creature = dynamic_cast<CreatureObject *>(Game::getPlayer());
            return creature ? creature->getPlayerObject() : nullptr;
        }
        // CreatureObject::getDraftSchematics: the PlayerObject's draft schematic vector (+0x2e4), or the function-static empty vector
        // when the creature has no PlayerObject.  The host calls the member instead of repeating it; without a creature (the
        // original calls through NULL) it answers an empty vector of its own.
        const DraftSchematicManager::PlayerDraftSchematics *getDraftSchematics(const void *playerCreature) override
        {
            static const DraftSchematicManager::PlayerDraftSchematics s_noCreature;
            return playerCreature ? &static_cast<const CreatureObject *>(playerCreature)->getDraftSchematics() : &s_noCreature;
        }
        void emitChanged(const void *playerCreature) override
        {
            m_changed.emitMessage(*static_cast<const CreatureObject *>(playerCreature));
        }
        // ClientCommandQueue::enqueueCommand(crc, NetworkId::cms_invalid, wide params)
        void enqueueCommand(uint32_t commandCrc, const std::string &params) override
        {
            ClientCommandQueue::enqueueCommand(commandCrc, NetworkId::cms_invalid, Unicode::narrowToWide(params.c_str()));
        }

    private:
        MessageDispatch::Transceiver<const CreatureObject &, DraftSchematicsChanged> m_changed;   // no listener yet: there is no crafting UI
    };

    GameDraftSchematicHost &draftSchematicHost()
    {
        static GameDraftSchematicHost *const host = new GameDraftSchematicHost;
        return *host;
    }

    // the three MessageDispatch callbacks DraftSchematicManager::install's caller connects (PlayerSetup, PlayerObject draft schematic
    // added / removed).  The original's PlayerSetup callback compares its argument with Game::getPlayerObject, the PlayerObject of the local player, so the PlayerSetup of the creature hands
    // over the creature's PlayerObject.
    class DraftSchematicCallback : public MessageDispatch::Callback
    {
    public:
        DraftSchematicCallback()
        {
            connect(*this, &DraftSchematicCallback::playerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
            connect(*this, &DraftSchematicCallback::added, static_cast<PlayerObject::Messages::DraftSchematicAdded *>(nullptr));
            connect(*this, &DraftSchematicCallback::removed, static_cast<PlayerObject::Messages::DraftSchematicRemoved *>(nullptr));
        }
        void playerSetup(const CreatureObject &creature) { DraftSchematicManager::onPlayerSetup(creature.getPlayerObject()); }
        void added(const PlayerObject::Messages::DraftSchematicChange &m) { DraftSchematicManager::onDraftSchematicAdded(m.player, m.schematic); }
        void removed(const PlayerObject::Messages::DraftSchematicChange &m) { DraftSchematicManager::onDraftSchematicRemoved(m.player, m.schematic); }
    };
    DraftSchematicCallback *s_draftSchematicCallback = nullptr;
    void removeDraftSchematicCallback() { delete s_draftSchematicCallback; s_draftSchematicCallback = nullptr; }

    // CharacterLodManager's manage-lod callback: every character except the player takes part in the planning
    bool isNotThePlayer(Object &object)
    {
        return &object != Game::getPlayer();
    }
}

void Game::install(const Data &data)
{
    // Done here: the singlePlayer flag, the done flag reset, the [Graphics] brightness / contrast / gamma statics, the exit chain
    // entries "Game::remove" and "Game::cleanupScene".
    // The five ClientGame debug flags are the first thing the original does after the InstallTimer (DebugFlags::registerFlag).
    DebugFlags::registerFlag(s_garbageCollectNextFrame, "ClientGame", "garbageCollectNextFrame");
    DebugFlags::registerFlag(s_reportNetworkTraffic, "ClientGame", "reportNetworkTraffic");
    DebugFlags::registerFlag(s_verifyGuardPatterns, "ClientGame", "verifyGuardPatterns");
    DebugFlags::registerFlag(s_verifyFreePatterns, "ClientGame", "verifyFreePatterns");
    DebugFlags::registerFlag(s_useSpaceHudOnly, "ClientGame", "useSpaceHudOnly");
    s_singlePlayer = data.singlePlayer;
    s_installArgument = data.installArgument;
    if (data.config)
    {
        // brightness = ConfigFile::getKeyFloat("Graphics", "brightness", the default) etc.; the default is asked while the space flag is still clear, so it is the ground value
        s_groundBrightness = data.config->getKeyFloat("Graphics", "brightness", 0, 1.1f);
        s_groundContrast = data.config->getKeyFloat("Graphics", "contrast", 0, 1.3f);
        s_groundGamma = data.config->getKeyFloat("Graphics", "gamma", 0, 1.0f);
    }
    s_done = false;
    s_installed = true;
    s_frameNumber = 0;
    s_elapsedTime = 0.0f;
    ExitChain::add(&Game::remove, "Game::remove", 0, false);

    if (!s_emitter)
        s_emitter = new MessageDispatch::Emitter;

    // the original copies ConfigClientGame's profanityFiltered into the profanity flag and registers it as a CurrentUserOption
    // ([ClientGame] profanityFiltered), right before MoodManagerClient::install
    s_profanityFiltered = ConfigClientGame::getProfanityFiltered();
    if (CurrentUserOptionManager::isInstalled() && !s_profanityOptionRegistered)
    {
        CurrentUserOptionManager::registerOption(s_profanityFiltered, "ClientGame", "profanityFiltered");
        s_profanityOptionRegistered = true;
    }

    // the manager installs of the original's Game::install that exist here, in their original order (the others are listed in the UNIMPLEMENTED lines below).
    // The datapad managers and QuestManager are installed here at their original places, before DraftSchematicManager /
    // ClientCommandQueue as in the original.
    if (LocalizationManager::isInstalled())
    {
        MoodManagerClient::install();                                       // the moods string table through LocalizationManager
        ExitChain::add(&removeMoodManagerClient, "MoodManagerClient::remove", 0, false);
    }
    else
        CoreDiag::unimplementedOnce("Game::install: MoodManagerClient::install skipped: LocalizationManager is not installed (SetupSharedGame got no TreeFile)");
    ObjectAttributeManager::install();
    ExitChain::add(&removeObjectAttributeManager, "ObjectAttributeManager::remove", 0, false);
    DraftSchematicManager::setHost(&draftSchematicHost());
    DraftSchematicManager::install();
    if (!s_draftSchematicCallback)
    {
        s_draftSchematicCallback = new DraftSchematicCallback;
        ExitChain::add(&removeDraftSchematicCallback, "DraftSchematicManager callbacks", 0, false);
    }
    ResourceIconBinding::install();                                         // ResourceIconManager with its engine provider: TreeFile / AppearanceTemplateList / SpriteAppearance / StaticShader
    // AuctionManagerClient::install needs its Host (AuctionManagerClientBinding: GameNetwork::send, TextManager::filterText,
    // CuiStringVariablesManager::process, CuiAuctionManager), which this library cannot link: the client application calls it right after Game::install
    // (CuiRuntime::run).
    PlanetMapManagerClient::install();
    ExitChain::add(&removePlanetMapManagerClient, "PlanetMapManagerClient::remove", 0, false);
    ClientRegionManager::install();
    ExitChain::add(&removeClientRegionManager, "ClientRegionManager::remove", 0, false);
    QuestJournalManager::install();
    ExitChain::add(&removeQuestJournalManager, "QuestJournalManager::remove", 0, false);
    if (!QuestManager::isInstalled())
        QuestManager::install();                                            // adds its own exit chain entry
    // the client command functions (87 registrations, 80 functions; the ones that need packages that do not exist yet log
    // UNIMPLEMENTED when they run) and the network link of the command queue (the original ClientCommandQueue calls PlayerCreatureController directly; here the
    // PlayerCommandQueueHost is its Host)
    if (!CommandCppFuncs::isInstalled())
        CommandCppFuncs::install();
    if (!ClientCommandQueue::isInstalled())
        ClientCommandQueue::install();
    PlayerCommandQueueHost::install();
    if (!ClientCombatPlaybackManager::isInstalled())
        ClientCombatPlaybackManager::install("combat/combat_manager.iff");  // the file system is set by SetupClientGame::installFileAccess
    SkeletalAppearance2::setContainsDestroyedAttachmentWearableCallback(&containsDestroyedAttachmentWearable);
    CellProperty::setAccessAllowedHookFunction(&isCellAccessAllowedHook);
    ExitChain::add(&Game::cleanupScene, "Game::cleanupScene", 0, false);
    // after CuiManager::install (which the application runs after this function, see CuiRuntime): the asynchronous loader
    // with misc/asynchronous_loader_data_<major shader version>.iff and the seven extensions it reads ahead (mgn pal dds vsh psh eft sht)
    AsynchronousLoaderBindings::install(Graphics::getShaderCapability());
    CharacterLodManager::setManageLodCallback(&isNotThePlayer);            // after the CuiManager / loader steps in the original
    // the rest of the original's Game::install is done elsewhere: GameNetwork::install (GameNetworkBindings::install), CuiManager::install and the
    // Splash / Backdrop pages (CuiRuntime, right after this function), the look-at target query (CreatureController::install), the typed SceneChanged
    // Transceiver (announceSceneChanged).  What is left is the other branch of the function: with [ClientGame] testIoWin set the original builds one of eight test windows
    // (TestIoWin, ShadowVolumeTest, DynamicNormalMapTest, TimeOfDayTest, JgrillsTest, LodShaderTest, SetTextureTest, WaterTest, SplitMeshTest) instead of the managers.
    if (data.config && !data.config->getKeyString("ClientGame", "testIoWin", 0, "").empty())
        CoreDiag::unimplementedOnce("Game::install: [ClientGame] testIoWin is set; the test IoWins are not reconstructed, the game starts as usual");
    // Game::preloadAssets, the last step of the game branch: PreloadedAssetManager::install with the production host
    if (data.config)
        preloadAssets(*data.config);
}

// the exit chain entry "Game::remove"; the Game emitter is released here
void Game::remove()
{
    // DebugFlags::unregisterFlag for four of the five flags of install, in this order; the original does not unregister
    // reportNetworkTraffic
    DebugFlags::unregisterFlag(s_garbageCollectNextFrame);
    DebugFlags::unregisterFlag(s_verifyGuardPatterns);
    DebugFlags::unregisterFlag(s_verifyFreePatterns);
    DebugFlags::unregisterFlag(s_useSpaceHudOnly);
    s_installed = false;
    s_scene = nullptr;
    delete s_emitter;
    s_emitter = nullptr;
}

bool Game::isInstalled() { return s_installed; }

void Game::setHooks(const Hooks &hooks) { s_hooks = hooks; }
void Game::setNetworkStatisticsUpdate(void (*update)(float frameTime)) { s_networkStatisticsUpdate = update; }
Game::Hooks &Game::hooks() { return s_hooks; }

void Game::setDone() { s_done = true; }

// Os::wasQuitRequested while the game is not done and Os is installed, else true
bool Game::isDone()
{
    if (!s_done && Os::isInstalled())
        return Os::wasQuitRequested();
    return true;
}

// Game::install with default data, the frame number cleared, then runGameLoopOnce with four zero arguments until isDone
void Game::run()
{
    Data data;
    install(data);
    s_frameNumber = 0;
    while (!isDone())
        runGameLoopOnce(false, nullptr, 0, 0);
}

void Game::runGameLoopOnce(bool presentToWindow, void *window, int width, int height)
{
    const bool keepGoing = Os::update();                                    // FPU control word, window message pump, Clock::update
    // [u] the statistics strings "MainLoop %d" / "UpTime %d" and the profiler hook (an empty function in the retail binary)
    const float elapsedTime = Clock::frameTime();
    // the five bytes-allocated slots move down one and the newest is MemoryManager::getCurrentNumberOfBytesAllocated; the
    // "BytesAllocated %d %d %d %d %d" string they are formatted into (a debug display buffer) is not kept.  Then the memory limit collection.
    for (int i = 0; i < 4; ++i)
        s_bytesAllocatedHistory[i] = s_bytesAllocatedHistory[i + 1];
    s_bytesAllocatedHistory[4] = MemoryManager::getCurrentNumberOfBytesAllocated();
    garbageCollect(false);
    // The scene cleanup timer: once the 30 seconds started by scheduleSceneCleanup have passed the cluster is
    // disconnected and the scene is cleaned up; the check precedes the Os::update result test as in the original
    if (s_cleanupTimerEnabled)
    {
        s_cleanupTimer += elapsedTime;
        if (kCleanupTimerLimit <= s_cleanupTimer)
        {
            s_cleanupTimer = 0.0f;
            if (s_hooks.disconnectFromCluster)
                s_hooks.disconnectFromCluster();                            // GameNetwork::disconnectConnectionServer + the cluster state reset
            cleanupScene();
        }
    }
    // the callbacks of the requests the asynchronous loader finished (every frame, before the Os::update result test)
    if (AsynchronousLoader::isInstalled())
        AsynchronousLoader::processCallbacks();

    if (!keepGoing)
    {
        s_done = true;
        return;
    }
    if (GameScheduler::isInstalled())
        GameScheduler::alter(elapsedTime);                                  // installed by SetupSharedGame when useGameScheduler, as SwgClient sets it
    if (s_hooks.inputUpdate)
        s_hooks.inputUpdate();                                              // DirectInput::update
    // the network timer adds up the frame time; once it reaches 0.05 seconds it is cleared and GameNetwork::update
    // runs (NetworkHandler::update / dispatch, the connection server end of frame and lag probe).  The network is the application's (GameNetworkBindings).
    s_networkTimer += elapsedTime;
    if (kNetworkUpdateInterval <= s_networkTimer)
    {
        s_networkTimer = 0.0f;
        if (GameNetwork::isInstalled())
            GameNetwork::update();
    }
    ClientCommandQueue::update(elapsedTime);
    if (ObjectAttributeManager::isInstalled())
        ObjectAttributeManager::update(elapsedTime);                        // Game::install always installs it
    ClientWaypointObject::update(elapsedTime);                              // the waypoints active on another planet go off, once a second
    DraftSchematicManager::update(elapsedTime);                             // the batched requestDraftSlotsBatch / requestResourceWeightsBatch commands
    if (s_hooks.beforeScene)
        s_hooks.beforeScene(elapsedTime);
    IoWinManager::processEvents(elapsedTime);
    // [u] the display mode change handling
    if (s_hooks.uiUpdate)
        s_hooks.uiUpdate(elapsedTime);                                      // CuiManager::update
    if (ClientEffectManager::isInstalled())
        ClientEffectManager::sendHeartbeat(elapsedTime);                    // installed by SetupClientGame; the original always has it
    // Audio::alter(elapsedTime, listener): the listener is the current camera of the GroundScene (dynamic_cast), else NULL.
    // the Object reaches clientAudio as its ObjectAudioAdapter (ObjectAudio::alter also drops the adapters of destroyed objects first)
    ObjectAudio::alter(elapsedTime, getCamera());
    if (TextureRendererManager::isInstalled())
        TextureRendererManager::alter(elapsedTime);                         // the queued texture renderers bake

    if (!isDone())
    {
        Object::setDisallowObjectDelete(true);
        Graphics::update(elapsedTime);
        Graphics::beginScene();
        Appearance::beginNewFrame();
        IoWinManager::draw();
        Object::setDisallowObjectDelete(false);
        Graphics::endScene();
        if (s_hooks.afterDraw)
            s_hooks.afterDraw();
        if (!presentToWindow)
            Graphics::present();
        else
            Graphics::present(static_cast<HWND>(window), width, height);
    }
    AppearanceTemplateList::update(elapsedTime);
    if (s_networkStatisticsUpdate)
        s_networkStatisticsUpdate(elapsedTime);                             // once a second statistics: the NetStatus window's bandwidth
    Clock::limitFrameRate();
    s_elapsedTime += elapsedTime;                                           // the frame time
    ++s_frameNumber;
    // the "[perf]" run time probe (diagnostics, no original counterpart; nothing happens unless a sample is due)
    RuntimeProbe::endFrame(elapsedTime);
}

// the scene is told to go away (vtable slot 3: Scene::quit sets its "is over" byte, the scene's next processEvent answers IOR_BlockKillMe
// and the IoWinManager drops it) and setScene(NULL) runs
void Game::cleanupScene()
{
    if (s_scene)
    {
        s_scene->quit();
        setScene(nullptr);
    }
}

const char *Game::getSetSceneWarningText(int index) { return (index >= 0 && index < 5) ? kSetSceneWarnings[index] : ""; }
const char *Game::getSceneChangedMessageName() { return "Game::SCENE_CHANGED"; }
bool Game::isSpaceSceneId(const std::string &sceneId) { return sceneIdIsSpace(sceneId); }
float Game::getBrightness() { return s_space ? s_spaceBrightness : s_groundBrightness; }
float Game::getContrast() { return s_space ? s_spaceContrast : s_groundContrast; }
float Game::getGamma() { return s_space ? s_spaceGamma : s_groundGamma; }
float Game::getDefaultBrightness() { return s_space ? 1.0f : 1.1f; }
float Game::getDefaultContrast() { return s_space ? 1.0f : 1.3f; }
float Game::getDefaultGamma() { return 1.0f; }
void Game::setSpace(bool space) { s_space = space; }

void Game::setBrightnessContrastGammaStatics(bool space, float brightness, float contrast, float gamma)
{
    if (space)
    {
        s_spaceBrightness = brightness;
        s_spaceContrast = contrast;
        s_spaceGamma = gamma;
    }
    else
    {
        s_groundBrightness = brightness;
        s_groundContrast = contrast;
        s_groundGamma = gamma;
    }
}

Scene *Game::getScene() { return s_scene; }
bool Game::hasScene() { return s_scene != nullptr; }
bool Game::getSinglePlayer() { return s_singlePlayer; }
void Game::setSinglePlayer(bool singlePlayer) { s_singlePlayer = singlePlayer; }   // the original stores the flag directly (SwgCuiLoginScreen ...)
int Game::getInstallArgument() { return s_installArgument; }
int Game::getFrameNumber() { return s_frameNumber; }
float Game::getElapsedTime() { return s_elapsedTime; }
int Game::getSceneChangedCount() { return s_sceneChangedCount; }
bool Game::isSpace() { return s_space; }
const std::string &Game::getSceneId() { return s_sceneId; }

// dynamic_cast<NetworkScene *>(ms_scene) ? scene->m_player : NULL
Object *Game::getPlayer()
{
    NetworkScene *const scene = dynamic_cast<NetworkScene *>(s_scene);
    return scene ? scene->getPlayer() : nullptr;
}

CreatureObject *Game::getPlayerCreature()
{
    NetworkScene *const scene = dynamic_cast<NetworkScene *>(s_scene);
    Object *const player = scene ? scene->getPlayer() : nullptr;              // NetworkScene +0x1c
    if (player && player->getObjectType() == 0x53434f54)                    // 'SCOT'
    {
        ClientObject *const clientObject = player->asClientObject();        // vtable +0x44
        if (clientObject)
            return clientObject->asCreatureObject();                        // vtable +0x60
    }
    return nullptr;
}

// dynamic_cast<CreatureObject *>(getPlayer) -> CreatureObject::getPlayerObject, else NULL
PlayerObject *Game::getPlayerObject()
{
    CreatureObject *const creature = dynamic_cast<CreatureObject *>(getPlayer());
    return creature ? creature->getPlayerObject() : nullptr;
}

Object *Game::getCamera()
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene ? scene->getCurrentCamera() : nullptr;
}

MessageQueue *Game::getGameMessageQueue()
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene ? scene->getMessageQueue() : nullptr;
}

InputMap *Game::getGameInputMap()
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene ? scene->getGroundInputMap() : nullptr;                    // +0x4c
}

Object *Game::getSceneCamera()
{
    GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene ? scene->getCurrentCamera() : nullptr;
}

bool Game::isViewFirstPerson()
{
    const GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene && scene->cameraSteersPlayer();
}

bool Game::isFreeCameraActive()
{
    const GroundScene *const scene = dynamic_cast<GroundScene *>(s_scene);
    return scene && scene->getCurrentCameraIndex() == 3;
}

void Game::setGameOptionChangedCallback(GameOptionChangedCallback callback)
{
    s_gameOptionChangedCallback = callback;
}

Game::GameOptionChangedCallback Game::getGameOptionChangedCallback()
{
    return s_gameOptionChangedCallback;
}

void Game::gameOptionChanged()
{
    if (s_gameOptionChangedCallback)
        s_gameOptionChangedCallback();
}

void Game::setSpaceRadarRange(float range)
{
    s_spaceRadarRange = range;
}

float Game::getSpaceRadarRange()
{
    return s_spaceRadarRange;
}

void Game::setScene(Scene *scene)
{
    if (s_scene == scene)
        return;
    s_cleanupTimerEnabled = false;
    if (s_scene)
    {
        // the player path of the scene that is being left is stored in the statics (getPlayerPath writes
        // them directly; its result and the player name temporary are dropped), so the next scene can tell whether the same character comes back
        Unicode::String playerName;
        getPlayerPath(s_lastLoginId, s_lastClusterName, playerName, s_lastNetworkId);
    }
    s_scene = scene;
    // the original clears the ClientCommandQueue here when scene is NULL (the command queue forgets the scene)
    TerrainObject *const terrain = TerrainObject::getInstance();
    s_sceneId.clear();                                                      // the first assignment resets the vector
    if (s_scene)
    {
        if (!terrain)
            Warning(kSetSceneWarnings[0]);
        else
        {
            const AppearanceTemplate *const terrainTemplate = terrain->getAppearance() ? terrain->getAppearance()->getAppearanceTemplate() : nullptr;
            const std::string terrainName = terrainTemplate && terrainTemplate->getName() ? terrainTemplate->getName() : "";   // the terrain appearance template's name
            if (terrainName.empty())
                Warning(kSetSceneWarnings[3]);
            else
            {
                char buffer[256];
                std::strncpy(buffer, terrainName.c_str(), sizeof(buffer) - 1);
                buffer[sizeof(buffer) - 1] = 0;
                FileName::stripPathAndExt(buffer, static_cast<int>(sizeof(buffer)));   // path and extension stripped
                s_sceneId = buffer;
            }
        }
        if (s_sceneId.empty())
            Warning(kSetSceneWarnings[4]);
    }
    s_nonInstanceSceneId = getNonInstanceSceneId(s_sceneId);
    s_space = sceneIdIsSpace(s_sceneId);
    // NebulaManagerClient::loadScene (the nebulas of a "space_" scene id; any other id clears them); the client region and planet map
    // managers follow the scene through the SCENE_CHANGED message below
    NebulaManagerClient::loadScene(s_sceneId);
    Log::write("Game::setScene: the command table holds %d commands", ClientCommandTables::load(s_space));       // before it nobody loaded the command tables: every command had hash 0
    Graphics::setBrightnessContrastGamma(getBrightness(), getContrast(), getGamma());
    ShadowManager::setAllowed(!s_space);                                    // no shadows in space scenes (the appearances ask the ShadowManager)

    announceSceneChanged();
}

// the SCENE_CHANGED announcement.  First MessageDispatch: MessageBase("Game::SCENE_CHANGED") (the literal is "EGame::SCENE_CHANGED" + 1)
// emitted by the Game emitter; ClientRegionManager, PlanetMapManagerClient and SwgCuiManager listen to it.  Then the typed Transceiver
// Game::Messages::SceneChanged with true, and the receivers added / removed meanwhile (no typed receiver exists yet).  The original ends with
// updateHudSceneType (the scene kind of the interface) and InputActivityManager::setInactive(IoWinManager::isInactive) (IoWinManager has no inactive query yet).
void Game::announceSceneChanged()
{
    if (s_emitter)
    {
        const MessageDispatch::MessageBase message("Game::SCENE_CHANGED");
        s_emitter->emitMessage(message);
    }
    {
        // the typed Transceiver Game::Messages::SceneChanged with true, after the MessageBase
        static MessageDispatch::Transceiver<const bool &, Game::Messages::SceneChanged> *const transceiver = new MessageDispatch::Transceiver<const bool &, Game::Messages::SceneChanged>;
        transceiver->emitMessage(true);
    }
    Log::write("Game::setScene: scene id '%s', SCENE_CHANGED emitted: %s", s_sceneId.c_str(), s_emitter ? "yes" : "no (Game not installed)");
    ++s_sceneChangedCount;
    updateHudSceneType();
}

// 3 before the first announcement, 2 after invalidateHudSceneType, else 0 ground / 1 space
int Game::getHudSceneType() { return s_hudSceneType; }

// the scene kind of the interface is remembered; with a scene the audio fall off power follows it (Audio::setSoundFallOffPower: 5 for space, 3)
void Game::updateHudSceneType()
{
    s_hudSceneType = isSpaceInterface() ? 1 : 0;
    if (s_scene)
        Audio::setSoundFallOffPower((s_hudSceneType != 0) * 2 + 3);
}

void Game::invalidateHudSceneType() { s_hudSceneType = 2; }


// ======================================================================================================================================================
// the player path, the scene kind of the interface and the scene cleanup timer
// ======================================================================================================================================================

bool Game::getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &networkId)
{
    NetworkScene *const scene = dynamic_cast<NetworkScene *>(s_scene);      // the player of the NetworkScene (+0x1c)
    Object *const player = scene ? scene->getPlayer() : nullptr;
    if (!player)
        return false;
    networkId = player->getNetworkId();
    loginId = GameNetwork::isInstalled() ? GameNetwork::getUserName() : std::string();
    if (loginId.empty())
        loginId = "default_temporary";
    if (!s_singlePlayer)
    {
        clusterName = GameNetwork::isInstalled() ? GameNetwork::getCentralServerName() : std::string();
        if (clusterName.empty() && &clusterName != &s_lastClusterName)
            clusterName = s_lastClusterName;                                // the cluster of the previous character
    }
    else
        clusterName = "single_player";
    if (ClientObject *const clientObject = player->asClientObject())
        playerName = clientObject->getLocalizedName();
    else
        playerName.clear();
    return true;
}

void Game::getLastPlayerPath(std::string &loginId, std::string &clusterName, NetworkId &networkId)
{
    networkId = s_lastNetworkId;
    loginId = s_lastLoginId;
    clusterName = s_lastClusterName;
}

void Game::setLastPlayerPathForTesting(const std::string &loginId, const std::string &clusterName, const NetworkId &networkId)
{
    s_lastLoginId = loginId;
    s_lastClusterName = clusterName;
    s_lastNetworkId = networkId;
}

bool Game::isSameCharacterAsLast()
{
    std::string loginId;
    std::string clusterName;
    Unicode::String playerName;
    NetworkId networkId;
    if (!getPlayerPath(loginId, clusterName, playerName, networkId))
        return false;
    return networkId == s_lastNetworkId && clusterName == s_lastClusterName && loginId == s_lastLoginId;
}

bool Game::isSceneLoading()
{
    const GroundScene *const ground = dynamic_cast<const GroundScene *>(s_scene);
    return ground && ground->isLoading();                                   // GroundScene +0xa3
}

bool Game::isSpaceInterface()
{
    if (isSceneLoading())
        return s_space;
    const CreatureObject *const creature = getPlayerCreature();
    if (!creature || creature->getSeatType() == 0)                          // CreatureObject +0x990
        return false;
    const GroundScene *const ground = dynamic_cast<const GroundScene *>(s_scene);
    if (!ground)
        return true;
    const int camera = ground->getCurrentCameraIndex();
    return camera != 3 && camera != 5;
}

bool Game::isProfanityFiltered() { return s_profanityFiltered; }
void Game::setProfanityFiltered(bool filtered) { s_profanityFiltered = filtered; }

float Game::getTargetingRange()
{
    return isSpaceInterface() ? ConfigClientGame::getTargetingRangeSpace() : ConfigClientGame::getTargetingRangeGround();
}

// The ConfigClientGame value that the original tests here is written once, with 0, by ConfigClientGame::install: the timer is never blocked here.
void Game::scheduleSceneCleanup()
{
    s_cleanupTimerEnabled = true;
    // the limit is the constant kCleanupTimerLimit (30.0f); s_cleanupTimer, the elapsed seconds, keeps its value as in the original (setScene clears the enable flag)
}

bool Game::isSceneCleanupScheduled() { return s_cleanupTimerEnabled; }
float Game::getSceneCleanupTimer() { return s_cleanupTimer; }

// the bits (written in base 2, _ultoa) also go into the crash report as the static lines "GameFeatureBits: %s\n" and
// "SubscriptionFeatureBits: %s\n" (CrashReportInformation::addStaticText)
void Game::setGameFeatureBits(uint32_t bits)
{
    char text[40];
    _ultoa(bits, text, 2);
    CrashReportInformation::addStaticText("GameFeatureBits: %s\n", text);
    s_gameFeatureBits = bits;
}
uint32_t Game::getGameFeatureBits() { return s_gameFeatureBits; }
void Game::setSubscriptionFeatureBits(uint32_t bits)
{
    char text[40];
    _ultoa(bits, text, 2);
    CrashReportInformation::addStaticText("SubscriptionFeatureBits: %s\n", text);
    s_subscriptionFeatureBits = bits;
}
uint32_t Game::getSubscriptionFeatureBits() { return s_subscriptionFeatureBits; }

bool Game::isCellAccessAllowed(const CellProperty &cell)
{
    if (const CreatureObject *const creature = getPlayerCreature())
        if (creature->hasState(0x1b))
            return false;
    if (&cell != CellProperty::getWorldCellProperty())
    {
        // the original reads the byte at +0x29c of the cell's owner object (CellObject::m_isPublic)
        if (const CellObject *const owner = dynamic_cast<const CellObject *>(&cell.getOwner()))
            return owner->isPublic();
    }
    return true;
}

void Game::preloadAssets(const ConfigFile &config)
{
    if (config.getKeyBool("ClientGame", "disablePreloadedAssetManager", 0, false))
        return;
    // the template lists, the TreeFile and the loader the original's install calls directly are the production host's
    PreloadedAssetHost::install(config);
    // the MemoryManager byte counter is read before the clock and after it, as in the original
    const unsigned long bytesBefore = MemoryManager::getCurrentNumberOfBytesAllocated();
    const int64_t before = Clock::timeMs();
    PreloadedAssetManager::install();
    const int64_t after = Clock::timeMs();
    const unsigned long bytesAfter = MemoryManager::getCurrentNumberOfBytesAllocated();
    // GameMusicManager::install keeps its sound templates in the manager's sound template list
    MusicExternals::audio().preloadAssetSoundTemplate = &PreloadedAssetHost::addSoundTemplate;
    if (!MemoryManager::isCounting())
        CoreDiag::unimplementedOnce("Game::preloadAssets: this program does not link the counting operator new (swg_shared_memory_operator_new): the MemoryManager "
                                    "byte counter stays 0 and the report line shows 0.00 MB");
    Report::setFlags(2);
    // (bytes after - before) * 2^-20 and (the unsigned millisecond difference) * 0.001f,
    // each rounded to the x87 precision control and stored as a double (GameMemoryLimit.h)
    s_lastPreloadSeconds = GameMemoryLimit::getPreloadSeconds(static_cast<uint32_t>(before), static_cast<uint32_t>(after));
    s_lastPreloadMegabytes = GameMemoryLimit::getPreloadMegabytes(static_cast<int>(bytesBefore), static_cast<int>(bytesAfter));
    Report::printf("Preloading took [%.2f] seconds and increased memory usage by [%.2f] MB.\n", s_lastPreloadSeconds, s_lastPreloadMegabytes);
}

double Game::getLastPreloadSeconds() { return s_lastPreloadSeconds; }
double Game::getLastPreloadMegabytes() { return s_lastPreloadMegabytes; }

void Game::garbageCollect(bool force)
{
    const int bytesAllocated = static_cast<int>(MemoryManager::getCurrentNumberOfBytesAllocated());
    const int limitMegabytes = MemoryManager::getLimit();
    if (s_garbageCollectNextFrame || force || GameMemoryLimit::isCollectionDue(bytesAllocated, limitMegabytes))
    {
        s_garbageCollectNextFrame = false;
        ++s_garbageCollections;
        ObjectTemplateList::garbageCollect();                               // DataResourceList<ObjectTemplate>: every loaded template's slot 4
        AppearanceTemplateList::garbageCollect();
        ClientTerrainArrayPools::garbageCollect();
        LogicalAnimationTableTemplateList::garbageCollect();
    }
}

void Game::setGarbageCollectNextFrame(bool collect) { s_garbageCollectNextFrame = collect; }
bool Game::getGarbageCollectNextFrame() { return s_garbageCollectNextFrame; }
int Game::getGarbageCollectionCount() { return s_garbageCollections; }

void Game::getBytesAllocatedHistory(unsigned long history[5])
{
    for (int i = 0; i < 5; ++i)
        history[i] = s_bytesAllocatedHistory[i];
}

// a scene id that contains "_2" loses its last two characters (the second instance of a planet is the planet)
std::string Game::getNonInstanceSceneId(const std::string &sceneId)
{
    if (sceneId.find("_2") != std::string::npos && sceneId.size() >= 2)
        return sceneId.substr(0, sceneId.size() - 2);
    return sceneId;
}

const std::string &Game::getNonInstanceSceneId() { return s_nonInstanceSceneId; }
