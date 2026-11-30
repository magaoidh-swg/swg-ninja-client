// see GroundScene.h
#include "GroundScene.h"
#include "LoadingScreenPace.h"
#include "FastGroundLoad.h"

#include "AutoCommManager.h"

#include <ctime>

#include "AlterScheduler.h"
#include "AwayFromKeyBoardManager.h"
#include "CameraMath.h"
#include "CommunityManager.h"
#include "MatchMakingManager.h"
#include "PlaybackScriptManager.h"
#include "CockpitCamera.h"
#include "DebugPortalCamera.h"
#include "OverheadMap.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "FreeChaseCamera.h"
#include "GroundSceneInput.h"
#include "MouseCursor.h"
#include "PlayerCreatureController.h"
#include "CameraController.h"
#include "CellProperty.h"
#include "ClientMissionObject.h"
#include "ClientPathObject.h"
#include "ParticleEffectAppearance.h"
#include "PlayerObject.h"
#include "WeatherManager.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameNetworkMessage.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "MessageQueue.h"
#include "ClientEffectMessages.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "ClientWorld.h"
#include "CombatVisualsInstall.h"
#include "CoreDiag.h"
#include "ConfigClientGame.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "QuestJournalManager.h"
#include "ShadowVolume.h"
#include "ShadowManager.h"
#include "FlyByCamera.h"
#include "FreeCamera.h"
#include "Game.h"
#include "GameMessages.h"
#include "LocalizationManager.h"
#include "StringId.h"
#include "GameNetwork.h"
#include "GroundSceneMessages.h"
#include "GroundSceneReceiver.h"
#include "SpaceSceneReceiver.h"
#include "SpaceTargetBracketOverlay.h"
#include "ClientAsteroidManager.h"
#include "GameLight.h"
#include "HyperspaceIoWin.h"
#include "NebulaManagerClient.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "ShipObject.h"
#include "ShipWeaponGroupManager.h"
#include "InputMap.h"
#include "InputScheme.h"
#include "Light.h"
#include "LocalMachineOptionManager.h"
#include "Log.h"
#include "NetworkIdManager.h"
#include "NetworkController.h"
#include "Object.h"
#include "UnicodeUtils.h"
#include "ObjectTemplate.h"
#include "RenderWorld.h"
#include "ConfigClientTerrain.h"
#include "ClientProceduralTerrainAppearance.h"
#include "GameCamera.h"
#include "Audio.h"
#include "GameMusicManager.h"
#include "PlayerMusicManager.h"
#include "GroundEnvironment.h"
#include "ProceduralTerrainAppearance.h"
#include "TerrainObject.h"
#include "TerrainQuadTree.h"
#include "TerrainWiring.h"
#include "Transform.h"
#include "TreeFile.h"
#include "X87Precision.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"

