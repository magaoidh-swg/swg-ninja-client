// no original counterpart: the frame latency probe of recon_s207_r.dll (SWG_FRAME_LATENCY_PROBE)
// Direct3d9LatencyProbe.cpp -- see Direct3d9LatencyProbe.h
//
//
// The client reads its input at the start of a frame (Game::runGameLoopOnce: Os::update, DirectInput::update), updates the game and then draws
// Graphics::update -> Gl_api::update is the plugin's first call of a frame.  The probe counts there the frames the GPU has not
// finished yet -- the frames queued ahead of the screen while this frame's input is being turned into a picture -- and times every frame from that call to
// the moment its event query is found signalled (the query is issued right after Present and flushed, so it signals when the GPU has executed the frame's
// draws and its present).  The queries are polled without a flush and never waited for: at Gl_api::update, before and after Present.  The poll interval is
// the resolution of the latency (a frame that finishes while the client waits in Clock::limitFrameRate is seen at the next frame's start; one that the
// runtime makes Present wait for is seen when Present returns).
//
// A plain device must not hold queries through a Reset: the probe lets go of them in a device lost callback of the plugin's own list (and makes new ones
// on the next frame).  Nothing of this file runs unless SWG_FRAME_LATENCY_PROBE is set.
#include "Direct3d9LatencyProbe.h"
#include "Direct3d9Internal.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

namespace Direct3d9
{
    namespace LatencyProbe
    {
        bool active = false;
    }
}

namespace
{
    using namespace Direct3d9;

    const char *const kVariable = "SWG_FRAME_LATENCY_PROBE";
    const double kBinMs = 0.1;                            // histogram bins of 0.1 ms
    const int kBins = 20000;                              // up to 2 s (the last bin takes everything longer)

    struct Pending
    {
        IDirect3DQuery9 *query;
        unsigned frame;
        double start, presentCall, presentReturn;
        unsigned queued;
    };

    LARGE_INTEGER s_frequency = {};
    double s_origin = 0.0;
    FILE *s_file = nullptr;
    std::deque<Pending> s_pending;
    std::vector<IDirect3DQuery9 *> s_free;
    std::vector<unsigned> s_latency, s_block;            // histograms
    ReconFrameLatencyStatistics s_stats;
    double s_latencySum = 0.0, s_queuedSum = 0.0;
    double s_frameStart = 0.0, s_presentCall = 0.0;
    unsigned s_frameQueued = 0;
    bool s_started = false;                              // a frame started (Gl_api::update) since the last present
    bool s_createFailed = false;

    double now()
    {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return static_cast<double>(t.QuadPart) / static_cast<double>(s_frequency.QuadPart);
    }

    void add(std::vector<unsigned> &histogram, double ms)
    {
        int bin = static_cast<int>(ms / kBinMs);
        if (bin < 0) bin = 0;
        if (bin >= kBins) bin = kBins - 1;
        ++histogram[static_cast<size_t>(bin)];
    }

    float percentile(const std::vector<unsigned> &histogram, double p)
    {
        unsigned long long total = 0;
        for (unsigned n : histogram) total += n;
        if (!total) return 0.0f;
        const unsigned long long target = static_cast<unsigned long long>(p * static_cast<double>(total - 1)) + 1;
        unsigned long long seen = 0;
        for (size_t i = 0; i < histogram.size(); ++i)
        {
            seen += histogram[i];
            if (seen >= target) return static_cast<float>((static_cast<double>(i) + 0.5) * kBinMs);
        }
        return static_cast<float>(kBins * kBinMs);
    }

    void releaseQueries()
    {
        for (const Pending &p : s_pending)
        {
            p.query->Release();
            ++s_stats.dropped;
        }
        s_pending.clear();
        for (IDirect3DQuery9 *q : s_free) q->Release();
        s_free.clear();
    }

    // the plugin's device lost list (deviceLostHandlers): a plain device's Reset must not find queries alive
    void __cdecl onDeviceLost() { releaseQueries(); }

    void poll()
    {
        while (!s_pending.empty())
        {
            Pending &p = s_pending.front();
            const HRESULT hr = p.query->GetData(nullptr, 0, 0);
            if (hr == S_FALSE) break;
            if (hr == S_OK)
            {
                const double done = now();
                const double ms = (done - p.start) * 1000.0;
                ++s_stats.completed;
                s_latencySum += ms;
                add(s_latency, ms);
                if (s_file)
                    fprintf(s_file, "%u,%.3f,%u,%.3f,%.3f,%.3f\n", p.frame, (p.start - s_origin) * 1000.0, p.queued, (p.presentCall - s_origin) * 1000.0,
                            (p.presentReturn - s_origin) * 1000.0, (done - s_origin) * 1000.0);
            }
            else
                ++s_stats.dropped;                       // the device was lost
            s_free.push_back(p.query);
            s_pending.pop_front();
        }
    }

