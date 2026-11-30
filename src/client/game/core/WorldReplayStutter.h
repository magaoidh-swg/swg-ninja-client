// the stutter replay of the world replay; no original counterpart
// WorldReplayStutter.h
//
// `SWG_W33_04_STUTTER=1 SwgClient_r.exe --cui --world-replay <capture> ...`: after the replay's shots the session plays, phase by phase, what made frames of live
// sessions long outside the loading screens, and FrameStutter counts the frames of each phase over 50 / 100 / 250 ms
//   steady    SWG_W33_04_STEADY seconds of game time (default 3) of the scene as it is (the reference: the HUD, the radar texture every 3 s)
//   probe     4.5 s with a "[perf]" sample of the run time probe every second (a session on a live server takes one every 60 s), when the run has no probe of its own
//   windows   every window of SWG_W33_04_WINDOWS (default: the datapad, skills, planet map, command browser, quest journal, mail, holocron, options,
//             chat rooms, experience monitor, net status, keymap) opened for the first time and closed (CuiMediatorFactory::activate / deactivate, what the toolbar
//             and the shortcuts call), 8 + 4 frames each; then the same windows a second time (the reference: no first-open work)
//   chat      a burst of SWG_W33_04_CHAT (default 60) system messages and as many tells, 10 a frame, as the server sends them
//   crowd     one more copy of the capture's object stream (creatures, wearables, items; new object ids) fed SWG_W33_04_PER_FRAME (default 250) messages a frame, as
//             the network pump hands over a burst of objects coming into range; then the frames until the asynchronous loader was idle for 1.25 s (at most 600)
//   newTypes  SWG_W33_04_NEW_TYPES (default 24) creatures and SWG_W33_04_NEW_BUILDINGS (default 4) installations whose object templates no object used so far
//             (every k-th of the object template table, a fixed choice), created around the player as the server creates them (SceneCreateObjectByName and
//             SceneEndBaselines through the scene's message stream): the first sight of new creature types and buildings; then the loader settle as above
//   ride      the player and the camera travel SWG_W33_04_RIDE seconds of game time (default 12) along a circle of 160 m at 24 m/s through the scene (the world
//             snapshot's buildings, the terrain chunks and the flora come and go)
// Each phase writes " phase ..." lines and the report keys w33_04_phase_<name> (frames:N over50:a over100:b over250:c worstMs:x meanMs:m) and
// w33_04_worst_<name> (the "[stutter]" text of the phase's worst frame); w33_04_window_<name> holds the longest frame of a window's first and second opening.
#ifndef SWG_CLIENT_GAME_CORE_WORLDREPLAYSTUTTER_H
#define SWG_CLIENT_GAME_CORE_WORLDREPLAYSTUTTER_H

#include <string>
#include <vector>

class GroundScene;
class ReplayConnection;

namespace WorldReplayStutter
{
    // SWG_W33_04_STUTTER is set (and not "0")
    bool isEnabled();

    // the phases; `connection` is rewound for the crowd (the replay is done with it); `shotBase` the screenshot base of the replay ("<base>_stutter_end.png" is the
    // scene at the end, after the loader went quiet).  Returns false (and a failure text) when a phase could not run.
    bool run(GroundScene &scene, ReplayConnection &connection, long long playerId, const std::string &shotBase, int &framesRun, std::string &failure);

    // the report lines (key=value)
    void appendReport(std::vector<std::string> &lines);
}

#endif
