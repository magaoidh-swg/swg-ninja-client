// the counters of [ClientImprovements] smaa in the Direct3D 9 plugin (Direct3d9SmaaFrame.h), for the tests and the client's measures.
// SmaaStatisticsApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin exports diagnostic functions the original s207_r.dll does not
// have.  Recon_GetSmaaStatistics fills the struct below (the counters since the plugin was loaded, the state of the current device).  Recon_TestSmaa sets
// the pass's test switches (never called by the game; they take effect at the next first run on a device).
#ifndef SWG_CLIENT_GRAPHICS_SMAASTATISTICSAPI_H
#define SWG_CLIENT_GRAPHICS_SMAASTATISTICSAPI_H

namespace SmaaStatisticsApi
{
    enum State
    {
        S_off = 0,          // smaa=0 (and aa not smaa), enabled=0, or no device yet
        S_on = 1,           // the pass runs in the scene target's composite
        S_refused = 2,      // msaa 2 or more on this device: the pass does not run, one log line
        S_unavailable = 3   // the device cannot run it (a capability, or the search decode self-check of the first run): `reason`
    };

    enum { kReasonChars = 160 };

    struct Statistics
    {
        unsigned size;                  // set by the caller: sizeof(Statistics)
        int state;                      // State
        unsigned samples;               // the scene's samples at the last create of the scene target (1: SMAA can run)
        int liteMode;                   // 1: the scene target runs in its Lite mode (100 %: the back buffer copied at the marker); 0: Full mode
        unsigned posts;                 // the scene target's composites that called the post pass
        unsigned runs;                  // of them, Smaa::run calls that drew the passes
        unsigned failures;              // Smaa::run calls that drew nothing (unavailable, a texture not made, a pass not drawn)
        unsigned intoDestination;       // runs that wrote the composite's destination (the back buffer) themselves
        unsigned intoScratch;           // runs that wrote the scene-size texture the scale filter reads (renderScale other than 100)
        unsigned handBacks;             // post passes that named the pass's whole state list for the scene target's hand-back (every run() call)
        unsigned skippedRepeat;         // Lite mode: a second composite in one BeginScene / EndScene pair (a back buffer read before the marker): not run
        unsigned scissorOn;             // composites at which the plugin's SCISSORTESTENABLE was on (stays 0 in the game's frames)
        unsigned clientCreates;         // the scene target's create() of this client (install, every Reset)
        unsigned clientReleases;        // the scene target's release() of this client (every Reset, remove)
        unsigned scratchMissing;        // runs left out because the scene-size texture could not be made
        // the pass's own counters (Direct3d9Smaa.h Statistics)
        unsigned deviceSetups, textureSetups, releases, generatedFailures, formatChecks;
        unsigned lastWidth, lastHeight;
        int selfCheckPixels, selfCheckDifferences, selfCheckWeighted;
        // the CPU time of the first run's set-up on the device and of the search decode self-check in it, microseconds (0: not run); the
        // self-check's read back waits for the GPU: the stall of SMAA's first frame on a device
        unsigned setupMicroseconds, selfCheckMicroseconds;
        int available;                  // 1: no verdict against the device (yet)
        char reason[kReasonChars];      // why SMAA is unavailable or refused, or the last run's failure ("" otherwise)
    };

    typedef int (__cdecl *GetStatisticsFunction)(Statistics *statistics);           // 1: filled; 0: the size does not match
    typedef void (__cdecl *TestFunction)(int skipSelfCheck, int damageSearchTexture); // the pass's test switches (Direct3d9Smaa.h TestSwitches)
}

#define SWG_SMAA_STATISTICS_EXPORT "Recon_GetSmaaStatistics"
#define SWG_SMAA_TEST_EXPORT "Recon_TestSmaa"

#endif
