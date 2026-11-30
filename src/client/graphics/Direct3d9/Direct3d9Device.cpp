// device life cycle of s207_r.dll (install, remove, reset, present, windowing, gamma, cursor, screenshots, render targets)
// Direct3d9Device.cpp
//
//   install, remove, desktopCompatible, positionWindow, the device lost / restored handlers, resize, setWindowedMode,
//   setBrightnessContrastGamma, the present parameters, clearViewport, update, beginScene, endScene, present / presentToWindow,
//   the gamma on a screenshot surface, screenShot, setMouseCursor, showMouseCursor, getOtherAdapterRects and the render target
//   support (the Gl_api glue is in Direct3d9.cpp)
//
// Improvement (no original counterpart): with [ClientImprovements] d3d9Ex (Direct3d9Ex.h) the device is a Direct3D 9Ex one; the functions below then branch into
// Direct3d9Ex.cpp where they test Ex::active.  With the key off (or no Direct3DCreate9Ex) Ex::active is false and none of the branches is taken.
// Improvement: install and remove also read [ClientImprovements] anisotropicFiltering and report the level the device
// allows (Direct3d9Anisotropic.cpp); with the key off they read the key and do nothing else.
// Improvement: install also reads the keys of the visual upgrades (Direct3d9SceneSettings.h); at their defaults nothing else happens.
// Improvement: with [ClientImprovements] renderScale (Direct3d9SceneTarget.h) the scene target's objects are made at install and after every Reset and
// released before it; the render target switches, the screenshot and the lost / restored handlers tell it.  Inactive, every hook is one false bool.
//
// D3DX and libjpeg are third-party code the original linked statically. D3DXLoadSurfaceFromSurface / D3DXSaveSurfaceToFileA are reconstructed on plain
// Direct3D 9 (SurfaceConvert.cpp) and the JPEG encoder is the vendored IJG libjpeg 6b (ScreenShotJpeg.cpp).
#include "Direct3d9Internal.h"
#include "Direct3d9SoftShadows.h"              // improvement: [ClientImprovements] shadowSoftness (its INTZ depth is the scene target's)
#include "Direct3d9SmaaFrame.h"                 // improvement: [ClientImprovements] smaa (the scene target's post pass)
#include "Direct3d9Engine.h"
#include "Direct3d9Ex.h"
#include "Direct3d9Factory.h"            // the one place that makes the Direct3D 9 object
#include "Direct3d9GpuTiming.h"          // the GPU timestamps of the test switch SWG_DV_GPU_TIMING (measurement only)
#include "Direct3d9SceneTarget.h"         // the scene target ([ClientImprovements] renderScale)
#include "Direct3d9HdrMeasure.h"          // the HDR measurement (test switches only)
#include "Direct3d9SceneSettings.h"       // the keys of the visual upgrades (read at install)
#include "Direct3d9StateCache.h"          // [ClientImprovements] fastRendering
#include "Direct3d9TestSwitches.h"        // the visual upgrades' test switches (none read with enabled=0)
#include "Direct3d9Timing.h"              // the breakdown timers (measurement only)
#include "AutomatedDesktop.h"
#include "DpiAwareness.h"
#include "ScreenShotJpeg.h"
#include "SurfaceConvert.h"
#include "WindowPosition.h"               // the remembered window position of the dpiAware frame

#include <ddraw.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Direct3d9
{
    IDirect3D9 *d3d = nullptr;
    IDirect3DDevice9 *device = nullptr;
    IDirect3DDevice9 *renderDevice = nullptr;
    D3DPRESENT_PARAMETERS presentParameters = {};
    D3DCAPS9 caps = {};
    D3DADAPTER_IDENTIFIER9 adapterIdentifier = {};
    HWND window = nullptr;
    int screenWidth = 0, screenHeight = 0;
    bool windowed = false;
    bool engineOwnsWindow = false;
    bool borderlessWindow = false;
    int windowX = 0, windowY = 0;
    void (__cdecl *windowedModeChanged)(bool) = nullptr;
    bool displayModeChangedFlag = false;
    bool deviceWasReset = false;
    bool installedFlag = false;
    unsigned adapterOrdinal = 0;
    int adapterFormat = 0;
    int backBufferFormat = 0;
    int depthStencilFormat = 0;
    D3DDISPLAYMODE displayMode = {};
    int videoMemoryMegabytes = 32;          // the original's initial value
    int shaderCapability = 0;
    bool depthBufferPresent = false;
    bool stencilBufferPresent = false;
    bool streamOffsetsSupported = false;
    float elapsedTimeSum = 0.0f;
    int updateCounter = 0;
    unsigned char gammaTable[256] = {};
    void *timer = nullptr;
}

namespace
{
    using namespace Direct3d9;

    std::vector<GlCallbackFunction> s_lostCallbacks;       // an STLport vector<void (*)()> in the original
    std::vector<GlCallbackFunction> s_restoredCallbacks;

    // render target support state
    IDirect3DSurface9 *s_defaultRenderTarget = nullptr;
    IDirect3DSurface9 *s_defaultDepthStencil = nullptr;
    IDirect3DTexture9 *s_renderTargetTexture = nullptr;     // 512x512 X8R8G8B8 render target texture
    IDirect3DTexture9 *s_systemMemoryTexture = nullptr;     // 512x512 system memory texture
    IDirect3DSurface9 *s_destinationSurface = nullptr;      // level of the non-render-target texture being rendered to
    IDirect3DSurface9 *s_renderTargetSurface = nullptr;
    IDirect3DSurface9 *s_systemMemorySurface = nullptr;
    int s_renderTargetWidth = 0, s_renderTargetHeight = 0;
    bool s_renderTargetIsDefault = true;
    bool s_renderTargetSupportInstalled = false;

    // Improvement (no original counterpart): [ClientImprovements] enabled && dpiAware (read by installDevice through the exe's ConfigFile::getKeyBool export)
    // in a per monitor DPI aware process (SwgClient's DpiAwareness::apply).  positionWindow then lays the windowed frame out for the DPI of the adapter's monitor.
    bool s_dpiAwareFrame = false;
    bool s_dpiFrameReported = false;

    // AdjustWindowRectExForDpi for the monitor the window goes to, so that its client area is exactly screenWidth x screenHeight physical pixels there (the
    // v1.0 AdjustWindowRect uses the system DPI, the scale Windows had at sign-in).  false: the v1.0 call is made instead.
    bool adjustWindowRectForAdapterMonitor(RECT &rect, DWORD style)
    {
        const unsigned dpi = DpiAwareness::getMonitorDpi(d3d->GetAdapterMonitor(adapterOrdinal));
        DpiAwareness::Rect frame = { rect.left, rect.top, rect.right, rect.bottom };
        if (!DpiAwareness::adjustWindowRectForDpi(frame, style, 0, dpi))
            return false;
        if (!s_dpiFrameReported)
        {
            s_dpiFrameReported = true;
            improvementReport("dpiAware", "the window's frame for the monitor's %u DPI (AdjustWindowRectExForDpi): a %dx%d window for the %dx%d client area", dpi,
                              static_cast<int>(frame.right - frame.left), static_cast<int>(frame.bottom - frame.top),
                              static_cast<int>(rect.right - rect.left), static_cast<int>(rect.bottom - rect.top));
        }
        rect.left = frame.left;
        rect.top = frame.top;
        rect.right = frame.right;
        rect.bottom = frame.bottom;
        return true;
    }

    // Improvement (no original counterpart; WindowPosition.h): the dpiAware frame works in physical pixels, while [ClientGraphics] windowX / windowY hold
    // the coordinates of the DPI unaware v1.0 client (Graphics::windowPositionChanged saves them that way with dpiAware on too): install turns them into physical
    // pixels once, so the window opens where v1.0 / the key-off path would open it.  "No position yet" (0x7fffffff) stays: the window is centred, as v1.0.
    void savedWindowPositionToPhysical()
    {
        if (windowX == 0x7fffffff || windowY == 0x7fffffff) return;
        std::vector<WindowPosition::Monitor> monitors;
        if (!WindowPosition::readMonitors(monitors)) return;
        int x = windowX, y = windowY;
        WindowPosition::logicalToPhysical(monitors, x, y);
        if (x != windowX || y != windowY)
            improvementReport("dpiAware", "the saved window position (%d, %d) in the coordinates of the DPI unaware v1.0 client is (%d, %d) in physical pixels", windowX,
                              windowY, x, y);
        windowX = x;
        windowY = y;
    }

