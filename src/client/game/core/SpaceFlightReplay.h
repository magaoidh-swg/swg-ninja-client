// the offline space flight (no original counterpart; it only drives original code paths)
// SpaceFlightReplay.h
//
// `SwgClient_r.exe --space-flight <zone> --screenshot <out.png>`: the single player path of the original into a space zone, with a ship to fly.
//   1. Game::install, Game::setSinglePlayer (what the login screen's "local" button does), OfflineScene::startScene("terrain/<zone>.trn", the player template): the single
//      player GroundScene on the space terrain (ClientSpaceTerrainAppearance + SpaceEnvironment).
//   2. The ship: the original has no single player ship flow of its own -- its ShipObject constructor only gives every ship that is created while the game is
//      single player the debugging X-Wing baselines (chassis "player_xwing", eng_generic, two disruptors, a booster, a shield).  The host creates the ship from
//      object/ship/player/shared_player_xwing.iff the way GroundSceneMessages creates a server object (createObject, the render world / portal notifications, the
//      default controller, a network id, begin / end baselines, addToWorld) and seats the player in its pilot slot through ClientObject::updateContainment,
//      which is what an UpdateContainmentMessage from the server does: the seat type becomes 1, CreatureObject::enterShipPilotSeat -> ShipObject::onShipPilotMounted
//      gives the ship its PlayerShipController, and the intro camera spin ends on the cockpit camera.
//   3. Once the scene is loaded: a shot from the cockpit (the environment), then the scripted flight: the space input scheme replaces the ground map (what
//      SwgCuiHudFactory::createHud does through GroundScene::resetGroundInputScheme; the InputScheme hooks are bound here when the CUI did not) and key events
//      (W: CMD_shipThrottleUp, D: CMD_shipYawRight of input/spaceinputmap_default.iff) go through IoWinManager -> GroundScene -> InputMap -> the controller queue
//      -> PlayerShipController::realAlter.  The report says which path moved the ship.
//   4. A shot after the turn, then (optional) the jump: a HyperspaceIoWin (S_enter) plays the cockpit and the third person stages; then a second space zone is started, the
//      ship and the player are made again and the end of loading of the GroundScene starts the arrival (HyperspaceIoWin S_leave).
// The report (key=value lines, "<base>.report.txt") describes the environment objects, the ship, the flight, the shots and the hyperspace stages.
// With the CUI (`--cui --space-flight <zone>`, the loading screens run) the application's CUI runs inside the Game loop and the scenes come one after the other as a
// player meets them: the first scene of the session on a planet (the special first loading page while [ClientUserInterface] messageOfTheDayTable is set, else the planet's
// page), the zoning to another planet (/Load2, SwgCuiLoadingGround::setLoadingInfo), the zoning into the space zone (/SpaceLoading, SwgCuiLoadingSpace::setupPage)
// where the flight takes place, and the jump with the arrival in the next space zone (/SpaceLoading, then HyperspaceIoWin S_leave once the page went down).
// For each the report has the loading page the CUI showed while the scene loaded, a shot of it, and the page after the load.
#ifndef SWG_CLIENT_GAME_CORE_SPACEFLIGHTREPLAY_H
#define SWG_CLIENT_GAME_CORE_SPACEFLIGHTREPLAY_H

#include <string>
#include <vector>

class ConfigFile;
class TreeFile;

