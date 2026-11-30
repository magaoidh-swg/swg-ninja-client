// LoadingScreenPace.h -- lifts the frame rate limit off the loading screen's frames ([ClientImprovements] fastLoadingScreen), and measures where the
// frames of a scene load spend their time (both paths, log only).
//
//
// Why.  A GroundScene loads over many frames of Game::runGameLoopOnce: each one takes the asynchronous loader's callbacks, the objects and
// the terrain's chunks (ClientWorld::update), the loading test with its preload slices, and draws the world behind the loading page
// the intro camera spin turns a sixteenth of a turn per drawn frame once everything asked for is loaded.  Every frame then waits in
// Clock::limitFrameRate for the frame rate limit (WinMain's 30, or [ClientImprovements] frameRateLimit).  The frames that have little to do
// the spin's, the space zones', the ones that wait for the loader's thread -- wait most of their time.
//
// The improvement ([ClientImprovements] fastLoadingScreen, default 1, with enabled=1).  From the first frame after a GroundScene began to load (GroundScene::init)
// to the first frame after its loading ended (or the scene's destruction), the Clock's limit is the loading frame rate
// ([ClientImprovements] fastLoadingScreenFrameRate, default 240, 0 = none; never lower than the configured limit, and none when the configured limit is none).
// Every system that steps once per frame keeps the original's real-time rhythm meanwhile: the original's 30 frames a second pacing (HighFrameRate) is
// emulated for the network pump, the UI clock (the loading page's bouncing bar), the objects' and game schedulers and the transform timers -- it is switched on for
// the loading when the configured limit is the original's 30 (and the UI clock's pacing installed with it), and it is already on at any other limit.  The work of
// the loading is the same, in the same order; only the frames between come sooner.  The loading frame rate keeps the frames that wait for the loader's thread or
// the network from spinning without a bound.
// With the key off, or enabled=0, nothing of this runs (the measurement only reads the clock): the v1.0 path.
//
// The measurement (both paths): while a GroundScene loads, Game::runGameLoopOnce marks the end of each part of its frame (mark) and the scene times its own parts
// (the world's alter, the loading test).  At the end of the loading one line sums the loading frames up:
//   GroundScene: loading frames: fast=<0|1> limit=<the loading's limit> frames=N wall=W ms longest=L ms | os A callbacks B network C scene D (world E
//   loading F) ui G draw H present I other J limiter K ms | network pumps P, transforms T; U updates
// SWG_W33_05_FRAME_LOG=1 adds one "[loadframe]" line per loading frame.
#ifndef SWG_CLIENT_GAME_CORE_LOADINGSCREENPACE_H
#define SWG_CLIENT_GAME_CORE_LOADINGSCREENPACE_H

#include <cstdint>
#include <string>

class ConfigFile;

class LoadingScreenPace
{
public:
    // the parts of a frame of Game::runGameLoopOnce, in their order (mark(part) ends the part that began at the previous mark)
    enum Part
    {
        P_os,            // Os::update (the message pump, Clock::update), the memory history, garbage collection, the scene cleanup timer
        P_callbacks,     // AsynchronousLoader::processCallbacks
        P_network,       // GameScheduler, input, the network pump, the command queue, the attribute / waypoint / schematic managers, beforeScene
        P_scene,         // IoWinManager::processEvents (the scene's update: the world's alter, the terrain, the loading test)
        P_ui,            // CuiManager::update, the effect heartbeat, audio, the texture renderers
        P_draw,          // Graphics::update .. endScene, afterDraw
        P_present,       // Graphics::present
        P_other,         // AppearanceTemplateList::update, the network statistics
        P_limiter,       // Clock::limitFrameRate (the wait for the frame rate limit)
        P_count
    };
    // parts the scene times inside P_scene
    enum Inner
    {
        I_world,         // ClientWorld::update (the objects' alter, the terrain's chunks)
        I_loading,       // GroundScene::updateLoading (the stages, the preload slices of at most a second each)
        I_count
    };

    static const int kDefaultLoadingFrameRate = 240;   // [ClientImprovements] fastLoadingScreenFrameRate

    // ---- the key ------------------------------------------------------------------------------------------------------------------------------------------------
    // Game::install: [ClientImprovements] fastLoadingScreen (enabled && the key, both default 1) and fastLoadingScreenFrameRate (ClientImprovements.h); logs the outcome
    static void install(const ConfigFile &config);
    static void setForTesting(bool fast, int loadingFrameRate);
    static bool isFast();
    static int getLoadingFrameRate();
    // the Clock's limit while a scene loads: none (0) when the configured limit is none or the loading frame rate is 0; `configured` itself when the loading frame
    // rate is not above it; otherwise the loading frame rate
    static float loadingLimit(float configured, int loadingFrameRate);

    // ---- the loading of a scene ---------------------------------------------------------------------------------------------------------------------------------
    static void beginLoading();                     // GroundScene::init
    static void endLoading(int updates);            // the end of the loading or the scene's destruction while it loads: the summary line
    static bool isLoading();
    // the limit is lifted now (fast, between the frame after beginLoading and the frame after endLoading)
    static bool isLifted();
    // the original's 30 frames a second pacing (HighFrameRate) was switched on for the loading (the configured limit is the original's 30)
    static bool isPacingSwitched();
    static int getNumberOfLifts();                  // since install (tests, the log)

    // ---- Game::runGameLoopOnce ------------------------------------------------------------------------------------------------------------------------------------
    // frameBegin is the first thing of the frame (before Os::update and its Clock::update): a lift or its end takes effect there, so a frame's clock update, its
    // per-frame systems and its limiter all see one state
    static void frameBegin();
    static void mark(Part part);
    static void frameEnd();
    // GroundScene: the inner parts (begin / end pairs; no nesting of the same part)
    static void beginInner(Inner inner);
    static void endInner(Inner inner);

    // ---- statistics of the current / last loading (tests) -----------------------------------------------------------------------------------------------------------
    struct Statistics
    {
        bool fast = false;
        float limit = 0.0f;              // the Clock's limit during the loading frames (the last one seen)
        int frames = 0;
        double wallMs = 0.0;
        double partMs[P_count] = {};
        double innerMs[I_count] = {};
        double longestFrameMs = 0.0;
        uint32_t networkPumps = 0;       // HighFrameRate::E_networkUpdate during the loading frames
        uint32_t transformsSent = 0;     // HighFrameRate::E_transformSent
    };
    static const Statistics &getLastStatistics();
    static std::string describe(const Statistics &statistics);

    static void resetForTesting();
};

#endif
