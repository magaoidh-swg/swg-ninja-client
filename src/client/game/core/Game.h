// Game.h -- Game: install, remove, cleanupScene, setDone, isDone, run, runGameLoopOnce, setScene, getPlayer, getPlayerCreature, getCamera, isSpace and
// the scene changed announcement.  Game::install also runs ClientCommandQueue::install and ClientCombatPlaybackManager::install and registers the
// SkeletalAppearance2 and CharacterLodManager callbacks.
//
// run (the callMainFunction target): Game::install(0); frame counter := 0; while (!isDone) runGameLoopOnce(false, 0, 0, 0).
// runGameLoopOnce follows the order of the original; the steps marked [x] are done here, [h] are host hooks (the subsystem is another library's or the
// input layer's), [u] are UNIMPLEMENTED:
//   [x] Os::update (FPU control word, message pump, Clock)  [u] Os::getNumberOfUpdates stat strings ("MainLoop %d", "UpTime %d")
//   [x] Clock::frameTime  [x] the five bytes-allocated history slots (MemoryManager)
//   [u] the "BytesAllocated %d %d %d %d %d" report string (a debug display buffer)
//   [x] the memory limit garbage collection (ObjectTemplateList, AppearanceTemplateList, ClientTerrainArrayPools,
//       LogicalAnimationTableTemplateList once the MemoryManager holds more than 9/10 of its limit; GameMemoryLimit.h)
//   [x] the scene cleanup timer check ([h] the cluster disconnect)  [x] the asynchronous loader pump
//   [x] Os::update false -> done flag set, iteration ends  [x] GameScheduler::alter
//   [h] DirectInput::update (input update hook)  [x] GameNetwork::update, every 0.05 seconds  [x] ClientCommandQueue::update
//   [x] ObjectAttributeManager::update, ClientWaypointObject::update, DraftSchematicManager::update
//   [x] IoWinManager::processEvents (the GroundScene runs its update here: ClientWorld::update etc.)
//   [u] the display mode change detection  [h] CuiManager::update (the UI is another library)
//   [x] ClientEffectManager::sendHeartbeat  [x] the audio listener update through ObjectAudio::alter  [x] TextureRendererManager::alter
//   [x] if the game is not done: Object::setDisallowObjectDelete(true); Graphics::update; Graphics::beginScene; Appearance::beginNewFrame;
//       IoWinManager::draw; setDisallowObjectDelete(false); Graphics::endScene; Graphics::present (or the window
//       flavour when the first argument is set)
//   [x] AppearanceTemplateList::update  [h] the network statistics  [x] Clock::limitFrameRate  frame counters
#ifndef SWG_CLIENT_GAME_CORE_GAME_H
#define SWG_CLIENT_GAME_CORE_GAME_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

class CellProperty;
class ConfigFile;
class CreatureObject;
class InputMap;
class MessageQueue;
class Object;
class PlayerObject;
class Scene;

class Game
{
public:
    // Game::Messages::SceneChanged, the tag of the typed Transceiver<bool const &, Game::Messages::SceneChanged> that emits (with true) after the
    // MessageBase "Game::SCENE_CHANGED"; the OwnedTransceivers of HyperspaceIoWin, SpaceDeath and SwgCuiToolbar listen to it in the original
    struct Messages { struct SceneChanged; };

    // Host hooks of the loop steps whose subsystem lives outside this library (the executable binds them).  A null hook is skipped.
    struct Hooks
    {
        void (*inputUpdate)();                   // DirectInput::update (devices -> IoWinManager events)
        void (*beforeScene)(float elapsedTime);  // the steps between the input update and IoWinManager::processEvents (network pump, replay feed)
        void (*afterDraw)();                     // after endScene, before the present (screenshots)
        void (*uiUpdate)(float elapsedTime);     // CuiManager::update, right after IoWinManager::processEvents (the application binds it)
        // CuiLoginManager::disconnectFromCluster, called right before the scene is cleaned up when the 30 second cleanup timer (scheduleSceneCleanup)
        // runs out (the connection server connection is dropped, the UI layer owns the cluster state)
        void (*disconnectFromCluster)();
    };
    struct Data
    {
        Data() : singlePlayer(false), config(nullptr), installArgument(0) {}
        bool singlePlayer;
        const ConfigFile *config;   // the [Graphics] brightness / contrast / gamma options are read from it
        int installArgument;        // the argument of the original's Game::install (Game::run passes 0); 1 makes the game menu's Exit button do nothing
    };

    static void install(const Data &data);
    static void remove();
    static bool isInstalled();

