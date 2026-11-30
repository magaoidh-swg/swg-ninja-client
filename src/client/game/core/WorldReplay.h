// drives the reconstructed Game loop with a captured server stream (no original counterpart)
// WorldReplay.h
//
// `SwgClient_r.exe --world-replay <capture.bin> --screenshot <out.png>`: the real Game::runGameLoopOnce drives a GroundScene that is built from the
// captured CmdStartScene (the scene name, the player template, the start position) while the rest of the captured server stream (SceneCreateObjectByCrc, the baselines,
// the deltas, ...) is fed to the scene's GroundSceneMessages a slice per frame -- what the network pump of the original does.  The scene loads the terrain of the
// scene id, creates the objects through ClientWorld, places the free camera at the player and draws through RenderWorld / ShaderPrimitiveSorter.  After the scene is
// ready two frames are written through Graphics::screenShot: the first from the player's position and heading, the second after a scripted camera
// rotation.  A report (key=value lines) describes what was submitted and where the camera was.
// The same scene is what the live `--world-test` path drives when the user runs it with a rendering window (LiveWorld in the executable); that path needs
// credentials, which only the user's dialog provides: automated runs always replay.
#ifndef SWG_CLIENT_GAME_CORE_WORLDREPLAY_H
#define SWG_CLIENT_GAME_CORE_WORLDREPLAY_H

#include "WalkReplay.h"

#include <string>
#include <vector>

class ConfigFile;
class TreeFile;
class GroundScene;

struct WorldReplayOptions
{
    WorldReplayOptions()
    : eyeHeight(1.7f), messagesPerFrame(250), maxFrames(4000), waitForFineTerrain(true), settleFrames(4), rotateYawRadians(0.9f), secondShot(true), terrainBudgetSeconds(0.0),
      overviewShot(true), overviewHeight(120.0f), overviewPitchRadians(0.55f), forcedTimeOfDay(-1.0f), hasCamera(false), cameraX(0.0f), cameraZ(0.0f), cameraYawDegrees(0.0f), walk(false) {}
    const ConfigFile *config = nullptr;   // read by Game::install (the [Graphics] brightness / contrast / gamma options)
    std::string capturePath;
    std::string screenshotPath;        // "<name>.png": the first shot; "<name>_rotated.png" the second; ".tga" siblings are what Graphics::screenShot wrote
    float eyeHeight;                   // camera height above the player's position
    int messagesPerFrame;              // how many captured messages one frame feeds
    int maxFrames;                     // give up after that many frames
    bool waitForFineTerrain;           // keep settling (at most 600 frames) until the chunk under the camera is 16 m wide, the size the flora lives on
    int settleFrames;                  // frames drawn after the scene is ready before the first shot
    float rotateYawRadians;            // the scripted rotation of the second shot
    bool secondShot;
    double terrainBudgetSeconds;       // unused (the scene decides)
    bool overviewShot;                 // a third shot from `overviewHeight` above the player, looking down by `overviewPitchRadians` (many objects in the frustum)
    float overviewHeight;
    float overviewPitchRadians;
    bool hasCamera;                    // the free camera stands at (cameraX, terrain height + eyeHeight, cameraZ) heading cameraYawDegrees instead of at the player
    float cameraX, cameraZ, cameraYawDegrees;
    bool shadowAb = false;             // after the first shot, three consecutive frames from the same camera: shadows as set ("_ab_on"), again ("_ab_on2", the noise reference), with ShadowManager disabled ("_ab_off")
    bool bloomAb = false;              // --bloom-ab (test only): the same three frames with the bloom switched off in the last one (Bloom::setEnabled(false): the next Bloom::preSceneRender
                                       // disables it); the bloom as the machine options set it in the first two, restored after the triplet
    bool particleAb = false;           // the same three frames with the emitter draw calls suppressed in the last one (ParticleManager::setSkipDrawForTesting); shadows stay as set
    bool walk;                         // after the shots the player walks (WalkReplay.h): terrain, an obstacle, the lit cells of the buildings
    bool introSpin = false;            // keep GroundScene's intro camera spin (camera 5 circles the player while the scene loads); the replay looks through its free camera, so it ends the spin at once unless this is set (or the environment variable SWG_REPLAY_INTRO_SPIN is 1)
    bool overheadMap = false;          // show the ground scene overhead map (OverheadMap::toggle, the CMD_radarMap key) when the scene is ready, or set SWG_REPLAY_OVERHEAD_MAP=1
    float forcedTimeOfDay;             // >= 0 pins the environment to that fraction of the day cycle (0 = 06:00 dawn) before the shots; < 0 keeps the server's time
    float holdSeconds = 0.0f;          // > 0 keeps the scene running for that much game time after the shots (the original client simply keeps running; the HUD keeps updating)
    // --cui with --world-replay: called right after Game::install (the managers the CUI needs from the game) and installed as Game::Hooks::uiUpdate (CuiManager::update)
    void (*afterGameInstall)() = nullptr;
    void (*uiUpdate)(float elapsedTime) = nullptr;
    // scripted input after the shots (and the walk): called before every frame with the frame number of the phase; false ends the phase.  The application's
    // CuiInputScript feeds IoEvents through the IoWinManager and records what the live chain did with them.
    bool (*scriptedInput)(int frame, GroundScene &scene) = nullptr;
    void (*beforeTeardown)() = nullptr;      // called after the shots, before the scene is detached (the scene change message tears the CUI windows down)
    // the scene change probe (SWG_TEST_SCENE_CHANGE) calls this in the new scene once it passed (the application's flow probe: travel / dance / social messages through the
    // production dispatch).  Appends lines that start with PASS or FAIL; false when a check failed.
    bool (*afterSceneChange)(GroundScene &scene, std::vector<std::string> &lines) = nullptr;
};

