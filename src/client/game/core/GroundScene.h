// GroundScene.h -- the GroundScene class (derives NetworkScene).
//
// Object layout of the original (offsets from the accesses): IoWin (+0 vptr, +4 name, +8 next); +0xc byte (the scene wants to be killed: processEvent returns 6);
// +0x10 Receiver sub-object; +0x1c player; +0x40 / +0x48 NetworkScene bytes; +0x4c ground InputMap (shared, InputScheme::fetchGroundInputMap) and +0x50 / +0x54 /
// +0x58 the maps of cameras 4, 5, 3 (each bound to its camera controller's message queue); +0x5c the mouse tracker; +0x60 the mouse delta (8 bytes);
// +0x64 .. +0x7c seven camera pointers and +0x80 .. +0x98 the same as Objects; +0x9c the current camera index (-1 before setCurrentCamera); +0xa0 byte (constructor
// argument 6); +0xa2 byte; +0xa3 byte "loading" (set by the constructor, cleared when the terrain around the player exists and the scene is ready: processEvent);
// +0xa4 byte "ready sent"; +0xa5 byte; +0xc4 the cursor / mouse look helper; +0xd8 .. +0xe8 id sets and the destroy set; +0xec / +0xf0 a random
// timer.
// Cameras (seven; init calls the constructors in this order; the object
// array +0x80 .. +0x98 holds them by camera index): 0 CockpitCamera, 1 ShipTurretCamera, 2 FreeChaseCamera, 3 FreeCamera,
// 4 FlyByCamera, 5 DebugPortalCamera (+0x94: the intro camera; its ground input map is scene +0x50), 6 StructurePlacementCamera; every one gets
// Object::setActive(false) and ClientWorld::addCamera.
//
// What this build does: create the player object from its template (ObjectTemplate::createObject), set its network id and
// position, RenderWorld::addObjectNotifications, CellProperty::addPortalCrossingNotification, then init: ClientWorld::install is the
// caller's; the cameras, the terrain object for the scene (terrain file check "%s is not a valid terrain file", TerrainObject, the camera near / far /
// field of view for every camera), the ground input maps, GroundScene's message registrations (the stream is delivered through receiveMessage).
#ifndef SWG_CLIENT_GAME_CORE_GROUNDSCENE_H
#define SWG_CLIENT_GAME_CORE_GROUNDSCENE_H

#include "GroundSceneInput.h"
#include "NetworkScene.h"
#include "NetworkId.h"
#include "Vector.h"

#include <functional>
#include <string>
#include <vector>

class CameraController;
class ClientPathObject;
class DebugPortalCamera;
class FreeCamera;
class FreeChaseCamera;
class GroundSceneMessages;
class GroundSceneReceiver;
class SpaceSceneReceiver;
class SpaceTargetBracketOverlay;
class InputMap;
class MessageQueue;
class MouseCursor;
class OverheadMap;
class PlayerCreatureController;
class StructurePlacementCamera;
class TerrainObject;
class TreeFile;

class GroundScene : public NetworkScene
{
public:
    static const int NUMBER_OF_CAMERAS = 7;
    enum CameraIndex { CI_cockpit = 0, CI_1 = 1, CI_freeChase = 2, CI_free = 3, CI_4 = 4, CI_5 = 5, CI_6 = 6 };

    // The state of the CUI the mouse look reads (and the flags of CuiManager); bound by the application that owns the CUI.  Missing
    // no smoothing, no locked axis (logged once)
    struct MouseLookServices
    {
        std::function<double()> getSmoothing;
        std::function<bool()> getYawLocked;
        std::function<bool()> getPitchLocked;
    };
    static MouseLookServices &mouseLookServices();
    // the test host's Escape (ends the --world-test / --world-replay run, which has no UI to quit through) is off while the CUI runs: Escape is the UI's and the input map's
    // (CMD_untarget, the game menu), it must not close the client.  Default on; CuiRuntime::install turns it off.
    static void setHostEscapeQuits(bool quits);
    static bool getHostEscapeQuits();