struct SpaceFlightOptions
{
    const ConfigFile *config = nullptr;
    std::string zone = "space_tatooine";                                       // terrain/<zone>.trn
    std::string screenshotPath;                                                // "<base>.png"
    std::string playerTemplate = "object/creature/player/shared_human_male.iff";
    std::string shipTemplate = "object/ship/player/shared_player_xwing.iff";
    int maxFrames = 6000;
    float throttleSeconds = 3.0f;                                              // W held
    float cruiseSeconds = 2.0f;                                                // nothing held
    float turnSeconds = 1.5f;                                                  // D held
    bool hyperspace = true;                                                    // the jump and the arrival
    std::string arrivalZone = "space_naboo";
    // the loading screens run (the application's CUI): bound by the application when it runs the CUI, else null
    void (*afterGameInstall)() = nullptr;                                      // after Game::install (the CUI's game dependents, the backdrop, the first loading enable)
    void (*uiUpdate)(float elapsedTime) = nullptr;                             // Game::Hooks::uiUpdate (CuiManager::update)
    std::string (*describeLoadingPage)() = nullptr;                            // "" without a loading page, else "page=<mediator>;key=value;..." of the page that is up
    bool loadingScreens = false;                                               // the planet scenes before the space zone (needs describeLoadingPage)
    std::string groundZone = "tatooine";                                       // the first scene of the session
    std::string secondGroundZone = "naboo";                                    // the zoning to another planet
    // --space-target: a second ship ahead of the player (60 m right, 15 m up, 400 m ahead) that the player looks at (CreatureObject::setLookAtTarget),
    // for the ship target indicator of the cockpit camera (SpaceTargetBracketOverlay, drawn by GroundScene::drawOverlays when its DebugFlags key
    // [ClientGame/SpaceTargetBracketOverlay] disable is false) and the radar.  With the overlay enabled the first cockpit shot is taken a second time with the overlay
    // switched off ("<base>_nobrackets"), so the two pictures differ only by what the overlay drew.
    bool targetShip = false;
    // --space-group: a group, mission critical objects, enemies and a space station around the player's ship once the scene is up.  The run then shows every
    // ship's bracket (showTargetStatusForAllShips) in the colour of its kind, the HUD's mission critical and group ship boxes (through the space
    // mode hooks of SpaceHudBindings), the off-screen arrow towards a look-at target behind the ship, the planet map key in a ship (the space zone map)
    // and the station registration of AutoCommManager.  Needs the CUI for the boxes and the zone map.
    bool groupScene = false;
    // the user interface probes of the CUI run (bound by the application with --cui, else null): key=value text about "keys" (CuiIoWin's input state), "hud" (the
    // HUD's selection boxes), "zonemap" (the space zone map window); and an action of the CuiActionManager ("planetMap" ...)
    std::string (*describeUi)(const std::string &what) = nullptr;
    bool (*performUiAction)(const std::string &id, const std::string &params) = nullptr;
};

// one scene change of the loading screens run: what the CUI showed while the scene loaded
struct SpaceFlightLoadingCase
{
    std::string name;                                                          // first / ground / space / hyperspace
    std::string terrainFile;
    bool started = false, loaded = false;
    std::string page;                                                          // the loading page while loading (describeLoadingPage at the shot)
    std::string pagesSeen;                                                     // the mediators seen up while loading, in order ("LoadingSpace,..." without repeats)
    std::string pageAfter;                                                     // the page after the load ("" = none)
    int framesLoading = 0, framesWithPage = 0;
    std::string shot;
    double coverage = 0.0;
    int colors = 0;
};