#include "ClientInteriorLayoutManager.h"
#include "FileName.h"
#include "ShipTurretCamera.h"
#include "StructurePlacementCamera.h"
#include "SpacePreloadedAssetManager.h"
#include "CachedFileManager.h"
#include "AsynchronousLoader.h"
#include "CuiLoadingManager.h"
#include "WorldSnapshot.h"
#include "WorldSnapshotReaderWriter.h"
#include "World.h"
#include "RuntimeProbe.h"
#include "DebugFlags.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace
{
    // statics of GroundScene::install
    float s_mouseSensitivity = 1.0f;
    float s_cameraFarPlane = 512.0f;
    float s_cameraFarPlaneSpace = 8192.0f;
    float s_cameraFieldOfView = 60.0f;
    bool s_invertMouse = false;
    bool s_installed = false;
    bool s_groundSceneNoDraw = false;    // [ClientGame] groundSceneNoDraw debug flag
    bool s_letterBoxedViewport = false;
    // the other ClientGame debug flags (registered by GroundScene::install; no code here reads them: they only decide what the
    // configuration file can set, as in the original)
    bool s_logCreateMessages = false;
    bool s_testCollision = false;
    bool s_renderDetailLevel = false;
    bool s_renderProjectilePath = false;
    bool s_testSpaceDeathUsingPanorama = false;
    bool s_hostEscapeQuits = true;       // host addition (see setHostEscapeQuits)
    const int kEscapeKey = 1;

    // setHorizontalFieldOfView(fov * 3.1415927 * 0.0055555557) evaluated on the x87
    float fieldOfViewRadians(float degrees)
    {
        const X87::Rounder r;
        return static_cast<float>(r(r(static_cast<double>(degrees) * 3.1415927f) * 0.0055555557f));
    }

    Object *g_noObject = nullptr;

    // the phase timings of the last teardown (diagnostics)
    GroundScene::TeardownStatistics s_lastTeardown;

    // improvement, NOT in the original: the faster loading of [ClientImprovements] parallelLoading.
    // The scene asks its TreeFile to read ahead what the loading will open: the world snapshot's object templates and the space preload list (and, through the
    // TreeFile's reference scan, the appearances, meshes, shaders and textures they name).  Only bytes are
    // read ahead; every template, appearance and resource is still made by the same code in the same order on the main thread.  Nothing of this runs when
    // the TreeFile has no parallel loading (the v1.0 path).
    const TreeFile *s_parallelLoadingFiles = nullptr;

    void logParallelLoading(const TreeFile &files, const char *when)
    {
        const TreeFile::ParallelLoadingStatistics s = files.getParallelLoadingStatistics();
        Log::write("GroundScene: parallel loading %s: loose lookups %llu from the index / %llu probed (%u files, %u rebuilds), archive index lookups %llu (%u names, %u archives mapped), "
                   "inflated ahead %llu (ready %llu, waited %llu, inline %llu), read ahead %llu of %llu requested (used %llu, waited %llu, missed %llu, dropped %llu; %.1f of %.1f MB used), %d workers",
                   when, static_cast<unsigned long long>(s.looseIndexAnswers), static_cast<unsigned long long>(s.looseProbes), s.looseIndexFiles, s.looseIndexRebuilds,
                   static_cast<unsigned long long>(s.archiveIndexLookups), s.archiveIndexNames, s.mappedArchives, static_cast<unsigned long long>(s.expandAhead),
                   static_cast<unsigned long long>(s.expandReady), static_cast<unsigned long long>(s.expandWaited), static_cast<unsigned long long>(s.expandInline),
                   static_cast<unsigned long long>(s.prefetchRead), static_cast<unsigned long long>(s.prefetchRequested), static_cast<unsigned long long>(s.prefetchHits),
                   static_cast<unsigned long long>(s.prefetchWaited), static_cast<unsigned long long>(s.prefetchMisses), static_cast<unsigned long long>(s.prefetchDropped),
                   static_cast<double>(s.prefetchBytesUsed) / 1048576.0, static_cast<double>(s.prefetchBytesRead) / 1048576.0, s.workerThreads);
    }

    // WorldSnapshot::load calls this right before its first preload slice: the snapshot's object templates are read ahead, with the files they name
    void readAheadSnapshotTemplates(const WorldSnapshotReaderWriter &reader)
    {
        if (!s_parallelLoadingFiles || !s_parallelLoadingFiles->isPrefetchSessionActive())
            return;
        std::vector<std::string> names;
        const int count = reader.getNumberOfObjectTemplateNames();
        names.reserve(static_cast<size_t>(count > 0 ? count : 0));
        for (int i = 0; i < count; ++i)
            if (const char *const name = reader.getObjectTemplateName(i))
                names.push_back(name);
        s_parallelLoadingFiles->prefetch(names, TreeFile::PM_open, true);
    }

    void endParallelLoading(const char *when)
    {
        if (!s_parallelLoadingFiles)
            return;
        if (s_parallelLoadingFiles->isPrefetchSessionActive())
        {
            s_parallelLoadingFiles->endPrefetchSession();
            logParallelLoading(*s_parallelLoadingFiles, when);
        }
        s_parallelLoadingFiles = nullptr;
        WorldSnapshot::setTemplateNamesReadyHook(nullptr);
    }

    // one line per teardown; the classes that took the longest in World::remove follow when the world took more than 250 ms
    void logTeardown(const GroundScene::TeardownStatistics &t)
    {
        Log::write("GroundScene: teardown took %.0f ms: save player %.0f, receivers / audio %.0f, SCENE_CHANGED %.0f, input maps / overhead map %.0f, cameras %.0f, "
                   "terrain %.0f (%d chunks), player %.0f, world %.0f (%d objects)",
                   t.totalMs, t.savePlayerMs, t.audioMs, t.sceneChangedMs, t.inputAndMapsMs, t.camerasMs, t.terrainMs, t.terrainChunks, t.playerMs, t.worldMs, t.worldObjects);
        const World::RemoveStatistics &world = World::getLastRemoveStatistics();
        if (t.worldMs > 250.0)
        {
            std::string slowest;
            for (size_t i = 0; i < world.slowest.size(); ++i)
            {
                char item[256];
                std::snprintf(item, sizeof(item), "%s%s %d in %.0f ms", i ? ", " : "", world.slowest[i].name.c_str(), world.slowest[i].count, world.slowest[i].milliseconds);
                slowest += item;
            }
            Log::write("GroundScene: World::remove deleted %d objects in %.0f ms; the slowest classes: %s", world.objectsDeleted, world.milliseconds, slowest.c_str());
        }
    }

    // the mouse tracker of the scene the routing hands every event to (GroundSceneInput::routeInputEvent's MouseTracker is a plain function)
    MouseCursor *s_mouseTracker = nullptr;
    void trackMouse(const IoEvent &event)
    {
        if (s_mouseTracker)
            s_mouseTracker->processEvent(&event);
    }

    GroundScene::MouseLookServices s_mouseLookServices;
    GroundScene::Hooks s_hooks;

    float cameraFarPlane(const Object &camera) { return static_cast<const Camera &>(camera).getFarPlane(); }       // Camera +0xfc

    // the intro camera spin.  The constructors set the flag and clear the yaw.
    bool s_loadingScreenRender = false;
    float s_loadingScreenRenderYaw = 0.0f;
    int s_introSpinSteps = 0;                                                         // diagnostics only: the frames that advanced the spin (logged when it ends)
    const float kTwoPi = 6.2831855f;                 // float(pi + pi)
    const float kSpinStep = 0.3926991f;              // 0x3ec90fdb: a sixteenth of a turn (22.5 degrees) per drawn frame
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// statics

void GroundScene::install()
{
    s_mouseSensitivity = ConfigClientGame::getMouseSensitivity();
    s_cameraFarPlane = ConfigClientGame::getCameraFarPlane();
    s_cameraFarPlaneSpace = ConfigClientGame::getCameraFarPlaneSpace();
    s_cameraFieldOfView = ConfigClientGame::getCameraFieldOfView();
    s_invertMouse = ConfigClientGame::getInvertMouse();
    // the seven debug flags, in the order of the original (after the five configuration reads, before the machine options;
    // DebugFlags::registerFlag reads the configuration file for the initial value)
    DebugFlags::registerFlag(s_logCreateMessages, "ClientGame", "logCreateMessages");
    DebugFlags::registerFlag(s_testCollision, "ClientGame", "testCollision");
    DebugFlags::registerFlag(s_renderDetailLevel, "ClientGame", "renderDetailLevel");
    DebugFlags::registerFlag(s_renderProjectilePath, "ClientGame", "renderProjectilePath");
    DebugFlags::registerFlag(s_letterBoxedViewport, "ClientGame", "letterBoxedViewport");
    DebugFlags::registerFlag(s_testSpaceDeathUsingPanorama, "ClientGame/GroundScene", "testSpaceDeathUsingPanorama");
    DebugFlags::registerFlag(s_groundSceneNoDraw, "ClientGame", "groundSceneNoDraw");
    // registers the five machine options after loading their defaults.
    if (LocalMachineOptionManager::isInstalled())
    {
        LocalMachineOptionManager::registerOption(s_mouseSensitivity, "ClientGame", "mouseSensitivity");
        LocalMachineOptionManager::registerOption(s_cameraFarPlane, "ClientGame", "cameraFarPlane");
        LocalMachineOptionManager::registerOption(s_cameraFarPlaneSpace, "ClientGame", "cameraFarPlaneSpace");
        LocalMachineOptionManager::registerOption(s_cameraFieldOfView, "ClientGame", "cameraFieldOfView");
        LocalMachineOptionManager::registerOption(s_invertMouse, "ClientGame", "invertMouse");
    }
    s_installed = true;
    ExitChain::add(&GroundScene::remove, "GroundSceneNamespace::remove", 0, false);
}

GroundScene::MouseLookServices &GroundScene::mouseLookServices() { return s_mouseLookServices; }
GroundScene::Hooks &GroundScene::hooks() { return s_hooks; }
bool GroundScene::getHyperspaceArrivalPending() { return HyperspaceIoWin::getPlayHyperspaceBeforeSceneChange(); }
void GroundScene::setHyperspaceArrivalPending(bool pending) { HyperspaceIoWin::setPlayHyperspaceBeforeSceneChange(pending); }
void GroundScene::setHostEscapeQuits(bool quits) { s_hostEscapeQuits = quits; }
bool GroundScene::getHostEscapeQuits() { return s_hostEscapeQuits; }

void GroundScene::remove()
{
    // DebugFlags::unregisterFlag for six of the seven flags of install, in this order; the original does not unregister groundSceneNoDraw
    DebugFlags::unregisterFlag(s_logCreateMessages);
    DebugFlags::unregisterFlag(s_testCollision);
    DebugFlags::unregisterFlag(s_renderDetailLevel);
    DebugFlags::unregisterFlag(s_renderProjectilePath);
    DebugFlags::unregisterFlag(s_letterBoxedViewport);
    DebugFlags::unregisterFlag(s_testSpaceDeathUsingPanorama);
    // The original also calls CrashReportInformation::removeDynamicText for the "Terrain: none" / "Player: none" texts, which install does not add yet.
    s_installed = false;
}
bool GroundScene::isInstalled() { return s_installed; }
float GroundScene::getFarPlane() { return s_cameraFarPlane; }
float GroundScene::getFarPlaneSpace() { return s_cameraFarPlaneSpace; }
float GroundScene::getFieldOfViewDegrees() { return s_cameraFieldOfView; }
// update every camera in the active ground scene, in addition to the global.
void GroundScene::setFieldOfViewDegrees(float degrees)
{
    s_cameraFieldOfView = degrees;
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (!scene) return;
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        if (scene->m_cameras[i])
            static_cast<Camera *>(scene->m_cameras[i])->setHorizontalFieldOfView(fieldOfViewRadians(degrees));
}
// the active scene uses the ground or space value; tutorial
// scenes use 1024 regardless of the selected option. The shadow distance follows it.
void GroundScene::setFarPlane(float distance)
{
    s_cameraFarPlane = distance;
    if (Game::isSpace()) return;
    ShadowManager::setVolumetricShadowDistanceLevel((distance - 512.0f) * 0.0006510417f);
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (!scene) return;
    if (scene->m_terrainFileName.find("tutorial") != std::string::npos) distance = 1024.0f;
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        if (scene->m_cameras[i]) static_cast<Camera *>(scene->m_cameras[i])->setFarPlane(distance);
}
void GroundScene::setFarPlaneSpace(float distance)
{
    s_cameraFarPlaneSpace = distance;
    if (!Game::isSpace()) return;
    ShadowManager::setVolumetricShadowDistanceLevel((distance - 512.0f) * 0.0006510417f);
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (!scene) return;
    if (scene->m_terrainFileName.find("tutorial") != std::string::npos) distance = 1024.0f;
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        if (scene->m_cameras[i]) static_cast<Camera *>(scene->m_cameras[i])->setFarPlane(distance);
}
float GroundScene::getMouseSensitivity() { return s_mouseSensitivity; }
bool GroundScene::getInvertMouse() { return s_invertMouse; }
void GroundScene::setInvertMouse(bool invert) { s_invertMouse = invert; }

// ---------------------------------------------------------------------------------------------------------------------------------------------
// construction

GroundScene::GroundScene(const char *terrainFileName, const NetworkId &playerId, const char *playerTemplateName, const Vector &startPosition, const TreeFile &files,
                         bool disableWorldSnapshot, float timeInSeconds)
: NetworkScene("GroundScene"), m_terrainFileName(terrainFileName), m_valid(false), m_messages(nullptr), m_currentCamera(-1), m_freeCamera(nullptr),
  m_freeController(nullptr), m_freeInputMap(nullptr), m_placementInputMap(nullptr), m_placementController(nullptr), m_portalInputMap(nullptr), m_portalController(nullptr), m_overheadMap(nullptr), m_modeCallback(nullptr), m_modeContext(nullptr), m_modeMapShown(false), m_playerController(nullptr), m_chaseCamera(nullptr), m_groundInputMap(nullptr), m_groundInputMapShared(false), m_mouseTracker(nullptr),
  m_flagA2(false), m_timeInSeconds(timeInSeconds), m_disableWorldSnapshot(disableWorldSnapshot), m_loading(true),
  m_ready(false), m_serverSceneReady(false), m_clientPath(nullptr), m_terrainValid(false),
  m_updateCount(0), m_eyeHeight(0.0f), m_placed(false), m_serverTimeOffset(0), m_receiver(nullptr), m_spaceSceneReceiver(nullptr),
  m_spaceTargetBracketOverlay(nullptr)
{
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        m_cameras[i] = nullptr;
    m_mouseDelta[0] = m_mouseDelta[1] = 0.0f;                                         // +0x60 (operator new(8), both zero)
    m_mouseTracker = new MouseCursor(0, MouseCursor::S_relative);                     // operator new(0x1c), arguments (0, 2): +0x5c
    s_mouseTracker = m_mouseTracker;
    s_loadingScreenRender = true;
    s_loadingScreenRenderYaw = 0.0f;
    s_introSpinSteps = 0;
    m_overheadMap = new OverheadMap;                                                  // operator new(0x40): +0xc4
    m_spaceTargetBracketOverlay = new SpaceTargetBracketOverlay;                      // operator new(1): +0xd4

    // ObjectTemplate::createObject on the player template, dynamic_cast<CreatureObject *>: "cannot load template %s".
    // The player is created with the asynchronous loader disabled (it is enabled again after the Fatal test when it was enabled before).
    const bool asynchronousLoaderWasEnabled = AsynchronousLoader::isEnabled();
    AsynchronousLoader::disable();
    Object *player = ObjectTemplate::createObject(playerTemplateName);
    if (!player || !player->asClientObject() || !player->asClientObject()->asCreatureObject())
        Fatal("cannot load template %s", playerTemplateName);
    if (asynchronousLoaderWasEnabled)
        AsynchronousLoader::enable();
    player->setNetworkId(playerId);
    const Vector previous = player->getPosition_w();
    Transform transform = player->getTransform_o2p();
    transform.setPosition_p(startPosition);
    player->setTransform_o2p(transform);                                              // the original stores the three translation floats and calls positionChanged
    (void)previous;
    RenderWorld::addObjectNotifications(*player);
    CellProperty::addPortalCrossingNotification(*player);
    if (CollisionProperty *const collision = player->getCollisionProperty())          // +0x8c: the flag at +0x7a (player)
        collision->setPlayer(true);

    m_player = player;
    init(files);
}

// the single player scene.  The member set-up is the network constructor's (both run the same stores), except +0xa0 (ConfigClientGame's
// singlePlayerDisableWorldSnapshot) and +0xa5 (1: no server answers CmdSceneReady).
GroundScene::GroundScene(const char *terrainFileName, const char *playerTemplateName, Object *player, const TreeFile &files)
: NetworkScene("GroundScene"), m_terrainFileName(terrainFileName), m_valid(false), m_messages(nullptr), m_currentCamera(-1), m_freeCamera(nullptr),
  m_freeController(nullptr), m_freeInputMap(nullptr), m_placementInputMap(nullptr), m_placementController(nullptr), m_portalInputMap(nullptr), m_portalController(nullptr), m_overheadMap(nullptr), m_modeCallback(nullptr), m_modeContext(nullptr), m_modeMapShown(false), m_playerController(nullptr), m_chaseCamera(nullptr), m_groundInputMap(nullptr), m_groundInputMapShared(false), m_mouseTracker(nullptr),
  m_flagA2(false), m_timeInSeconds(0.0f), m_disableWorldSnapshot(ConfigClientGame::getSinglePlayerDisableWorldSnapshot()), m_loading(true),
  m_ready(false), m_serverSceneReady(true), m_clientPath(nullptr), m_terrainValid(false),
  m_updateCount(0), m_eyeHeight(0.0f), m_placed(false), m_serverTimeOffset(0), m_receiver(nullptr), m_spaceSceneReceiver(nullptr),
  m_spaceTargetBracketOverlay(nullptr)
{
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        m_cameras[i] = nullptr;
    m_mouseDelta[0] = m_mouseDelta[1] = 0.0f;                                         // +0x60 (operator new(8), both zero)
    m_mouseTracker = new MouseCursor(0, MouseCursor::S_relative);                     // operator new(0x1c), arguments (0, 2): +0x5c
    s_mouseTracker = m_mouseTracker;
    m_overheadMap = new OverheadMap;                                                  // operator new(0x40): +0xc4
    m_spaceTargetBracketOverlay = new SpaceTargetBracketOverlay;                      // operator new(1): +0xd4
    s_loadingScreenRender = true;
    s_loadingScreenRenderYaw = 0.0f;
    s_introSpinSteps = 0;

    // a player handed in is used as it is; else ObjectTemplate::createObject + dynamic_cast<CreatureObject *> with the asynchronous loader off
    // (it is turned on again after the Fatal test when it was on)
    if (!player)
    {
        const bool asynchronousLoaderWasEnabled = AsynchronousLoader::isEnabled();
        AsynchronousLoader::disable();
        player = ObjectTemplate::createObject(playerTemplateName);
        if (!player || !player->asClientObject() || !player->asClientObject()->asCreatureObject())
            Fatal("cannot load template %s\n", playerTemplateName);                   // "cannot load template %s\n", name
        if (asynchronousLoaderWasEnabled)
            AsynchronousLoader::enable();
    }

    // ConfigClientGame::getSinglePlayerStartLocation overwrites the translation column (+0x5c / +0x6c / +0x7c), then
    // positionChanged(false, the old position)
    player->setPosition_p(Vector(ConfigClientGame::getSinglePlayerStartLocationX(), ConfigClientGame::getSinglePlayerStartLocationY(),
                                 ConfigClientGame::getSinglePlayerStartLocationZ()));
    RenderWorld::addObjectNotifications(*player);
    CellProperty::addPortalCrossingNotification(*player);

    // the player's name is [ClientGame] playerName: narrowToWide + ClientObject::setObjectName, and
    // Object::setDebugName with the same text
    const std::string &playerName = ConfigClientGame::getPlayerName();
    if (ClientObject *const clientObject = player->asClientObject())
    {
        clientObject->setObjectName(Unicode::narrowToWide(playerName));
        player->setDebugName(playerName.c_str());
        if (CreatureObject *const creature = clientObject->asCreatureObject())
            creature->updateHeldItem();                                               // ecx = the player
    }
    else
    {
        player->setDebugName(playerName.c_str());
        CoreDiag::unimplementedOnce("GroundScene: the single player object is no ClientObject; its name and held item are not set");
    }

    // the init gets the terrain's environment start time (ConfigClientTerrain, the float pushed with fstp) as the time of day
    m_timeInSeconds = ConfigClientTerrain::getEnvironmentStartTime();
    m_player = player;
    init(files);

    // the baselines of the player end (ClientObject slot 31, +0x7c), it goes into the world when that did not put it there (Object::isInWorld
    // addToWorld slot 2), it is the collision player (+0x8c: the CollisionProperty, +0x7a := 1) and its controller (+0x2c) is authoritative (slot 7 with 1)
    if (ClientObject *const clientObject = player->asClientObject())
        clientObject->endBaselines();
    if (!player->isInWorld())
        player->addToWorld();
    if (CollisionProperty *const collision = player->getCollisionProperty())
        collision->setPlayer(true);
    if (NetworkController *const controller = dynamic_cast<NetworkController *>(player->getController()))
        controller->setAuthoritative(true);
    else
        CoreDiag::unimplementedOnce("GroundScene: the single player's controller is no NetworkController (slot 7 setAuthoritative not called)");
}

void GroundScene::init(const TreeFile &files)
{
    // timing of the loading stages (diagnostics: logged with and without the parallelLoading improvement, so that both can be compared)
    m_loadingStartMs = RuntimeProbe::wallClockMilliseconds();
    m_loadStagesLogged = 0;
    LoadingScreenPace::endLoading(-1);   // a loading the previous scene did not finish
    LoadingScreenPace::beginLoading();   // the loading frames' parts (measurement, both paths)
    FastGroundLoad::beginLoading();      // the measurement of the loading's work (both paths) and [ClientImprovements] fastGroundLoad
    // parallelLoading: the read-ahead session of this scene's loading
    endParallelLoading("(the previous scene's loading had not finished)");
    if (files.isParallelLoading())
    {
        static bool described = false;
        if (!described)
        {
            described = true;
            Log::write("GroundScene: the TreeFile has the faster loading of [ClientImprovements] parallelLoading: %s", files.describeParallelLoading().c_str());
        }
        s_parallelLoadingFiles = &files;
        files.beginPrefetchSession();
        WorldSnapshot::setTemplateNamesReadyHook(&readAheadSnapshotTemplates);
    }
    // The original gives the player the shared notification, calls RenderWorld::setDpvsCameraFlag with the space flag and sets the terrain create function
    // hooks here.
    // The scene installs the ClientWorld and ~GroundScene removes it, so a scene change
    // (travel: CmdStartScene while a scene runs) starts with an empty world and a fresh lot manager.  SetupClientGame::install keeps installing the world once before the
    // first scene (the object stream and the tests need it earlier than the original does), so only a scene after a destroyed one installs it here.
    if (!ClientWorld::isInstalled())
        ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);                 // the function is an empty function
    RenderWorld::setDpvsCameraFlag(std::strstr(m_terrainFileName.c_str(), "space_") != nullptr);

    setupTerrain(files);   // called after the cameras in the original; the cameras need the terrain only for their near / far set-up
    if (m_terrainValid)
        loadWorldSnapshot();   // after the player is stored at +0x1c; it reads the terrain appearance template's name

    // the cameras, each created inactive and added to the ClientWorld camera list.  The space
    // cameras are created at their indexes, the cockpit camera and the ship turret camera before the free camera
    // and the fly by camera after it, as the original orders them; both follow the player.  Their message queues
    // (with the player's PlayerCreatureController queue) stay unset: the GroundScene player has no PlayerCreatureController here.
    CockpitCamera *cockpitCamera = nullptr;
    ShipTurretCamera *shipTurretCamera = nullptr;
    {
        cockpitCamera = new CockpitCamera();                                          // operator new(0x310)
        m_cameras[CI_cockpit] = cockpitCamera;
        cockpitCamera->setActive(false);
        ClientWorld::addCamera(cockpitCamera);
        shipTurretCamera = new ShipTurretCamera();                                    // operator new(0x2a0)
        m_cameras[CI_1] = shipTurretCamera;
        shipTurretCamera->setActive(false);
        ClientWorld::addCamera(shipTurretCamera);
        cockpitCamera->setTarget(m_player);
        shipTurretCamera->setTarget(m_player);
    }
    m_chaseCamera = new FreeChaseCamera();                                            // operator new(0x2c8): camera 2 (+0x6c / +0x88)
    m_cameras[CI_freeChase] = m_chaseCamera;
    m_chaseCamera->setActive(false);
    ClientWorld::addCamera(m_chaseCamera);
    m_freeCamera = new FreeCamera();
    m_cameras[CI_free] = m_freeCamera;
    m_freeCamera->setActive(false);
    ClientWorld::addCamera(m_freeCamera);
    // camera 5 is the DebugPortalCamera (operator new(0x290), object slot +0x94 / +0x74), created right after the free camera
    DebugPortalCamera *const portalCamera = new DebugPortalCamera();
    m_cameras[CI_5] = portalCamera;
    portalCamera->setActive(false);
    ClientWorld::addCamera(portalCamera);
    // camera 6 is the StructurePlacementCamera (operator new(0x2a8), created before the fly by camera: object slot +0x98)
    StructurePlacementCamera *const placementCamera = new StructurePlacementCamera();
    m_cameras[CI_6] = placementCamera;
    placementCamera->setActive(false);
    ClientWorld::addCamera(placementCamera);
    {
        FlyByCamera *const flyByCamera = new FlyByCamera();                           // operator new(0x280)
        m_cameras[CI_4] = flyByCamera;
        flyByCamera->setActive(false);
        ClientWorld::addCamera(flyByCamera);
    }

    // the controller of the free camera and its ground input map ("input/groundinputmap_swg.iff", map->queue := controller queue)
    m_freeController = new CameraController(m_freeCamera);
    m_freeCamera->setController(m_freeController);                                    // Object::setController
    m_freeCamera->setMessageQueue(m_freeController->getMessageQueue());
    InputScheme::install();
    m_freeInputMap = InputScheme::loadSchemeWithoutProfile("swg", m_freeController->getMessageQueue(), false); // the original makes this map from the base file alone
    if (!m_freeInputMap)
        Log::write("GroundScene: the ground input map could not be loaded");
    m_freeCamera->setTarget(m_player);                                                // +0x258 := player (watcher)

    // A new PlayerCreatureController (operator new(0x158)) + Object::setController: the player's controller replaces the one the template gave the creature.  The ground input map
    // (+0x4c: InputScheme::fetchGroundInputMap, its queue := the player's controller queue) feeds it, and the three cameras that follow the
    // player read the same queue
    m_playerController = new PlayerCreatureController(m_player);
    m_player->setController(m_playerController);
    MessageQueue *const playerQueue = m_playerController->getMessageQueue();
    // The original fetches the player's profile map here (InputScheme::fetchGroundInputMap, right after its own Game::setScene).  The
    // caller of this constructor sets the game's scene afterwards, so Game::getPlayerPath has no player yet: the base map stands in until SwgCuiHudFactory::createHud
    // calls resetGroundInputScheme, which fetches the map with the custom .inp of the character (profiles/<login>/<cluster>/<id>.inp)
    m_groundInputMap = InputScheme::loadSchemeWithoutProfile("swg", playerQueue, false);
    if (!m_groundInputMap)
        Log::write("GroundScene: the player's ground input map could not be loaded");
    cockpitCamera->setMessageQueue(playerQueue);
    shipTurretCamera->setMessageQueue(playerQueue);
    m_chaseCamera->setTarget(m_player);
    m_chaseCamera->setMessageQueue(playerQueue);

    // the portal camera's controller, its ground input map (+0x50: input/groundinputmap_swg.iff, queue := the controller's queue), the player as
    // the camera's target (the watcher store at +0x258) and the map's queue as the camera's input queue (+0x248)
    m_portalController = new CameraController(portalCamera);
    portalCamera->setController(m_portalController);                                  // Object::setController
    m_portalInputMap = InputScheme::loadSchemeWithoutProfile("swg", m_portalController->getMessageQueue(), false); // the original makes this map from the base file alone
    if (!m_portalInputMap)
        Log::write("GroundScene: the portal camera's input map could not be loaded");
    portalCamera->setTarget(m_player);
    portalCamera->setMessageQueue(m_portalInputMap ? m_portalInputMap->getMessageQueue() : m_portalController->getMessageQueue());

    // the placement camera's controller, its ground input map (+0x54) whose queue the camera reads and the player as the camera's target
    m_placementController = new CameraController(placementCamera);
    placementCamera->setController(m_placementController);                            // Object::setController
    m_placementInputMap = InputScheme::loadSchemeWithoutProfile("swg", m_placementController->getMessageQueue(), false); // the original makes this map from the base file alone
    if (!m_placementInputMap)
        Log::write("GroundScene: the structure placement input map could not be loaded");
    placementCamera->setTarget(m_player);
    placementCamera->setMessageQueue(m_placementController->getMessageQueue());

    // CollisionWorld::update runs after every frame's alters (AlterScheduler's post alter hook)
    AlterScheduler::setPostAlterHookFunction(&CollisionWorld::update);
    // the particle effects follow the planet's wind (WeatherManager::addWeatherChangedFunction calls the function once with the current wind)
    WeatherManager::addWeatherChangedFunction(&ParticleEffectAppearance::setGlobalWind);

    applyCameraSetup();
    setCurrentCamera(CI_freeChase);

    // the lighting is the terrain's GroundEnvironment (time of day, sun / moon lights, fog, sky: the collaborators of the terrain appearance)

    GameMusicManager::install();                                                      // scene/game_music_manager.iff

    GroundSceneReceiver::SceneBranches branches;
    branches.serverSceneReady = [this]() { onServerSceneReady(); };                           // CmdSceneReady
    branches.createClientPath = [this](const std::vector<Vector> &points) { createClientPath(points); };   // CreateClientPathMessage
    branches.destroyClientPath = [this]() { destroyClientPath(); };                           // DestroyClientPathMessage
    m_receiver = new GroundSceneReceiver([this](int offset) { setServerTimeOffset(offset); }, [this](const std::string &request) { onNewbieTutorialRequest(request); }, branches);   // the connectToMessage calls of init for the environment messages
    m_spaceSceneReceiver = new SpaceSceneReceiver;                                    // the space message names of the same connectToMessage list

    open();

    // right after IoWin::open and Game::setScene: the scene puts the full screen loading page up itself.  The planet name is the text between
    // the last '/' and ".trn" of the terrain file (CuiLoadingManager::setPlanetName), the page is enabled (a change of state resets the
    // percent and the text, turns the detail / mesh fade-in off and emits FullscreenLoadingEnabled), its back button is off (a scene that exists cannot be
    // backed out of) and its text is ui:loading (the StringId static "ui" "loading" localized).  A scene made by a CmdStartScene of a running session
    // (a shuttle or ticket trip, every teleport: Core3 sends CmdStartScene from CreatureObject::sendToOwner) depends on this: only the login flow (the avatar selection)
    // puts the page up otherwise, so the state would stay "disabled", the end of loading (setFullscreenLoadingEnabled(false) below) would change nothing, FullscreenLoadingDisabled would
    // never be emitted and the loading page that SCENE_CHANGED shows would stay over the new planet for good.
    {
        // the LAST '/' (searched from the end); without one, the FIRST '\' (a forward search); ".trn" is searched
        // forward from that position
        std::string::size_type slash = m_terrainFileName.rfind('/');
        if (slash == std::string::npos)
            slash = m_terrainFileName.find('\\');
        const std::string::size_type extension = slash == std::string::npos ? std::string::npos : m_terrainFileName.find(".trn", slash);
        if (slash != std::string::npos && extension != std::string::npos)
            CuiLoadingManager::setPlanetName(m_terrainFileName.substr(slash + 1, extension - slash - 1));
        CuiLoadingManager::setFullscreenLoadingEnabled(true);
        CuiLoadingManager::setFullscreenBackButtonEnabled(false);
        if (LocalizationManager::isInstalled())
            CuiLoadingManager::setFullscreenLoadingString(StringId("ui", "loading").localize());
    }
    // the single player constructor: there is no server to answer the scene's CmdSceneReady, +0xa5 starts set
    if (Game::getSinglePlayer())
        m_serverSceneReady = true;
    enableToggle();                                                                   // end of init: NetworkScene::enableToggle
    m_valid = m_terrainValid && m_freeCamera && m_freeInputMap && m_groundInputMap && m_playerController;
}

