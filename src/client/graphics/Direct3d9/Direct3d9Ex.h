// no original counterpart: the Direct3D 9Ex device path of recon_s207_r.dll ([ClientImprovements] d3d9Ex)
// Direct3d9Ex.h -- see Direct3d9Ex.cpp
//
// [ClientImprovements] enabled (default 1) and d3d9Ex (default 1): the plugin creates IDirect3D9Ex / IDirect3DDevice9Ex (Direct3DCreate9Ex, CreateDeviceEx)
// and presents a windowed device through the flip model (D3DSWAPEFFECT_FLIPEX; [ClientImprovements] d3d9ExFlipModel, default 1).  Direct3D 9Ex devices
// are not lost: a Reset becomes ResetEx (resources stay), a failed mode switch keeps the mode that works instead of a Fatal, a hung device is recovered
// from system memory copies.  Direct3D 9Ex has no D3DPOOL_MANAGED, so textures, static vertex and index buffers are created in D3DPOOL_DEFAULT with a
// system memory copy that their lock / unlock work on (the memory D3DPOOL_MANAGED itself keeps).
//
// With the key off, [ClientImprovements] enabled=0, or when Direct3DCreate9Ex fails, Ex::active stays false and every function of the plugin runs its
// v1.0 code: the branches into this file are the only difference and none of them is taken.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_EX_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_EX_H

#include <d3d9.h>

class StaticVertexBufferGraphicsData;  class StaticIndexBufferGraphicsData;  class TextureGraphicsData;

namespace Direct3d9
{
    namespace Ex
    {
        extern bool active;                 // the Direct3D object (and so the device) is the Direct3D 9Ex one
        extern bool flip;                   // the current swap chain is the windowed flip model one (D3DSWAPEFFECT_FLIPEX)

        void readConfig();                                                   // [ClientImprovements] enabled / d3d9Ex / d3d9ExFlipModel
        IDirect3D9 *createDirect3D();                                        // IDirect3D9Ex (active = true) or NULL: the caller does the v1.0 Direct3DCreate9
        void abandon();                                                      // CreateDeviceEx failed for every format: release the 9Ex object, active = false
        HRESULT createDevice(UINT adapter, D3DDEVTYPE type, HWND window, DWORD behavior, D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **device);
        void deviceCreated();                                                // reports the device; installs the resource managers below
        void removeDevice();                                                 // before the device is released (resource managers, state)
        HRESULT getAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE *mode);   // GetAdapterDisplayMode, retried while the desktop is changing mode

        // the device life cycle (Direct3d9Device.cpp branches here when active)
        void setWindowedMode(bool wantWindowed, bool force);                // on the 9Ex device
        void resize(int width, int height);                                  // on the 9Ex device
        bool present(bool windowedPresent, HWND hwnd, int width, int height);   // on the 9Ex device
        IDirect3DSurface9 *readableBackBuffer();                             // screenShot of the back buffer under the flip model (no lockable back buffer)
        HRESULT resetForHdr();                                               // ResetEx retried, with the HDR fallback (Direct3d9Hdr.h)
        void restoreAfterReset();                                            // the textures / buffers a hung device lost, made again

        // resources without D3DPOOL_MANAGED
        ::StaticVertexBufferGraphicsData *createStaticVertexBufferData(const void *engineBuffer);
        ::StaticIndexBufferGraphicsData *createStaticIndexBufferData(const void *engineBuffer);
        ::TextureGraphicsData *createTextureData(const void *engineTexture, const int *formats, int numberOfFormats);
        IDirect3DBaseTexture9 *materializeTexture(const void *textureData);  // setTextureStage: the D3DPOOL_DEFAULT texture, created on its first bind
        HRESULT renderTargetDestination(const void *engineTexture, int cubeFace, int mipmapLevel, IDirect3DSurface9 **surface);   // a scratch copy of the level
        void commitRenderTargetDestination(const RECT &rect);              // copyRenderTargetToNonRenderTargetTexture wrote that copy: into the texture
        IDirect3DSurface9 *cursorSurface(const void *engineTexture);        // setMouseCursor: a system memory surface of the top level (NULL: none)

        // reconstruction diagnostics (Recon_GetDeviceInfo): bit 0 = 9Ex device, bit 1 = flip model, bit 2 = 9Ex requested by the configuration
        int deviceInfo(char *text, int size);

