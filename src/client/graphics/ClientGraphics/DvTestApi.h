// the measurement and test exports of the Direct3D 9 plugin's visual upgrades (new code, no counterpart in the original).  Nothing in the game calls
// them: the test hosts read the GPU timing of SWG_DV_GPU_TIMING (Direct3d9GpuTiming.h) and the counters of the upgrades' own passes through them.
// DvTestApi.h
#ifndef SWG_CLIENT_GRAPHICS_DVTESTAPI_H
#define SWG_CLIENT_GRAPHICS_DVTESTAPI_H

#include <cstdint>

// the timed parts: the frame (from its first BeginScene to its Present) and the upgrades' passes inside it
enum ReconDvGpuPart
{
    RDV_frame,          // first BeginScene of a frame .. before its Present
    RDV_composite,      // the scene target's composite (resolve, copy / filter passes, the post pass inside it), every trigger
    RDV_shadows,        // the soft shadows' passes of every marked quad (shadowSoftness)
    RDV_post,           // the scene target's post pass (SMAA), inside the composite
    RDV_hdrConvert,     // the HDR output's convert pass (the frame base into the scRGB back buffer, before the Present; inside the frame)
    RDV_count
};

struct ReconDvGpuPartTiming
{
    uint32_t frames;                  // frames in which the part ran at least once (and whose timestamps were read)
    uint32_t intervals;               // begin / end pairs timed (a part may run several times in a frame: the frame's value is their sum)
    double meanMs, medianMs, maxMs;   // over those frames, milliseconds per frame
};

struct ReconDvGpuTiming
{
    uint32_t size;                    // in: sizeof(ReconDvGpuTiming)
    int32_t state;                    // 0 off (the switch unset, or enabled=0), 1 on, 2 refused (the device has no timestamp queries: nothing queried)
    uint32_t framesBracketed;         // frames whose queries were issued
    uint32_t framesRead;              // ... and read (not disjoint, not dropped)
    uint32_t disjoint;                // frames discarded because the timestamp counter was disjoint
    uint32_t dropped;                 // frames not read: their results were not there a ring later, or a Reset released their queries
    uint32_t untimed;                 // part intervals not timed (more than a frame's timestamps hold)
    double frequencyHz;               // the last TIMESTAMPFREQ read
    ReconDvGpuPartTiming parts[RDV_count];
};

// Recon_DvGetGpuTiming(info, flush): fills `info` (info->size set by the caller); flush = 1 first reads the frames still in flight with D3DGETDATA_FLUSH
// (a stall: tests only).  Returns 1, or 0 for a null / too small struct.
typedef int (__cdecl *ReconDvGetGpuTimingFunction)(ReconDvGpuTiming *info, int flush);
#define SWG_DV_GET_GPU_TIMING_EXPORT "Recon_DvGetGpuTiming"

// Recon_DvGetTestSwitches(text, size): the test switches that applied at the last install ("SWG_D3D9_SCENE_SCALE=400, SWG_D3D9_SCENE_FILTER=box ...", empty:
// none), and whether they could be read at all.  Returns 1 when [ClientImprovements] enabled let the switches be read, 0 when enabled=0 (nothing read).
typedef int (__cdecl *ReconDvGetTestSwitchesFunction)(char *text, int size);
#define SWG_DV_GET_TEST_SWITCHES_EXPORT "Recon_DvGetTestSwitches"

// Recon_DvGetSceneDumps(): the scene dumps written since the last install (SWG_DV_SCENE_DUMP)
typedef int (__cdecl *ReconDvGetSceneDumpsFunction)();
#define SWG_DV_GET_SCENE_DUMPS_EXPORT "Recon_DvGetSceneDumps"

#endif