struct SpaceFlightReport
{
    bool ok = false;
    std::string failure;
    std::string zone, terrainFile, appearanceClass;
    int framesRun = 0, framesToReady = 0;
    // the space terrain
    bool spaceAppearance = false;
    float mapWidth = 0.0f;
    unsigned char clearR = 0, clearG = 0, clearB = 0;
    int environmentLights = 0, parallelLights = 0, environmentObjects = 0, distantObjects = 0, celestials = 0;
    bool skyBox = false, stars = false, fogEnabled = false;
    int nebulas = 0;
    // the ship and the pilot
    std::string shipTemplate, pilotArrangement;
    bool shipCreated = false, shipInWorld = false, pilotSeated = false, playerShipController = false, cockpitCameraTargetsShip = false;
    int seatType = 0, cameraIndex = -1, componentCount = 0;
    float engineSpeedMaximum = 0.0f, shipActualSpeedMaximum = 0.0f;
    // the flight
    std::string inputPath;                                                     // "keys" (the space input map) or "messages" (the controller queue directly)
    float throttleAfter = 0.0f;
    float startX = 0, startY = 0, startZ = 0, endX = 0, endY = 0, endZ = 0;
    float startYaw = 0.0f, endYaw = 0.0f;
    float distance = 0.0f, forwardDistance = 0.0f, flightSeconds = 0.0f, finalSpeed = 0.0f;
    // the flight on the clock the ship flies by: the object alter scheduler's (AlterScheduler adds a frame's time in whole milliseconds, truncated, and
    // bumps a frame under 1 ms to 1 ms; PlayerShipController::realAlter moves the dynamics model by the alter time it gets).  flightSeconds is
    // Game::getElapsedTime's, the sum of the frame times.  The speed check bounds the distance by the scheduler's seconds.
    float flightSchedulerSeconds = 0.0f;
    int flightFrames = 0, flightFramesUnder1ms = 0;
    bool transformMatchesModel = false;                                        // the ship's transform is the dynamics model's (PlayerShipController keeps them in step)
    // the shots
    std::string shot1, shot2, shot3;
    double coverage1 = 0, coverage2 = 0, coverage3 = 0, difference12 = 0;
    int colors1 = 0, colors2 = 0, colors3 = 0, width = 0, height = 0;
    // the jump and the arrival
    bool hyperspaceRan = false, hyperspaceOk = false;
    bool hyperspaceDataLoaded = false;
    std::vector<std::string> stagesSeen;
    int hyperspaceFrames = 0;
    bool playBeforeSceneChangeAfterEnter = false, environmentDisabled = false;
    float hyperspaceShipMove = 0.0f;
    bool arrivalStarted = false, arrivalFinished = false;
    std::string arrivalZone;
    std::string pageWhenArrivalStarted;                                        // the loading page up in the frame the arrival started ("" = none)
    std::vector<SpaceFlightLoadingCase> loadingCases;
    // the target ship and the target brackets (--space-target)
    bool targetCreated = false, lookAtTargetSet = false, overlayInstalled = false, overlayDisabled = true;
    int brackets1 = 0, brackets2 = 0;                                          // SpaceTargetBracketOverlay::getLastBrackets after the cockpit shot / after the turn
    bool activeBracket1 = false;
    float bracketX = 0.0f, bracketY = 0.0f, bracketSize = 0.0f;                // the look-at target's bracket of the cockpit shot (screen pixels)
    unsigned bracketColor = 0;
    std::string shotNoBrackets;                                                // the cockpit shot again with the overlay switched off
    // the HyperspaceMessage of the target delivered through GroundScene::receiveMessage (the captured stream path) after the turn
    bool targetHyperspaceSent = false, targetGone = false;
    float targetHyperspaceMove = 0.0f;                                         // how far the target was from where the message found it in its last frame (15 s at most)
    // the keys under the CUI (describeUi("keys") before the flight and while W is held)
    std::string uiKeysBefore, uiKeysDuring;
    // the cockpit frame object of the cockpit camera at the cockpit shot (1) and after the turn (2): rendered in the frame of the shot, the distance of the position
    // its appearance was last rendered at / of the object / of the ship from the camera
    std::string frameTemplate;
    bool frameObject = false, frameRendered1 = false, frameRendered2 = false;
    float frameRenderToCamera1 = -1.0f, frameRenderToCamera2 = -1.0f, frameObjectToCamera1 = -1.0f, frameObjectToCamera2 = -1.0f, shipToCamera1 = -1.0f, shipToCamera2 = -1.0f;
    // --space-group
    bool groupCreated = false;
    int groupMembers = 0, missionCritical = 0;
    std::string groupBracketColors;                                            // the colours of the brackets of the group shot (sorted, comma separated)
    std::string shotGroup, shotArrow;
    std::string hudBoxes;                                                      // describeUi("hud") in the group shot's frame
    int arrowCount = 0;
    float arrowX = 0.0f, arrowY = 0.0f, arrowSize = 0.0f;
    unsigned arrowColor = 0;
    std::string zoneMapAfterKey, zoneMapAfterSecondKey;
    bool planetMapHandled = false;
    int autoCommStations = 0, autoCommEntries = 0;
    // the target screen of the space HUD (describeUi("alltargets")) in the group frame and with a look-at ship within the gun range; that ship's bracket
    std::string allTargetsGroup, allTargetsLead, shotLead;
    bool leadBracketActive = false;
    float leadBracketX = 0.0f, leadBracketY = 0.0f;
    // the effects of the player's ship (ShipObjectEffects::Backend::describe) after the throttle and, with --space-group, in a third person shot after the turn
    std::string effectsAfterThrottle, effectsExternal, shotExternal;
    std::vector<std::string> unimplemented;
};

bool runSpaceFlight(const SpaceFlightOptions &options, const TreeFile &files, SpaceFlightReport &report);
bool writeSpaceFlightReport(const std::string &path, const SpaceFlightOptions &options, const SpaceFlightReport &report);

#endif
