// mock_d3d9.h -- scriptable Direct3D 9 mock (tracing). See mock_d3d9_base.h / gen_mock_d3d9.py.
#pragma once
#include "mock_d3d9_base.h"

#include <set>
#include <vector>

struct MockConfig
{
    D3DCAPS9 caps;                                   // returned by IDirect3D9::GetDeviceCaps and IDirect3DDevice9::GetDeviceCaps
    std::vector<HRESULT> presentResults;             // consumed one per Present (empty -> D3D_OK)
    std::vector<HRESULT> testCooperativeLevelResults;// consumed one per TestCooperativeLevel (empty -> D3D_OK)
    std::vector<HRESULT> resetResults;               // consumed one per Reset (empty -> D3D_OK)
    std::vector<HRESULT> getRenderTargetDataResults; // consumed one per GetRenderTargetData (empty -> D3D_OK)
    std::set<int> unsupportedFormats;                // D3DFORMAT values CheckDeviceFormat/CheckDeviceType refuse
    std::set<int> unsupportedDepthStencil;           // D3DFORMAT values CheckDepthStencilMatch refuses (by depth format)
    UINT adapterWidth = 1920, adapterHeight = 1080;  // desktop mode
    UINT adapterCount = 1;                           // IDirect3D9::GetAdapterCount (every adapter reports the primary monitor)
    UINT availableTextureMem = 0x10000000u;
    bool failCreateDevice = false;
    int createDeviceFailures = 0;                    // the first N CreateDevice calls fail (D3DERR_NOTAVAILABLE)
    unsigned long long driverVersion = 0x0006000E000A0A8Bull;   // D3DADAPTER_IDENTIFIER9::DriverVersion
    unsigned videoMemoryBytes = 0;                   // DirectDraw dwVidMemTotal; 0 = DirectDrawCreate fails (plugin keeps its default of 32 MB)
    // surfaces with pixel content. false (default) = the original behaviour: zero filled surfaces, LockRect ignores the rectangle, every GetSurfaceLevel makes a new
    // surface. true = every surface starts with a deterministic colour pattern, LockRect returns the memory of the requested rectangle, a texture keeps one surface per level
    // (GetSurfaceLevel / LockRect work on the same memory), GetRenderTargetData copies, and UnlockRect adds "Surface9#N.UnlockData(<hash of the locked rectangle>)" to the trace.
    bool realSurfaces = false;
    // Direct3DCreate9Ex.  false (default) = it fails with D3DERR_NOTAVAILABLE and leaves no trace line, so a plugin that asks
    // for Direct3D 9Ex and falls back to Direct3DCreate9 traces exactly what the original plugin traces.  true = a tracing IDirect3D9Ex whose
    // CreateDeviceEx makes an IDirect3DDevice9Ex ("Direct3D9Ex#n" / "Device9Ex#n") that keeps the Direct3D 9Ex rules: no D3DPOOL_MANAGED, no lock of a
    // D3DPOOL_DEFAULT texture, no lockable back buffer / rectangles / other window with D3DSWAPEFFECT_FLIPEX, a display mode only in full screen.
    bool exAvailable = false;
    bool exRefuseFlip = false;                       // CreateDeviceEx refuses D3DSWAPEFFECT_FLIPEX (D3DERR_INVALIDCALL)
    std::vector<HRESULT> checkDeviceStateResults;    // consumed one per IDirect3DDevice9Ex::CheckDeviceState (empty -> D3D_OK); resetResults serve ResetEx
    // IDirect3D9Ex::GetAdapterDisplayModeEx reports adapterWidth x adapterHeight, this format and refresh rate; GetAdapterLUID this LUID (0:0 = an
    // adapter DXGI does not know).  The plain object's GetAdapterDisplayMode is unchanged (X8R8G8B8, 60 Hz).
    D3DFORMAT adapterFormat = D3DFMT_X8R8G8B8;
    UINT adapterRefreshRate = 60;
    LUID adapterLuid = {};
    HRESULT adapterModeResult = D3D_OK;              // what GetAdapterDisplayModeEx returns (a failure: the display is gone, e.g. a monitor in standby)
    bool exModelsDisplayMode = false;                // a full screen CreateDeviceEx / ResetEx sets the adapter's mode to its own, a windowed ResetEx gives the desktop's back
    // IDirect3DDevice9Ex::Set / GetMaximumFrameLatency keep the device's value (exDefaultFrameLatency at creation; Set(0) = the default, above 20 refused)
    // setMaximumFrameLatencyResult is what every Set returns (a failure leaves the value); exResetKeepsFrameLatency = false makes ResetEx go back to the default
    UINT exDefaultFrameLatency = 3;
    HRESULT setMaximumFrameLatencyResult = D3D_OK;
    bool exResetKeepsFrameLatency = true;
    // the next exGoneObjects IDirect3D9Ex objects are made while the display is gone (a monitor in standby): for their whole life their adapter has no LUID
    // GetAdapterDisplayModeEx fails (D3DERR_DEVICELOST) and CreateDeviceEx fails with E_OUTOFMEMORY -- what the real objects of a gone window do (also after
    // the display is back).  exCreateDeviceExFailures: the first N CreateDeviceEx calls of good objects fail (D3DERR_NOTAVAILABLE; -1 = every one), the plain
    // CreateDevice does not.
    int exGoneObjects = 0;
    int exCreateDeviceExFailures = 0;
    // what Reset needs released.  At every Reset (plain) / ResetEx (9Ex) the number of D3DPOOL_DEFAULT objects still alive (textures,
    // standalone surfaces -- render targets, depth-stencil surfaces, the back buffer references of GetRenderTarget / GetBackBuffer / GetDepthStencilSurface --,
    // vertex and index buffers; a level surface a texture owns counts with its texture) and a summary of them.  The real plain device refuses a Reset while
    // any is alive; a 9Ex device keeps them over ResetEx.
    std::vector<int> defaultPoolAliveAtReset;
    std::vector<std::string> defaultPoolAtResetSummary;
    // IDirect3D9(Ex)::CheckDeviceMultiSampleType refuses (D3DERR_NOTAVAILABLE) every sample count above this, for every format; the
    // default 16 refuses none (the answer of every mock before: D3D_OK, the quality levels not written)
    int maxMultiSamples = 16;
    // D3DADAPTER_IDENTIFIER9::VendorId of every adapter (0x1002 with 'ATOC' in unsupportedFormats: the AMD route of alpha to coverage)
    unsigned vendorId = 0x10DE;
    // GetRenderTarget(0) answers the surface SetRenderTarget(0, ...) bound last (the device holds a reference, as a real device does),
    // or the back buffer when nothing was bound.  false (default) = the original behaviour: every GetRenderTarget makes a new back buffer surface.
    bool trackRenderTarget0 = false;
    // the device remembers the render states, sampler states, textures (holding a reference, as a real device does) and shaders
    // set since it was made or last reset, and GetRenderState / GetSamplerState / GetTexture / GetVertexShader / GetPixelShader answer them (a state never
    // set: D3DERR_INVALIDCALL, so a reader skips it) -- the plugin's Recon_TestSceneStateMismatches then compares its caches with this device.  false
    // (default) = the original behaviour: the Get* calls answer D3D_OK and write nothing, and nothing is held.
    bool answerStateGets = false;
    // DXVK's own extension interfaces (src/client/graphics/Direct3d9/DxvkExtensions.h), as DXVK 3.2 answers them.  false (default) = the
    // original behaviour: every QueryInterface answers E_NOINTERFACE untraced, GetSwapChain answers D3D_OK with no object.  true = the object answers
    // ID3D9VkExtInterface (traced "Direct3D9#n.QueryInterface(ID3D9VkExtInterface)", its UnlockAdditionalFormats traced); GetSwapChain(0) makes a traced swap
    // chain whose QueryInterface answers ID3D9VkExtSwapchain (CheckColorSpaceSupport / SetColorSpace / SetHDRMetaData / GetCurrentOutputDesc traced, the
    // metadata's numbers in the line).  As DXVK: a device copies the object's "formats unlocked" once, when it is created, and its Reset / ResetEx refuses an
    // A16B16G16R16F back buffer (D3DERR_INVALIDCALL) unless it was unlocked then.
    bool dxvkExtensions = false;
    bool dxvkObject = false;                         // the object answers its own interfaces (IUnknown, IDirect3D9, IDirect3D9Ex) as DXVK's does (implied by dxvkExtensions)
    std::set<int> dxvkColorSpaces;                   // VkColorSpaceKHR values CheckColorSpaceSupport answers TRUE for (default: 0 sRGB, scRGB, HDR10)
    int dxvkF16ResetFailures = 0;                    // the next N Resets / ResetEx with an A16B16G16R16F back buffer fail (D3DERR_INVALIDCALL; -1 = every one)
    HRESULT dxvkSetColorSpaceResult = D3D_OK;        // what a SetColorSpace of a supported colour space returns
    // CreateTexture of a D3DPOOL_DEFAULT texture of exactly failTextureWidth x failTextureHeight fails with D3DERR_OUTOFVIDEOMEMORY
    // while failTextureCount > 0 (one less per failure); 0 (default): none fails
    UINT failTextureWidth = 0, failTextureHeight = 0;
    int failTextureCount = 0;
    MockConfig();
    void resetToDefaults();
};

