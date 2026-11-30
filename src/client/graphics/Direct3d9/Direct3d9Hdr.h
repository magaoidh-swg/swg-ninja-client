// Direct3d9Hdr.h -- the HDR output of the plugin (the request, the display state, DXVK's extension interfaces and the route choice; the HDR swap chain
// and the convert pass; the highlights).  New code, x64 only, no counterpart in the original.
//
// The request comes from the plugin's settings module (the [ClientImprovements] hdr keys are read there, not here): installDevice calls
// setRequest(hdrRequest(sceneSettings())) at every install, before the device is made (Direct3d9SceneSettings.h).  removeDevice forgets it.
// With the request off nothing of this file runs and no Direct3D call is made: every hook in the plugin is a test of a bool.
//
// On the system's Direct3D 9 (renderer=d3d9, or a fallback from Vulkan): one log line "hdr: Direct3D 9 has no HDR output ...", nothing else, no call on any
// Direct3D object (the renderer says whether DXVK made the object, rendererObjectIsDxvk).
//
// On DXVK, in this order:
//   1. objectMade (the renderer, for every DXVK object it hands out): ID3D9VkExtInterface::UnlockAdditionalFormats, before CreateDevice(Ex) -- a device
//      copies the flag once, when it is made (DxvkExtensions.h).  The device search itself is unchanged.
//   2. deviceCreated (install): the display (HdrDisplay.h displayHdrInfo or SWG_HDR_DISPLAY), DXVK's answers, the route (scRGB or SDR with its reason).
//      scRGB: the first route reset here, at once, before the game has made anything -- a Reset with an A16B16G16R16F back buffer, then the colour space
//      EXTENDED_SRGB_LINEAR and the HDR metadata (afterReset).  A refused Reset falls back to SDR with the game's format (logged), never a Fatal.
//   3. the frame base (frameBaseFor, from the render target support at install and after every Reset): a window-sized render target texture -- the game's
//      own back buffer format with hdrHighlights=0, so every pixel the game draws is the pixel of hdr=0; A16B16G16R16F with hdrHighlights=1 -- bound as
//      the device's default render target, so the scene, the bloom's returns and the UI all draw into it as they drew into the back buffer.
//   4. beforePresent (api_present): the convert pass, in a BeginScene / EndScene pair of its own: the frame base, read through a POINT / CLAMP sampler,
//      decoded and scaled to paper white (Direct3d9Hdr.hlsl, HdrConvert.h) into the scRGB back buffer.  Every state the pass sets is put back to the value
//      the plugin's caches hold (not merely forgotten), so the next frame's calls are those of hdr=0.
//   5. afterPresent: the display poll -- the window's monitor every frame, IDXGIFactory1::IsCurrent, WM_DISPLAYCHANGE -- reads the display again on a
//      change.  A new route is applied by a route reset at the next api_beginScene; new paper white / peak numbers only change the constants and metadata.
//   6. every Reset of the plugin (resize, mode change, lost or hung device, full screen) goes through the plugin's Reset wrappers: the present parameters
//      carry the route's format (applyFormat: windowed only -- full screen is SDR), a refused A16B16G16R16F Reset is retried once with the game's format
//      (resetFailed), and afterReset sends the colour space and metadata again (DXVK does not re-send metadata at a Reset).
//   7. screen shots read the frame base (readFrameBase), never the scRGB back buffer: an ordinary SDR picture (the A16B16G16R16F frame base through a
//      StretchRect into A8R8G8B8).  The flip model's copy of the presented frame is not made: the frame base still holds it.
// hdrHighlights=1: the frame base, and the scene target's scene colour where the scene target is on for its own keys, are A16B16G16R16F; the convert
// pass rolls the values above white off to the peak (HdrConvert.h).  A draw in the UI phase (after the marker E_uiBegins) whose pixel program can write
// above 1 is drawn with a saturated variant of its program (PixelSaturateRewriter.h), made at first use and cached beside the original; the scene keeps
// its values above 1, unless the test switch SWG_HDR_SCENE_CLAMP=1 asks for the scene's non-additive draws saturated too.
//
// Test switches of the environment (never set by the product): SWG_HDR_DISPLAY (HdrDisplay.h), SWG_HDR_SCENE_CLAMP=1, SWG_HDR_TEST_READBACK=1 (the convert
// pass copies the converted back buffer into system memory before Present, for Recon_TestHdrReadback).
#pragma once

#include "HdrDisplay.h"

#include <cstdint>

