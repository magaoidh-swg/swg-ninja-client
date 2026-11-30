// HdrDisplay.h -- the HDR output's facts and its route choice (new code, no counterpart in the original).  A static library (swg_d3d9_hdr) so the tests check the same code the plugin runs (tests/dxvk_visuals/hdr).
//
// What is here, and what is not:
//   * HdrRequest: what the settings ask for.  The keys ([ClientImprovements] hdr, hdrPaperWhite, hdrPeak, hdrHighlights) are read, range-checked and
//     logged by the plugin's one settings module; it hands the result over as this plain struct.  Nothing here reads a key.
//   * displayHdrInfo: what Windows says about the monitor a window is on -- advanced colour (Windows HDR) supported / on, the SDR white level, and DXGI's
//     luminance range and primaries of the same output.  Pure Win32 / DXGI (dxgi.dll loaded at run time); nothing is changed.
//   * queryDxvk: DXVK's two extension interfaces (DxvkExtensions.h) from a DXVK object and device, and what the swap chain answers to
//     CheckColorSpaceSupport for scRGB and HDR10.  Only ever called on a DXVK object: the system's Direct3D 9 answers neither interface.
//   * chooseRoute: the pure choice between scRGB, HDR10 and SDR, with the reason of an SDR answer; routeLine etc. the log texts.
// Nothing here presents in HDR, sets a colour space or changes the display: Direct3d9Hdr.cpp does.
//
// Written from the Windows display configuration documentation (DisplayConfigGetDeviceInfo with DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO and
// DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL), the DXGI documentation (IDXGIOutput6::GetDesc1), DXVK v3.2's published extension interfaces, and
// ITU-R BT.2408 (203 nits graphics white).  No code from any other project.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>

#include "DxvkExtensions.h"

#include <cstdint>
#include <string>

namespace Direct3d9Hdr
{
    // What the settings ask for.  on false: nothing of the HDR output runs.  paperWhite / peak: nits, 0 = from the display (the Windows SDR white level,
    // DXGI's MaxLuminance).  highlights: values above white kept and rolled off to the peak.
    struct HdrRequest
    {
        bool on = false;
        int paperWhite = 0;
        int peak = 0;
        bool highlights = false;
    };

    // What Windows says about the monitor of a window (nothing is changed)
    struct DisplayHdrInfo
    {
        bool valid = false;                      // the monitor was found in the display configuration
        bool overridden = false;                 // the numbers come from SWG_HDR_DISPLAY (tests), not from Windows
        std::string device;                      // its GDI name (\\.\DISPLAYn)
        // Whether Windows HDR is on.  Windows 11 24H2 and later: DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 (type 15), whose activeColorMode tells HDR from
        // WCG.  WCG is "advanced colour" with SDR luminance (automatic colour management on an SDR display); the older type 9 sets its advancedColorEnabled
        // bit for WCG as well, so it alone cannot say "HDR".  Older Windows: type 9, HDR = advanced colour on and wide colour not enforced.
        bool hdrKnown = false;                   // an advanced colour query answered (false: Windows did not say; the swap chain's colour spaces decide)
        bool advancedColorSupported = false;     // the display can do HDR (type 15 highDynamicRangeSupported; type 9 advancedColorSupported)
        bool advancedColorEnabled = false;       //   ... and Windows HDR is on for it (type 15 activeColorMode HDR; type 9 see above)
        bool wideColor = false;                  // advanced colour is on as WCG only (SDR luminance): not HDR
        int colorMode = -1;                      // type 15 activeColorMode: 0 SDR, 1 WCG, 2 HDR; -1: type 15 not answered (older Windows)
        bool sdrWhiteValid = false;
        double sdrWhiteNits = 0.0;               // DISPLAYCONFIG_SDR_WHITE_LEVEL (1000 = 80 nits): Windows' "SDR content brightness"
        bool dxgiValid = false;                  // DXGI found the output of the same GDI name
        double minNits = 0.0, maxNits = 0.0, maxFullFrameNits = 0.0;     // DXGI_OUTPUT_DESC1
        float red[2] = {}, green[2] = {}, blue[2] = {}, white[2] = {};    // DXGI_OUTPUT_DESC1 primaries and white point (CIE 1931 xy)
        int bitsPerColorChannel = 0;             // DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO(_2)
    };
    DisplayHdrInfo displayHdrInfo(HWND window);