    static void run();
    static void runGameLoopOnce(bool presentToWindow, void *window, int width, int height);
    static bool isDone();
    static void setDone();

    static void setHooks(const Hooks &hooks);
    static Hooks &hooks();
    // called every frame with the frame time after AppearanceTemplateList::update: the once-a-second network sample (the UI library installs it)
    static void setNetworkStatisticsUpdate(void (*update)(float frameTime));

    static void setScene(Scene *scene);
    static Scene *getScene();
    static void cleanupScene();                          // the exit chain entry "Game::cleanupScene"
    static Object *getPlayer();
    // the player when its object type is 'SCOT' (a creature), as a CreatureObject (ClientObject vtable +0x60, through Object vtable +0x44); else NULL
    static CreatureObject *getPlayerCreature();
    static PlayerObject *getPlayerObject();
    // dynamic_cast<GroundScene *>(scene) ? scene->getCurrentCamera : NULL
    static Object *getCamera();
    // dynamic_cast<GroundScene *>(scene) ? scene->getMessageQueue : NULL
    static MessageQueue *getGameMessageQueue();
    // ---- the ground scene accessors and callbacks ----
    // dynamic_cast<GroundScene *>(scene) ? scene->+0x4c (the ground input map) : NULL
    static InputMap *getGameInputMap();
    // the original has a second copy of getCamera that calls a second copy of GroundScene's camera accessor (the same body): the camera
    // the current camera index selects.  Its one caller is the group box of the HUD (SwgCuiHudServices), which tests it for a CockpitCamera
    static Object *getSceneCamera();
    // dynamic_cast<GroundScene *>(scene) && scene->cameraSteersPlayer (the first person view); CuiIoWin::getScreenCenter and the mouse
    // look smoothing ask it
    static bool isViewFirstPerson();
    // dynamic_cast<GroundScene *>(scene) && scene->getCurrentCameraIndex == 3: the free camera is on
    static bool isFreeCameraActive();
    // the callback the options window installs (SwgCuiOpt) and the function every option change calls (brightness,
    // contrast, gamma, an alarm added, the profanity filter ...); without a callback nothing happens
    typedef void (*GameOptionChangedCallback)();
    static void setGameOptionChangedCallback(GameOptionChangedCallback callback);
    static GameOptionChangedCallback getGameOptionChangedCallback();
    static void gameOptionChanged();
    // the range of the space radar in meters (SwgCuiSpaceRadar* clamp it to 64 .. 8192, halve it on the zoom
    // key and save it in the CuiSettings key)
    static void setSpaceRadarRange(float range);
    static float getSpaceRadarRange();
    static bool hasScene();
    static bool isSpace();                               // applied to the current scene id
    static const std::string &getSceneId();
    static bool getSinglePlayer();
    // the single player flag is a global the original writes directly: Game::install (Data::singlePlayer) and the "local" button of the login screen
    // (SwgCuiLoginScreen::OnButtonPressed); the login screens reach it through SwgCuiLoginHost's set / getSinglePlayer
    static void setSinglePlayer(bool singlePlayer);
    static int getInstallArgument();

    // the scene id starts with "space_"
    static bool isSpaceSceneId(const std::string &sceneId);
    // brightness, contrast and gamma (the value of the current scene kind: space or ground) and their option defaults
    static float getBrightness();
    static float getContrast();
    static float getGamma();
    static float getDefaultBrightness();
    static float getDefaultContrast();
    static float getDefaultGamma();
    // the brightness / contrast / gamma statics (ground and space) and the space flag
    static void setBrightnessContrastGammaStatics(bool space, float brightness, float contrast, float gamma);
    static void setSpace(bool space);

    // the five Warning texts of setScene (null terrain / appearance / appearance template / template name,
    // empty scene id) and the name of the scene changed message ("EGame::SCENE_CHANGED", the symbol starts after the 'E')
    static const char *getSetSceneWarningText(int index);
    static const char *getSceneChangedMessageName();

    static int getFrameNumber();
    static float getElapsedTime();                       // the frame times summed by runGameLoopOnce since Game::install
    static int getSceneChangedCount();                   // number of announcements (diagnostics)