    // the intro camera spin (the "loading screen render" hack).  A new scene (both constructors) sets and zeroes
    // while it is set draw looks through camera 5 from above the player and turns it by 22.5 degrees per drawn frame once the preloads are done and the
    // terrain around the camera is fine (so the whole surrounding of the player is drawn before the loading screen goes away), then picks the camera of the player's posture
    // and clears it.  The scene is not ready (the loading flag stays) as long as it is set (processEvent).
    static bool getLoadingScreenRender();
    static float getLoadingScreenRenderYaw();
    static void setLoadingScreenRender(bool render, float yaw = 0.0f);   // the constructors' stores (render true, yaw 0); tests / replays may end the spin early

    // the collaborators of the scene that live in libraries the core does not link (the application binds them)
    struct Hooks
    {
        // CuiCachedAvatarManager::saveCurrentPlayer: the very first thing ~GroundScene does (the cached avatar of the character the scene was played with, before
        // the scene's sounds, music, player and cameras go)
        std::function<bool()> saveCurrentPlayer;
        // the branch that sends CmdSceneReady ends with CuiModifierManager::removeAllModifiers (the buffs of the previous scene) and
        // AuctionManagerClient::requestItemTypeList (asked for by the commerce flow's own world entry step)
        std::function<void()> sceneReadySent;
    };
    static Hooks &hooks();

    // The "hyperspace arrival is pending" flag (HyperspaceIoWin::get / setPlayHyperspaceBeforeSceneChange): a jump (HyperspaceIoWin
    // S_enter) sets it; the end of loading of the next scene clears it and starts the arrival (HyperspaceIoWin S_leave) when the scene is space, has a cockpit
    // camera and the player sits in a ship.
    static bool getHyperspaceArrivalPending();
    static void setHyperspaceArrivalPending(bool pending);

    // diagnostics, no original counterpart: the phases of the last ~GroundScene in milliseconds of real time.  The destructor logs them
    // ("GroundScene: teardown ..."); a scene change (the clone after a death, a shuttle) waits for all of them before the new scene and its loading page come up.
    struct TeardownStatistics
    {
        double totalMs = 0.0;
        double savePlayerMs = 0.0;          // CuiCachedAvatarManager::saveCurrentPlayer
        double audioMs = 0.0;               // the receivers, IoWin::close, Audio::stopAllSounds, GameMusicManager::remove
        double sceneChangedMs = 0.0;        // Game::setScene(0): the SCENE_CHANGED listeners (the HUD and its windows go)
        double inputAndMapsMs = 0.0;        // the input maps, the overhead map, the target bracket overlay, the mouse tracker
        double camerasMs = 0.0;
        double terrainMs = 0.0;             // TerrainWiring::destroyTerrainObject (the terrain object, its chunks, flora, water, sky)
        double playerMs = 0.0;
        double worldMs = 0.0;               // ClientWorld::remove (World::remove deletes every object left in the world)
        int terrainChunks = 0;              // chunks of the terrain when it was destroyed
        int worldObjects = 0;               // objects in the world lists before ClientWorld::remove
    };
    static const TeardownStatistics &getLastTeardownStatistics();

    // reads [ClientGame] mouseSensitivity / cameraFarPlane / cameraFarPlaneSpace / cameraFieldOfView / invertMouse into the statics, registers the debug
    // flags, creates the CrcString names ("misc/object_template_crc_string_table", "Terrain: none", "Player: none") and the exit chain entry "GroundSceneNamespace::remove"
    static void install();
    static void remove();
    static bool isInstalled();
    static float getFarPlane();
    static float getFarPlaneSpace();
    static float getFieldOfViewDegrees();
    static void setFieldOfViewDegrees(float degrees);
    static void setFarPlane(float distance);
    static void setFarPlaneSpace(float distance);
    static float getMouseSensitivity();
    static bool getInvertMouse();
    static void setInvertMouse(bool invert);