void GroundScene::setupTerrain(const TreeFile &files)
{
    // the crash report text
    std::string error;
    if (!files.exists(m_terrainFileName))
        Fatal("%s is not a valid terrain file", m_terrainFileName.c_str());                // TreeFile::exists
    // a space terrain (FORM STAT) is a ClientSpaceTerrainAppearance (src/client/terrain/space) the AppearanceTemplateList creates through the 'STAT' binding of
    // SetupClientTerrain; the procedural terrain through 'PTAT' / 'MPTA'
    TerrainObject *const terrain = TerrainWiring::createTerrainObject(m_terrainFileName.c_str(), m_timeInSeconds, &error);      // new TerrainObject (0xd0 bytes) + createAppearance
    m_terrainValid = terrain != nullptr;
    if (!m_terrainValid)
    {
        Log::write("GroundScene: terrain '%s' could not be set up: %s", m_terrainFileName.c_str(), error.c_str());
        return;
    }
    // __RTDynamicCast(appearance, Appearance -> ProceduralTerrainAppearance); a hit goes to
    // ClientObjectTerrainModificationNotification::setTerrainAppearance (the terrain the building modification layers are added to)
    ProceduralTerrainAppearance *const procedural = dynamic_cast<ProceduralTerrainAppearance *>(terrain->getAppearance());
    if (procedural)
        ClientObjectTerrainModificationNotification::setTerrainAppearance(procedural);
    const bool tutorial = m_terrainFileName.find("tutorial") != std::string::npos;     // strstr(.., "tutorial") -> GroundScene +0xe4
    const bool space = m_terrainFileName.find("space_") != std::string::npos;          // strstr(.., "space_")
    (void)tutorial;
    // the scene name (the terrain file without path and extension) sets up the static asteroid fields of the zone
    // ClientAsteroidManager::setupStaticFields; a ground scene has none and clears them
    {
        char sceneName[256];
        std::strncpy(sceneName, m_terrainFileName.c_str(), sizeof(sceneName) - 1);
        sceneName[sizeof(sceneName) - 1] = 0;
        FileName::stripPathAndExt(sceneName, static_cast<int>(sizeof(sceneName)));
        ClientAsteroidManager::setupStaticFields(sceneName);                                 // nothing without ClientAsteroidManager / its data
    }
    // ShaderPrimitiveSetTemplate's floor triangles are made only outside space
    ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate::setCreateFloorTriangles(!space);
    // the terrain must fit the scene name -- a "space_" scene with a procedural terrain or a planet with a terrain that is not procedural
    // is fatal (the obfuscated texts of the original)
    if (space && procedural)
        Fatal("0xA50MM3R5 unknown error 1");
    if (!space && !procedural)
        Fatal("0xA50MM3R5 unknown error 2");
    Log::write("GroundScene: terrain %s set up (%s, time %.1f s of the server, cycle %.1f s)", m_terrainFileName.c_str(), space ? "space zone" : "planet", m_timeInSeconds,
               terrain->getEnvironmentCycleTime());
}