    // A windowed window at a remembered position (physical pixels) that could not be grabbed or seen there -- its caption on no monitor's work area, or most of
    // it off the monitors: a position saved in physical pixels by an older build, a monitor that is gone -- is moved into the work area of the nearest monitor
    // (WindowPosition::keepVisible).  `frame` is the window rectangle of the client area at 0, 0 (its top is minus the caption's height).
    void keepWindowVisible(const RECT &frame, int &x, int &y)
    {
        std::vector<WindowPosition::Monitor> monitors;
        if (!WindowPosition::readMonitors(monitors)) return;
        const WindowPosition::Rect placed = { x, y, x + (frame.right - frame.left), y + (frame.bottom - frame.top) };
        int nx = x, ny = y;
        if (WindowPosition::keepVisible(monitors, placed, static_cast<int>(-frame.top), nx, ny)) return;
        improvementReport("dpiAware", "[ClientGraphics] windowX / windowY (%d, %d): the window could not be grabbed or seen there (its caption on no monitor's work area, "
                          "or most of it off the monitors); moved to (%d, %d), into the work area of the nearest monitor", x, y, nx, ny);
        x = nx;
        y = ny;
    }

    // back to the device's own render target and depth buffer
    void restoreDefaultRenderTarget()
    {
        if (!s_renderTargetIsDefault)
        {
            IDirect3DSurface9 *color = s_defaultRenderTarget, *depth = s_defaultDepthStencil;
            if (Scene::active()) Scene::defaultTargets(color, depth);     // improvement: the scene's targets in the scene phase (Direct3d9SceneTarget.h)
            HRESULT hr = device->SetRenderTarget(0, color);
            if (FAILED(hr)) fatalHr("SetRenderTarget failed %d", hr);
            hr = device->SetDepthStencilSurface(depth);
            if (FAILED(hr)) fatalHr("SetDepthStencilSurface failed %d", hr);
            s_renderTargetIsDefault = true;
            Hdr::noteTargetSwitch();                                         // improvement: the switch reset the viewport (two bool stores)
            if (Scene::active()) Scene::boundDefault();
        }
    }

    // (re)create the render target resources; called at install and after every device reset
    void createRenderTargetResources()
    {
        IDirect3DDevice9 *d = device;
        s_renderTargetIsDefault = true;
        HRESULT hr = d->GetRenderTarget(0, &s_defaultRenderTarget);
        if (FAILED(hr)) fatalHr("GetRenderTarget() failed %d", hr);
        // improvement (Direct3d9Hdr.h): while the HDR output presents scRGB, the default target is its frame base (one bool test otherwise)
        if (Hdr::presenting()) s_defaultRenderTarget = Hdr::frameBaseFor(s_defaultRenderTarget);
        hr = d->GetDepthStencilSurface(&s_defaultDepthStencil);
        if (FAILED(hr)) fatalHr("GetDepthStencilSurface() failed %d", hr);
        hr = d->EvictManagedResources();
        if (FAILED(hr)) fatalHr("EvictManagedResources failed %d", hr);
        if (!s_renderTargetTexture)
        {
            hr = d->CreateTexture(512, 512, 0, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &s_renderTargetTexture, nullptr);
            if (FAILED(hr)) fatalHr("CreateTexture failed for render target texture %d", hr);
            if (!s_renderTargetTexture) svc.fatal("RenderTarget renderTargetTexture is null");
        }
        if (!s_systemMemoryTexture)
        {
            hr = d->CreateTexture(512, 512, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &s_systemMemoryTexture, nullptr);
            if (FAILED(hr)) fatalHr("CreateTexture failed for system memory texture %d", hr);
            if (!s_systemMemoryTexture) svc.fatal("RenderTarget systemMemoryTexture is null");
        }
    }

    template <class T> void releaseAndClear(T *&p)
    {
        if (p)
        {
            p->Release();
            p = nullptr;
        }
    }

    void releaseRenderTargetResources()
    {
        if (Hdr::active()) Hdr::releaseFrameBase();                       // improvement: the real back buffer bound again, the frame base released
        s_renderTargetIsDefault = true;
        releaseAndClear(s_defaultRenderTarget);
        releaseAndClear(s_defaultDepthStencil);
        releaseAndClear(s_destinationSurface);
        releaseAndClear(s_renderTargetSurface);
        releaseAndClear(s_systemMemorySurface);
        releaseAndClear(s_renderTargetTexture);
        releaseAndClear(s_systemMemoryTexture);
    }
}

// ------------------------------------------------------------------------------------------------------------ callbacks
namespace Direct3d9
{
    // add: vector push_back; remove: erase the first match. (Removing a callback that was never
    // added makes the original memmove with a size of -4 bytes, i.e. it corrupts memory; that case is a no-op here.)
    void addDeviceLostCallback(GlCallbackFunction f) { s_lostCallbacks.push_back(f); }
    void addDeviceRestoredCallback(GlCallbackFunction f) { s_restoredCallbacks.push_back(f); }
    void removeDeviceLostCallback(GlCallbackFunction f)
    {
        auto it = std::find(s_lostCallbacks.begin(), s_lostCallbacks.end(), f);
        if (it != s_lostCallbacks.end()) s_lostCallbacks.erase(it);
    }
    void removeDeviceRestoredCallback(GlCallbackFunction f)
    {
        auto it = std::find(s_restoredCallbacks.begin(), s_restoredCallbacks.end(), f);
        if (it != s_restoredCallbacks.end()) s_restoredCallbacks.erase(it);
    }
}

// ----------------------------------------------------------------------------------------------------- render targets
namespace Direct3d9
{
    void installRenderTargetSupport() { s_renderTargetSupportInstalled = true; createRenderTargetResources(); }
    void removeRenderTargetSupport()
    {
        if (s_renderTargetSupportInstalled)
        {
            releaseRenderTargetResources();
            s_renderTargetSupportInstalled = false;
        }
    }

    void setRenderTargetImpl(const void *texture, int cubeFace, int mipmapLevel)
    {
        if (!texture)
        {
            restoreDefaultRenderTarget();
            return;
        }
        IDirect3DDevice9 *d = device;
        s_renderTargetIsDefault = false;
        // improvement: in the scene phase the bloom's texture of the window's size is drawn into the scene target's proxy instead (Direct3d9SceneTarget.h)
        if (Scene::active() && Scene::bindTexture(texture, cubeFace, mipmapLevel))
            return;
        IDirect3DBaseTexture9 *base = textureD3dTexture(texture);
        const bool isRenderTargetTexture = textureIsRenderTarget(texture);
        HRESULT hr;
        auto getLevelSurface = [&](IDirect3DSurface9 **out) {
            // cubeFace 6 = a plain 2D texture; 0..5 = D3DCUBEMAP_FACES (identity map, table)
            if (cubeFace == 6) return static_cast<IDirect3DTexture9 *>(base)->GetSurfaceLevel(mipmapLevel, out);
            return static_cast<IDirect3DCubeTexture9 *>(base)->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(cubeFace), mipmapLevel, out);
        };
        if (!isRenderTargetTexture)
        {
            // a 9Ex texture has no lockable level: the copy goes into a scratch copy of the level (Ex::commitRenderTargetDestination stores it)
            hr = Ex::active ? Ex::renderTargetDestination(texture, cubeFace, mipmapLevel, &s_destinationSurface) : D3DERR_INVALIDCALL;
            if (!Ex::active || FAILED(hr))
                hr = getLevelSurface(&s_destinationSurface);
            if (FAILED(hr)) fatalHr("GetSurfaceLevel() failed for render d3dTexture %d", hr);
            // size of the requested level, clamped to 1; the shared 512x512 render target is used at the matching mip level
            const unsigned w = static_cast<unsigned>(textureWidth(texture) >> mipmapLevel), h = static_cast<unsigned>(textureHeight(texture) >> mipmapLevel);
            s_renderTargetWidth = static_cast<int>(w > 1u ? w : 1u);
            s_renderTargetHeight = static_cast<int>(h > 1u ? h : 1u);
            const int edge = s_renderTargetWidth > s_renderTargetHeight ? s_renderTargetWidth : s_renderTargetHeight;
            int level;
            if (edge > 256) level = 0;
            else if (edge > 128) level = 1;
            else level = (edge <= 64 ? 1 : 0) + 2;
            hr = s_systemMemoryTexture->GetSurfaceLevel(level, &s_systemMemorySurface);
            if (FAILED(hr)) fatalHr("GetSurfaceLevel() failed for system memory surface %d", hr);
            hr = s_renderTargetTexture->GetSurfaceLevel(level, &s_renderTargetSurface);
            if (FAILED(hr)) fatalHr("GetSurfaceLevel() failed for render target surface %d", hr);
            hr = d->SetDepthStencilSurface(nullptr);
            if (FAILED(hr)) fatalHr("SetDepthStencilSurface() failed %d", hr);
        }
        else
        {
            hr = getLevelSurface(&s_renderTargetSurface);
            if (FAILED(hr)) fatalHr("GetSurfaceLevel() failed for render d3dTexture %d", hr);
        }
        hr = d->SetRenderTarget(0, s_renderTargetSurface);
        if (FAILED(hr)) fatalHr("SetRenderTarget() failed %d", hr);
        Hdr::noteTargetSwitch();                                             // improvement: the switch reset the viewport (two bool stores)
        if (isRenderTargetTexture)
            releaseAndClear(s_renderTargetSurface);
        if (Scene::active()) Scene::boundTexture(isRenderTargetTexture);   // improvement: the window's depth with it, c9 and point sizes unscaled
    }

    // copy what was rendered into the shared render target back into the (non render target) texture; false when the device was lost
    bool copyRenderTargetToNonRenderTargetTextureImpl()
    {
        bool ok = true;
        if (s_renderTargetWidth <= 512 && s_renderTargetHeight <= 512)
        {
            HRESULT hr = device->GetRenderTargetData(s_renderTargetSurface, s_systemMemorySurface);
            if (hr == D3DERR_DEVICELOST)
                ok = false;
            else
            {
                if (FAILED(hr)) fatalHr("GetRenderTargetData failed %d", hr);
                RECT rect = { 0, 0, s_renderTargetWidth, s_renderTargetHeight };
                // D3DXLoadSurfaceFromSurface(destination, NULL, &rect, systemMemory, NULL, &rect, D3DX_FILTER_NONE, 0)
                hr = SurfaceCopy::loadSurfaceFromSurface(s_destinationSurface, &rect, s_systemMemorySurface, &rect);
                if (hr == E_NOTIMPL)
                {
                    svc.reportPrintf("UNIMPLEMENTED Direct3d9 copyRenderTargetToNonRenderTargetTexture: no reconstructed D3DX conversion from X8R8G8B8 to the format of the destination texture");
                    ok = false;
                }
                else if (FAILED(hr))
                    fatalHr("D3DXLoadSurfaceFromSurface failed %d", hr);
                else if (Ex::active)
                    Ex::commitRenderTargetDestination(rect);                         // the system memory copy goes to the texture
            }
        }
        releaseAndClear(s_destinationSurface);
        releaseAndClear(s_systemMemorySurface);
        releaseAndClear(s_renderTargetSurface);
        restoreDefaultRenderTarget();
        return ok;
    }
}