    // The test override SWG_HDR_DISPLAY (never set by the product): "off" = a monitor with Windows HDR off; "on[,<sdrWhiteNits>,<peakNits>]" = Windows HDR on,
    // with these numbers (default 240, 400).  It replaces the whole display read.  False (and `error`) for any other text.
    bool parseDisplayOverride(const std::string &text, DisplayHdrInfo &info, std::string &error);
    std::string describeDisplay(const DisplayHdrInfo &info);

    // What a DXVK object and device answer.  `calls` counts every call made on a Direct3D object, its swap chain or the extension interfaces.
    struct DxvkHdrAnswers
    {
        bool asked = false;
        bool extInterface = false;               // IDirect3D9 -> ID3D9VkExtInterface
        bool extSwapchain = false;               // GetSwapChain(0) -> ID3D9VkExtSwapchain
        HRESULT interfaceResult = E_NOINTERFACE, swapChainResult = E_FAIL, swapchainExtResult = E_NOINTERFACE;
        bool scRgb = false;                      // CheckColorSpaceSupport(EXTENDED_SRGB_LINEAR)
        bool hdr10 = false;                      // CheckColorSpaceSupport(HDR10_ST2084)
        bool srgb = false;                       // CheckColorSpaceSupport(SRGB_NONLINEAR): the SDR swap chain (a sanity answer)
        bool outputDescValid = false;            // GetCurrentOutputDesc (DXVK's EDID read; in a window the PRIMARY monitor's, so logged only)
        HRESULT outputDescResult = E_FAIL;
        float outputMinNits = 0.0f, outputMaxNits = 0.0f, outputMaxFullFrameNits = 0.0f;
        unsigned calls = 0;
    };
    // `object`: the DXVK Direct3D 9 object the device was made from; `device`: that device, created (or Reset) successfully on a live window.
    // Releases everything it obtained before it returns.
    DxvkHdrAnswers queryDxvk(IDirect3D9 *object, IDirect3DDevice9 *device);
    std::string describeAnswers(const DxvkHdrAnswers &answers);

    enum class Route : int { Off = 0, Unavailable = 1, Sdr = 2, ScRgb = 3, Hdr10 = 4 };
    const char *routeName(Route route);

    struct RouteInputs
    {
        HdrRequest request;
        bool dxvk = false;                       // the device was made by DXVK (the renderer knows; no call needed)
        std::string fallbackReason;              // renderer=vulkan was asked for but the plugin fell back to Direct3D 9: why
        bool windowed = true;
        DisplayHdrInfo display;
        DxvkHdrAnswers answers;
    };
    struct RouteChoice
    {
        Route route = Route::Off;
        D3DFORMAT backBufferFormat = D3DFMT_UNKNOWN;   // the back buffer the route needs (D3DFMT_UNKNOWN: the game's own)
        DxvkExt::VkColorSpace colorSpace = 0;           // the swap chain colour space the route needs (VkColorSpaceKHR)
        double paperWhite = 0.0, peak = 0.0;            // nits
        std::string paperWhiteFrom, peakFrom;
        std::string why;                                // the reason of every answer that is not HDR
    };
    // HDR10 alone is SDR: the convert pass writes scRGB only; DXVK answers scRGB wherever it can convert it to HDR10
    RouteChoice chooseRoute(const RouteInputs &inputs);
    // The log line of a choice (one line, without the "hdr: " key)
    std::string routeLine(const RouteChoice &choice, const RouteInputs &inputs);