// the scene name is the terrain appearance template's name with path and extension stripped (FileName); unless the
// CmdStartScene flag disabled it (+0xa0) WorldSnapshot::load reads snapshot/<scene>.ws; then SpacePreloadedAssetManager::load
// gets the same name, whatever the flag: a "space_" scene starts the preload of misc/space_preload.iff, any other scene releases it.  Its
// preloadSomeAssets / donePreloading take part in the loading branch of processEvent.
void GroundScene::loadWorldSnapshot()
{
    char sceneName[256];
    std::strncpy(sceneName, m_terrainFileName.c_str(), sizeof(sceneName) - 1);
    sceneName[sizeof(sceneName) - 1] = 0;
    FileName::stripPathAndExt(sceneName, static_cast<int>(sizeof(sceneName)));
    if (!m_disableWorldSnapshot)
    {
        if (WorldSnapshot::isInstalled())
        {
            WorldSnapshot::load(sceneName);
            Log::write("GroundScene: world snapshot '%s' loaded, %d nodes", sceneName, WorldSnapshot::getReader().getNumberOfNodes());
        }
        else
            CoreDiag::unimplementedOnce("GroundScene::loadWorldSnapshot: WorldSnapshot is not installed (SetupClientGame::install installs it outside the viewer mode)");
    }
    // parallelLoading: the space preload list is read ahead with the files it names -- before load, whose first slice (a space scene) opens
    // them; the world snapshot's templates are read ahead from WorldSnapshot::load (readAheadSnapshotTemplates).  The cache list of
    // CachedFileManager::preloadSomeAssets is not read ahead: with the TreeFile's indexes its cacheFile calls are no slower than taking a read-ahead
    // copy, and reading it ahead would fill the read-ahead budget.
    if (s_parallelLoadingFiles && s_parallelLoadingFiles->isPrefetchSessionActive())
    {
        const bool space = std::strstr(sceneName, "space_") != nullptr;
        std::vector<std::string> names;
        for (int i = space && !SpacePreloadedAssetManager::isLoaded() ? 0 : SpacePreloadedAssetManager::getNumberOfAssetsLoaded(); i < SpacePreloadedAssetManager::getAssetCount(); ++i)
            if (const char *const name = SpacePreloadedAssetManager::getAssetName(i))
                names.push_back(name);
        s_parallelLoadingFiles->prefetch(names, TreeFile::PM_open, true);
    }
    SpacePreloadedAssetManager::load(sceneName);
}


// the camera loop: near plane, far plane (ground / space / tutorial 1024.0f), horizontal field of view
void GroundScene::applyCameraSetup()
{
    const bool space = m_terrainFileName.find("space_") != std::string::npos;
    const bool tutorial = m_terrainFileName.find("tutorial") != std::string::npos;
    const float farPlane = tutorial ? 1024.0f : (space ? s_cameraFarPlaneSpace : s_cameraFarPlane);
    int width = Graphics::getCurrentRenderTargetWidth();
    int height = Graphics::getCurrentRenderTargetHeight();
    if (width <= 0) width = Graphics::getFrameBufferMaxWidth();
    if (height <= 0) height = Graphics::getFrameBufferMaxHeight();
    for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
    {
        Camera *const camera = static_cast<Camera *>(m_cameras[i]);
        if (!camera)
            continue;
        camera->setViewport(0, 0, width, height);
        camera->setNearPlane(ConfigClientGame::getCameraNearPlane());
        camera->setFarPlane(farPlane);
        camera->setHorizontalFieldOfView(fieldOfViewRadians(s_cameraFieldOfView));
    }
}