// ------------------------------------------------------------------------------------------------------------- install
namespace Direct3d9
{
    // put the window where the (full screen or windowed) device expects it
    void positionWindow()
    {
        if (!engineOwnsWindow) return;
        BOOL ok;
        MONITORINFO mi;
        if (!windowed)
        {
            SetWindowLongA(window, GWL_STYLE, static_cast<LONG>(0x86000000u));                 // WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN
            HMONITOR monitor = d3d->GetAdapterMonitor(adapterOrdinal);
            memset(&mi, 0, sizeof(mi));
            mi.cbSize = sizeof(mi);
            GetMonitorInfoA(monitor, &mi);
            ok = SetWindowPos(window, HWND_TOPMOST, mi.rcMonitor.left, mi.rcMonitor.top, screenWidth, screenHeight,
                              AutomatedDesktop::windowPositionFlags(0x140, AutomatedDesktop::isHeadless()));
        }
        else
        {
            RECT rect = { 0, 0, screenWidth, screenHeight };
            const DWORD style = AutomatedDesktop::windowStyle((borderlessWindow ? 0x7f380000u : 0u) + 0x6c80000u,
                                                               AutomatedDesktop::isHeadless());
            SetWindowLongA(window, GWL_STYLE, static_cast<LONG>(style));
            if (!s_dpiAwareFrame || !adjustWindowRectForAdapterMonitor(rect, style))   // improvement ([ClientImprovements] dpiAware); off: the v1.0 call
                AdjustWindowRect(&rect, style, FALSE);
            HMONITOR monitor = d3d->GetAdapterMonitor(adapterOrdinal);
            memset(&mi, 0, sizeof(mi));
            mi.cbSize = sizeof(mi);
            GetMonitorInfoA(monitor, &mi);
            int y = mi.rcMonitor.top, x = mi.rcMonitor.left;
            if (!borderlessWindow)
            {
                bool center = windowX == 0x7fffffff;
                if (!center)
                {
                    y = windowY;
                    x = windowX;
                    center = windowY == 0x7fffffff;
                }
                if (center)
                {
                    y = ((mi.rcMonitor.bottom - screenHeight) - mi.rcMonitor.top) / 2 + mi.rcMonitor.top;
                    x = ((mi.rcMonitor.right - screenWidth) - mi.rcMonitor.left) / 2 + mi.rcMonitor.left;
                }
                else if (s_dpiAwareFrame)
                    keepWindowVisible(rect, x, y);                                     // improvement ([ClientImprovements] dpiAware); off: the v1.0 position as it is
            }
            windowX = x;
            windowY = y;
            ok = SetWindowPos(window, HWND_NOTOPMOST, windowX, windowY, rect.right - rect.left, rect.bottom - rect.top,
                              AutomatedDesktop::windowPositionFlags(0x140, AutomatedDesktop::isHeadless()));
        }
        if (!ok) svc.fatal("SetWindowPos failed");
    }

    // is the desktop able to host the requested window (windowed) / full screen mode?
    bool desktopCompatible()
    {
        displayModeChangedFlag = false;
        if (!windowed || !engineOwnsWindow) return true;
        memset(&displayMode, 0, sizeof(displayMode));
        HRESULT hr = Ex::active ? Ex::getAdapterDisplayMode(adapterOrdinal, &displayMode)          // retried while the desktop changes mode
                                : d3d->GetAdapterDisplayMode(adapterOrdinal, &displayMode);
        if (FAILED(hr)) fatalHr("GetAdapterDisplayMode failed %d", hr);
        adapterFormat = static_cast<int>(displayMode.Format);
        const char *reason;
        if (!borderlessWindow && (static_cast<int>(displayMode.Width) == screenWidth || static_cast<int>(displayMode.Height) == screenHeight))
        {
            reason = (displayMode.Format == D3DFMT_A8R8G8B8 || displayMode.Format == D3DFMT_X8R8G8B8) ? "desktop_same" : "desktop_same_not_32";
        }
        else
        {
            if (static_cast<int>(displayMode.Width) < screenWidth || static_cast<int>(displayMode.Height) < screenHeight)
            {
                if (displayMode.Format != D3DFMT_A8R8G8B8 && displayMode.Format != D3DFMT_X8R8G8B8)
                {
                    svc.setLastError("engine", "desktop_too_small_not_32");
                    return false;
                }
                svc.setLastError("engine", "desktop_too_small");
                return false;
            }
            if (displayMode.Format == D3DFMT_A8R8G8B8) return true;
            if (displayMode.Format == D3DFMT_X8R8G8B8) return true;
            reason = "desktop_not_32bit";
        }
        svc.setLastError("engine", reason);
        return false;
    }

    // the parts of the present parameters that depend on windowed / full screen
    void fillPresentParametersForMode()
    {
        if (!windowed)
        {
            presentParameters.Windowed = FALSE;
            presentParameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
            const int hz = config.fullscreenRefreshRate;
            presentParameters.FullScreen_RefreshRateInHz = static_cast<UINT>(hz < 1 ? 0 : hz);
        }
        else
        {
            presentParameters.Windowed = TRUE;
            presentParameters.SwapEffect = D3DSWAPEFFECT_COPY;
            presentParameters.FullScreen_RefreshRateInHz = 0;
        }
        presentParameters.MultiSampleType = D3DMULTISAMPLE_NONE;
        presentParameters.PresentationInterval = config.allowTearing ? D3DPRESENT_INTERVAL_IMMEDIATE : D3DPRESENT_INTERVAL_ONE;
        // improvement (Direct3d9Hdr.h): the HDR route's back buffer, windowed only (nothing unless the HDR output is active on DXVK)
        if (Hdr::active()) Hdr::applyFormat(presentParameters);
    }

