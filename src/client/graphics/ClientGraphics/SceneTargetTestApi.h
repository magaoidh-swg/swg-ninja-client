// the test exports of the Direct3D 9 plugin's scene target (Direct3d9SceneTarget.h; new code, no counterpart in the original).  Nothing in the game
// calls them: the tests read the scene target's sizes and counters
// through Recon_TestSceneTarget and the scene's colour through Recon_TestReadScene.
// SceneTargetTestApi.h
#ifndef SWG_CLIENT_GRAPHICS_SCENETARGETTESTAPI_H
#define SWG_CLIENT_GRAPHICS_SCENETARGETTESTAPI_H

#include <cstdint>

struct ReconSceneTargetInfo
{
    uint32_t size;                    // in: sizeof(ReconSceneTargetInfo) (a smaller struct of an older test is filled as far as it goes)
    // the configuration (from the install's keys and the test switches)
    int32_t active;                   // 1: the scene target is active (configure); 0: off, every other field below is 0
    int32_t mode;                     // 0 off, 1 Lite, 2 Full
    int32_t scalePercentAsked;        // renderScale (or SWG_D3D9_SCENE_SCALE)
    int32_t scalePercent;             // in use after the size limits
    int32_t samples;
    int32_t filter;                   // 0 bilinear, 1 bicubic, 2 box
    int32_t forced, testFill, noShift, edgeMode;   // test switches (edgeMode 0 auto, 1 area, 2 edge)
    // the objects of the current device
    int32_t created;                  // 1: the objects exist
    uint32_t backWidth, backHeight, sceneWidth, sceneHeight;
    int32_t sizeLimited;              // 1: the scale was lowered for the device's size limits or the memory budget
    uint32_t maxEdgeWidth, maxEdgeHeight;          // the limits used (the device's MaxTextureWidth / Height, or SWG_D3D9_SCENE_MAX_EDGE)
    int32_t colorIsTexture;           // 1: the scene colour is a render target texture (D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES); 0: a plain surface
    int32_t objectsAlive;             // Direct3D objects (and surface references) the scene target holds now
    // counters over the device's life (install to remove)
    uint32_t creates, releases;       // create() / release() that made / let go of objects
    uint32_t markers;                 // Recon_SceneLayer(E_uiBegins) calls while active
    uint32_t compositesMarker, compositesEndScene, compositesRead;   // composites by trigger
    uint32_t cleanMarkers;            // markers of a frame that drew nothing into the scene (nothing composited)
    uint32_t sceneDraws, sceneClears; // draws / Clears into a scene image (the scene colour or the proxy)
    uint32_t proxiesMade, proxiesDropped, proxyStageRebinds;
    uint32_t proxyDraws;              // draws into the proxy
    uint32_t uiDepthClears;           // the window depth cleared at the marker
    uint32_t uiDepthTestedDraws;      // UI-phase draws that depth-test (ZENABLE, ZFUNC not ALWAYS) before a UI-phase depth Clear of the game
    uint32_t edgeDraws, areaDraws;    // 2D bias in effect at draws into a scaled scene image: edge (stencil-tested) / area
    uint32_t handBacks;
    uint32_t phase;                   // 0 none yet, 1 scene, 2 ui
    // the stages whose texture is the game's texture the proxy stands for, and how many of them the device answers with the proxy (GetTexture; tests only)
    uint32_t proxyStagesHeld, proxyStagesOnDevice;
    // the composite
    int32_t compositePrograms;        // 1: the composite's programs exist on this device (vs_3_0 / ps_3_0)
    int32_t stretchFromTexture;       // 1: the 1:1 composite is a StretchRect from the scene texture; 0: the copy program (or a plain surface's StretchRect)
    uint32_t compositeFilters;        // composites through the filter programs (two passes each)
    uint32_t compositeCopies;         // composites through the copy program
    uint32_t compositeStretches;      // composites through StretchRect (the exact copy, or linear filtering on a device without the programs)
    uint32_t compositePasses;         // program passes drawn
    uint32_t tapsX, tapsY;            // texels per output pixel of the last filter composite, x and y pass
    int32_t intermediateFloat;        // the intermediate: 1 A16B16G16R16F, 0 A8R8G8B8, -1 none
    uint32_t intermediateWidth, intermediateHeight;
    // MSAA (`samples` above is the count in use)
    int32_t samplesAsked;             // the msaa key (or SWG_D3D9_MSAA)
    int32_t samplesLowered;           // 1: the device (CheckDeviceMultiSampleType), SWG_D3D9_SCENE_MAX_SAMPLES or the memory budget gave fewer than asked
    uint32_t colorResolves;           // StretchRect of the multisampled scene colour into its single sampled texture (resolvedColor, the scaled composite)
    uint32_t proxyResolves;           // StretchRect of the multisampled proxy into its texture, when the game left the proxy after drawing into it
    uint32_t compositeResolves;       // composites that were the resolve itself (the multisampled scene into the back buffer at its size)
    uint32_t proxiesMultisampled;     // proxies made as a multisampled surface with a texture as its resolve (of proxiesMade)
    // alpha to coverage (msaaAlphaToCoverage)
    int32_t a2cAsked;                 // 1: msaaAlphaToCoverage=1 with msaa above 1
    int32_t a2cRoute;                 // the vendor switch of the current device: 0 none (not asked, not multisampled, or unavailable), 1 ATOC, 2 A2M1
    int32_t a2cHeld;                  // 1: the device holds the switch on now
    uint32_t a2cDraws;                // draws made with the switch on (alpha-tested, not blended, into the multisampled scene or proxy)
    uint32_t a2cSwitches;             // SetRenderState calls that turned the switch on or off
};

// One disagreement between the device and the plugin's caches (Recon_TestSceneStateMismatches, tests only): kind 1 render state (index = the state),
// 2 sampler state (index = sampler * 256 + type), 3 an empty texture stage the device holds a texture on (index = stage), 4 vertex shader, 5 pixel shader
struct ReconStateMismatch
{
    uint32_t kind, index;
    uint64_t device, cache;           // the values (a state's value; for textures / shaders the object pointers)
};

// int Recon_TestSceneTarget(ReconSceneTargetInfo *info): 1 when filled (the plugin has a scene target, active or not), 0 when info is null or too small
typedef int (__cdecl *ReconTestSceneTargetFunction)(ReconSceneTargetInfo *info);
// int Recon_TestReadScene(uint32_t *argb, int capacity, int *width, int *height): the single sampled scene colour (0xAARRGGBB, top row first) through
// GetRenderTargetData; 1 when read (width * height <= capacity), 0 when there is no scene or it could not be read (*width / *height still say its size)
typedef int (__cdecl *ReconTestReadSceneFunction)(uint32_t *argb, int capacity, int *width, int *height);

// int Recon_TestSceneStateMismatches(ReconStateMismatch *entries, int capacity): the device's render states, sampler states, texture stages and shaders
// (Get*, not on a pure device) against the plugin's caches; the number of disagreements (the first `capacity` written)
typedef int (__cdecl *ReconTestSceneStateMismatchesFunction)(ReconStateMismatch *entries, int capacity);

#define SWG_SCENE_TARGET_TEST_EXPORT "Recon_TestSceneTarget"
#define SWG_SCENE_TARGET_MISMATCH_EXPORT "Recon_TestSceneStateMismatches"
#define SWG_SCENE_TARGET_READ_EXPORT "Recon_TestReadScene"

#endif