GroundScene::~GroundScene()
{
    endParallelLoading("when the scene was destroyed during its loading");   // parallelLoading
    if (m_loading)
    {
        LoadingScreenPace::endLoading(m_updateCount);                                 // destroyed while it loaded
        FastGroundLoad::endLoading();                                                 // fastGroundLoad
    }
    // every phase is timed (diagnostics; the steps and their order are the original's)
    TeardownStatistics &timing = s_lastTeardown;
    timing = TeardownStatistics();
    const double teardownStart = RuntimeProbe::wallClockMilliseconds();
    double phaseStart = teardownStart;
    const auto phase = [&phaseStart](double &into) { const double now = RuntimeProbe::wallClockMilliseconds(); into = now - phaseStart; phaseStart = now; };

    // CuiCachedAvatarManager::saveCurrentPlayer, before anything of the scene goes
    if (s_hooks.saveCurrentPlayer)
        s_hooks.saveCurrentPlayer();
    phase(timing.savePlayerMs);
    delete m_receiver;
    m_receiver = nullptr;
    delete m_spaceSceneReceiver;
    m_spaceSceneReceiver = nullptr;
    close();
    if (Audio::isInstalled())                                                         // a guard of this code: the original calls it unconditionally
        Audio::stopAllSounds(0.0f);
    GameMusicManager::remove();
    m_loading = false;                                                                // the loading byte (+0xa3) is cleared
    phase(timing.audioMs);
    // a scene that is still the game's scene takes the game's scene away with it (Game::setScene(0)), so the SCENE_CHANGED
    // announcement of a scene change runs while the old scene is still whole (before its player, cameras and world go)
    if (Game::getScene() == this)
        Game::setScene(nullptr);
    phase(timing.sceneChangedMs);
    delete m_freeInputMap;
    m_freeInputMap = nullptr;
    delete m_portalInputMap;
    m_portalInputMap = nullptr;
    delete m_placementInputMap;
    m_placementInputMap = nullptr;
    delete m_overheadMap;
    m_overheadMap = nullptr;
    delete m_spaceTargetBracketOverlay;                                               // +0xd4
    m_spaceTargetBracketOverlay = nullptr;
    if (m_groundInputMapShared)
    {
        m_groundInputMap->setMessageQueue(nullptr);                                   // the destructor: queue := 0, then InputScheme::releaseGroundInputMap
        InputScheme::releaseGroundInputMap();
    }
    else
        delete m_groundInputMap;
    m_groundInputMap = nullptr;
    m_groundInputMapShared = false;
    delete m_mouseTracker;
    if (s_mouseTracker == m_mouseTracker)
        s_mouseTracker = nullptr;
    m_mouseTracker = nullptr;
    phase(timing.inputAndMapsMs);
    if (m_chaseCamera)
    {
        ClientWorld::removeCamera(m_chaseCamera);
        delete m_chaseCamera;
        m_chaseCamera = nullptr;
        m_cameras[CI_freeChase] = nullptr;
    }
    if (m_freeCamera)
    {
        ClientWorld::removeCamera(m_freeCamera);
        delete m_freeCamera;                  // also deletes the controller
        m_freeCamera = nullptr;
        m_cameras[CI_free] = nullptr;
    }
    // the space cameras
    const int spaceCameras[] = { CI_cockpit, CI_1, CI_4, CI_5, CI_6 };      // CI_5: the portal camera, CI_6: the structure placement camera; deleting them deletes their controllers
    for (int i = 0; i < 5; ++i)
    {
        Object *&camera = m_cameras[spaceCameras[i]];
        if (camera)
        {
            ClientWorld::removeCamera(camera);
            delete camera;
            camera = nullptr;
        }
    }
    phase(timing.camerasMs);
    // the objects with a terrain modification layer leave the world after the terrain (ClientWorld::remove below); the notification must not reach for it any more
    ClientObjectTerrainModificationNotification::setTerrainAppearance(nullptr);
    if (const TerrainObject *const terrain = TerrainObject::getInstance())
        timing.terrainChunks = terrain->getNumberOfChunks();
    TerrainWiring::destroyTerrainObject();
    phase(timing.terrainMs);
    if (m_player)
    {
        delete m_player;
        m_player = nullptr;
    }
    phase(timing.playerMs);
    // AlterScheduler::setPostAlterHookFunction(0) and ClientWorld::remove: the scene takes its world with it.  Every
    // object the stream created and the scene did not delete (the planet's buildings, creatures, the sky objects ...) dies here, and the lot manager of the planet goes
    // with the World; the next scene (ClientWorld::install in init) starts with an empty one.  Before this the objects of the old planet stayed after a CmdStartScene.
    AlterScheduler::setPostAlterHookFunction(nullptr);
    m_clientPath = nullptr;                                                           // the path object is a world object: ClientWorld::remove deletes it with the others
    timing.worldObjects = World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0;
    if (ClientWorld::isInstalled())
        ClientWorld::remove();
    WeatherManager::removeWeatherChangedFunction(&ParticleEffectAppearance::setGlobalWind);
    phase(timing.worldMs);
    timing.totalMs = RuntimeProbe::wallClockMilliseconds() - teardownStart;
    logTeardown(timing);
}

const GroundScene::TeardownStatistics &GroundScene::getLastTeardownStatistics() { return s_lastTeardown; }