// the scene change probe (SWG_TEST_SCENE_CHANGE=1 with --cui --world-replay): a planet change while a scene runs.  After the replay's shots the captured CmdStartScene is
// emitted again as the server sends it (GameNetwork::Listener -> startScene -> the application's leave / create hooks), the object stream after it is routed through the production
// GameMessageRouter to the new scene, and the world of the first scene is compared with the second's.
struct SceneChangeReport
{
    SceneChangeReport() { clear(); }
    void clear();
    bool ran;
    bool ok;
    std::string failure;
    int sceneChangedAnnouncements;      // Game::SCENE_CHANGED emitted during the change (the old scene's setScene(0) and the new scene's)
    int worldObjectsBefore, worldObjectsAfter;      // objects in all World lists: first scene (shots done) / second scene (loaded)
    int footprintsBefore, footprintsAfter;          // LotManager structure footprint entries
    int oldObjectsWatched, oldObjectsAlive;         // watchers of the first scene's world objects (but the player and the terrain): how many still point at an object
    bool oldPlayerGone, oldTerrainGone, oldSceneGone;
    bool newTerrain, newPlayer, newPlayerInWorld, newSceneReady, newSceneIsGameScene;
    bool worldInstalled, musicInstalled, routerGateOpen;
    bool loadingPageUp, loadingPageDown;            // CuiLoadingManager's full screen loading state right after the change / after the new scene loaded
    int framesToReady, messagesFed;
    int terrainChunksAfter, objectsRenderedAfter;
    bool flowsRan, flowsOk;                         // the application's flow probe (WorldReplayOptions::afterSceneChange)
    std::vector<std::string> flowLines;             // its PASS / FAIL lines
    float playerX, playerY, playerZ;                // the second scene's player at the end
    std::string shot;
    double coverage;
    int distinctColors;
    // the stall of the change in milliseconds of real time: the whole CmdStartScene delivery (the old scene left, the new one constructed: the loading page can
    // come up only after it), the leave (~GroundScene + the object stream store reset), the destructor's slowest phases and the sizes it tore down
    double changeMs, leaveMs, teardownMs, resetWorldMs, teardownWorldMs, teardownTerrainMs, teardownSceneChangedMs, constructMs;
    int teardownChunks, teardownObjects;
};