extern MockConfig g_mockConfig;

IDirect3D9 *WINAPI MockDirect3DCreate9(UINT sdkVersion);
HRESULT WINAPI MockDirect3DCreate9Ex(UINT sdkVersion, IDirect3D9Ex **out);
HRESULT WINAPI MockDirectDrawCreate(void *guid, void **out, void *outer);

// Patches `moduleHandle`'s import address table: d3d9.dll!Direct3DCreate9 (and Direct3DCreate9Ex) and ddraw.dll!DirectDrawCreate go to the mocks above.
// Returns the number of imports patched.
int mockPatchImports(HMODULE moduleHandle);

// The device created by the last CreateDevice (not reference counted by the caller; valid until the plugin releases it). May be NULL.
IDirect3DDevice9 *mockLastDevice();

// the D3DPOOL_DEFAULT objects alive now (see MockConfig::defaultPoolAliveAtReset) and a summary of them; the level surfaces handed out by
// GetSurfaceLevel (realSurfaces) and still referenced when their texture went away (a reference the caller never released)
int mockDefaultPoolLive();
std::string mockDefaultPoolSummary();
int mockLeakedLevelReferences();
// Method ("Device9.Clear") -> number of calls since MockTrace::clear() (cheap assertions on top of the trace).
int mockCallCount(const std::string &method);
// MockConfig::dxvkExtensions: what the extension interfaces were told last -- the colour space set on a swap chain (-1: never),
// the HDR metadata's MaxCLL / MaxFALL / max luminance; reset by MockTrace::clear()
struct MockDxvkState
{
    int colorSpace = -1;
    unsigned setColorSpaceCalls = 0, metadataCalls = 0, unlockCalls = 0;
    float maxContentLightLevel = 0.0f, maxFrameAverageLightLevel = 0.0f, maxLuminance = 0.0f;
};
const MockDxvkState &mockDxvkState();
// the memory of a level of a mock 2D texture (MockConfig::realSurfaces), read without a traced call and without the lock rules; false when the
// texture is not a mock 2D texture or has no such level.
bool mockTextureLevelBytes(IDirect3DBaseTexture9 *texture, unsigned level, std::vector<unsigned char> &bytes);
