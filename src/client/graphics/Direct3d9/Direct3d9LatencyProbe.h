// no original counterpart: the frame latency probe of recon_s207_r.dll (SWG_FRAME_LATENCY_PROBE)
// Direct3d9LatencyProbe.h -- see Direct3d9LatencyProbe.cpp
//
// A measurement tool, off unless the environment variable SWG_FRAME_LATENCY_PROBE is set when the device is installed (=1: a summary line in the client log
// when the device is removed; =<file>: the summary and one line per frame into <file>).  It works on both devices (plain Direct3D 9 and 9Ex) and changes
// nothing the game sees: an event query after every Present, polled (never waited for) at the frame's Gl_api::update and around Present.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_LATENCYPROBE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_LATENCYPROBE_H

// Recon_GetFrameLatencyStatistics (a reconstruction-only diagnostic export; the layout is the export's)
struct ReconFrameLatencyStatistics
{
    unsigned frames;              // frames started (Gl_api::update) while the probe ran
    unsigned queued[5];           // the frames presented and not yet done by the GPU at a frame's start: 0, 1, 2, 3, 4 or more
    unsigned queuedMax;
    unsigned presents;            // Present calls that returned true
    unsigned completed;           // presented frames whose GPU-done time was seen
    unsigned dropped;             // presented frames whose query was lost (a reset) or never created
    float queuedMean;
    float latencyMeanMs, latencyMedianMs, latencyP95Ms;   // the frame's start (Gl_api::update) -> its event query signalled (draws and present executed)
    float blockMedianMs, blockP95Ms;                      // the time Present blocked
};

namespace Direct3d9
{
    namespace LatencyProbe
    {
        extern bool active;                   // SWG_FRAME_LATENCY_PROBE was set at install

        void install();                       // after the device exists (api_install)
        void remove();                        // before the device goes (api_remove): the summary line, the queries released
        void frameStart();                    // Gl_api::update (Graphics::update: after the frame's input and game update)
        void beforePresent();
        void afterPresent(bool presented);    // the frame's event query, issued and flushed
        bool statistics(ReconFrameLatencyStatistics &out);
    }
}

#endif