// the single player probe (SWG_TEST_OFFLINE_SCENE=1 with --world-replay): after the shots the game goes single player (Game::setSinglePlayer, what the login screen's
// "local" button does), the replay's network scene is left (IoWin::close + delete, as GameNetwork::startScene leaves a scene) and the scene selection's single player scene is
// built on the capture's terrain (OfflineScene::startScene -> GroundScene + Game::setScene, the tail of SwgCuiSceneSelection::loadScene).  Then the
// Locations dialog's offline teleport (OfflineScene::teleport, the single player branch of SwgCuiLocations::OnButtonPressed) moves the player inside the planet and
// finally to another planet (a new single player scene of the player's template).
struct OfflineSceneReport
{
    OfflineSceneReport() { clear(); }
    void clear();
    bool ran, ok;
    std::string failure;
    // the scene
    bool singlePlayer;                          // Game::getSinglePlayer while the probe runs
    bool started, isGameScene, oldSceneGone, oldPlayerGone;
    bool serverSceneReadyAtStart;               // +0xa5 set by the constructor (no server answers CmdSceneReady)
    bool loadingAtStart, sceneReady;            // +0xa3 right after the constructor / the loading ended
    int framesToReady;
    std::string playerName, playerDebugName, playerTemplate, expectedName, expectedTemplate;
    float playerX, playerY, playerZ;            // the player once the scene is ready
    float expectedX, expectedY, expectedZ;      // [ClientGame] singlePlayerStartLocationX / Y / Z
    bool playerInWorld, playerAuthoritative, collisionPlayer, playerControllerIsPlayer;
    int terrainChunks;
    std::string shot;
    double coverage;
    int distinctColors;
    // the teleport inside the planet
    bool localRan, localResult, localSceneKept, localTransformSent;
    float localTargetX, localTargetZ, localEndX, localEndZ;
    // the teleport to another planet
    bool otherRan, otherResult, otherSceneReplaced, otherOldPlayerGone, otherNewPlayer, otherSceneReady, otherTransformSent, otherCameraPathLoaded;
    std::string otherTerrain, otherCurrentTerrain, otherPlayerTemplate;
    float otherTargetX, otherTargetZ, otherEndX, otherEndZ;
    int otherFramesToReady, otherTerrainChunks;
    std::string otherShot;
    double otherCoverage;
    int otherColors;
    // a teleport to a terrain file that does not exist: the dialog stays, nothing changes
    bool missingRan, missingResult, missingReported, missingSceneKept;
};

