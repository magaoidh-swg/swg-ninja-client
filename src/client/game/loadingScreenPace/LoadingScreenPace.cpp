// LoadingScreenPace.cpp -- see LoadingScreenPace.h.  ORIGINAL DESIGN: new code, no function of the original is reconstructed here.
#include "LoadingScreenPace.h"

#include "ClientImprovements.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "HighFrameRate.h"
#include "Log.h"
#include "UIManager.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace
{
    const char *const kPartNames[LoadingScreenPace::P_count] = { "os", "callbacks", "network", "scene", "ui", "draw", "present", "other", "limiter" };
    const char *const kInnerNames[LoadingScreenPace::I_count] = { "world", "loading" };

    // the UI clock's pacing at the original's rate (ClientMain sets the same when the original's pacing is emulated from the start)
    const UIManager::UpdatePacing s_uiPacing = { &HighFrameRate::beginOriginalPacedUpdate, &HighFrameRate::endOriginalPacedUpdate };

    struct Lift
    {
        bool applied = false;            // the state of the loading is in force (a lift, or the finding that nothing had to be lifted)
        float configured = 0.0f;         // the Clock's limit before
        float limit = 0.0f;              // the Clock's limit during the loading
        bool pacingSwitched = false;     // HighFrameRate::setEffectiveFrameRateLimit was given the loading's limit
        bool uiPacingSwitched = false;   // UIManager::SetUpdatePacing was given s_uiPacing
    };

    struct State
    {
        bool fast = false;
        int loadingFrameRate = LoadingScreenPace::kDefaultLoadingFrameRate;
        bool loading = false;
        bool inFrame = false;
        bool frameLog = false;
        Lift lift;
        int lifts = 0;
        bool notLiftedLogged = false;
        LoadingScreenPace::Statistics current;
        LoadingScreenPace::Statistics last;
        double loadingStart = 0.0;
        double frameStart = 0.0;
        double markAt = 0.0;
        double frameParts[LoadingScreenPace::P_count] = {};
        double frameInner[LoadingScreenPace::I_count] = {};
        double innerStart[LoadingScreenPace::I_count] = {};
        uint32_t frameNetwork = 0;
        uint32_t frameTransforms = 0;
    };

    State &paceState()
    {
        static State s;
        return s;
    }

    double nowMs()
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // the loading's state takes effect (frameBegin, fast only)
    void applyLift(State &s)
    {
        Lift &lift = s.lift;
        lift = Lift();
        lift.applied = true;
        lift.configured = Clock::getFrameRateLimit();
        lift.limit = LoadingScreenPace::loadingLimit(lift.configured, s.loadingFrameRate);
        if (lift.limit == lift.configured)
            return;   // nothing to lift: no limit already, or the configured limit is at least the loading frame rate
        if (!HighFrameRate::isActive())
        {
            // the configured limit is the original's 30: the per-frame systems need the original's pacing for frames above it.  Without HighFrameRate (it is not
            // installed, or the improvements are off for it) there is none, and the limit stays (the v1.0 frames)
            if (!HighFrameRate::isImprovementsEnabled())
            {
                if (!s.notLiftedLogged)
                {
                    s.notLiftedLogged = true;
                    Log::write("LoadingScreenPace: fastLoadingScreen: the limit stays %.1f while scenes load (the original's pacing of HighFrameRate is not installed)",
                               static_cast<double>(lift.configured));
                }
                lift.limit = lift.configured;
                return;
            }
            Clock::setFrameRateLimit(lift.limit);
            HighFrameRate::setEffectiveFrameRateLimit(lift.limit);
            lift.pacingSwitched = true;
            if (!UIManager::GetUpdatePacing())
            {
                UIManager::SetUpdatePacing(&s_uiPacing);
                lift.uiPacingSwitched = true;
            }
        }
        else
            Clock::setFrameRateLimit(lift.limit);
        ++s.lifts;
    }

    // the loading ended (frameBegin): the configured state again
    void endLift(State &s)
    {
        Lift &lift = s.lift;
        if (!lift.applied)
            return;
        if (lift.limit != lift.configured)
            Clock::setFrameRateLimit(lift.configured);
        if (lift.pacingSwitched)
            HighFrameRate::setEffectiveFrameRateLimit(lift.configured);
        if (lift.uiPacingSwitched && UIManager::GetUpdatePacing() == &s_uiPacing)
            UIManager::SetUpdatePacing(nullptr);
        lift = Lift();
    }
}

