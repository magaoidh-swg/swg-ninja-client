// Direct3d9HdrMeasure.h -- the HDR measurement of the plugin.  New code, test-only, no counterpart in the original.  Nothing here is a
// [ClientImprovements] key and nothing is presented in HDR: it answers what hdrHighlights can recover from the game's frames.
//
// It runs only when the environment asks for it (test switches, never set by the product), and only on a float scene:
//   SWG_D3D9_SCENE_FLOAT=1|2       (the scene target's switch, Direct3d9SceneTarget.h) the scene colour in A16B16G16R16F: nothing clamps the frame's draws
//                                  at 1.0 there except the programs' own _sat; 2 also the bloom's proxy (the world before the bloom's composite)
//   SWG_HDR_DUMP=<dir>             every screenshot of the client (Graphics::screenShot) also writes the float scene as it is at that moment:
//                                  <dir>\<shot>.scene.f16 (the A16B16G16R16F texels, rows top down, no padding), <shot>.proxy.f16 (the proxy, when it is float
//                                  and was drawn in this frame) and <shot>.hdr.txt (sizes, formats, the frame's number and counters); at remove
//                                  <dir>\shaders.csv: every pixel program the game made (HdrShaderCensus: version, _sat on the output) with the draws it
//                                  made into the float scene and the proxy, by blend kind, and the fixed-function draws
//   SWG_HDR_DRAW_FRAMES=<n,n,..|all>  (with SWG_HDR_DUMP) in these frames (numbered by Present from 0) every draw and Clear into the float scene or proxy is
//                                  read back (GetRenderTargetData) and compared with the target before it: the pixels it changed, how many of them it left
//                                  above 1.0 and the largest value; a shot in such a frame also writes <shot>.draws.csv (one line per draw) and
//                                  <shot>.scene.writer / .proxy.writer (per pixel the number of the last draw that changed it, 0: none in this frame).
//                                  Slow (a read back per draw): for the frames of the shots only (a frame-locked replay names the same frames every run).
// Without SWG_HDR_DUMP or without the float scene nothing of this runs: every hook below is one test of a bool, and no Direct3D call is made.
#pragma once

#include <d3d9.h>

namespace Direct3d9
{
    namespace HdrMeasure
    {
        extern bool g_active;      // the measurement runs: SWG_HDR_DUMP with the scene target's float scene
        extern bool g_census;      // this frame's draws are read back one by one (SWG_HDR_DRAW_FRAMES)
        inline bool active() { return g_active; }

        void configure();          // installDevice, after Scene::configure: reads the switches, logs one line when on
        // a pixel program of the game was made (Direct3d9Shader.cpp): its tokens analysed and named (the engine's file name)
        void pixelShaderMade(const DWORD *tokens, IDirect3DPixelShader9 *shader, const char *name);
        void beforeWrite();        // drawPrimitive / drawIndexedPrimitive / api_clearViewport, right before the device call
        // right after it: kind 0 a draw (type, count), 1 a Clear (flags)
        void afterWrite(int kind, unsigned type, unsigned count);
        void presented();          // api_present / api_presentToWindow: the next frame
        void atScreenShot(const char *fileName);   // screenShotImpl, before it reads anything
        void remove();             // removeDevice, before the scene target's objects go: the census file and the summary line
    }
}