    // the init body included.  `terrainFileName` is "terrain/<scene>.trn"; the player is created from `playerTemplateName`.
    // `files` resolves the terrain file.  Throws nothing; check isValid() (an invalid terrain file is a Fatal in the original: "%s is not a valid terrain file").
    // `disableWorldSnapshot` is the CmdStartScene flag (+0x38 of the message; GameNetwork::startScene hands it to the sixth parameter, stored at +0xa0): when set,
    // the scene does not load snapshot/<scene>.ws.
    // `timeInSeconds` is the server time of CmdStartScene (the third argument of the init that setupTerrain turns into the time of day:
    // fmod(timeInSeconds, cycle) / cycle).
    GroundScene(const char *terrainFileName, const NetworkId &playerId, const char *playerTemplateName, const Vector &startPosition, const TreeFile &files,
                bool disableWorldSnapshot = false, float timeInSeconds = 0.0f);
    // the SINGLE PLAYER scene (no server; SwgCuiSceneSelection::loadScene and the offline teleport of SwgCuiLocations build it).
    // `player` is the creature the scene is played with (the one the avatar creation made); NULL creates it from `playerTemplateName` with the asynchronous loader off
    // ("cannot load template %s" when the template is no creature).  Unlike the network constructor the player keeps the network id its template gave it and is
    // placed at [ClientGame] singlePlayerStartLocationX / Y / Z (the translation column is overwritten, then positionChanged(false, the old position)); it is
    // named [ClientGame] playerName (ClientObject::setObjectName and Object::setDebugName); CreatureObject::updateHeldItem
    // runs; the init gets ConfigClientTerrain::getEnvironmentStartTime as the time of day; then the player's baselines end (ClientObject
    // slot 31), it is added to the world when that did not do it (Object::isInWorld, slot 2), it is the collision player (+0x8c +0x7a := 1, after the init here)
    // and its controller is authoritative (slot 7, NetworkController::setAuthoritative, with true).  +0xa0 (no world snapshot) is ConfigClientGame's
    // singlePlayerDisableWorldSnapshot (always false in this build) and +0xa5 (the server's CmdSceneReady) starts set: there is no server to answer.
    GroundScene(const char *terrainFileName, const char *playerTemplateName, Object *player, const TreeFile &files);
    virtual ~GroundScene();

    virtual IoResult processEvent(IoEvent *event);
    virtual void draw() const;
    virtual void receiveMessage(const uint8_t *data, size_t size);

    bool isValid() const { return m_valid; }
    const std::string &getTerrainFileName() const { return m_terrainFileName; }