void LoadingScreenPace::install(const ConfigFile &config)
{
    State &s = paceState();
    s.fast = ClientImprovements::isOn(config, "fastLoadingScreen");
    s.loadingFrameRate = s.fast ? ClientImprovements::getFastLoadingScreenFrameRate(config) : kDefaultLoadingFrameRate;
    s.lifts = 0;
    s.notLiftedLogged = false;
    const char *const frameLog = std::getenv("SWG_W33_05_FRAME_LOG");
    s.frameLog = frameLog && frameLog[0] == '1';
    if (s.fast)
    {
        char rate[64];
        if (s.loadingFrameRate > 0)
            std::snprintf(rate, sizeof(rate), "%d frames a second", s.loadingFrameRate);
        else
            std::snprintf(rate, sizeof(rate), "no limit");
        Log::write("ClientImprovements: fastLoadingScreen on: while a scene loads its frames are limited to %s (or the frame rate limit when it is higher), "
                   "with the original's 30 frames a second pacing for the per-frame systems", rate);
    }
    else
        Log::write("ClientImprovements: fastLoadingScreen off: the loading frames keep the frame rate limit (the v1.0 path)");
}

void LoadingScreenPace::setForTesting(bool fast, int loadingFrameRate)
{
    State &s = paceState();
    s.fast = fast;
    s.loadingFrameRate = loadingFrameRate;
}

bool LoadingScreenPace::isFast() { return paceState().fast; }
int LoadingScreenPace::getLoadingFrameRate() { return paceState().loadingFrameRate; }

float LoadingScreenPace::loadingLimit(float configured, int loadingFrameRate)
{
    if (configured == 0.0f || loadingFrameRate == 0)
        return 0.0f;
    if (loadingFrameRate < 0 || static_cast<float>(loadingFrameRate) <= configured)
        return configured;
    return static_cast<float>(loadingFrameRate);
}

void LoadingScreenPace::beginLoading()
{
    State &s = paceState();
    s.current = Statistics();
    s.current.fast = s.fast;
    s.current.limit = Clock::getFrameRateLimit();
    s.loading = true;
    s.loadingStart = nowMs();
}

void LoadingScreenPace::endLoading(int updates)
{
    State &s = paceState();
    if (!s.loading)
        return;
    s.loading = false;
    s.current.wallMs = nowMs() - s.loadingStart;
    s.last = s.current;
    if (updates >= 0)
        Log::write("GroundScene: loading frames: %s; %d updates", describe(s.last).c_str(), updates);
    else
        Log::write("GroundScene: loading frames: %s; the loading did not finish", describe(s.last).c_str());
}

bool LoadingScreenPace::isLoading() { return paceState().loading; }
bool LoadingScreenPace::isLifted() { return paceState().lift.applied && paceState().lift.limit != paceState().lift.configured; }
bool LoadingScreenPace::isPacingSwitched() { return paceState().lift.pacingSwitched; }
int LoadingScreenPace::getNumberOfLifts() { return paceState().lifts; }

void LoadingScreenPace::frameBegin()
{
    State &s = paceState();
    // the improvement: the loading's limit from the first frame after the loading began to the first frame after it ended
    if (s.fast && s.loading && !s.lift.applied)
        applyLift(s);
    else if (s.lift.applied && !(s.fast && s.loading))
        endLift(s);
    s.inFrame = s.loading;
    if (!s.inFrame)
        return;
    s.frameStart = s.markAt = nowMs();
    for (int i = 0; i < P_count; ++i)
        s.frameParts[i] = 0.0;
    for (int i = 0; i < I_count; ++i)
        s.frameInner[i] = 0.0;
    s.frameNetwork = HighFrameRate::getEventCount(HighFrameRate::E_networkUpdate);
    s.frameTransforms = HighFrameRate::getEventCount(HighFrameRate::E_transformSent);
}