namespace Direct3d9
{
    namespace Hdr
    {
        void setRequest(const Direct3d9Hdr::HdrRequest &request);     // the settings module, at every install before the device is made
        // Recon_TestHdrRequest (a test hook): a request that replaces the settings module's at the next device creation; for the plugin hosts of the
        // tests, which have no settings of their own for it.  Never called by the product.
        void setTestRequest(const Direct3d9Hdr::HdrRequest &request);
        // the renderer loaded DXVK's library, before its first Direct3DCreate9(Ex): with the request on, DXVK's Vulkan engine name "DXVK" becomes "DXVk"
        // in its image (NVIDIA's driver composes a window of the engine "DXVK" as SDR, scRGB or not); request off: nothing
        void libraryLoaded(HMODULE dxvkModule);
        void objectMade(IDirect3D9 *dxvkObject);                       // the renderer handed out a DXVK object: the formats unlocked (request on only)
        void deviceCreated();                                         // installDevice, once the device and the renderer line exist
        void removeDevice();                                          // removeDevice: the summary line (request on only); the request is forgotten
        void state(Direct3d9Hdr::ReconHdrState &out);                 // Recon_GetHdrState

        // ---- the route, the frame base, the convert pass --------------------------------------------------------------------------------------------
        extern bool g_active;          // the request is on and the device is DXVK's: the hooks below may have something to do
        extern bool g_presenting;      // the back buffer is A16B16G16R16F with the scRGB colour space: the frame base and the convert pass
        extern bool g_routeHdr;        // the route is scRGB (windowed: presenting; full screen: SDR until windowed again)
        extern bool g_variants;        // hdrHighlights and an A16B16G16R16F frame base: the per-draw choice of saturated variants
        extern bool g_highlights;      // hdrHighlights requested on DXVK: the game's pixel programs are remembered (whatever the route is now)
        inline bool active() { return g_active; }
        inline bool presenting() { return g_presenting; }

        // the present parameters' back buffer format for the route: A16B16G16R16F when the route is scRGB and the parameters are windowed, else the
        // game's (backBufferFormat).  fillPresentParametersForMode and the route reset.
        void applyFormat(D3DPRESENT_PARAMETERS &pp);
        // a Reset / ResetEx failed: when `pp` asked for the A16B16G16R16F back buffer the route falls back to SDR for this process (logged once with the
        // HRESULT), `pp` gets the game's format, and true says "Reset again".  False: not the HDR route's failure (the caller does what it did before).
        bool resetFailed(HRESULT hr, D3DPRESENT_PARAMETERS &pp);
        void afterReset();                                            // every successful Reset / ResetEx: colour space and metadata for the back buffer
        // the render target support's default target (install and after every Reset): the frame base while presenting (it takes over `backBuffer`'s
        // reference and returns one of its own for the caller), else `backBuffer` itself.  Binds the frame base.
        IDirect3DSurface9 *frameBaseFor(IDirect3DSurface9 *backBuffer);
        void releaseFrameBase();                                      // the render target support lets go: the real back buffer bound again first
        void beginScene();                                            // api_beginScene, before BeginScene: a pending route change (a route reset)
        void beforePresent();                                         // api_present: the convert pass
        void afterPresent();                                          // after Present: the display poll
        void marker(int event);                                       // Recon_SceneLayer: the UI phase begins
        IDirect3DSurface9 *readFrameBase();                           // a screen shot: an A8R8G8B8 / X8R8G8B8 system memory copy (the caller releases)

        // the device's viewport and scissor rectangle as a render target switch of the plugin left them (the convert pass puts them back)
        extern bool g_viewportWhole, g_scissorWhole;
        inline void noteTargetSwitch() { g_viewportWhole = g_scissorWhole = true; }
        inline void noteViewport() { g_viewportWhole = false; }
        void noteScissor(long left, long top, long right, long bottom);

        // the highlights' saturated variants (pixelShaderMade / Released: g_highlights; originalOf / beforeDraw: g_variants)
        void pixelShaderMade(const DWORD *tokens, IDirect3DPixelShader9 *shader, const char *fileName);
        void pixelShaderReleased(IDirect3DPixelShader9 *shader);
        void *originalOf(void *boundPixelShader);                     // the game's program of what the device holds (a variant -> its original)
        void beforeDraw();                                            // the draw prologue, after prepareDraw: the variant of this draw bound

        // test exports (Direct3d9.cpp)
        typedef void (__cdecl *TraceMarker)(const char *text);
        void setTraceMarker(TraceMarker marker);                      // Recon_TestHdrTraceMarker: brackets every call of the HDR code ("hdr-begin <what>" / "hdr-end")
        void testDisplayChanged();                                    // Recon_TestHdrDisplayChanged: the next afterPresent reads the display again
        int testReadback(uint16_t *rgba, int capacity, int *width, int *height);   // Recon_TestHdrReadback: the last converted back buffer (halves)
        int testFillFrameBase(const uint16_t *rgba, int width, int height);         // Recon_TestHdrFillFrameBase: the frame base's texels (halves or 8 bit)
    }
}