    void summarize(ReconFrameLatencyStatistics &out)
    {
        out = s_stats;
        out.queuedMean = s_stats.frames ? static_cast<float>(s_queuedSum / s_stats.frames) : 0.0f;
        out.latencyMeanMs = s_stats.completed ? static_cast<float>(s_latencySum / s_stats.completed) : 0.0f;
        out.latencyMedianMs = percentile(s_latency, 0.50);
        out.latencyP95Ms = percentile(s_latency, 0.95);
        out.blockMedianMs = percentile(s_block, 0.50);
        out.blockP95Ms = percentile(s_block, 0.95);
    }
}

namespace Direct3d9
{
    namespace LatencyProbe
    {
        void install()
        {
            active = false;
            char value[MAX_PATH] = "";
            const DWORD length = GetEnvironmentVariableA(kVariable, value, sizeof(value));
            if (length == 0 || length >= sizeof(value) || !device) return;
            QueryPerformanceFrequency(&s_frequency);
            s_origin = now();
            memset(&s_stats, 0, sizeof(s_stats));
            s_latency.assign(kBins, 0u);
            s_block.assign(kBins, 0u);
            s_latencySum = s_queuedSum = 0.0;
            s_started = false;
            s_createFailed = false;
            s_file = nullptr;
            if (strcmp(value, "1") != 0)
            {
                s_file = fopen(value, "w");
                if (s_file) fprintf(s_file, "frame,start_ms,queued,present_call_ms,present_return_ms,done_ms\n");
            }
            addDeviceLostCallback(&onDeviceLost);
            active = true;
            if (svc.reportPrintf)
            {
                if (svc.reportSetFlags) svc.reportSetFlags(2);
                svc.reportPrintf("Direct3d9 frame latency probe (%s): on%s%s\n", kVariable, s_file ? ", frames into " : "", s_file ? value : "");
            }
        }

        void remove()
        {
            if (!active) return;
            poll();
            ReconFrameLatencyStatistics s;
            summarize(s);
            releaseQueries();
            removeDeviceLostCallback(&onDeviceLost);
            if (s_file)
            {
                fclose(s_file);
                s_file = nullptr;
            }
            active = false;
            if (svc.reportPrintf)
            {
                if (svc.reportSetFlags) svc.reportSetFlags(2);
                svc.reportPrintf("Direct3d9 frame latency probe: %u frames, %u presents; frames queued at a frame's start: mean %.2f, max %u (0:%u 1:%u 2:%u 3:%u 4+:%u); "
                                 "frame start -> GPU done: %u frames, mean %.2f ms, median %.2f, p95 %.2f; Present blocked: median %.2f ms, p95 %.2f; %u dropped%s\n",
                                 s.frames, s.presents, static_cast<double>(s.queuedMean), s.queuedMax, s.queued[0], s.queued[1], s.queued[2], s.queued[3], s.queued[4],
                                 s.completed, static_cast<double>(s.latencyMeanMs), static_cast<double>(s.latencyMedianMs), static_cast<double>(s.latencyP95Ms),
                                 static_cast<double>(s.blockMedianMs), static_cast<double>(s.blockP95Ms), s.dropped,
                                 s_createFailed ? " (CreateQuery(D3DQUERYTYPE_EVENT) failed: no latency)" : "");
            }
        }

        void frameStart()
        {
            poll();
            s_frameStart = now();
            s_frameQueued = static_cast<unsigned>(s_pending.size());
            ++s_stats.frames;
            ++s_stats.queued[s_frameQueued < 4 ? s_frameQueued : 4];
            if (s_frameQueued > s_stats.queuedMax) s_stats.queuedMax = s_frameQueued;
            s_queuedSum += s_frameQueued;
            s_started = true;
        }

        void beforePresent()
        {
            poll();
            s_presentCall = now();
        }

        void afterPresent(bool presented)
        {
            const double presentReturn = now();
            add(s_block, (presentReturn - s_presentCall) * 1000.0);
            if (presented && s_started)
            {
                ++s_stats.presents;
                IDirect3DQuery9 *query = nullptr;
                if (!s_free.empty())
                {
                    query = s_free.back();
                    s_free.pop_back();
                }
                else if (FAILED(device->CreateQuery(D3DQUERYTYPE_EVENT, &query)) || !query)
                {
                    query = nullptr;
                    s_createFailed = true;
                    ++s_stats.dropped;
                }
                if (query)
                {
                    query->Issue(D3DISSUE_END);
                    query->GetData(nullptr, 0, D3DGETDATA_FLUSH);          // submitted now, not with the next frame's commands
                    const Pending p = { query, s_stats.frames, s_frameStart, s_presentCall, presentReturn, s_frameQueued };
                    s_pending.push_back(p);
                }
            }
            s_started = false;
            poll();
        }

        bool statistics(ReconFrameLatencyStatistics &out)
        {
            if (!active)
            {
                memset(&out, 0, sizeof(out));
                return false;
            }
            poll();
            summarize(out);
            return true;
        }
    }
}