    bool installDevice(Gl_install *glInstall)
    {
        improvementWordsReload();                                                    // the words of [ClientImprovements] read once for this install
        readConfig();
        Ex::readConfig();                                                            // [ClientImprovements] enabled / d3d9Ex / d3d9ExFlipModel
        // [ClientImprovements] enabled && dpiAware, in a per monitor DPI aware process only (every in-process test host is unaware: the v1.0 frame)
        s_dpiAwareFrame = improvementOn("dpiAware") && DpiAwareness::isPerMonitorAware();   // the plugin's one reader (Direct3d9Support.cpp)
        s_dpiFrameReported = false;
        ShaderBuild::readConfig();                                                   // [ClientImprovements] shaderCache, SWG_SHADER_STATS
        StateCache::readConfig();                                                    // [ClientImprovements] enabled / fastRendering
        Timing::readEnvironment();                                                   // the breakdown timers (measurement only)
        Anisotropic::readConfig();                                                   // [ClientImprovements] enabled / anisotropicFiltering
        {
            // [ClientImprovements] renderScale, msaa, smaa, shadowSoftness, hdr ... -- every key of the visual upgrades (Direct3d9SceneSettings.h);
            // nothing read with enabled=0, nothing logged at the defaults
            const SceneConfigAccess access = { svc.getKeyBool, svc.getKeyInt, &improvementWord, &improvementReportV };
            readSceneSettings(access);
            // the HDR output's request from those keys, at every install before the device is made: off with hdr=0, the key absent or enabled=0
            // (Recon_TestHdrRequest, a test hook, still replaces it at the next device creation)
            Hdr::setRequest(hdrRequest(sceneSettings()));
            // the scene target from those keys (renderScale) and the environment's test switches; off at the defaults and with enabled=0 (nothing read)
            std::string switches;
            const Scene::Settings sceneTarget = Scene::settingsFor(sceneSettings(), &switches);
            Scene::configure(sceneTarget);
            if (Scene::active() || !switches.empty())
                improvementReport(Scene::reportKey(), "scene target %s%s%s", Scene::active() ? "on" : "off", switches.empty() ? "" : "; test switches: ",
                                  switches.c_str());
            GpuTiming::configure();                                                  // SWG_DV_GPU_TIMING (a test switch: off unless set, never with enabled=0)
            if (GpuTiming::on)                                                       // (it logs its own line; listed here for the export)
                switches += (switches.empty() ? "" : ", ") + std::string("SWG_DV_GPU_TIMING=1");
            TestSwitches::noteApplied(switches);                                     // for Recon_DvGetTestSwitches: every switch that applied
            HdrMeasure::configure();                 // the HDR measurement: only with its test switches and the float scene (Direct3d9HdrMeasure.h; it
                                                     // adds its switches to the list when it runs)
        }
        // the original also allocates a PerformanceTimer here that nothing ever reads; it is not reproduced
        installedFlag = true;
        elapsedTimeSum = 0.0f;
        alphaFadeEnabled = false;
        alphaFadeBloomDirty = true;
        alphaFadeConstant[0] = alphaFadeConstant[1] = alphaFadeConstant[2] = alphaFadeConstant[3] = 0.0f;
        screenWidth = glInstall->width;
        screenHeight = glInstall->height;
        windowed = glInstall->windowed;
        // Never attempt a fullscreen device during an automated run. Unlike a
        // hidden window, a fullscreen reset can take over the user's desktop.
        if (AutomatedDesktop::isHeadless() && !windowed) return false;
        window = glInstall->window;
        engineOwnsWindow = glInstall->engineOwnsWindow;
        borderlessWindow = glInstall->borderlessWindow;
        windowX = glInstall->windowX;
        windowY = glInstall->windowY;
        if (s_dpiAwareFrame) savedWindowPositionToPhysical();                       // improvement ([ClientImprovements] dpiAware); off: the v1.0 coordinates as they are
        windowedModeChanged = glInstall->windowedModeChanged;

        d3d = Ex::createDirect3D();                                                  // IDirect3D9Ex, or NULL: the v1.0 object below
        if (!d3d) d3d = SWG_D3D9_CREATE();
        if (!d3d) svc.fatal("Could not create direct3d");
        // x64 only: d3d9.dll stays loaded until the process ends.  The plugin is the only module that imports it, so the exe's
        // Graphics::remove (FreeLibrary of the plugin) would unload it too -- while the x64 NVIDIA driver nvd3dumx.dll, which stays loaded, can still run a
        // worker thread that calls back into d3d9.dll: the client would end with 0xC0000005, executing the unloaded image, at exit.
        // The x86 build does not show the problem and is unchanged.
        {
            HMODULE pinned = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"d3d9.dll", &pinned);
        }

        const bool verbose = svc.verboseHardwareLogging();
        if (!Ex::videoMemoryWithoutDirectDraw(&videoMemoryMegabytes))              // DXGI on the 9Ex path, no DirectDraw object ([ClientImprovements] d3d9ExNoDirectDraw)
        {
            // how much video memory is there? (DirectDraw is the only 2005-era way to ask)
            IDirectDraw *dd = nullptr;
            if (SUCCEEDED(DirectDrawCreate(nullptr, &dd, nullptr)) && dd)
            {
                DDCAPS ddcaps;
                memset(&ddcaps, 0, sizeof(ddcaps));
                ddcaps.dwSize = sizeof(ddcaps);
                if (SUCCEEDED(dd->GetCaps(&ddcaps, nullptr)))
                    videoMemoryMegabytes = static_cast<int>(ddcaps.dwVidMemTotal >> 20);
                dd->Release();
            }
        }
        if (verbose)
        {
            svc.reportSetFlags(2);
            svc.reportPrintf("Video memory = %i\n", videoMemoryMegabytes);
        }
        svc.addStaticText("VideoMemory: %i\n", videoMemoryMegabytes);
        if (videoMemoryMegabytes < 32 && (screenWidth > 1024 || screenHeight > 768))
        {
            glInstall->width = screenWidth = 1024;
            glInstall->height = screenHeight = 768;
            if (verbose)
            {
                svc.reportSetFlags(2);
                svc.reportPrintf("Restricting screen resolution to %i x %i\n", screenWidth, screenHeight);
            }
        }
        if (videoMemoryMegabytes < 64 && (screenWidth > 1280 || screenHeight > 1024))
        {
            glInstall->width = screenWidth = 1280;
            glInstall->height = screenHeight = 1024;
            if (verbose)
            {
                svc.reportSetFlags(2);
                svc.reportPrintf("Restricting screen resolution to %i x %i\n", screenWidth, screenHeight);
            }
        }
        svc.addStaticText("GameResolution: %d %d\n", screenWidth, screenHeight);

        const int configuredAdapter = config.adapter;
        adapterOrdinal = configuredAdapter < 0 ? 0u : static_cast<unsigned>(configuredAdapter);
        const unsigned adapterCount = d3d->GetAdapterCount();
        if (verbose)
        {
            svc.reportSetFlags(2);
            svc.reportPrintf("Using adapter %d of %d:\n", configuredAdapter, adapterCount);
        }
        svc.addStaticText("VideoAdapter: %d/%d\n", configuredAdapter, adapterCount);
        HRESULT hr = d3d->GetAdapterIdentifier(adapterOrdinal, 0, &adapterIdentifier);
        if (FAILED(hr)) fatalHr("GetAdapterIdentifier failed %d", hr);
        const unsigned driverA = static_cast<unsigned short>(adapterIdentifier.DriverVersion.HighPart >> 16);
        const unsigned driverB = static_cast<unsigned short>(adapterIdentifier.DriverVersion.HighPart);
        const unsigned driverC = static_cast<unsigned short>(adapterIdentifier.DriverVersion.LowPart >> 16);
        const unsigned driverD = static_cast<unsigned short>(adapterIdentifier.DriverVersion.LowPart);
        if (verbose)
        {
            svc.reportSetFlags(2);
            svc.reportPrintf("Adapter driver: %s\n", adapterIdentifier.Driver);
            svc.reportSetFlags(2);
            svc.reportPrintf("Adapter desc  : %s\n", adapterIdentifier.Description);
            svc.reportSetFlags(2);
            svc.reportPrintf("Adapter name  : %s\n", adapterIdentifier.DeviceName);
            svc.reportSetFlags(2);
            svc.reportPrintf("Adapter device: 0x%08x 0x%08x 0x%08x 0x%08x\n", adapterIdentifier.VendorId, adapterIdentifier.DeviceId, adapterIdentifier.SubSysId, adapterIdentifier.Revision);
            svc.reportSetFlags(2);
            svc.reportPrintf("Adapter ver   : %d.%d.%04d.%04d\n", driverA, driverB, driverC, driverD);
        }
        svc.addStaticText("D3dDevice: 0x%04x 0x%04x\n", adapterIdentifier.VendorId, adapterIdentifier.DeviceId);
        svc.addStaticText("D3dDriver: %d.%d.%04d.%04d\n", driverA, driverB, driverC, driverD);

        // list the display modes of the three formats the game can use
        static const D3DFORMAT s_modeFormats[3] = { D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_A2B10G10R10 };
        for (int f = 0; f < 3; ++f)
        {
            const UINT count = d3d->GetAdapterModeCount(adapterOrdinal, s_modeFormats[f]);
            if (verbose)
            {
                svc.reportSetFlags(2);
                svc.reportPrintf("Available display modes:\n");
            }
            for (UINT i = 0; i < count; ++i)
            {
                hr = d3d->EnumAdapterModes(adapterOrdinal, s_modeFormats[f], i, &displayMode);
                if (FAILED(hr)) fatalHr("EnumAdapterModes failed %d", hr);
                if (verbose)
                {
                    svc.reportSetFlags(2);
                    svc.reportPrintf("  %d=width %d=height %d=refresh %d=format\n", displayMode.Width, displayMode.Height, displayMode.RefreshRate, displayMode.Format);
                }
            }
        }
        memset(&displayMode, 0, sizeof(displayMode));
        hr = Ex::active ? Ex::getAdapterDisplayMode(adapterOrdinal, &displayMode) : d3d->GetAdapterDisplayMode(adapterOrdinal, &displayMode);
        if (FAILED(hr)) fatalHr("GetAdapterDisplayMode failed %d", hr);
        adapterFormat = static_cast<int>(displayMode.Format);

