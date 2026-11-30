// the long session soak of the world replay; no original counterpart
// WorldReplaySoak.h
//
// `SWG_TEST_SCENE_CHANGE=1 SWG_W31_05_SOAK=<cycles> SwgClient_r.exe --cui --world-replay <capture> ...`: after the replay's scene change probe the session is played on
// for <cycles> cycles of what a long session on a live server does over and over (such sessions grew by 200 .. 270 MB of private bytes, uiObjects 39k -> 48k):
//   * the windows of the HUD opened and closed again (CuiMediatorFactory::activate / deactivate, what the toolbar and the keyboard shortcuts call), every window of
//     SWG_W31_05_WINDOWS (a comma separated list of mediator names; default: the datapad, skills, options, planet map, command browser, quest journal, mail, holocron,
//     chat rooms, experience monitor and net status);
//   * a burst of chat: SWG_W31_05_CHAT (default 60) ChatSystemMessage and as many ChatInstantMessageToClient through the production dispatch (as the server sends them);
//   * an idle hold of SWG_W31_05_HOLD seconds of game time (0: none), the growth of the private bytes outside the heaps measured across it;
//   * a scene change: the captured CmdStartScene once more (WorldReplay's runSceneChangeProbe), the planet left and built again.
// After every cycle a census goes into the log (" ..." lines and a "[perf]" sample): the probe's counters, the breakdown of the private bytes (the heaps, the
// rest), the UI objects in the root page's tree and the detached ones by group (SWG_UI_CENSUS=1 registers them), the mediators; the groups and the mediators that
// changed since the last census are listed.  The report gets w31_05_* keys: the counters of the first and the last cycle.
#ifndef SWG_CLIENT_GAME_CORE_WORLDREPLAYSOAK_H
#define SWG_CLIENT_GAME_CORE_WORLDREPLAYSOAK_H

#include <string>
#include <vector>

class GroundScene;

namespace WorldReplaySoak
{
    struct Counters
    {
        double privateMB = 0.0;
        double crtHeapCommittedMB = 0.0;
        double crtHeapAllocatedMB = 0.0;
        double otherHeapsCommittedMB = 0.0;
        double nonHeapPrivateMB = 0.0;
        long long heapKB = 0;
        long long heapBlocks = 0;
        long uiObjects = 0;
        long uiInTree = 0;
        long uiDetached = 0;
        int mediators = 0;
        int clockListeners = 0;
        int effectors = 0;
        int namedTextures = 0;
        int appearanceTemplates = 0;
        int shaderTemplates = 0;
        int worldObjects = 0;
        int receivers = 0;
        int connections = 0;
        double holdNonHeapGrowthMB = 0.0;   // the growth of the private bytes outside the heaps during the cycle's idle hold (SWG_W31_05_HOLD)
        int holdFrames = 0;
    };

    // SWG_W31_05_SOAK: the number of cycles (0 = no soak)
    int getCycles();

    // the windows and the chat burst of one cycle, with the frames between them
    void exerciseUi(GroundScene &scene, int cycle);

    // the census after a cycle (cycle 0: before the first); returns the counters
    Counters census(const char *label, int cycle);

    // the report lines (key=value) of the soak
    void appendReport(std::vector<std::string> &lines);
    void recordCycle(const Counters &counters);
    void recordFailure(const std::string &failure);
}

#endif