    // cameras
    int getNumberOfCameras() const { return NUMBER_OF_CAMERAS; }
    Object *getCamera(int index) const;
    int getCurrentCameraIndex() const { return m_currentCamera; }
    Object *getCurrentCamera() const;
    void setCurrentCamera(int index);              // clamped to 0 .. 6; the previous camera is deactivated, the new one activated
    FreeCamera *getFreeCamera() const { return m_freeCamera; }
    // camera 6 (object slot +0x98, constructor): the overhead camera of the structure placement mode
    StructurePlacementCamera *getPlacementCamera() const;
    FreeChaseCamera *getChaseCamera() const { return m_chaseCamera; }                 // camera 2 (+0x88): the third person camera that follows the player
    DebugPortalCamera *getPortalCamera() const;                                       // camera 5: the intro camera
    OverheadMap *getOverheadMap() const { return m_overheadMap; }                     // +0xc4
    // the callback (with its context) runs once when the overhead map is shown or hidden after this call (processEvent); +0xc8 / +0xcc / +0xd0
    typedef void (*ModeCallback)(void *context);
    void setModeCallback(ModeCallback callback, void *context);
    // the scene's branch of NewbieTutorialRequest (GroundScene::receiveMessage): "zoomCamera" asks the third person camera to report a zoom
    // (FreeChaseCamera::setCallback), "overlayMap" asks for the next overhead map toggle (setModeCallback), "changeLookAtTarget" for the next change of the
    // player's look at target (PlayerCreatureController::setTargetChangedCallback); each report is a NewbieTutorialResponse with the request's name
    void onNewbieTutorialRequest(const std::string &request);
    // the manager updates of GroundScene::alter that sit between ClientWorld::alter and the lightsaber collision manager
    // CommunityManager::alter, MatchMakingManager::alter, AwayFromKeyBoardManager::alter, each only while the application installed it
    static void alterGameManagers(float elapsedTime);
    static void alterPlaybackScripts(float elapsedTime);   // PlaybackScriptManager::update, called once per frame right after the mouse look
    // CuiIoWin::draw, after the scene and the UI-less post effects: the current camera's screen effects, the overhead map
    void drawOverlays() const;
    PlayerCreatureController *getPlayerController() const { return m_playerController; }   // the player's controller (GroundScene::init, owned by the player object)
    // the camera of the scene steers the player (PlayerControlExternals::groundSceneCameraSteersPlayer): camera 2 -> FreeChaseCamera::isHidden (first
    // person view), 0 -> the cockpit camera's flag, 1, 3 and 5 -> true, anything else false
    bool cameraSteersPlayer() const;
    // the ground input map (+0x4c) whose message queue is the player controller's queue; null before init / after the destructor
    InputMap *getGroundInputMap() const { return m_groundInputMap; }
    // the scene's ground input map is released (queue := null, InputScheme::releaseGroundInputMap) and fetched again with the player's profile
    // InputScheme::fetchGroundInputMap, its queue := the player controller's queue.  SwgCuiHudFactory::createHud calls it once the player's path exists.  Without a
    // profile (no Game::getPlayerPath) the map the constructor loaded from the base scheme file stays.
    void resetGroundInputScheme();
    bool groundInputMapIsShared() const { return m_groundInputMapShared; }
    // the message queue of the current camera's input map: camera 3 -> the free camera's map (+0x58), camera 5 -> the map at +0x50 (not created here: null), else the
    // ground input map (+0x4c).  Game::getGameMessageQueue hands it to CuiMessageQueueManager::update (the clients commands of the hot keys) and the ship controllers.
    MessageQueue *getMessageQueue() const;
    // places the free camera at the player (eye height above the player's position, the player's heading) -- the camera of the replay / screenshot scene
    void placeFreeCameraAtPlayer(float eyeHeight);
    // places the free camera at a world position heading `yawRadians` (FreeCamera's yaw, atan2(forward.x, forward.z)), looking level
    void placeFreeCamera(const Vector &position_w, float yawRadians);
    // a scripted look: appends a yaw / pitch message (FreeCamera::MSG_yaw 0x5a / MSG_pitch 0x5b, what does for the mouse) to the camera's queue
    void lookAround(float yawRadians, float pitchRadians);

    // ---- loading (+0xa3) ----
    bool isLoading() const { return m_loading; }
    // +0xa4: CmdSceneReady has been sent to the server (the scene had everything it waits for); +0xa5: the server answered with its own CmdSceneReady (the single player
    // constructor sets it at once).  The loading page goes down and "clientReady" is sent in the frame where both are set, the player is in the world and the asynchronous
    // loader is idle (processEvent).
    bool isReadySent() const { return m_ready; }
    bool getServerSceneReady() const { return m_serverSceneReady; }
    // the server's CmdSceneReady, branch of GroundScene::receiveMessage: the cameras are given the player again and +0xa5 := 1
    void onServerSceneReady();
    // CreateClientPathMessage / DestroyClientPathMessage: the path the server shows (path finding): the scene's path object (+0xd8) and the overhead map's path
    void createClientPath(const std::vector<Vector> &points);
    void destroyClientPath();
    ClientPathObject *getClientPath() const { return m_clientPath; }
    // true once the terrain chunk under the player (or the camera) exists, or there is no terrain: the scene is ready to be shown (processEvent)
    bool isReadyToShow() const;
    int getUpdateCount() const { return m_updateCount; }
    Vector getCameraPosition() const;

    // the offset between the server galactic time and the local clock (+0xc0, set by the ServerTimeMessage handler) and the server time it gives
    void setServerTimeOffset(int offset) { m_serverTimeOffset = offset; }
    int getServerTimeOffset() const { return m_serverTimeOffset; }
    int getServerTime() const;                     // time(NULL) + the offset

    // the sink of the server stream (GroundSceneMessages::handleMessage); not owned
    void setMessageSink(GroundSceneMessages *sink) { m_messages = sink; }
    GroundSceneMessages *getMessageSink() const { return m_messages; }   // the stutter replay's report

    InputMap *getInputMap() const { return m_freeInputMap; }

private:
    GroundScene(const GroundScene &);
    GroundScene &operator=(const GroundScene &);