    // Did the adapters / outputs change since the last look?  IDXGIFactory1::IsCurrent turns false when they do (a monitor added or removed, a mode,
    // the Windows HDR switch -- Microsoft's DXGI HDR documentation uses it so; that the switch turns it is not confirmed by a test).  dxgi.dll
    // is loaded at run time.  The first call opens the factory and answers false.  Cheap: one call per look.
    class DxgiWatch
    {
    public:
        DxgiWatch() {}
        ~DxgiWatch();
        bool changed();
        void close();
    private:
        DxgiWatch(const DxgiWatch &) = delete;
        DxgiWatch &operator=(const DxgiWatch &) = delete;
        bool open();
        void *m_module = nullptr;                // HMODULE
        void *m_factory = nullptr;               // IDXGIFactory1
        bool m_failed = false;
    };

    // Recon_GetHdrState's record (a C layout: the tests read it through the export).  -1 in a tri-state field: not asked.
    struct ReconHdrState
    {
        int size;                                // set by the caller: sizeof(ReconHdrState)
        int requested;                           // the request was on
        int route;                               // Route
        int dxvk;
        int windowed;
        int extInterface, extSwapchain;          // -1: not asked
        int scRgbSupported, hdr10Supported, srgbSupported;   // -1: not asked
        int displayValid, displayOverridden, advancedColorSupported, advancedColorEnabled, sdrWhiteValid, dxgiValid;
        int hdrKnown, wideColor, colorMode;      // DisplayHdrInfo's (colorMode -1: type 15 not answered)
        float sdrWhiteNits, minNits, maxNits, maxFullFrameNits;
        int outputDescValid;                     // DXVK's GetCurrentOutputDesc
        float outputMinNits, outputMaxNits, outputMaxFullFrameNits;
        float paperWhite, peak;
        int highlights;
        unsigned backBufferFormat;               // D3DFORMAT of the route (0: the game's)
        int colorSpace;                          // VkColorSpaceKHR of the route
        unsigned d3dCalls;                       // calls the HDR code made on Direct3D objects since the device was made
        unsigned choices;                        // route choices made since the plugin was loaded
        char display[64];
        char why[512];
        int requestPaperWhite, requestPeak;      // the request's numbers as handed over (0: from the display), whatever the route
        // ---- the HDR swap chain, the convert pass, the highlights (counters since the device was made unless said otherwise)
        int presenting;                          // the swap chain is scRGB now: the frame base and the convert pass run
        unsigned unlocks;                        // ID3D9VkExtInterface::UnlockAdditionalFormats calls (one per DXVK object made with the request on)
        int colorSpaceSet;                       // the colour space the plugin set last (-1: none)
        unsigned colorSpaceCalls, metadataCalls; // SetColorSpace / SetHDRMetaData calls
        unsigned convertPasses;                  // frames converted into the scRGB back buffer
        unsigned presents;                       // Present calls made while presenting (the convert passes must equal them)
        unsigned routeResets;                    // Resets made by the HDR code itself (the route reset at install, later route changes)
        unsigned afterResets;                    // successful Resets the HDR code followed (colour space and metadata sent again)
        unsigned fallbacks;                      // A16B16G16R16F Resets that failed: the route fell back to SDR
        unsigned frameBaseFormat, frameBaseWidth, frameBaseHeight;   // the frame base (0: none)
        unsigned frameBases;                     // frame bases made (install and every Reset while presenting)
        unsigned displayReads;                   // the display read again after a change (the poll)
        unsigned routeChanges;                   // route changes the poll asked for
        float maxContentLight, maxFrameAverageLight;   // the metadata sent last
        int sceneFloat;                          // the scene target's scene colour was asked in A16B16G16R16F (highlights with the scene target on)
        unsigned programsSeen;                   // game pixel programs the highlights looked at
        unsigned variantsMade, variantFailures;  // saturated variants made, or refused (by the rewriter or CreatePixelShader)
        unsigned saturatedDraws, uiDraws;        // draws drawn with a saturated variant; draws in the UI phase
        int sceneClamp;                          // the test switch SWG_HDR_SCENE_CLAMP=1 applies
        unsigned screenShots;                    // screen shots read from the frame base
        char fallbackWhy[192];                   // why the route fell back to SDR (empty: it did not)
    };
}