    // ---- the player path, the scene kind of the interface and the scene cleanup timer ----
    // the identity of the player character: loginId = GameNetwork::getUserName, "default_temporary" when empty; clusterName =
    // GameNetwork::getCentralServerName (the cluster of the previous character when that is empty), or "single_player" in the single player mode;
    // playerName = the player ClientObject's localized name; networkId = the player's.  False (nothing written) without a player in the scene.
    static bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &networkId);
    // the path of the previous scene's character (statics login id, cluster name, network id), stored by setScene
    static void getLastPlayerPath(std::string &loginId, std::string &clusterName, NetworkId &networkId);
    static void setLastPlayerPathForTesting(const std::string &loginId, const std::string &clusterName, const NetworkId &networkId);
    // the current player path equals the stored one (login id, cluster name and network id); false without a player
    static bool isSameCharacterAsLast();
    // the interface in use is the space one: while the ground scene loads the space flag of the scene id; else true only when the player
    // sits in a ship (CreatureObject +0x990) and, with a ground scene, the current camera is neither camera 3 nor 5
    static bool isSpaceInterface();
    // the profanity flag: isProfanityFiltered reads it, setProfanityFiltered writes it (the chat parser's "filter" command); Game::install
    // sets it from ConfigClientGame::getProfanityFiltered and registers it as the CurrentUserOption [ClientGame] profanityFiltered.  The
    // value before Game::install is the configuration default (true).
    static bool isProfanityFiltered();
    static void setProfanityFiltered(bool filtered);
    // isSpaceInterface ? [ClientGame] targetingRangeSpace (2048) : targetingRangeGround (160)
    static float getTargetingRange();
    // the scene is a GroundScene that is still loading (GroundScene +0xa3)
    static bool isSceneLoading();
    // unless the configuration blocks it (false in ConfigClientGame::install) the scene cleanup timer starts: after 30 seconds of
    // game loop time (runGameLoopOnce) the cluster is disconnected (Hooks::disconnectFromCluster) and cleanupScene runs
    static void scheduleSceneCleanup();
    static bool isSceneCleanupScheduled();
    static float getSceneCleanupTimer();                 // the seconds waited so far
    // the SCENE_CHANGED announcement setScene ends with (also called by SwgCuiManager when the kind of the interface changed); updateHudSceneType follows it
    static void announceSceneChanged();
    static int getHudSceneType();                        // 3 before the first announcement, 0 ground, 1 space, 2 after invalidateHudSceneType
    static void updateHudSceneType();
    static void invalidateHudSceneType();
    // the scene id without the "_2" instance mark (the last two characters go when the id contains "_2"), stored by setScene
    static std::string getNonInstanceSceneId(const std::string &sceneId);
    static const std::string &getNonInstanceSceneId();
    // the setters also add the crash report lines "GameFeatureBits: %s" / "SubscriptionFeatureBits: %s" with the bits written in base 2
    static void setGameFeatureBits(uint32_t bits);
    static uint32_t getGameFeatureBits();
    static void setSubscriptionFeatureBits(uint32_t bits);
    static uint32_t getSubscriptionFeatureBits();
    // CellProperty::setAccessAllowedHookFunction, installed by install: false while the player creature has state 0x1b; else the cell's owner flag
    // (CellObject +0x29c is public) unless it is the world cell
    static bool isCellAccessAllowed(const CellProperty &cell);
    // PreloadedAssetManager::install unless [ClientGame] disablePreloadedAssetManager, with the timing report line (the memory it took
    // from MemoryManager::getCurrentNumberOfBytesAllocated)
    static void preloadAssets(const ConfigFile &config);
    // the two numbers of the last report line of preloadAssets (diagnostics; 0 before it ran)
    static double getLastPreloadSeconds();
    static double getLastPreloadMegabytes();

    // Game's memory limit collection:
    // when the debug flag garbageCollectNextFrame is set, `force` is true or the MemoryManager holds more than 9/10 of its limit
    // (GameMemoryLimit::isCollectionDue), the flag is cleared and the four template caches drop what they can: ObjectTemplateList::garbageCollect,
    // AppearanceTemplateList::garbageCollect, ClientTerrainArrayPools::garbageCollect, LogicalAnimationTableTemplateList::garbageCollect.
    // runGameLoopOnce calls it with false every frame; the chat command "garbageCollect" with true.
    static void garbageCollect(bool force);
    // the DebugFlags entry "garbageCollectNextFrame" of Game::install (the debug flag registry is not reconstructed: the flag is set through this)
    static void setGarbageCollectNextFrame(bool collect);
    static bool getGarbageCollectNextFrame();
    static int getGarbageCollectionCount();                // collections run since the process started (diagnostics)
    // MemoryManager::getCurrentNumberOfBytesAllocated of the last five frames, oldest first (runGameLoopOnce)
    static void getBytesAllocatedHistory(unsigned long history[5]);

private:
    Game();
};

#endif