        // Display mode changes and the screen shot under the flip model
        //   [ClientImprovements] d3d9ExKeepSwapChain (default 1): S_PRESENT_MODE_CHANGED resets the swap chain only when the display mode it was made for really
        //     changed (the desktop format of a windowed swap chain, the mode of a full screen one); otherwise the frame counts as presented.  0 = every
        //     S_PRESENT_MODE_CHANGED is answered with ResetEx.
        //   [ClientImprovements] d3d9ExNoDirectDraw (default 1): install takes the video memory size from DXGI (the kernel's segment sizes DirectDraw reads) and
        //     creates no DirectDraw object, so ddraw.dll never registers its trim notification callback in the client (the dxcore thread pool crash).  0 =
        //     DirectDrawCreate as v1.0.
        //   The back buffer screen shot ([Direct3d9] screenShotBackBuffer=1) under the flip model reads the frame the last Present showed when it is taken between
        //     that Present and the next beginScene (what the copy swap chain's back buffer still holds there), and the back buffer while a frame is drawn.
        bool videoMemoryWithoutDirectDraw(int *megabytes);                  // true: answered without DirectDraw (DXGI); false (key off, plain device): DirectDraw (v1.0)
        void beginScene();                                                  // a frame starts drawing into the back buffer
        IDirect3DSurface9 *presentedFrame();                                // a system memory copy of the frame the last Present showed (NULL: none kept)
        bool shotShowsPresentedFrame();                                     // screenShot is between a Present and the next beginScene under the flip model
        void presentStatistics(unsigned *modeChanged, unsigned *resets, unsigned *kept, unsigned *presents);   // Recon_GetPresentStatistics

        // Frame latency
        //   [ClientImprovements] maxFrameLatency (default 1; read with d3d9Ex, used on the 9Ex device only): IDirect3DDevice9Ex::SetMaximumFrameLatency(value) once
        //     the device is made, so the client queues at most that many frames ahead of the GPU (the driver's default is 3: the input of a frame waits behind up
        //     to three frames on their way to the screen).  0 (or a negative value / a word) = no call: the driver's default, as v1.0.  More than 16
        //     gives 16.  After every ResetEx the device is asked again and the value set again when it lost it.  The plain Direct3D 9 device has no such call.
        // Recon_GetFrameLatency: the latency in effect (0: none set); `configured` = the key's value on the 9Ex device (0 on the plain device), `driverDefault` =
        // GetMaximumFrameLatency before the call (-1 unknown / not asked), `restoredAfterReset` = the ResetEx after which it had to be set again.
        int frameLatency(int *configured, int *driverDefault, unsigned *restoredAfterReset);

        // The retried device search and the lifetime of the screen shot copy
        //   [ClientImprovements] d3d9ExRetryCreate (default 1; read with d3d9Ex): when CreateDeviceEx failed for every format, install does not take the plain device
        //     at once.  A monitor in standby drops off the adapter for ~100 ms about every 9 s; an IDirect3D9Ex made in that moment has no LUID and no display
        //     mode, and stays unusable after the display is back (CreateDeviceEx answers E_OUTOFMEMORY on it every time, while a new object works).  retryCreate
        //     releases the object and makes a new one -- waiting while a new object still cannot read the display mode -- and install runs the same device search on
        //     it, until a 9Ex device is made or kRetryCreateMs / kRetryCreateSearches are used up; then the fallback (the plain device).  0 = the
        //     fallback at once.
        //   The flip model's screen shot copy ([Direct3d9] screenShotBackBuffer=1) is freed as soon as it is no longer used -- a full screen or copy swap chain
        //     (Alt+Enter), a hidden or minimised window -- and made again by the next Present that needs it.
        bool retryCreateWanted();                                           // the first device search failed on the 9Ex object and d3d9ExRetryCreate is on
        bool retryCreate();                                                 // a new IDirect3D9Ex (d3d) whose display mode reads: search again; false = give up
        void retryCreateFinished(bool found);                               // the outcome (a report line after the device's)
        int createRetry(unsigned *objects, unsigned *waitedMs, unsigned *outcome);   // Recon_GetCreateRetry: searches; outcome 0 none, 1 9Ex device, 2 plain
        int screenShotCopy(unsigned *width, unsigned *height, unsigned *created, unsigned *released);   // Recon_GetScreenShotCopy: 1 = the copy exists
    }
}

#endif