        if (!desktopCompatible())
        {
            if (AutomatedDesktop::isHeadless()) return false;
            glInstall->windowed = false;
            windowed = false;
        }
        const D3DDEVTYPE deviceType = D3DDEVTYPE_HAL;
        const bool lockableBackBuffer = config.screenShotBackBuffer;
        const int *depthCandidates = depthFormatCandidates(glInstall->zBufferBitDepth, glInstall->stencilBufferBitDepth);
        if (!depthCandidates) svc.fatal("invalid depth/stencil format specified");
        const int *colorCandidates = colorFormatCandidates(glInstall->colorBufferBitDepth, glInstall->alphaBufferBitDepth);
        if (!colorCandidates) svc.fatal("invalid color/alpha format specified");

        bool found = false;
        auto findDevice = [&]() {
            for (int pass = 0; pass < 2; ++pass)
            {
                DWORD behavior = 0;
                const char *label = "software";
                const int mode = config.vertexProcessingMode;
                if (mode == 0)
                {
                    if (pass == 0)
                    {
                        behavior = D3DCREATE_HARDWARE_VERTEXPROCESSING;
                        label = "hardware";
                    }
                    else
                    {
                        behavior = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
                        label = "software";
                    }
                }
                else
                {
                    if (pass == 1) break;
                    if (mode == 1)
                    {
                        behavior = D3DCREATE_HARDWARE_VERTEXPROCESSING;
                        label = "hardware";
                    }
                    else if (mode == 2)
                    {
                        behavior = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
                        label = "software";
                    }
                    else
                    {
                        svc.fatal("Invalid vertex processing mode");
                        behavior = 0;
                        label = "software";
                    }
                }
                for (const int *color = colorCandidates; !found && *color != 0; ++color)
                {
                    for (const int *depth = depthCandidates; *depth != 0 && !found; ++depth)
                    {
                        if (!windowed) adapterFormat = adapterFormatFor(*color);
                        backBufferFormat = *color;
                        depthStencilFormat = *depth;
                        hr = d3d->CheckDeviceType(adapterOrdinal, deviceType, static_cast<D3DFORMAT>(adapterFormat), static_cast<D3DFORMAT>(backBufferFormat), windowed ? TRUE : FALSE);
                        if (SUCCEEDED(hr))
                            hr = d3d->CheckDeviceFormat(adapterOrdinal, deviceType, static_cast<D3DFORMAT>(adapterFormat), D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, static_cast<D3DFORMAT>(depthStencilFormat));
                        if (SUCCEEDED(hr))
                            hr = d3d->CheckDepthStencilMatch(adapterOrdinal, deviceType, static_cast<D3DFORMAT>(adapterFormat), static_cast<D3DFORMAT>(backBufferFormat), static_cast<D3DFORMAT>(depthStencilFormat));
                        if (FAILED(hr))
                        {
                            if (verbose)
                            {
                                svc.reportSetFlags(2);
                                svc.reportPrintf("Failed checks %s %s %s %s\n", label, formatName(adapterFormat), formatName(backBufferFormat), formatName(depthStencilFormat));
                            }
                            continue;
                        }
                        hr = d3d->GetDeviceCaps(adapterOrdinal, deviceType, &caps);
                        if (FAILED(hr)) fatalHr("GetDeviceCaps failed %d", hr);
                        memset(&presentParameters, 0, sizeof(presentParameters));
                        presentParameters.BackBufferWidth = static_cast<UINT>(screenWidth);
                        presentParameters.BackBufferHeight = static_cast<UINT>(screenHeight);
                        presentParameters.BackBufferFormat = static_cast<D3DFORMAT>(backBufferFormat);
                        presentParameters.BackBufferCount = 1;
                        presentParameters.EnableAutoDepthStencil = TRUE;
                        presentParameters.hDeviceWindow = window;
                        presentParameters.AutoDepthStencilFormat = static_cast<D3DFORMAT>(depthStencilFormat);
                        presentParameters.Flags = lockableBackBuffer ? 1u : 0u;      // D3DPRESENTFLAG_LOCKABLE_BACKBUFFER
                        fillPresentParametersForMode();
                        if (behavior == D3DCREATE_HARDWARE_VERTEXPROCESSING && config.usePureDevice)
                            behavior = 0x50;                                           // HARDWARE | PUREDEVICE
                        hr = Ex::active ? Ex::createDevice(adapterOrdinal, deviceType, window, behavior, &presentParameters, &device)   // CreateDeviceEx
                                        : d3d->CreateDevice(adapterOrdinal, deviceType, window, behavior, &presentParameters, &device);
                        if (SUCCEEDED(hr))
                            deviceBehaviorFlags = behavior;
                        SWG_X64_DIRECT3D_FPU_SETUP(hr);                            // what x86 Direct3D 9 does to the x87 word (nothing on x86)
                        if (FAILED(hr))
                        {
                            if (verbose)
                            {
                                svc.reportSetFlags(2);
                                svc.reportPrintf("Failed create %s %s %s %s\n", label, formatName(adapterFormat), formatName(backBufferFormat), formatName(depthStencilFormat));
                            }
                            continue;
                        }
                        IDirect3DSurface9 *depthSurface = nullptr;
                        hr = device->GetDepthStencilSurface(&depthSurface);
                        if (FAILED(hr)) fatalHr("GetDepthStencilSurface failed %d", hr);
                        D3DSURFACE_DESC desc;
                        hr = depthSurface->GetDesc(&desc);
                        if (FAILED(hr)) fatalHr("GetDesc failed %d", hr);
                        depthSurface->Release();
                        if (static_cast<int>(desc.Format) == depthStencilFormat)
                            found = true;
                        else if (!found)
                        {
                            if (verbose)
                            {
                                svc.reportSetFlags(2);
                                svc.reportPrintf("Failed wrong depth/stencil format %s %s %s %s\n", label, formatName(adapterFormat), formatName(backBufferFormat), formatName(depthStencilFormat));
                            }
                            device->Release();
                            device = nullptr;
                            continue;
                        }
                        if (verbose)
                        {
                            svc.reportSetFlags(2);
                            svc.reportPrintf("Passed format %s %s %s %s\n", label, formatName(adapterFormat), formatName(backBufferFormat), formatName(depthStencilFormat));
                        }
                    }
                }
            }
        };
        findDevice();
        if (!found && Ex::retryCreateWanted())
        {
            // [ClientImprovements] d3d9ExRetryCreate -- the 9Ex object may have been made while the display was gone (a monitor in standby): it stays unusable.
            // The same search on a new object once the display is there (bounded); the desktop's format is read again from that object.
            while (!found && Ex::retryCreate())
            {
                D3DDISPLAYMODE mode = {};                                      // (no retry of its own: retryCreate saw the display mode read)
                if (SUCCEEDED(d3d->GetAdapterDisplayMode(adapterOrdinal, &mode)))
                {
                    displayMode = mode;
                    adapterFormat = static_cast<int>(mode.Format);
                }
                findDevice();
            }
            Ex::retryCreateFinished(found);
        }
        if (!found && Ex::active)
        {
            // no 9Ex device for any format: the v1.0 Direct3D 9 object and device
            Ex::abandon();
            d3d = SWG_D3D9_CREATE();
            if (!d3d) svc.fatal("Could not create direct3d");
            findDevice();
        }
        if (!found && rendererSearchFailed(d3d))
        {
            // x64 only: no device on the renderer hook's object (DXVK).  That renderer is given up; the same search runs on the system's Direct3D 9
            // object the factory hands out now
            d3d->Release();
            d3d = SWG_D3D9_CREATE();
            if (!d3d) svc.fatal("Could not create direct3d");
            D3DDISPLAYMODE mode = {};                                          // the desktop's mode from the new object, as the 9Ex retry above does
            if (SUCCEEDED(d3d->GetAdapterDisplayMode(adapterOrdinal, &mode)))
            {
                displayMode = mode;
                adapterFormat = static_cast<int>(mode.Format);
            }
            findDevice();
        }
        if (!found)
        {
            const char *const message = "Direct3D could not be correctly initialized.  Sometimes this will be fixed by rebooting your machine.\r\nIf it still occurs after a fresh reboot, you may need to reinstall DirectX.";
            AutomatedDesktop::reportOrShow(AutomatedDesktop::isHeadless(),
                [message]() { MessageBoxA(nullptr, message, nullptr, MB_ICONERROR); },
                [message]() { std::fprintf(stderr, "Direct3d9: %s\n", message); });
            return false;
        }