void GroundScene::resetGroundInputScheme()
{
    if (!m_playerController)
        return;
    if (m_groundInputMap && m_groundInputMapShared)
    {
        // the original order: queue := 0, release (use count - 1: at 0 the map and its Callback go), +0x4c := 0, then the fetch builds the map again from the files
        m_groundInputMap->setMessageQueue(nullptr);                                   // *(map + 0xc) = 0
        InputScheme::releaseGroundInputMap();
        m_groundInputMap = nullptr;
        m_groundInputMapShared = false;
    }
    // the private base map of GroundScene::init (see there) goes only once the profile map exists: when there is no player path yet (fetchGroundInputMap answers null)
    // it stays (tech debt: the original holds no private map and dereferences the fetch result unconditionally)
    InputMap *const fetched = InputScheme::fetchGroundInputMap();
    if (!fetched)
        return;
    delete m_groundInputMap;
    m_groundInputMap = fetched;
    m_groundInputMapShared = true;
    m_groundInputMap->setMessageQueue(m_playerController->getMessageQueue());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// cameras

StructurePlacementCamera *GroundScene::getPlacementCamera() const { return static_cast<StructurePlacementCamera *>(m_cameras[CI_6]); }
DebugPortalCamera *GroundScene::getPortalCamera() const { return static_cast<DebugPortalCamera *>(m_cameras[CI_5]); }

Object *GroundScene::getCamera(int index) const { return (index >= 0 && index < NUMBER_OF_CAMERAS) ? m_cameras[index] : g_noObject; }

Object *GroundScene::getCurrentCamera() const { return getCamera(m_currentCamera); }

void GroundScene::setCurrentCamera(int index)
{
    if (index < 0)
        index = 0;
    else if (index > NUMBER_OF_CAMERAS - 1)
        index = NUMBER_OF_CAMERAS - 1;
    if (m_currentCamera != -1 && m_currentCamera != index)
    {
        // leaving camera 0 / 1 / 2 resets the ground map (+0x4c), 3 the free map (+0x58), 6 the placement map (+0x54): the held keys are released
        InputMap *const leaving = (m_currentCamera >= CI_cockpit && m_currentCamera <= CI_freeChase) ? m_groundInputMap
                                  : (m_currentCamera == CI_free) ? m_freeInputMap : (m_currentCamera == CI_5) ? m_portalInputMap
                                  : (m_currentCamera == CI_6) ? m_placementInputMap : nullptr;
        if (leaving)
            leaving->handleInputReset();
        if (m_cameras[m_currentCamera])
            m_cameras[m_currentCamera]->setActive(false);
        // entering camera 3 / 5 / 6 starts a frame of that map's queue (twice in the original)
        InputMap *const entering = (index == CI_free) ? m_freeInputMap : (index == CI_5) ? m_portalInputMap : (index == CI_6) ? m_placementInputMap : nullptr;
        if (entering)
        {
            entering->beginFrame();
            entering->beginFrame();
        }
    }
    m_currentCamera = index;
    if (m_cameras[index])
        m_cameras[index]->setActive(true);
}

Vector GroundScene::getCameraPosition() const { return m_freeCamera ? m_freeCamera->getPosition_w() : Vector::zero; }

void GroundScene::placeFreeCameraAtPlayer(float eyeHeight)
{
    if (!m_freeCamera || !m_player)
        return;
    m_eyeHeight = eyeHeight;
    const Transform &playerTransform = m_player->getTransform_o2w();
    Vector position = playerTransform.getPosition_p();
    position.y += eyeHeight;
    // heading of the player: the camera starts looking along the player's forward axis (FreeCamera yaw is measured like Transform::yaw_l)
    const Vector forward = playerTransform.getLocalFrameK_p();
    placeFreeCamera(position, std::atan2(forward.x, forward.z));
}

void GroundScene::placeFreeCamera(const Vector &position_w, float yawRadians)
{
    if (!m_freeCamera)
        return;
    setCurrentCamera(CI_free);                                                        // the replay / screenshot host looks through the free camera
    m_freeCamera->setPosition_w(position_w);
    lookAround(yawRadians - m_freeCamera->getYaw(), -m_freeCamera->getPitch());      // the FreeCamera starts 45 degrees down: look level along the heading
    m_placed = true;
}

void GroundScene::lookAround(float yawRadians, float pitchRadians)
{
    if (!m_freeController)
        return;
    if (yawRadians != 0.0f)
        m_freeController->appendMessage(FreeCamera::MSG_yaw, yawRadians);
    if (pitchRadians != 0.0f)
        m_freeController->appendMessage(FreeCamera::MSG_pitch, pitchRadians);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// events

bool GroundScene::isReadyToShow() const
{
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (!terrain)
        return true;
    // processEvent: TerrainObject::hasHighLevelOfDetailTerrain at the current camera's position (the request queue of the appearance is empty).  The
    // appearance has to have chosen its chunks at least once before an empty queue means anything.
    const Object *const camera = getCurrentCamera() ? getCurrentCamera() : m_player;
    const Vector probe = camera ? camera->getPosition_w() : Vector::zero;
    // the chunk count is this code's guard of the procedural terrain only; a space terrain has no chunks and the original's test (slot 60 of
    // SpaceTerrainAppearance: TerrainAppearance's default, true) answers at once
    const bool procedural = dynamic_cast<const ProceduralTerrainAppearance *>(terrain->getAppearance()) != nullptr;
    return (!procedural || terrain->getNumberOfChunks() > 0) && terrain->hasHighLevelOfDetailTerrain(probe);
}

IoResult GroundScene::processEvent(IoEvent *event)
{
    // the mouse tracker sees the event, then the input map of the current camera gets it (the wheel becomes a zoom message first)
    if (m_groundInputMap && m_freeInputMap)
    {
        GroundSceneInput::InputMapTarget ground(*m_groundInputMap);
        GroundSceneInput::InputMapTarget free(*m_freeInputMap);
        std::unique_ptr<GroundSceneInput::InputMapTarget> placement;
        if (m_placementInputMap)
            placement.reset(new GroundSceneInput::InputMapTarget(*m_placementInputMap));   // camera 6
        std::unique_ptr<GroundSceneInput::InputMapTarget> portal;
        if (m_portalInputMap)
            portal.reset(new GroundSceneInput::InputMapTarget(*m_portalInputMap));         // camera 5
        GroundSceneInput::InputRoutes routes = { &ground, portal.get(), placement.get(), &free };
        GroundSceneInput::routeInputEvent(*event, m_currentCamera, routes, &trackMouse);
    }
    // Host addition (not in the original): Escape ends the run of the --world-test --render / --world-replay host, which has no UI to
    // quit through (in the original Escape is a key of the ground input map and the UI).
    if (s_hostEscapeQuits && event->type == IOET_KeyDown && event->arg2 == kEscapeKey)
        Game::setDone();

    const IoResult base = NetworkScene::processEvent(event);
    if (base != IOR_Pass)
        return base;
    if (m_isOver)                                                                     // 0x0c, set by Scene::quit (Game::cleanupScene)
        return IOR_BlockKillMe;                                                       // 6
    if (event->type == IOET_WindowKill)
        return IOR_PassKillMe;                                                        // 5
    if (event->type != IOET_Update)
        return IOR_Block;                                                             // 2
    updateTerrainAndWorld(event->arg3);
    return IOR_Block;
}

// the objects the terrain and the environment are relative to
void GroundScene::setTerrainReferences()
{
    TerrainObject *const terrain = TerrainObject::getInstance();
    Object *const camera = getCurrentCamera();
    const bool followCamera = !m_loading && m_currentCamera != CI_freeChase;                 // *(this+0xa3) == 0 && the current camera index != 2
    Object *const reference = followCamera ? camera : m_player;
    if (terrain)
    {
        if (!ConfigClientTerrain::getUseClientServerProceduralTerrain())
        {
            terrain->removeAllReferenceObjects();
            terrain->addReferenceObject(reference);
        }
        else
        {
            if (camera && !terrain->isReferenceObject(camera))
                terrain->addReferenceObject(camera);
        }
    }
}

// the Update branch
void GroundScene::updateTerrainAndWorld(float elapsedTime)
{
    ++m_updateCount;
    TerrainObject *const terrain = TerrainObject::getInstance();
    processInputMessages();
    setTerrainReferences();
    if (terrain && m_updateCount == 1 && m_player)
    {
        const Vector p = m_player->getPosition_w();
        Log::write("GroundScene: player at (%.2f, %.2f, %.2f)", p.x, p.y, p.z);
    }
    updateMouseLook(elapsedTime);
    // PlaybackScriptManager::update(elapsedTime), called right here by the original (every running playback script -- combat actions, emotes, effects
    // -- advances in it; nothing else in this client called it, so a submitted script never played)
    alterPlaybackScripts(elapsedTime);
    if (m_overheadMap)
        m_overheadMap->update(elapsedTime);                                                 // the planet map entries are refreshed every 15 seconds
    SpaceTargetBracketOverlay::alter(elapsedTime);                                          // the blink timer of the target bracket
    Object *const camera = getCurrentCamera();
    const bool followCamera = !m_loading && m_currentCamera != CI_freeChase;
    Object *const reference = followCamera ? camera : m_player;
    GroundEnvironment::setReferenceCamera(camera, &cameraFarPlane);
    ClientProceduralTerrainAppearance::setPlayerObject(camera);                             // the camera drives the level of detail
    GroundEnvironment::setReferenceObject(reference);
    ConfigClientTerrain::setWaterDetailReference(reference);                                // read by nothing (its getter has no caller)
    FloraManager::setReferenceObject(reference);
    GameMusicManager::setReferenceObject(reference);
    TerrainQuadTree::setUseDistance2d(!followCamera);
    // the client made static world (snapshot/<scene>.ws): the scene hands the player's
    // parent cell and world position to WorldSnapshot::update (the single player branch with camera 5 is not reachable here)
    const bool snapshot = WorldSnapshot::isInstalled() && m_player;
    if (snapshot)
        WorldSnapshot::update(m_player->getParentCell(), m_player->getPosition_w());
    // What the original does at this point is NOT an ambient sound timer.  +0xf0 += elapsedTime; at +0xec the timer restarts with a new random
    // interval (a random number * 2.3283064e-10 + 0.5 seconds) and, when the id set at +0xe8 is not empty, ONE object is taken out of it, looked up
    // in the NetworkIdManager map and its virtual function 6 is called: a throttled deferred object removal.  Not implemented here (nothing
    // fills the set; it belongs to the object lifecycle, not to audio).
    ClientInteriorLayoutManager::update();
    LoadingScreenPace::beginInner(LoadingScreenPace::I_world);                        // measurement (nothing unless the scene loads)
    ClientWorld::update(elapsedTime);
    LoadingScreenPace::endInner(LoadingScreenPace::I_world);
    GameMusicManager::update(elapsedTime);                                            // ambience, zone / combat / incapacitation / death music
    PlayerMusicManager::alter(elapsedTime);                                           // the band, the musicians' sounds and particles
    // the community managers of the list, each run only when the application installed it (their Hosts are the application's)
    // CommunityManager::alter (loads the community file once the player is known, asks the chat server for the friend and ignore lists when it connects
    // delivers the queued friend online messages, saves), MatchMakingManager::alter (the match making timers).  AlarmManager::alter and
    // CustomerServiceManager::alter are run by the application's frame hooks (ClientScreenHosts::update, CuiServiceBindings::alterCustomerServiceManager)
    alterGameManagers(elapsedTime);
    CombatVisualsInstall::update(elapsedTime);                                        // LightsaberCollisionManager::update
    // the space managers of the list; on a planet they find nothing to do
    ClientAsteroidManager::update(elapsedTime);                                       // the radial rocks of the field the player is in
    NebulaManagerClient::update(elapsedTime);                                         // the nebula shells, sounds and lightning
    ShipWeaponGroupManager::update(elapsedTime);                                      // the weapon groups of the ships
    AutoCommManager::update(elapsedTime);                                             // the automatic station comm of a piloted ship
    if (QuestJournalManager::isInstalled())
        QuestJournalManager::update(elapsedTime);                                     // installed by Game::install
    // the lights of the client data files follow the time of day of the terrain (GameLight::setNight with !TerrainObject::isDay)
    if (TerrainObject *const dayTerrain = TerrainObject::getInstance())
        GameLight::setNight(!dayTerrain->isDay());

    // the mode callback runs once when the overhead map was shown or hidden since setModeCallback
    if (m_modeCallback && m_overheadMap && m_overheadMap->getRenderMap() != m_modeMapShown)
    {
        const ModeCallback callback = m_modeCallback;
        void *const context = m_modeContext;
        m_modeCallback = nullptr;
        m_modeContext = nullptr;
        callback(context);
    }

    // the loading branch and the ready test (the first thing in it: `if (*(this + 0xa3) == 0) return 2`)
    if (m_loading)
    {
        FastGroundLoad::noteUpdate(m_updateCount);                                    // measurement (nothing unless asked for)
        LoadingScreenPace::beginInner(LoadingScreenPace::I_loading);                  // measurement
        updateLoading(snapshot);
        LoadingScreenPace::endInner(LoadingScreenPace::I_loading);
    }
}

// The loading part of the frame, from the test of +0xa3 on (the whole of it, as the original does it every frame while the scene loads).
// The stage flags the loading page shows are published first.  A scene that waits for something, or that already told the server it is ready, takes
// another slice of the preloaders and shows the percent; one that has everything it waits for tells the server (CmdSceneReady) and is ready SENT -- but it
// is not done: the loading page goes down, +0xa3 is cleared and "clientReady" goes out only in a LATER frame in which the server's own CmdSceneReady has arrived as well (+0xa5,
// set by onServerSceneReady), the player is in the world and the asynchronous loader is idle.
void GroundScene::updateLoading(bool snapshot)
{
    const bool fileCaching = CachedFileManager::donePreloading();
    const bool worldLoaded = (!snapshot || WorldSnapshot::donePreloading()) && SpacePreloadedAssetManager::donePreloading();
    // AsynchronousLoader::isIdle -- the "server objects" stage: every request the scene's objects made is loaded (the loader runs)
    const bool serverObjects = AsynchronousLoader::isIdle();
    const bool terrainGenerated = isReadyToShow();                                                        // TerrainObject::hasHighLevelOfDetailTerrain at the current camera
    const bool playerReady = m_serverSceneReady && m_player && m_player->isInWorld();                    // 0xa5 and Object::isInWorld
    CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_fileCaching, fileCaching);
    CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_worldLoaded, worldLoaded);
    CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_serverObjects, serverObjects);
    CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_terrainGenerated, terrainGenerated);
    CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_playerReady, playerReady);
    // diagnostics (with and without the parallelLoading improvement): when each stage was first complete, counted from the scene's set up
    {
        const bool stages[5] = { fileCaching, worldLoaded, serverObjects, terrainGenerated, playerReady };
        static const char *const stageNames[5] = { "file caching", "world loaded", "server objects", "terrain generated", "player ready" };
        for (int i = 0; i < 5; ++i)
        {
            if (stages[i] && !(m_loadStagesLogged & (1u << i)))
            {
                m_loadStagesLogged |= 1u << i;
                Log::write("GroundScene: loading stage '%s' complete after %.0f ms (update %d)", stageNames[i], RuntimeProbe::wallClockMilliseconds() - m_loadingStartMs,
                           m_updateCount);
            }
        }
    }

    // Game's install argument (non zero in the tools) lets the scene tell the server at once; the intro camera spin holds the scene back
    const bool waiting = Game::getInstallArgument() == 0 &&
                         (s_loadingScreenRender || !fileCaching || !worldLoaded || !serverObjects || !terrainGenerated);
    if (waiting || m_ready)
    {
        // both preloaders take another slice of at most a second each, and the loading screen shows the smallest of the
        // three preload percentages (CachedFileManager, WorldSnapshot, SpacePreloadedAssetManager)
        // diagnostics (with and without the improvement): how long each preloader's slice took
        const double sliceStart = RuntimeProbe::wallClockMilliseconds();
        const bool snapshotWorked = snapshot && !WorldSnapshot::donePreloading();
        if (snapshot && !WorldSnapshot::donePreloading())
            WorldSnapshot::preloadSomeAssets();
        const double snapshotEnd = RuntimeProbe::wallClockMilliseconds();
        const bool spaceWorked = !SpacePreloadedAssetManager::donePreloading();
        if (!SpacePreloadedAssetManager::donePreloading())
            SpacePreloadedAssetManager::preloadSomeAssets();
        const double spaceEnd = RuntimeProbe::wallClockMilliseconds();
        const bool cacheWorked = !CachedFileManager::donePreloading();
        if (!CachedFileManager::donePreloading())
            CachedFileManager::preloadSomeAssets();
        const double cacheEnd = RuntimeProbe::wallClockMilliseconds();
        if (snapshotWorked || spaceWorked || cacheWorked)
            Log::write("GroundScene: preload slices of update %d: world snapshot %.0f ms, space preload %.0f ms, cache list %.0f ms", m_updateCount, snapshotEnd - sliceStart,
                       spaceEnd - snapshotEnd, cacheEnd - spaceEnd);
        int percent = static_cast<int>(CachedFileManager::getPercentDone());
        if (snapshot && WorldSnapshot::getLoadingPercent() <= percent)
            percent = WorldSnapshot::getLoadingPercent();
        if (SpacePreloadedAssetManager::getLoadingPercent() <= percent)
            percent = SpacePreloadedAssetManager::getLoadingPercent();
        CuiLoadingManager::setFullscreenLoadingPercent(percent);
    }
    else
    {
        // the ready branch.  The snapshot runs once more with the player's own cell property, CmdSceneReady goes to the connection server
        // (GameNetwork::setSceneChannel; nothing without one), +0xa4 := 1
        if (snapshot)
            WorldSnapshot::update(m_player->getCellProperty(), m_player->getPosition_w());
        if (GameNetwork::isInstalled())
            GameNetwork::setSceneChannel();
        m_ready = true;
        if (s_hooks.sceneReadySent)
            s_hooks.sceneReadySent();
    }

    // what the loading page says: the terrain first, then the server objects
    if (LocalizationManager::isInstalled())
    {
        if (!terrainGenerated)
            CuiLoadingManager::setFullscreenLoadingString(StringId("ui", "generatingterrain").localize());
        else if (!serverObjects)
            CuiLoadingManager::setFullscreenLoadingString(StringId("ui", "loadingobjects").localize());
    }

    // the separate per-frame test of the end of loading
    if (m_ready && playerReady && serverObjects)
    {
        CuiLoadingManager::setFullscreenLoadingEnabled(false);                        // FullscreenLoadingDisabled, the page goes down
        m_loading = false;                                                            // +0xa3 := 0
        if (Audio::isInstalled())
            Audio::setNormalPreMixBuffer();                                           // AIL_set_preference(0x2a, 0x10), AIL_serve
        Audio::beginFadeIn();                                                         // the world fades in
        // with a player object the ready frame makes the waypoint objects of its maps (PlayerObject) and then handles the missions that
        // arrived while the player was still being set up (ClientMissionObject)
        if (PlayerObject *const playerObject = Game::getPlayerObject())
        {
            playerObject->createMissingWaypointObjects();
            ClientMissionObject::applyDeferredMissionObjectProcessing();
        }
        // a client that is not single player tells the server it is ready (NewbieTutorialResponse("clientReady"), GameNetwork::send; Core3 starts the tutorial on it)
        if (GameNetwork::isInstalled() && !Game::getSinglePlayer())
            GameNetwork::send(NewbieTutorialResponse("clientReady"), true);
        // the ship that jumped arrives from hyperspace: a new HyperspaceIoWin (operator new(0x5c)) plays the arrival stage once
        // in a space scene with a cockpit camera and the ship the player sits in (Game::getPlayerContainingShip)
        if (HyperspaceIoWin::getPlayHyperspaceBeforeSceneChange())
        {
            HyperspaceIoWin::setPlayHyperspaceBeforeSceneChange(false);
            ShipObject *const ship = Game::isSpace() && m_cameras[CI_cockpit] ? ShipObject::getPlayerContainingShip() : nullptr;
            if (ship)
                (void)new HyperspaceIoWin(static_cast<CockpitCamera *>(m_cameras[CI_cockpit]), ship, HyperspaceIoWin::S_leave, false);   // opens itself; the IoWinManager owns it
        }
        TerrainObject *const terrain = TerrainObject::getInstance();
        Log::write("GroundScene: scene loaded after %d updates (terrain chunks %d)", m_updateCount, terrain ? terrain->getNumberOfChunks() : -1);
        Log::write("GroundScene: the loading took %.0f ms (from the scene's set up)", RuntimeProbe::wallClockMilliseconds() - m_loadingStartMs);
        LoadingScreenPace::endLoading(m_updateCount);                                 // the loading frames' parts
        FastGroundLoad::endLoading();                                                 // fastGroundLoad
        endParallelLoading("at the end of the loading");   // parallelLoading
    }
}

