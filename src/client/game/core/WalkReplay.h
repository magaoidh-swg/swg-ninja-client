// scripted keyboard input for the world replay; no original counterpart
// WalkReplay.h
//
// `SwgClient_r.exe --world-replay <capture> --walk --screenshot <png>`: after the replay's shots the player walks.  The harness feeds IoEvents (key down / key up of the key the
// ground input map binds to "move forward", the message 0x7c of PlayerCreatureController) to the real IoWinManager, so the whole chain runs: IoWinManager::processEvents ->
// GroundScene::processEvent -> GroundSceneInput::routeInputEvent -> InputMap -> the controller queue of the player -> PlayerCreatureController::realAlter -> the creature moves
// -> CollisionWorld::update (the footprint follows the terrain and stops at obstacles) and FreeChaseCamera::alter (the follow camera).
//   phase A   walk forward on open ground: the distance, the speed and how far the player's height is from the terrain height at every frame
//   phase B   the nearest obstacle with a collision extent (building, rock, statue ...): the player is put 10 m before it, facing its centre, and walks into it twice; the second
//             time the obstacle's collision is switched off (the control: without it the player must be able to go through) -- the collision of the objects
//             attached to it as well, and candidates with a floor (which no collision flag switches off) are skipped
// every frame of the walk runs with the same frame time (1/60 s, see WalkReplay.cpp kWalkFrameRate), so a capture's walk is the same in every run.
//   phase C  the cells of the buildings of the world: the lights the CellObjects created (CellLightFactory) and a shot from inside a lit cell
// The report fields are written next to the replay's own (WorldReplay.cpp writeWorldReplayReport) as walk* keys.
#ifndef SWG_CLIENT_GAME_CORE_WALKREPLAY_H
#define SWG_CLIENT_GAME_CORE_WALKREPLAY_H

#include <string>
#include <vector>

class GroundScene;

struct WalkReport
{
    WalkReport() { clear(); }
    void clear();
    bool ran;
    std::string failure;
    std::string forwardCommand;     // the input map command bound to the message 0x7c
    int forwardKey;                 // its key (the DirectInput scan code)
    int keyboard;                   // the keyboard number of the map
    // phase A
    int groundFrames;
    float groundSeconds, groundDistance, groundSpeed, groundMaxHeightError;
    int groundSamples, groundSamplesOnTerrain, groundSamplesOnFloor;   // samples on the terrain / on a floor (steps of a building) under the footprint
    float groundMaxFloorRise, groundMaxFloorMismatch;                  // on a floor: the highest rise above the terrain, the largest difference to the height the
                                                                       // footprint stands on (the higher of the floor and the terrain, Footprint::updateHeights)
    float groundStartX, groundStartZ, groundEndX, groundEndZ, groundHeading;
    float chaseCameraDistance;      // distance of the follow camera to the player at the end of the walk
    // mouse look: a scripted mouse movement of mouseDx / mouseDy device units through the IoWinManager -> the mouse tracker -> GroundSceneInput::mouseLook -> the chase camera
    float mouseDx, mouseDy, mouseExpectedYaw, mouseExpectedPitch, mouseYawChange, mousePitchChange;
    float fixedFrameTime;           // the frame time every frame of the walk runs with (Clock's maximum frame time, 1/60 s)
    // phase B
    bool obstacleFound;
    std::string obstacleTemplate;
    int obstacleParts;              // the obstacle and its attached objects with a collision property (all switched off for the control pass)
    int candidatesWithFloor;        // candidates skipped because a floor of theirs would stop the control pass
    float obstacleX, obstacleZ, obstacleRadius, obstacleStartDistance;
    float blockedTravel, blockedClosest;    // how far the player got towards the centre / the smallest distance to the centre reached
    float blockedMinClearance;              // the smallest distance between the player's sphere and the obstacle's shapes over the pass (negative: they overlapped)
    float freeTravel, freeClosest;
    float freeMinClearance;
    int blockedFramesTouching;              // frames the player's collision capsule overlapped the obstacle (the detector of CollisionDetect)
    int obstaclesTried;
    // phase C
    int cellLightObjects, cellLightAmbient, cellLightParallel, cellLightPoint, cellsWithLights, cellsTotal;
    int cellLightsExpected;         // the lights the cells' layout templates ask for (a second one for every light with a specular colour)
    std::string interiorShot;
    bool interiorShotTaken;
    // the walk inside the lit cell: the floor keeps the player (attached, at the floor's height) whatever the key does
    int interiorWalkFrames, interiorFramesInCell, interiorFramesAttached;
    float interiorMaxFloorMismatch, interiorTravel;
    bool interiorLeftToWorld;
    std::string interiorCellName;
    std::string followShot;
    bool followShotTaken;
    double followCoverage, interiorCoverage;
    int followColors, interiorColors;
};

class WalkReplay
{
public:
    WalkReplay(GroundScene &scene, WalkReport &report);
    ~WalkReplay();

    void beforeFrame();         // the input events of the frame
    void afterFrame();          // samples what the frame did
    // 4 = the follow camera shot, 5 = the interior shot: asked once; the caller writes the screenshot after the frame is drawn and answers with shotWritten
    int takeShotRequest();
    void shotWritten(int which, bool written);
    bool isDone() const;

    // the fixed frame time of a --walk run.  WorldReplay runs the WHOLE replay on it (the frames before the walk too: the animation phase of the
    // creatures at the walk's start depends on them), the walk itself calls waitForFixedFrame before each of its frames as well.
    static float beginFixedFrameTime();                       // Clock's minimum frame rate := 60 (maxFrameTime 1/60 s); returns the former maximum frame time
    static void endFixedFrameTime(float formerMaxFrameTime);  // restores it
    static void waitForFixedFrame();                          // sleeps until 19 ms of the clock's time have passed since the last Clock::update
    // Test harness only, no original counterpart: SWG_REPLAY_FIXED_STEP=1 in the environment asks every offline replay (the world replay without --walk, the
    // offline space flight) for the walk's frame lock: the fixed 1/60 s frame time, the asynchronous loader drained before every frame and the terrain chunks built in the
    // frame, so that the moment of a shot is a frame count and not a wall-clock moment; the shared random generator seeded with a constant at start-up (ClientMain)
    // and from the frame's number before every frame; the world snapshot's creates in network id order (WorldSnapshot::setStableCreateOrderForTesting).
    // Unset (the default) changes nothing: the game runs as before.
    static bool fixedStepRequested();

private:
    struct Impl;
    Impl *m_impl;
};

#endif