        {   // x64 only: the renderer line, written once the device exists -- the object the device came from decides (a renderer that could not make a
            // device has fallen back to a Direct3D 9 object by now); the adapter is asked again from that object
            D3DADAPTER_IDENTIFIER9 inUse = adapterIdentifier;
            if (SUCCEEDED(d3d->GetAdapterIdentifier(adapterOrdinal, 0, &inUse)))
                noteRendererInUse(inUse.Description, static_cast<unsigned short>(inUse.DriverVersion.HighPart >> 16), static_cast<unsigned short>(inUse.DriverVersion.HighPart),
                                  static_cast<unsigned short>(inUse.DriverVersion.LowPart >> 16), static_cast<unsigned short>(inUse.DriverVersion.LowPart));
        }
        Ex::deviceCreated();                                                         // reports the 9Ex device, its resource managers
        positionWindow();
        depthBufferPresent = depthBitsOf(depthStencilFormat) != 0;
        stencilBufferPresent = stencilBitsOf(depthStencilFormat) != 0;
        hr = device->GetDeviceCaps(&caps);
        if (FAILED(hr)) fatalHr("GetDeviceCaps failed %d", hr);
        streamOffsetsSupported = (caps.DevCaps2 & D3DDEVCAPS2_STREAMOFFSET) != 0;
        caps.VertexShaderVersion &= 0xffffu;
        caps.PixelShaderVersion &= 0xffffu;
        if (static_cast<unsigned>(config.maxVertexShaderVersion) < caps.VertexShaderVersion) caps.VertexShaderVersion = static_cast<DWORD>(config.maxVertexShaderVersion);
        if (static_cast<unsigned>(config.maxPixelShaderVersion) < caps.PixelShaderVersion) caps.PixelShaderVersion = static_cast<DWORD>(config.maxPixelShaderVersion);

        // shader capability: 0x200 = vs/ps 2.0, 0x104 = ps 1.4, 0x101 = vs/ps 1.1; below 1.1 there are no pixel shaders
        bool atiCheck = false;
        bool skipNoPixelShaderPatch = false;
        if (config.shaderCapabilityOverride == 0)
        {
            if (!config.disableVertexAndPixelShaders && caps.VertexShaderVersion >= 0x200u && caps.PixelShaderVersion >= 0x200u)
            {
                shaderCapability = 0x200;
                atiCheck = true;
            }
            else if (!config.disableVertexAndPixelShaders && caps.VertexShaderVersion > 0x100u && caps.PixelShaderVersion > 0x103u)
            {
                shaderCapability = 0x104;
                skipNoPixelShaderPatch = true;
            }
            else if (!config.disableVertexAndPixelShaders && caps.VertexShaderVersion > 0x100u && caps.PixelShaderVersion > 0x100u)
            {
                shaderCapability = 0x101;
                skipNoPixelShaderPatch = true;
            }
            else if (shaderCapability == 0x200)
                atiCheck = true;
        }
        else
            shaderCapability = config.shaderCapabilityOverride;
        if (atiCheck)
        {
            // ATI Catalyst 3.2 / 3.4 drivers (6.14.10.6343 / 6.14.1.6307, 4.14.1.9099 / 4.14.1.9088) crash on 2.0 shaders
            bool ati;
            if (driverA == 6)
                ati = driverB == 14 && ((driverC == 10 && driverD == 6343) || (driverC == 1 && driverD == 6307));
            else
                ati = driverA == 4 && driverB == 14 && driverC == 1 && (driverD == 9099 || driverD == 9088);
            if (ati)
            {
                if (verbose)
                {
                    svc.reportSetFlags(2);
                    svc.reportPrintf("Detected ATI catalyst 3.2 or 3.4 - falling back to shader capability 2.5\n");
                }
                svc.addStaticText("D3d9Hack1: enabling ATI catalyst 3.2/3.4  workaround\n");
                shaderCapability = 0x104;
            }
            skipNoPixelShaderPatch = true;
        }
        if (!skipNoPixelShaderPatch && shaderCapability < 0x101)
            noPixelShadersHook = true;                                              // slot 57 (setAlphaFadeOpacity) becomes a bare `ret`
        if (verbose)
        {
            svc.reportSetFlags(2);
            svc.reportPrintf("Using graphics shader capability %d.%d\n", (shaderCapability >> 8) & 0xff, shaderCapability & 0xff);
        }
        svc.addStaticText("ShaderCapability: %d.%d\n", (shaderCapability >> 8) & 0xff, shaderCapability & 0xff);
        Anisotropic::deviceCreated();                    // the anisotropic level the device allows (nothing with the key off)
        SoftShadows::deviceCreated();                    // shadowSoftness on this device or refused, logged (nothing with the key off; Direct3d9SoftShadows.h)
        SmaaFrame::deviceCreated();                      // smaa: the scene target's post pass, or refused, logged (nothing with the key off; Direct3d9SmaaFrame.h)
        // the HDR route, logged (nothing with the request off; Direct3d9Hdr.h).  After the soft shadows and SMAA have refused or not: with
        // hdrHighlights its route reset asks the scene target for the float scene only while the target is on for its own keys (Scene::floatScene), so a
        // target that a refusal turns off (withoutSampledDepth, withoutPost) is never kept on, in Full mode, by the float scene alone
        Hdr::deviceCreated();

        // subsystems (the order is the original's)
        ShaderBuild::install();                          // nothing on the v1.0 path
        installShaderIncludeCache();
        initRenderStateLayer(getMaximumStreamCount());
        installStaticVertexBufferManager();
        installDynamicVertexBuffer();
        installStaticIndexBufferManager();
        installDynamicIndexBuffer();
        installTextureManager();
        installRenderTargetSupport();
        if (Scene::active()) Scene::create(s_defaultRenderTarget, s_defaultDepthStencil);   // improvement: the scene target's objects (Direct3d9SceneTarget.h)
        if (GpuTiming::on) GpuTiming::deviceCreated();   // measurement (SWG_DV_GPU_TIMING): the timestamp queries of this device
        setViewportImpl(0, 0, screenWidth, screenHeight, 0, 0x3f800000u);
        objectToWorldMatrix[12] = objectToWorldMatrix[13] = objectToWorldMatrix[14] = 0.0f;       // the last rows
        objectToWorldMatrix[15] = 1.0f;
        viewMatrix[12] = viewMatrix[13] = viewMatrix[14] = 0.0f;
        viewMatrix[15] = 1.0f;
        createQuadIndexBuffer(4096);
        return true;
    }
}

// ------------------------------------------------------------------------------------------------------ remove / reset
namespace Direct3d9
{
    void removeDevice()
    {
        installedFlag = false;
        releaseScratchBuffer();
        destroyQuadIndexBuffer();
        if (GpuTiming::on) GpuTiming::remove();          // measurement (SWG_DV_GPU_TIMING): the frames in flight read, the summary line
        SoftShadows::removeDevice();                     // improvement (shadowSoftness): the passes' objects, the summary line (nothing when off)
        if (HdrMeasure::active()) HdrMeasure::remove();  // measurement (test switches only): the census file and the summary line
        SmaaFrame::removeDevice();                       // improvement (smaa): the pass's objects, the summary line (nothing when off)
        if (Scene::active())                             // improvement: the scene target's objects and its summary line (Direct3d9SceneTarget.h)
        {
            Scene::release();
            Scene::remove();
        }
        removeRenderTargetSupport();
        removeTextureManager();
        removeDynamicIndexBuffer();
        removeStaticIndexBufferManager();
        removeStaticVertexBufferManager();
        removeDynamicVertexBuffer();
        ShaderBuild::remove();                           // the summary line (nothing on the v1.0 path)
        removeShaderIncludeCache();                      // between the two halves of removeVertexFormatCaches in the original
        releaseShaderCompiler();                         // reconstruction only: the D3DX provider dll
        removeVertexFormatCaches();
        shutdownRenderStateLayer();
        Ex::removeDevice();                              // nothing on the v1.0 path
        Anisotropic::removeDevice();                     // the summary line (nothing on the v1.0 path)
        Hdr::removeDevice();                             // the summary line (nothing with the request off)
        improvementWordsReload();                        // the words' configuration is not kept between installs
        if (device)
        {
            device->Release();
            device = nullptr;
        }
        if (d3d)
        {
            d3d->Release();
            d3d = nullptr;
        }
        if (engineOwnsWindow)
            SetWindowPos(window, HWND_BOTTOM, 0, 0, 0, 0, 0x183 | (AutomatedDesktop::isHeadless() ? SWP_NOACTIVATE | SWP_NOZORDER : 0));
    }

    // improvement: every Reset of the plain device goes through here.  With the HDR output inactive it is the single Reset call of before (and its
    // FPU word); active, a refused A16B16G16R16F back buffer is retried once with the game's format (Direct3d9Hdr.h resetFailed: the route falls back to SDR,
    // never a Fatal) and a success tells the HDR output, which sets the swap chain's colour space and metadata again.  D3DERR_DEVICELOST is the caller's.
    HRESULT resetDevice()
    {
        HRESULT hr = device->Reset(&presentParameters);
        SWG_X64_DIRECT3D_FPU_SETUP(hr);                                            // nothing on x86
        if (FAILED(hr) && hr != D3DERR_DEVICELOST && Hdr::active() && Hdr::resetFailed(hr, presentParameters))
        {
            hr = device->Reset(&presentParameters);
            SWG_X64_DIRECT3D_FPU_SETUP(hr);
        }
        if (SUCCEEDED(hr) && Hdr::active()) Hdr::afterReset();
        return hr;
    }

    HRESULT resetForHdr()
    {
        return Ex::active ? Ex::resetForHdr() : resetDevice();
    }

