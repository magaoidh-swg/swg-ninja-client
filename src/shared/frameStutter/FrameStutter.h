// FrameStutter.h -- which part of a long frame took its time.
//
//
// The main loop (Game::runGameLoopOnce) calls beginFrame at its top and mark(step) at the end of each of its steps; loaders and other suspects open named
// Scopes.  A frame is the time from one beginFrame to the next: the steps, then what ran outside the loop before the next one (S_outside: the replay harness).  A frame
// of `threshold` ms or more (4 times that on a loading screen) is written to the log as one "[stutter]" line with the steps that took 0.5 ms or more and the scopes
// of the frame (count, time, longest).
// The frames over 50 / 100 / 250 ms and the worst frame are counted separately for the frames of a loading screen and for the frames of play.
//
// Only the thread that called install is measured: a Scope on another thread (the asynchronous loader's, a worker) costs one GetCurrentThreadId and does nothing.
#ifndef SWG_SHARED_FRAMESTUTTER_FRAMESTUTTER_H
#define SWG_SHARED_FRAMESTUTTER_FRAMESTUTTER_H

#include <string>

namespace FrameStutter
{
    // the steps of Game::runGameLoopOnce, in its order
    enum Step
    {
        S_os,                   // Os::update (the window messages, Clock::update)
        S_garbage,              // the memory limit collection
        S_loaderCallbacks,      // AsynchronousLoader::processCallbacks
        S_scheduler,            // GameScheduler::alter
        S_input,                // DirectInput::update
        S_network,              // GameNetwork::update (every 0.05 s of game time)
        S_managers,             // ClientCommandQueue, ObjectAttributeManager, waypoints, DraftSchematicManager
        S_beforeScene,          // the application's hook before the scene (the replay's message feed)
        S_scene,                // IoWinManager::processEvents: the scene's update, the objects
        S_ui,                   // CuiManager::update
        S_audio,                // ClientEffectManager heartbeat, ObjectAudio::alter
        S_textureRenderers,     // TextureRendererManager::alter (the baked textures of the characters)
        S_draw,                 // Graphics::update, beginScene, IoWinManager::draw, endScene
        S_present,              // the afterDraw hook and Graphics::present
        S_templates,            // AppearanceTemplateList::update and the network statistics
        S_limit,                // Clock::limitFrameRate (the wait for the frame rate limit)
        S_probe,                // RuntimeProbe::endFrame (the "[perf]" sample when one is due)
        S_outside,              // between the end of this frame's loop and the next beginFrame (a host's own work)
        S_count
    };
    const char *getStepName(int step);

    struct Totals
    {
        long long frames = 0;
        long long over50 = 0;
        long long over100 = 0;
        long long over250 = 0;
        double worstMs = 0.0;
        long long worstFrame = -1;           // getFrameIndex() of the worst frame
        double totalMs = 0.0;
        std::string worstLine;               // the "[stutter]" text of the worst frame (also when it was under the threshold)
        // the same for the measured thread's own CPU time in each frame (QueryThreadCycleTime): a frame that is long because the thread waited (the GPU, a busy
        // machine that did not run it) is long in time but not in CPU; the work of the frame is in both
        long long cpuOver50 = 0;
        long long cpuOver100 = 0;
        long long cpuOver250 = 0;
        double cpuWorstMs = 0.0;
        long long cpuWorstFrame = -1;
        double cpuTotalMs = 0.0;
        std::string cpuWorstLine;
    };

    // thresholdMs: a frame that long or longer gets a "[stutter]" line (0: none; the counts are kept anyway).  The calling thread is the one measured.
    void install(double thresholdMs);
    void remove();
    bool isInstalled();
    void setThreshold(double thresholdMs);
    double getThreshold();

    // the top of the main loop: the previous frame ends here (counted, maybe written).  `loading`: the frame that starts now belongs to a loading screen.
    void beginFrame(bool loading);
    // the time since the previous mark (or the beginFrame) belongs to `step`
    void mark(Step step);

    const Totals &getPlayTotals();
    const Totals &getLoadingTotals();
    void resetTotals();
    long long getFrameIndex();               // frames begun since install
    double getLastFrameMs();                 // the frame that ended at the last beginFrame
    double getLastFrameCpuMs();              // the measured thread's CPU time in it
    double getLastStepMs(int step);          // its steps
    double getLastScopeMs(const char *name); // its scopes (by name; 0 when the scope did not run)
    int getLastScopeCount(const char *name);
    const std::string &getLastLongLine();    // the last "[stutter]" line written

    // a long frame's window in QueryPerformanceCounter ticks, for the sampling profiler (RuntimeProbe::noteProfileWindow); called after the line is written
    typedef void (*LongFrameCallback)(long long beginTicks, long long endTicks, double milliseconds, double cpuMilliseconds, long long frameIndex);
    void setLongFrameCallback(LongFrameCallback callback);

    // a named part of the work of a frame.  `name` must be a string literal (it is compared by address).  A Scope inside a Scope of the same name is not timed again.
    // `detail` (may be null; read at the end of the Scope, so it must live as long as the Scope) names what the scope worked on -- a file, a texture, a
    // window; the detail of the longest Scope of each name in a frame is kept and written after its "max" in the "[stutter]" line ("file 4x 82.1 ms (max 81.9
    // texture/ui_map.dds)"), so a long frame names its slow file or window.
    class Scope
    {
    public:
        explicit Scope(const char *name, const char *detail = nullptr);
        ~Scope();
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;
    private:
        int m_slot;
        long long m_start;
        const char *m_detail;
    };
    // the detail of the longest Scope of `name` in the frame that ended last ("" when it had none)
    const std::string &getLastScopeDetail(const char *name);

    // a count without a time (`name` a string literal)
    void count(const char *name, int amount = 1);
}

#endif