    void init(const TreeFile &files);
    void setupTerrain(const TreeFile &files);
    void applyCameraSetup();                       // the camera loop of setupTerrain (near plane, far plane, field of view)
    void updateTerrainAndWorld(float elapsedTime); // the Update branch
    void setTerrainReferences();                   // the terrain / environment / flora / music reference objects
    void loadWorldSnapshot();
    void processInputMessages();                   // the camera switch / overhead map messages of the active map's queue
    void updateIntroSpin(TerrainObject *terrain);  // the intro camera part of draw
    // GroundSceneInput::mouseLook fed with the mouse tracker and the camera viewport.  Improvement: the frame time of the update
    // event, for the smoothing on the frames of the original's pacing (GroundSceneInput::MouseLookPacing; the v1.0 path does not read it)
    void updateMouseLook(float elapsedTime);
    void updateLoading(bool snapshot);             // the stage flags, the preload slices, the CmdSceneReady send and the end of loading

    std::string m_terrainFileName;
    bool m_valid;
    GroundSceneMessages *m_messages;
    Object *m_cameras[NUMBER_OF_CAMERAS];          // +0x80 .. +0x98
    int m_currentCamera;                           // +0x9c
    FreeCamera *m_freeCamera;                      // camera 3
    CameraController *m_freeController;
    InputMap *m_freeInputMap;                      // +0x58
    InputMap *m_placementInputMap;                 // +0x54 (camera 6, the StructurePlacementCamera)
    CameraController *m_placementController;       // owned by the placement camera (Object::setController)
    InputMap *m_portalInputMap;                    // +0x50 (camera 5, the DebugPortalCamera)
    CameraController *m_portalController;          // owned by the portal camera (Object::setController)
    OverheadMap *m_overheadMap;                    // +0xc4
    ModeCallback m_modeCallback;                   // +0xc8
    void *m_modeContext;                           // +0xcc
    bool m_modeMapShown;                           // +0xd0
    PlayerCreatureController *m_playerController;  // owned by the player object (Object::setController)
    FreeChaseCamera *m_chaseCamera;                // camera 2 (+0x88)
    InputMap *m_groundInputMap;                    // +0x4c
    bool m_groundInputMapShared;                   // the map is InputScheme's held one (use counted), not a private copy of the base scheme file
    MouseCursor *m_mouseTracker;                   // +0x5c (style relative, mouse 0)
    float m_mouseDelta[2];                         // +0x60 (the previous frame's yaw / pitch of the mouse look)
    GroundSceneInput::MouseLookPacing m_mouseLookPacing;   // improvement, no counterpart in the original: the smoothing on the original's frames
    bool m_flagA2;                                 // +0xa2
    float m_timeInSeconds;                         // the init argument: the server time
    bool m_disableWorldSnapshot;                   // +0xa0
    bool m_loading;                                // +0xa3
    bool m_ready;                                  // +0xa4 (CmdSceneReady sent)
    bool m_serverSceneReady;                       // +0xa5 (the server's CmdSceneReady arrived)
    ClientPathObject *m_clientPath;                // +0xd8 (the receiver's +0xc8)
    bool m_terrainValid;
    int m_updateCount;
    float m_eyeHeight;
    bool m_placed;
    int m_serverTimeOffset;                        // +0xc0
    GroundSceneReceiver *m_receiver;               // the scene MessageDispatch receiver (NetworkScene +0x10): ServerTimeMessage / ServerWeatherMessage
    SpaceSceneReceiver *m_spaceSceneReceiver;      // the space branches of the same receiver (projectiles, missiles, ship transforms / destruction, SpaceDeath, hyperspace)
    // +0xd4, the ship target indicator of the cockpit / turret cameras (operator new(1); the scene alters,
    // draws and destroys it)
    SpaceTargetBracketOverlay *m_spaceTargetBracketOverlay;
    // diagnostics (not in the original): the loading's start (RuntimeProbe::wallClockMilliseconds) and the stages already logged ("loading stage ... complete")
    double m_loadingStartMs = 0.0;
    unsigned m_loadStagesLogged = 0;
};

#endif