    void routeChangeReset()
    {
        deviceLostHandlers();
        Hdr::applyFormat(presentParameters);
        const HRESULT hr = resetForHdr();
        if (FAILED(hr)) fatalHr("Reset failed in the HDR route change %d", hr);
        if (Ex::active) Ex::restoreAfterReset();
        deviceRestoredHandlers();
    }

    // everything that must let go of D3DPOOL_DEFAULT resources before Reset
    void deviceLostHandlers()
    {
        for (size_t i = 0; i < s_lostCallbacks.size(); ++i)
            s_lostCallbacks[i]();
        releaseDynamicVertexBuffer();
        releaseDynamicIndexBuffer();
        unbindDeviceResources();
        if (GpuTiming::on) GpuTiming::deviceLost();      // measurement (SWG_DV_GPU_TIMING): the queries go before a Reset
        if (Scene::active()) Scene::release();           // improvement: its clients' objects (shadowSoftness), then the scene target's (the INTZ depth
                                                         // included), the window's targets bound again first
        releaseRenderTargetResources();
        resetCurrentShaderImplementation();
        matricesDirty = true;
    }

    // and the way back after a successful Reset
    void deviceRestoredHandlers()
    {
        createRenderTargetResources();
        if (Scene::active()) Scene::create(s_defaultRenderTarget, s_defaultDepthStencil);   // improvement: remade for the new back buffer
        if (GpuTiming::on) GpuTiming::deviceCreated();   // measurement (SWG_DV_GPU_TIMING): the queries made again
        createDynamicVertexBuffer();
        createDynamicIndexBuffer();
        restoreRenderStates();
        if (Scene::active()) Scene::afterRestoreRenderStates();   // improvement: the restore wrote the unscaled point sizes
        setViewportImpl(viewportX, viewportY, viewportWidth, viewportHeight, viewportMinZBits, viewportMaxZBits);
        for (size_t i = 0; i < s_restoredCallbacks.size(); ++i)
            s_restoredCallbacks[i]();
        deviceWasReset = true;
    }

    void resizeDevice(int width, int height)
    {
        if (Ex::active)                                                            // ResetEx, retried
        {
            Ex::resize(width, height);
            return;
        }
        deviceLostHandlers();
        screenWidth = width;
        presentParameters.BackBufferWidth = static_cast<UINT>(width);
        screenHeight = height;
        presentParameters.BackBufferHeight = static_cast<UINT>(height);
        const HRESULT hr = resetDevice();                                          // (the Reset and its FPU word; the HDR fallback)
        if (FAILED(hr)) fatalHr("Reset failed in resize %d", hr);
        deviceRestoredHandlers();
    }

    void setWindowedModeImpl(bool wantWindowed, bool force)
    {
        if (Ex::active)                                                           // ResetEx; a mode that cannot be reset keeps the one that works
        {
            Ex::setWindowedMode(wantWindowed, force);
            return;
        }
        // A test must never take over the desktop by switching to fullscreen.
        if (AutomatedDesktop::isHeadless() && !wantWindowed) return;
        if (engineOwnsWindow && (force || windowed != wantWindowed))
        {
            const bool oldWindowed = windowed;
            if (windowed)
            {
                RECT rect;
                GetWindowRect(window, &rect);
                windowX = rect.left;
                windowY = rect.top;
            }
            windowed = wantWindowed;
            fillPresentParametersForMode();
            deviceLostHandlers();
            HRESULT hr = resetDevice();                                            // (the Reset and its FPU word; the HDR fallback)
            if (FAILED(hr))
            {
                windowed = oldWindowed;                  // go back to the old mode
                fillPresentParametersForMode();
                const HRESULT hr2 = resetDevice();
                if (FAILED(hr2)) svc.fatal("Reset failed in setWindowedMode %d %d", (unsigned)hr & 0xffffu, (unsigned)hr2 & 0xffffu);
            }
            positionWindow();
            if (windowed)
                RedrawWindow(nullptr, nullptr, nullptr, 0x81);         // RDW_INVALIDATE | RDW_ALLCHILDREN
            deviceRestoredHandlers();
        }
        if (!desktopCompatible())
            setWindowedModeImpl(false, false);
        windowedModeChanged(windowed);
    }

    // builds the 256 entry gamma ramp and the byte table used by screenshots
    void applyGamma(float brightness, float contrast, float gamma)
    {
        D3DGAMMARAMP ramp;
        const float inverseGamma = 1.0f / gamma;
        float x = 0.0f;
        for (int i = 0; i < 256; ++i)
        {
            // x87 chain of the original (53-bit precision control): ((x*brightness - 0.5) * contrast + 0.5) ^ (1/gamma)
            const double base = ((static_cast<double>(x) * static_cast<double>(brightness) - static_cast<double>(0.5f)) * static_cast<double>(contrast)) + static_cast<double>(0.5f);
            const double p = pow(base, static_cast<double>(inverseGamma));
            int word = static_cast<int>(static_cast<double>(65535.0f) * p);       // __ftol truncates
            unsigned short ramp16 = word < 0 ? 0 : (word > 0xffff ? 0xffff : static_cast<unsigned short>(word));
            int byteValue = static_cast<int>(p * static_cast<double>(255.0f));
            unsigned char b8 = byteValue < 0 ? 0 : (byteValue > 0xff ? 0xff : static_cast<unsigned char>(byteValue));
            ramp.red[i] = ramp16;
            ramp.green[i] = ramp16;
            ramp.blue[i] = ramp16;
            gammaTable[i] = b8;
            x = static_cast<float>(static_cast<double>(x) + static_cast<double>(0.00390625f));
        }
        device->SetGammaRamp(0, 0, &ramp);
    }

    // Gl_api::present / presentToWindow
    bool presentImpl(bool windowedPresent, HWND hwnd, int w, int h)
    {
        if (Ex::active) return Ex::present(windowedPresent, hwnd, w, h);          // flip model; the 9Ex results of Present
        if (displayModeChangedFlag)
        {
            if (desktopCompatible()) return false;
            setWindowedModeImpl(false, false);
            return false;
        }
        RECT source = { 0, 0, w, h };
        const RECT *sourcePointer = nullptr;
        if (windowedPresent) sourcePointer = &source;
        else hwnd = nullptr;
        HRESULT hr = device->Present(sourcePointer, nullptr, hwnd, nullptr);
        if (hr == D3DERR_DEVICELOST || hr == D3DERR_DRIVERINTERNALERROR)
        {
            hr = device->TestCooperativeLevel();
            if (SUCCEEDED(hr) || hr == D3DERR_DEVICENOTRESET)
            {
                deviceLostHandlers();
                hr = resetDevice();                                                // (the Reset and its FPU word; the HDR fallback)
                if (hr == D3DERR_DRIVERINVALIDCALL) fatalHr("Reset failed %d - likely unreleased render target", 0x86c);
                for (int retry = 0; hr == D3DERR_DEVICELOST && retry < 60; ++retry)
                {
                    Sleep(500);
                    hr = resetDevice();
                }
                if (FAILED(hr)) fatalHr("Reset failed after present %d", hr);
                deviceRestoredHandlers();
                return false;
            }
            if (hr == D3DERR_DEVICELOST)
            {
                Sleep(50);
                return false;
            }
            fatalHr("TestCooperativeLevel failed %d", hr);
        }
        else if (FAILED(hr))
            fatalHr("Present failed %d", hr);
        deviceWasReset = false;
        return true;
    }

    // run the gamma table over a screenshot surface (A8R8G8B8 / X8R8G8B8 only)
    bool applyGammaToSurface(IDirect3DSurface9 *surface)
    {
        if (!surface) return false;
        D3DSURFACE_DESC desc;
        surface->GetDesc(&desc);
        if (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8) return false;
        D3DLOCKED_RECT locked;
        if (FAILED(surface->LockRect(&locked, nullptr, 0))) return false;
        for (UINT row = 0; row < desc.Height; ++row)
        {
            uint32_t *p = reinterpret_cast<uint32_t *>(static_cast<unsigned char *>(locked.pBits) + static_cast<size_t>(locked.Pitch) * row);
            for (UINT col = 0; col < desc.Width; ++col)
            {
                const uint32_t v = p[col];
                const uint32_t r = gammaTable[(v >> 16) & 0xff], g = gammaTable[(v >> 8) & 0xff], b = gammaTable[v & 0xff];
                p[col] = (v & 0xff000000u) | (r << 16) | (g << 8) | b;
            }
        }
        surface->UnlockRect();
        return true;
    }
}