// the server says the scene is ready.  The player is cast to a CreatureObject and every camera that follows the player is given it again (init gave them the
// same object), then +0xa5 := 1
void GroundScene::onServerSceneReady()
{
    if (m_player)
    {
        if (CockpitCamera *const camera = dynamic_cast<CockpitCamera *>(m_cameras[CI_cockpit]))
            camera->setTarget(m_player);
        if (ShipTurretCamera *const camera = dynamic_cast<ShipTurretCamera *>(m_cameras[CI_1]))
            camera->setTarget(m_player);
        if (m_chaseCamera)
            m_chaseCamera->setTarget(m_player);
        if (m_freeCamera)
            m_freeCamera->setTarget(m_player);                                        // on camera +0x254
        if (DebugPortalCamera *const camera = getPortalCamera())
            camera->setTarget(m_player);                                              // on camera +0x258
        if (StructurePlacementCamera *const camera = getPlacementCamera())
            camera->setTarget(m_player);
    }
    m_serverSceneReady = true;
}

void GroundScene::createClientPath(const std::vector<Vector> &points)
{
    delete m_clientPath;
    m_clientPath = nullptr;
    if (!points.empty())
    {
        m_clientPath = new ClientPathObject(points);                                  // operator new(0xa8)
        m_clientPath->addNotification(ClientWorld::getIntangibleNotification());
        m_clientPath->addToWorld();
        if (m_overheadMap)
            m_overheadMap->setClientPath(points);
    }
}

void GroundScene::destroyClientPath()
{
    delete m_clientPath;
    m_clientPath = nullptr;
    if (m_overheadMap)
        m_overheadMap->clearClientPath();
}

void GroundScene::alterPlaybackScripts(float elapsedTime) { PlaybackScriptManager::update(elapsedTime); }

void GroundScene::alterGameManagers(float elapsedTime)
{
    if (CommunityManager::isInstalled())
        CommunityManager::alter(elapsedTime);
    if (MatchMakingManager::getHost())
        MatchMakingManager::alter(elapsedTime);
    if (AwayFromKeyBoardManager::isInstalled())
        AwayFromKeyBoardManager::alter(elapsedTime);                                  // the automatic away from keyboard timer
}

bool GroundScene::cameraSteersPlayer() const
{
    switch (m_currentCamera)
    {
    case CI_cockpit:
        return m_cameras[CI_cockpit] && static_cast<const CockpitCamera *>(m_cameras[CI_cockpit])->isFirstPerson();
    case CI_1:
    case CI_free:
    case CI_5:
        return true;
    case CI_freeChase:
        return m_chaseCamera && m_chaseCamera->isHidden();
    default:
        return false;
    }
}

// the messages the active camera's map appended to its queue that the scene itself answers
void GroundScene::processInputMessages()
{
    InputMap *map = m_groundInputMap;                                                       // modes 0, 1, 2, 4: +0x4c
    if (m_currentCamera == CI_free)
        map = m_freeInputMap;                                                               // 3: +0x58
    else if (m_currentCamera == CI_6)
        map = m_placementInputMap;                                                          // 6: +0x54
    else if (m_currentCamera == CI_5)
        map = m_portalInputMap;                                                             // 5: +0x50
    MessageQueue *const queue = map ? map->getMessageQueue() : nullptr;
    if (!queue)
        return;
    bool resetInput = false;
    for (int i = 0; i < queue->getNumberOfMessages(); ++i)
    {
        int message = 0;
        float value = 0.0f;
        queue->getMessage(i, &message, &value, static_cast<uint32_t *>(nullptr));
        if (message == 0x1f1)
        {
            if (m_overheadMap)
                m_overheadMap->zoom(value > 0.0f);                                          // a value that is not above zero zooms out
        }
        else if (message == 499)
        {
            if (m_overheadMap)
                m_overheadMap->toggle();
        }
        else if (message == 0x21)
            resetInput = true;
        else if (message == 0xa6)
        {
            // the camera switch: the free camera (3) when the flag at +0xa2 is set, else the chase camera, or the ship cameras while the player sits in a ship seat
            if (!m_flagA2)
            {
                int camera = CI_freeChase;
                if (m_player)
                {
                    ClientObject *const clientObject = m_player->asClientObject();
                    CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
                    const int seatType = creature ? creature->getSeatType() : 0;
                    if (seatType == 1 || seatType == 3)
                        camera = CI_cockpit;
                    else if (seatType > 3 && seatType < 12)
                        camera = CI_1;
                }
                setCurrentCamera(camera);
            }
            else
                setCurrentCamera(CI_free);
            resetInput = true;
        }
    }
    if (resetInput)
        map->handleInputReset();
}

void GroundScene::updateMouseLook(float elapsedTime)
{
    Camera *const camera = static_cast<Camera *>(getCurrentCamera());
    if (!camera || !m_mouseTracker)
        return;
    GroundSceneInput::MouseLookInput input;
    camera->getViewport(input.viewportLeft, input.viewportTop, input.viewportRight, input.viewportBottom);
    input.mouseDeltaX = m_mouseTracker->getX();                                             // **(tracker + 0x14)
    input.mouseDeltaY = m_mouseTracker->getY();                                             // **(tracker + 0x18)
    const MouseLookServices &services = mouseLookServices();
    if (!services.getSmoothing)
        CoreDiag::unimplementedOnce("GroundScene::updateMouseLook: the CUI state of the mouse look (smoothing, the axis locks) is not bound: no smoothing, no locked axis");
    input.smoothing = services.getSmoothing ? services.getSmoothing() : 0.0;
    input.cameraMode = m_currentCamera;
    input.flagA2 = m_flagA2;
    input.disableYaw = services.getYawLocked ? services.getYawLocked() : false;             // the mouse look axis locks of the CUI
    input.disablePitch = services.getPitchLocked ? services.getPitchLocked() : false;
    input.invertPitch = s_invertMouse;
    GroundSceneInput::MouseLookOutput output[2];
    // improvement: on the paced path the smoothing runs on the frames of the original's pacing; off, and at and below 30 frames a second, the
    // original's call (GroundSceneInput::mouseLook) itself
    const int count = m_mouseLookPacing.step(input, elapsedTime, m_mouseDelta, output);
    for (int i = 0; i < count; ++i)
    {
        InputMap *map = nullptr;
        switch (output[i].queueSlot)
        {
        case GroundSceneInput::QS_ground: map = m_groundInputMap; break;
        case GroundSceneInput::QS_map58: map = m_freeInputMap; break;
        case GroundSceneInput::QS_map54: map = m_placementInputMap; break;                  // camera 6
        case GroundSceneInput::QS_map50: map = m_portalInputMap; break;                     // camera 5
        default: break;
        }
        if (MessageQueue *const queue = map ? map->getMessageQueue() : nullptr)
            queue->appendMessage(output[i].message, output[i].value, 0u);
    }
}

