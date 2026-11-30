// Direct3d9TestSwitches.h -- the one reader of the visual upgrades' test switches (improvement, no counterpart in the original).
//
// The test switches are environment variables only: never read from a configuration file, never set by the product, logged
// where they apply.  Every one of them obeys [ClientImprovements] enabled: with enabled=0 (SceneSettings::enabled is false; Direct3d9SceneSettings.h)
// none is read, whatever the environment holds, so the original's path stays exactly the original's.  The upgrades read them through read() / flag() only:
//   SWG_D3D9_SCENE_* , SWG_D3D9_MSAA   the scene target's (the list is in Direct3d9SceneTarget.h)
//   SWG_DV_SCENE_FLOAT=1               the scene colour in 16-bit float (A16B16G16R16F) without an HDR output: the float scene of the HDR output, measured
//                                      offscreen; the scene target becomes active (Full mode) at 100 % too
//   SWG_DV_SCENE_DUMP=<folder>         at every back buffer read (a screenshot) the scene image as drawn, at its own size, single sampled (a multisampled
//                                      scene is resolved first), written as <folder>\scene_<n>.npy (Direct3d9SceneTarget.h says the layout)
//   SWG_DV_GPU_TIMING=1                GPU timestamps of the frame and of the upgrades' passes, one summary line at removeDevice (Direct3d9GpuTiming.h)
//   SWG_DV_SHADOW_BLUR_ZERO=1          the soft shadows' passes with the blur left out (Direct3d9SoftShadows.cpp): a client run's frames equal those of
//                                      shadowSoftness=0; read at device creation, only while the soft shadows are on
//   SWG_D3D9_SCENE_FLOAT=1|2, SWG_HDR_DUMP, SWG_HDR_DRAW_FRAMES   the HDR measurement (Direct3d9HdrMeasure.h)
//   SWG_HDR_SCENE_CLAMP=1, SWG_HDR_TEST_READBACK=1   the HDR output's (Direct3d9Hdr.h).  SWG_HDR_DISPLAY (HdrDisplay.h) is read only for an HDR
//                                      request, which enabled=0 never makes (Hdr::setRequest), so it needs no gate of its own
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_TESTSWITCHES_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_TESTSWITCHES_H

#include <string>

namespace Direct3d9
{
    namespace TestSwitches
    {
        // the switches may be read: [ClientImprovements] enabled as the last readSceneSettings found it (true before the first, which no switch reads)
        bool allowed();
        // the value of the variable `name`: false when the switches are not allowed, or the variable is unset, empty or longer than 511 characters
        bool read(const char *name, std::string &value);
        // read() and the value is exactly "1"
        bool flag(const char *name);
        // the switches that applied at the last install ("NAME=value, ..."), for the log line and Recon_DvGetTestSwitches (DvTestApi.h)
        void noteApplied(const std::string &text);
        // a switch read after the install's list was noted (the HDR output's, at device creation): "NAME=value" added once
        void noteAlso(const char *name, const std::string &value);
        const std::string &applied();
    }
}

#endif