// ----------------------------------------------------------------------------------------------- screenshots and cursor
namespace
{
    // uncompressed true colour TGA, bottom-up
    void writeTga(const char *fileName, int width, int height, const unsigned char *bits, bool hasAlpha, int pitch)
    {
        unsigned char header[18] = {};
        const int rowBytes = (hasAlpha ? 4 : 3) * width;
        if (pitch == 0) pitch = rowBytes;
        header[2] = 2;
        header[12] = static_cast<unsigned char>(width);
        header[13] = static_cast<unsigned char>(width >> 8);
        header[14] = static_cast<unsigned char>(height);
        header[15] = static_cast<unsigned char>(height >> 8);
        header[16] = static_cast<unsigned char>((hasAlpha ? 8 : 0) + 24);
        header[17] = static_cast<unsigned char>(hasAlpha ? 8 : 0);
        const unsigned char *row = bits + static_cast<ptrdiff_t>(height - 1) * pitch;
        FILE *f = fopen(fileName, "wb");
        if (f)
        {
            fwrite(header, 18, 1, f);
            for (int y = height; y > 0; --y)
            {
                fwrite(row, static_cast<size_t>(rowBytes), 1, f);
                row -= pitch;
            }
            fclose(f);
        }
    }
}

namespace Direct3d9
{
    bool screenShotImpl(int format, int quality, const char *fileName)
    {
        if (HdrMeasure::active()) HdrMeasure::atScreenShot(fileName);   // improvement (test switches only): the float scene beside the shot
        IDirect3DSurface9 *surface = nullptr;
        POINT clientOrigin = { 0, 0 };
        int offsetBytes = 0;
        int monitorLeft = 0, monitorTop = 0;
        MONITORINFO mi;
        memset(&mi, 0, sizeof(mi));
        bool haveSurface = false;
        if (Hdr::presenting())
        {
            // improvement (Direct3d9Hdr.h): the back buffer is scRGB, and the screen would be read as such: the shot is the frame base, an ordinary
            // SDR picture at offset 0, on both branches (windowed only, so no gamma table)
            if (backBufferFormat != D3DFMT_A8R8G8B8 && backBufferFormat != D3DFMT_X8R8G8B8)
            {
                svc.setLastError("engine", "screenshot_failed_wrong_format");
                return false;
            }
            if (Scene::active()) Scene::beforeRead();
            surface = Hdr::readFrameBase();
            haveSurface = surface != nullptr;
        }
        else if (!config.screenShotBackBuffer)
        {
            D3DDISPLAYMODE mode;
            if (SUCCEEDED(device->GetDisplayMode(0, &mode)))
            {
                HMONITOR monitor = d3d->GetAdapterMonitor(adapterOrdinal);
                mi.cbSize = sizeof(mi);
                GetMonitorInfoA(monitor, &mi);
                if (windowed)
                {
                    ClientToScreen(window, &clientOrigin);
                    if (clientOrigin.x < mi.rcMonitor.left || mi.rcMonitor.right < screenWidth + clientOrigin.x ||
                        clientOrigin.y < mi.rcMonitor.top || mi.rcMonitor.bottom < screenHeight + clientOrigin.y)
                    {
                        svc.setLastError("engine", "screenshot_failed_off_desktop");
                        return false;
                    }
                    offsetBytes = (((clientOrigin.y - mi.rcMonitor.top) * static_cast<int>(mode.Width) - mi.rcMonitor.left) + clientOrigin.x) * 4;
                }
                if (SUCCEEDED(device->CreateOffscreenPlainSurface(mode.Width, mode.Height, D3DFMT_A8R8G8B8, D3DPOOL_SCRATCH, &surface, nullptr)) && surface)
                {
                    if (SUCCEEDED(device->GetFrontBufferData(0, surface)))
                    {
                        monitorLeft = mi.rcMonitor.left;
                        monitorTop = mi.rcMonitor.top;
                        if (!windowed) applyGammaToSurface(surface);
                        haveSurface = true;
                    }
                    else
                    {
                        svc.setLastError("engine", "screenshot_failed_unknown");
                        surface->Release();
                        return false;
                    }
                }
            }
        }
        else
        {
            if (backBufferFormat != D3DFMT_A8R8G8B8 && backBufferFormat != D3DFMT_X8R8G8B8)
            {
                svc.setLastError("engine", "screenshot_failed_wrong_format");
                return false;
            }
            if (Scene::active()) Scene::beforeRead();    // improvement: a shot during a frame without the marker shows the composed frame
            if (Ex::active && Ex::flip)
            {
                // between a Present and the next frame the shot shows the presented frame (what a copy swap chain's back buffer still holds there)
                surface = Ex::shotShowsPresentedFrame() ? Ex::presentedFrame() : nullptr;
                if (!surface) surface = Ex::readableBackBuffer();   // no lockable back buffer under the flip model: a system memory copy of it
                haveSurface = surface != nullptr;
            }
            else if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)) && surface)
                haveSurface = true;
        }
        if (!haveSurface)
        {
            svc.setLastError("engine", "screenshot_failed_unknown");
            return false;
        }

        char path[512];
        const char *failure = nullptr;
        if (format == 0)                                  // GSSF_tga
        {
            D3DLOCKED_RECT locked;
            if (SUCCEEDED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
            {
                _snprintf(path, sizeof(path) - 1, "%s.tga", fileName);
                path[sizeof(path) - 1] = 0;
                writeTga(path, screenWidth, screenHeight, static_cast<const unsigned char *>(locked.pBits) + offsetBytes, true, locked.Pitch);
                const HRESULT hr = surface->UnlockRect();
                if (FAILED(hr)) fatalHr("Unlock failed %d", hr);
                surface->Release();
                return true;
            }
            failure = "screenshot_failed_unknown";
        }
        else if (format == 1)                             // GSSF_bmp
        {
            _snprintf(path, sizeof(path) - 1, "%s.bmp", fileName);
            path[sizeof(path) - 1] = 0;
            RECT rect;
            rect.left = clientOrigin.x - monitorLeft;
            rect.right = rect.left + screenWidth;
            rect.top = clientOrigin.y - monitorTop;
            rect.bottom = rect.top + screenHeight;
            const HRESULT saved = SurfaceCopy::saveSurfaceToBmpFile(path, surface, &rect);        // D3DXSaveSurfaceToFileA(path, D3DXIFF_BMP, surface, NULL, &rect)
            if (FAILED(saved))
            {
                if (saved == E_NOTIMPL)
                    svc.reportPrintf("UNIMPLEMENTED Direct3d9 screenShot: the BMP encoder of the reconstructed D3DX does not handle surface format %d", backBufferFormat);
                svc.setLastError("engine", "screenshot_failed_write_problem");
                surface->Release();
                return false;
            }
            surface->Release();
            return true;
        }
        else if (format == 2)                             // GSSF_jpg: libjpeg 6b, the same call sequence as the original (ScreenShotJpeg.cpp)
        {
            D3DLOCKED_RECT locked;
            if (SUCCEEDED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
            {
                _snprintf(path, sizeof(path) - 1, "%s.jpg", fileName);
                path[sizeof(path) - 1] = 0;
                FILE *file = fopen(path, "wb");
                if (!file)
                {
                    // the original sets the error and returns here with the surface still locked and referenced (its failure path skips the
                    // unlock / release); a locked back buffer would keep the next Present from working, so this version cleans up
                    surface->UnlockRect();
                    surface->Release();
                    svc.setLastError("engine", "screenshot_failed_write_problem");
                    return false;
                }
                const bool written = writeJpegFile(file, screenWidth, screenHeight, static_cast<const unsigned char *>(locked.pBits) + offsetBytes, locked.Pitch, quality);
                fclose(file);
                const HRESULT hr = surface->UnlockRect();
                if (FAILED(hr)) fatalHr("Unlock failed %d", hr);
                surface->Release();
                if (!written)                             // libjpeg raised an error (the original's stock handler would exit the process)
                {
                    svc.setLastError("engine", "screenshot_failed_write_problem");
                    return false;
                }
                return true;
            }
            failure = "screenshot_failed_unknown";
        }
        else
            failure = "screenshot_failed_unknown_format";
        svc.setLastError("engine", failure);
        surface->Release();
        return false;
    }

    bool setMouseCursorImpl(const void *texture, int hotSpotX, int hotSpotY)
    {
        if (AutomatedDesktop::isHeadless()) return false;
        if (GetForegroundWindow() != window) return false;
        IDirect3DSurface9 *surface = Ex::active ? Ex::cursorSurface(texture) : nullptr;      // a 9Ex texture's top level in system memory
        HRESULT hr = surface ? D3D_OK : static_cast<IDirect3DTexture9 *>(textureD3dTexture(texture))->GetSurfaceLevel(0, &surface);
        if (FAILED(hr)) fatalHr("Could not get top surface %d", hr);
        hr = device->SetCursorProperties(static_cast<UINT>(hotSpotX), static_cast<UINT>(hotSpotY), surface);
        if (FAILED(hr)) fatalHr("Could not set cursor properties %d", hr);
        surface->Release();
        return true;
    }

    bool showMouseCursorImpl(bool visible)
    {
        if (AutomatedDesktop::isHeadless()) return false;
        if (GetForegroundWindow() != window) return false;
        device->ShowCursor(visible ? TRUE : FALSE);       // ShowCursor returns the previous state, not an HRESULT: the original's `< 0` test never fires
        return true;
    }
}