void LoadingScreenPace::mark(Part part)
{
    State &s = paceState();
    if (!s.inFrame || part < 0 || part >= P_count)
        return;
    const double now = nowMs();
    s.frameParts[part] += now - s.markAt;
    s.markAt = now;
}

void LoadingScreenPace::frameEnd()
{
    State &s = paceState();
    if (!s.inFrame)
        return;
    s.inFrame = false;
    const double total = nowMs() - s.frameStart;
    Statistics &current = s.current;
    ++current.frames;
    current.limit = Clock::getFrameRateLimit();
    for (int i = 0; i < P_count; ++i)
        current.partMs[i] += s.frameParts[i];
    for (int i = 0; i < I_count; ++i)
        current.innerMs[i] += s.frameInner[i];
    if (total > current.longestFrameMs)
        current.longestFrameMs = total;
    const uint32_t network = HighFrameRate::getEventCount(HighFrameRate::E_networkUpdate) - s.frameNetwork;
    const uint32_t transforms = HighFrameRate::getEventCount(HighFrameRate::E_transformSent) - s.frameTransforms;
    current.networkPumps += network;
    current.transformsSent += transforms;
    if (s.frameLog)
    {
        char line[640];
        int n = std::snprintf(line, sizeof(line), "[loadframe] fast=%d limit=%.0f n=%d total=%.2f", s.fast ? 1 : 0, static_cast<double>(current.limit),
                              current.frames, total);
        for (int i = 0; i < P_count && n > 0 && n < static_cast<int>(sizeof(line)); ++i)
            n += std::snprintf(line + n, sizeof(line) - static_cast<size_t>(n), " %s=%.2f", kPartNames[i], s.frameParts[i]);
        for (int i = 0; i < I_count && n > 0 && n < static_cast<int>(sizeof(line)); ++i)
            n += std::snprintf(line + n, sizeof(line) - static_cast<size_t>(n), " %s=%.2f", kInnerNames[i], s.frameInner[i]);
        if (n > 0 && n < static_cast<int>(sizeof(line)))
            std::snprintf(line + n, sizeof(line) - static_cast<size_t>(n), " net=%u tx=%u", network, transforms);
        Log::write("%s", line);
    }
}

void LoadingScreenPace::beginInner(Inner inner)
{
    State &s = paceState();
    if (s.inFrame && inner >= 0 && inner < I_count)
        s.innerStart[inner] = nowMs();
}

void LoadingScreenPace::endInner(Inner inner)
{
    State &s = paceState();
    if (s.inFrame && inner >= 0 && inner < I_count)
        s.frameInner[inner] += nowMs() - s.innerStart[inner];
}

const LoadingScreenPace::Statistics &LoadingScreenPace::getLastStatistics() { return paceState().last; }

std::string LoadingScreenPace::describe(const Statistics &statistics)
{
    char text[896];
    int n = std::snprintf(text, sizeof(text), "fast=%d limit=%.0f frames=%d wall=%.0f ms longest=%.0f ms |", statistics.fast ? 1 : 0,
                          static_cast<double>(statistics.limit), statistics.frames, statistics.wallMs, statistics.longestFrameMs);
    for (int i = 0; i < P_count && n > 0 && n < static_cast<int>(sizeof(text)); ++i)
    {
        n += std::snprintf(text + n, sizeof(text) - static_cast<size_t>(n), " %s %.0f", kPartNames[i], statistics.partMs[i]);
        if (i == P_scene && n > 0 && n < static_cast<int>(sizeof(text)))
            n += std::snprintf(text + n, sizeof(text) - static_cast<size_t>(n), " (world %.0f, loading %.0f)", statistics.innerMs[I_world],
                               statistics.innerMs[I_loading]);
    }
    if (n > 0 && n < static_cast<int>(sizeof(text)))
        std::snprintf(text + n, sizeof(text) - static_cast<size_t>(n), " ms | network pumps %u, transforms %u", statistics.networkPumps,
                      statistics.transformsSent);
    return std::string(text);
}

void LoadingScreenPace::resetForTesting()
{
    State &s = paceState();
    endLift(s);
    s.loading = false;
    s.inFrame = false;
    s.lifts = 0;
    s.current = Statistics();
    s.last = Statistics();
}