struct WorldReplayReport
{
    WorldReplayReport() { clear(); }
    void clear();
    SceneChangeReport sceneChange;              // ran == false unless SWG_TEST_SCENE_CHANGE is set
    OfflineSceneReport offlineScene;            // ran == false unless SWG_TEST_OFFLINE_SCENE is set
    bool ok;
    std::string failure;
    std::string sceneName, terrainFile;
    long long playerId;
    float startX, startY, startZ;               // CmdStartScene start position
    float cameraX, cameraY, cameraZ;            // free camera position of the first shot
    float cameraYaw;
    float rotatedCameraYaw;
    float rotatedCameraX, rotatedCameraY, rotatedCameraZ;
    float eyeHeight;
    int messagesTotal, messagesFed;
    int framesRun, framesWhileLoading;
    int realObjects;                            // real objects the stream created
    int objectsRendered;                        // objects whose appearance rendered in the first shot frame
    int terrainLeaves, terrainChunksAlive, terrainChunksSubmitted, terrainTilesSubmitted, terrainNodes;
    int terrainChunksCreated;
    int terrainModificationLayers;              // the objects whose terrain modification layer is in the terrain (buildings, flattened theaters)
    bool sceneReadySent, serverSceneReady;      // the scene sent CmdSceneReady (+0xa4) and got the server's (+0xa5) before its loading ended
    // the asynchronous loader (Game::install) and the TreeFile caches: at the end of loading (the GroundScene ready test needs the
    // loader idle) and at the end of the replay; every request queued by add() must have had its callback run
    bool loaderInstalled, loaderIdleAtReady, loaderIdleAtEnd, fileCachingDoneAtReady;
    int loaderExtensions, loaderExtensionsBound, loaderFileRecordLists;
    int loaderRequestsAtReady, loaderCallbacksAtReady, loaderCancelledAtReady, loaderRequests, loaderCallbacks, loaderCancelled, loaderFilesRead;
    int searchCacheFiles;                       // the CachedFileManager's cache list in the TreeFile's search cache (TreeFile::cacheFile)
    long long searchCacheBytes;
    int preloadedAssets;                        // PreloadedAssetManager: the assets of [PreloadedAssets] held
    // the MemoryManager at the end of the replay, Game's memory limit collections and the preload report line
    unsigned long memoryBytesAllocated;
    unsigned long memoryMaximumBytesAllocated;
    int memoryAllocations;
    int memoryLimitMegabytes;
    bool memoryCounting;                        // the counting operator new is linked (SwgClient)
    int garbageCollections;
    double preloadSeconds;
    double preloadMegabytes;
    int terrainLeavesInCone;                    // independent geometry: leaves inside the horizontal view cone of the first shot
    int objectsInViewCone;                      // real objects with a drawable appearance inside the cone and the far plane (excluding the player and objects in cells)
    float farPlane, horizontalFov;
    double terrainGenerateSeconds, terrainCreateSeconds;
    int sorterObjectPrimitives;                 // primitives handed to the ShaderPrimitiveSorter besides the terrain nodes (first shot frame)
    std::string shot1, shot2, shot3;            // png paths ("" when not written); shot3 is the overview
    float overviewX, overviewY, overviewZ, overviewYaw, overviewPitch;
    int objectsInOverviewFrustum;               // objects with a drawable appearance inside the (conservative, margin = object radius) frustum of the overview shot
    int objectsInsideOverviewFrustum;           // the same with margin -radius: objects that lie completely inside
    int objectsRenderedOverview, sorterObjectPrimitivesOverview, terrainChunksSubmittedOverview, terrainTilesSubmittedOverview;
    double coverage3;
    int distinctColors3;
    double difference13;
    // image metrics of the shots (computed from the TGA that Graphics::screenShot wrote)
    double coverage1, coverage2;                // fraction of pixels that differ from the scene's clear colour
    int distinctColors1, distinctColors2;       // distinct 4:4:4 quantised colours
    double difference12;                        // mean absolute channel difference between the two shots (0 .. 255)
    unsigned char clearR, clearG, clearB;
    int width, height;
    std::vector<std::string> unimplemented;     // the UNIMPLEMENTED texts logged in this process
    // the shadow and particle draw statistics up to the first shot (cumulative counters of the draw paths)
    int blobPrimitivesSubmitted, blobVerticesSubmitted, blobPrimitivesDrawn, blobObjects;
    int shadowVolumesSubmitted, shadowVolumesAnimating, shadowScreenAlphaDrawn;
    int particleEffectsRendered, particleEmitterPrimitivesSubmitted, particleEmitterPrimitivesDrawn, particlesDrawn, particleEffectAppearances;
    // --shadow-ab: pixels (summed channel difference > 12) between the consecutive frames: on -> on2 is the noise, on -> off the shadows
    bool abTaken;
    int abNoiseDarker, abNoiseLighter, abDarker, abLighter;
    std::string abOn, abOn2, abOff;
    std::vector<std::string> particleEffects;   // the effects submitted in the first shot frame: "<template> x y z particles"
    int skinnedPrimitiveDraws;                  // SoftwareBlendSkeletalShaderPrimitive::draw calls up to the first shot (the CPU skinned creature primitives)
    std::vector<std::string> appearanceClassesInCone;   // first shot: "<appearance class> inCone=<n> rendered=<m>" (rendered: DPVS reported the instance visible)
    // first shot: the datapad managers installed by Game::install, fed by the SCENE_CHANGED message and LocalizationManager
    bool localizationInstalled;                 // SetupSharedGame ran LocalizationManager::install
    std::string clientRegionPlanet;             // ClientRegionManager's current planet (loaded on Game::SCENE_CHANGED)
    int clientRegionCount;                      // regions of that planet in the sphere tree
    std::string regionAtPlayer;                 // getRegionOnCurrentPlanetAtPoint(player position), "table:text" or empty
    std::string regionAtPlayerText;             // that StringId localized, narrowed
    int moodCount;                              // MoodManagerClient: moods read from the moods string table
    int planetMapLocations;                     // PlanetMapManagerClient: stored static + dynamic + persist locations (GetMapLocationsResponseMessage)
    int attributeListsCached;                   // ObjectAttributeManager: objects with a cached attribute list (AttributeListMessage)
    // the managers GroundScene::alter drives each frame: PlaybackScriptManager::update calls so far and whether the community, match making
    // and away from keyboard managers are installed (the application installs them after Game::install)
    unsigned long playbackScriptUpdates;
    bool communityManagerInstalled, matchMakingManagerInstalled, awayFromKeyBoardManagerInstalled;
    // first shot: the clientGame WorldSnapshot (snapshot/<scene>.ws) and the baked texture renderers
    int snapshotNodes;                          // nodes of the loaded snapshot (cells and their contents included)
    int snapshotLoadedNodes;                    // root nodes the update made objects of (the loaded list)
    int snapshotObjectsCreated, snapshotObjectsRefused;   // WorldSnapshot::getCounters (creates by update / loadIfClientCached, refusals)
    int snapshotBuildings, snapshotCells;       // objects in the world with a PortalProperty / a CellProperty of their own (buildings and their cells)
    int textureRendererTemplates;               // TextureRendererList: named templates loaded (the .trt files of the skeletal meshes)
    // first shot: the environment and the objects of the terrain appearance
    int timeHour, timeMinute;                   // GroundEnvironment: the hour / minute of the day at the first shot
    float timeOfDayFraction;                    // the fraction of the day cycle
    bool fogEnabled;
    float fogDensity;
    int floraManagers, waterManagers, waterObjects;     // the managers the appearance owns (collaborators)
    int dynamicFloraNodes, dynamicFloraQueued, dynamicFloraPrimitives;   // dynamic near + far flora: radial nodes, nodes queued in buckets, quad primitives of the last draw
    int staticFloraNodes, staticFloraFloraNodes;         // static non collidable flora: radial nodes with flora, distinct appearances
    int skyObjects;                             // sky, cloud, star, sun and moon objects that carry an appearance
    bool belowWater;                            // the first shot's camera is below the water table
    WalkReport walk;                            // the walk phase (options.walk)
    // live2 fixes 3, first shot: the player's slotted container (SwgCuiInventory::performActivate reads the "inventory" slot)
    bool playerSlottedContainer;                // the player creature has a SlottedContainer
    int playerContainerContents;                // items the container holds (Container::depersistContents of the containment updates)
    int playerSlottedItems;                     // of those, the items placed in a slot of the slot map
    std::string playerInventory;                // CreatureObject::getInventory: "<id> <template>", empty when the slot is empty
    std::string playerDatapad;                  // CreatureObject::getDatapad
    // first shot and again at the overview shot: the objects drawn with the default appearance (the box with the question mark)
    int defaultAppearanceObjects;               // world objects and their child objects whose appearance template is the default appearance's
    std::vector<std::string> defaultAppearanceTemplates;   // "<object template> objects=<n> nearest=<m> appearanceFilename=<name>"
    int defaultAppearanceRequests;              // AppearanceTemplateList: every request the default appearance answered in this process
    std::vector<std::string> defaultAppearanceFallbacks;   // "<reason>: <requested name> x<requests>"
    int collidableFloraObjects;                 // the terrain's live static collidable flora objects (ProceduralTerrainAppearance::createFlora)
    int collidableFloraCached;                  // the parked ones (their chunk was dropped; createFlora revives them)
    int collidableFloraDefault;                 // of the live and the parked ones, the ones with the default appearance (counted in defaultAppearanceObjects too)
    std::string collidableFloraCalls;           // ProceduralTerrainAppearance::getCreateFloraStatistics: "calls=.. alreadyThere=.. cleared=.. outsideChunk=.. noHeight=.. noFlora=.. revived=.. created=.."
};

// "terrain/<scene>.trn" for the scene name of CmdStartScene (the server sends the bare name; a path is kept)
std::string terrainFileNameForScene(const std::string &sceneName);

// Runs the replay in a process whose graphics, input, file system and object systems are up (SwgClient's WinMain).  Writes `<screenshot>.report.txt`.
bool runWorldReplay(const WorldReplayOptions &options, const TreeFile &files, WorldReplayReport &report);

// Writes the report as key=value lines
bool writeWorldReplayReport(const std::string &path, const WorldReplayOptions &options, const WorldReplayReport &report);

// the image helpers of the replay for the other hosts of this library (SpaceFlightReplay): the TGA "<base>.tga" that Graphics::screenShot wrote, written as
// "<base>.png", its coverage (the pixels that differ from `clear` by more than 8 in a channel) and its distinct 4:4:4 colours; false when the TGA is missing / unreadable
bool convertWorldReplayShot(const std::string &base, const unsigned char clear[3], std::string &png, double &coverage, int &distinctColors, int &width, int &height);
// the mean absolute channel difference of two TGAs ("<base>.tga"); -1 when one is missing or the sizes differ
double worldReplayShotDifference(const std::string &baseA, const std::string &baseB);

#endif