void GroundScene::draw() const
{
    if (s_groundSceneNoDraw)
        return;
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (s_loadingScreenRender)
        const_cast<GroundScene *>(this)->updateIntroSpin(terrain);
    Object *const camera = getCurrentCamera();
    unsigned char clear[3] = { 0, 0, 0 };
    bool belowWater = false;
    if (terrain)
    {
        const Vector cameraPosition = camera ? camera->getPosition_w() : Vector::zero;
        belowWater = terrain->isBelowWater(cameraPosition);
        const swg::terrain::PackedRgb clearColor = terrain->getClearColor();
        clear[0] = clearColor.r;
        clear[1] = clearColor.g;
        clear[2] = clearColor.b;
    }
    float savedNear[NUMBER_OF_CAMERAS], savedFar[NUMBER_OF_CAMERAS], savedFieldOfView[NUMBER_OF_CAMERAS];
    if (belowWater)
    {
        // under water: the fixed colour, near plane 0.1, far plane 500 on every camera (and the camera flag +0xd0)
        clear[0] = 0x4d;
        clear[1] = 0x73;
        clear[2] = 0x71;
        for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        {
            Camera *const c = static_cast<Camera *>(m_cameras[i]);
            if (!c)
                continue;
            savedNear[i] = c->getNearPlane();
            savedFar[i] = c->getFarPlane();
            savedFieldOfView[i] = c->getHorizontalFieldOfView();
            c->setNearPlane(0.1f);
            c->setFarPlane(500.0f);
            c->setHorizontalFieldOfView(savedFieldOfView[i]);
            if (GameCamera *const gameCamera = dynamic_cast<GameCamera *>(c))
                gameCamera->setFlag208(true);
        }
    }
    const int width = Graphics::getCurrentRenderTargetWidth();
    const int height = Graphics::getCurrentRenderTargetHeight();
    {
        static int s_logged = 0;
        if (s_logged++ < 2)
            Log::write("GroundScene::draw: render target %d x %d, clear %d %d %d, camera %p", width, height, clear[0], clear[1], clear[2], static_cast<void *>(camera));
    }
    Graphics::setViewport(0, 0, width, height, 0.0f, 1.0f);
    (void)s_letterBoxedViewport;
    if (camera)
        static_cast<Camera *>(camera)->setViewport(0, 0, width, height);
    // the original passes (r << 16) | (g << 8) | b: the alpha byte of the clear colour is 0
    const uint32_t argb = (static_cast<uint32_t>(clear[0]) << 16) | (static_cast<uint32_t>(clear[1]) << 8) | clear[2];
    Graphics::clearViewport(true, argb, true, 1.0f, true, 0);
    // the shadow volumes may be submitted only while the world and the selection markers draw (setAllowShadowSubmissions true .. false); the stencil pass then darkens the pixels
    // they left (with the current camera).  The original calls ShadowVolume::renderShadowAlpha unconditionally (it starts with clearProxyLocalShaderPrimitiveList); the
    // camera / installed guard only covers the scenes without a camera or without SetupClientObject (tests), where the original cannot draw at all
    ShadowVolume::setAllowShadowSubmissions(true);
    ClientWorld::draw();
    // selection / target markers after the world (other libraries)
    ShadowVolume::setAllowShadowSubmissions(false);
    if (camera && ShadowVolume::isInstalled())
        ShadowVolume::renderShadowAlpha(static_cast<const Camera *>(camera));
    Graphics::setViewport(0, 0, width, height, 0.0f, 1.0f);
    if (belowWater)
    {
        for (int i = 0; i < NUMBER_OF_CAMERAS; ++i)
        {
            Camera *const c = static_cast<Camera *>(m_cameras[i]);
            if (!c)
                continue;
            c->setNearPlane(savedNear[i]);
            c->setFarPlane(savedFar[i]);
            c->setHorizontalFieldOfView(savedFieldOfView[i]);
            if (GameCamera *const gameCamera = dynamic_cast<GameCamera *>(c))
                gameCamera->setFlag208(false);
        }
    }
    if (camera)
        drawHud(camera);
}

// is on, the world is drawn from camera 5 at the player's position and two meters above it, looking along a yaw that grows by 22.5 degrees per drawn frame once everything is
// preloaded and the terrain at the camera is fine; a whole turn later the camera of the player's posture is selected and the spin is over.
void GroundScene::updateIntroSpin(TerrainObject *terrain)
{
    if (s_loadingScreenRenderYaw < kTwoPi)
    {
        setCurrentCamera(CI_5);
        DebugPortalCamera *const camera = getPortalCamera();
        if (!camera || !m_player)
            return;
        camera->setParentCell(m_player->getParentCell());
        camera->setPosition_p(m_player->getPosition_p());                             // the three floats of the player's o2p transform, then slot 20 (positionChanged)
        const X87::Rounder r;
        (void)r;
        camera->move_p(CameraMath::rotateL2P_4361f0(camera->getTransform_o2p(), Vector(0.0f, 2.0f, 0.0f)));    // move_o of (0, 2, 0)
        camera->resetRotate_o2p();                                                    // the identity rotation, the counter 0, slot 21 (rotationChanged)
        if (s_loadingScreenRenderYaw != 0.0f)
            camera->yaw_o(s_loadingScreenRenderYaw);                                  // the re-orthonormalise counter, slot 21
        if (CachedFileManager::donePreloading() && SpacePreloadedAssetManager::donePreloading() && (!WorldSnapshot::isInstalled() || WorldSnapshot::donePreloading()) &&
            AsynchronousLoader::isIdle())                                                                     // the fourth test
        {
            // the position of the current camera must have terrain of the high level of detail under it (TerrainObject::hasHighLevelOfDetailTerrain
            const Object *const current = getCurrentCamera();
            const Vector probe = current ? current->getPosition_w() : Vector::zero;
            if (!terrain || terrain->hasHighLevelOfDetailTerrain(probe))
            {
                const double step = r(static_cast<double>(3.1415927f) * static_cast<double>(0.125f));                // fld pi; fmul 0.125
                s_loadingScreenRenderYaw = static_cast<float>(r(step + static_cast<double>(s_loadingScreenRenderYaw)));
                ++s_introSpinSteps;
            }
        }
    }
    else
    {
        int camera = CI_freeChase;
        if (m_player)
        {
            ClientObject *const clientObject = m_player->asClientObject();
            CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
            const int seatType = creature ? creature->getSeatType() : 0;
            if (seatType == 1 || seatType == 3)
                camera = CI_cockpit;
            else if (seatType > 3 && seatType < 12)
                camera = CI_1;
        }
        setCurrentCamera(camera);
        Log::write("GroundScene: intro camera spin finished after %d steps (camera %d selected)", s_introSpinSteps, camera);
        s_loadingScreenRender = false;
        if (ConfigClientGame::getAutoQuitAfterLoadScreen())
            Game::setDone();
    }
}

bool GroundScene::getLoadingScreenRender() { return s_loadingScreenRender; }
float GroundScene::getLoadingScreenRenderYaw() { return s_loadingScreenRenderYaw; }
void GroundScene::setLoadingScreenRender(bool render, float yaw)
{
    s_loadingScreenRender = render;
    s_loadingScreenRenderYaw = yaw;
}

void GroundScene::setModeCallback(ModeCallback callback, void *context)
{
    m_modeContext = context;
    m_modeCallback = callback;
    m_modeMapShown = m_overheadMap && m_overheadMap->getRenderMap();
}

namespace
{
    // NewbieTutorialResponse(name) reliably to the server (GameNetwork::send)
    void sendNewbieTutorialResponse(const char *name)
    {
        if (GameNetwork::isInstalled())
            GameNetwork::send(NewbieTutorialResponse(name), true);
    }
    void zoomCameraReported(void *) { sendNewbieTutorialResponse("zoomCamera"); }
    void overlayMapReported(void *) { sendNewbieTutorialResponse("overlayMap"); }
    void changeLookAtTargetReported(void *) { sendNewbieTutorialResponse("changeLookAtTarget"); }
}

void GroundScene::onNewbieTutorialRequest(const std::string &request)
{
    if (request == "zoomCamera")
    {
        if (m_chaseCamera)
            m_chaseCamera->setCallback(&zoomCameraReported, this);
    }
    else if (request == "overlayMap")
        setModeCallback(&overlayMapReported, this);
    else if (request == "changeLookAtTarget")
    {
        if (m_player)
            if (PlayerCreatureController *const controller = dynamic_cast<PlayerCreatureController *>(m_player->getController()))
                controller->setTargetChangedCallback(&changeLookAtTargetReported, this);
    }
}

// the screen effects of the current camera (flash, screen colour, screen shader), the overhead map, then the object at +0xd4 (operator new(1) in the
// constructor) whose draw is the ship target indicator of the cockpit / turret cameras: it returns at once unless camera 0 or 1 is current (and while the
// DebugFlags key ClientGame/SpaceTargetBracketOverlay disable is set, its retail default), so on the ground it draws nothing.
void GroundScene::drawOverlays() const
{
    if (GameCamera *const camera = dynamic_cast<GameCamera *>(getCurrentCamera()))
        camera->renderScreenEffects();
    if (m_overheadMap)
        m_overheadMap->render();
    if (m_spaceTargetBracketOverlay)
        m_spaceTargetBracketOverlay->draw();
}

MessageQueue *GroundScene::getMessageQueue() const
{
    if (m_currentCamera == CI_free)
        return m_freeInputMap ? m_freeInputMap->getMessageQueue() : nullptr;
    if (m_currentCamera == CI_5)
        return m_portalInputMap ? m_portalInputMap->getMessageQueue() : nullptr;      // camera 5: the map at +0x50
    return m_groundInputMap ? m_groundInputMap->getMessageQueue() : nullptr;
}

int GroundScene::getServerTime() const
{
    // `add eax, ecx`: the 32 bit time(NULL) (_time32) plus +0xc0, wrapping (no signed overflow)
    return static_cast<int>(static_cast<uint32_t>(std::time(nullptr)) + static_cast<uint32_t>(m_serverTimeOffset));
}

// the stream handler.  The captured-stream hosts (WorldReplay) deliver the server's messages here instead of through the MessageDispatch receiver the live game
// connects: the messages whose branches act on the scene itself (CmdSceneReady, the client path, the flattened theater) go to the receiver's branches, the space
// messages to the space branches, all of them to the store
void GroundScene::receiveMessage(const uint8_t *data, size_t size)
{
    uint16_t count = 0;
    uint32_t type = 0;
    if (m_receiver && GameNetworkMessage::peekHeader(data, size, count, type))
    {
        static const uint32_t s_sceneReady = GameNetworkMessage::calculateType("CmdSceneReady");
        static const uint32_t s_createPath = GameNetworkMessage::calculateType("CreateClientPathMessage");
        static const uint32_t s_destroyPath = GameNetworkMessage::calculateType("DestroyClientPathMessage");
        static const uint32_t s_flattened = GameNetworkMessage::calculateType("IsFlattenedTheaterMessage");
        static MessageDispatch::Emitter s_replayEmitter;
        if (type == s_sceneReady || type == s_createPath || type == s_destroyPath || type == s_flattened)
        {
            const GameMessageEnvelope envelope(type, Archive::ByteStream(data, size));
            m_receiver->receiveMessage(s_replayEmitter, envelope);
        }
        // the ten space names the same receiver of the original is connected to go to the space branches, as the live
        // MessageDispatch path delivers them
        else if (m_spaceSceneReceiver)
        {
            for (int b = 0; b < SpaceSceneReceiver::B_count; ++b)
            {
                if (type != GameNetworkMessage::calculateType(SpaceSceneReceiver::getMessageName(static_cast<SpaceSceneReceiver::Branch>(b))))
                    continue;
                const GameMessageEnvelope envelope(type, Archive::ByteStream(data, size));
                m_spaceSceneReceiver->receiveMessage(s_replayEmitter, envelope);
                break;
            }
        }
    }
    if (m_messages)
        m_messages->handleMessage(data, size);
}
