// no original counterpart: the Direct3D 9Ex device path of recon_s207_r.dll ([ClientImprovements] d3d9Ex)
// Direct3d9Ex.cpp -- see Direct3d9Ex.h
//
// What the original plugin does (and the v1.0 path keeps): a plain IDirect3D9 / IDirect3DDevice9, windowed presentation through D3DSWAPEFFECT_COPY,
// textures and static buffers in D3DPOOL_MANAGED, and a Fatal whenever IDirect3DDevice9::Reset fails twice ("Reset failed in setWindowedMode %d %d",
// "Reset failed in resize %d", "Reset failed after present %d").  A plain device cannot Reset while any
// D3DPOOL_DEFAULT resource it did not release is alive (D3DERR_INVALIDCALL: an engine render target texture is enough), and it is lost (D3DERR_DEVICELOST)
// while another program owns the display.
//
// What this file does instead, when [ClientImprovements] d3d9Ex is on (the default) and Direct3DCreate9Ex works:
//   * IDirect3D9Ex::CreateDeviceEx; a windowed device presents through the flip model (D3DSWAPEFFECT_FLIPEX, two back buffers, Present(NULL, NULL, NULL,
//     NULL)), unless [ClientImprovements] d3d9ExFlipModel=0 or the driver refuses it (then D3DSWAPEFFECT_COPY, as v1.0).  Full screen stays
//     D3DSWAPEFFECT_DISCARD with the D3DDISPLAYMODEEX of the back buffer.
//   * every Reset is IDirect3DDevice9Ex::ResetEx, which keeps D3DPOOL_DEFAULT resources; a ResetEx that fails with a transient error is retried
//     (50 x 100 ms); a mode switch that still fails goes back to the mode that worked (and to the windowed mode as the last resort) instead of the Fatal.
//   * Present's 9Ex results: S_PRESENT_OCCLUDED (minimised / hidden / covered) is a presented frame; S_PRESENT_MODE_CHANGED resets the swap chain;
//     D3DERR_DEVICEHUNG (and D3DERR_DRIVERINTERNALERROR) releases every D3DPOOL_DEFAULT resource, resets, and creates them again from their system
//     memory copies; D3DERR_DEVICELOST is handled like v1.0 (wait while lost, reset when it can be reset); D3DERR_DEVICEREMOVED is a Fatal.
//   * D3DPOOL_MANAGED does not exist on a 9Ex device: textures, static vertex and index buffers are D3DPOOL_DEFAULT objects with a system memory copy
//     (a D3DPOOL_SYSTEMMEM texture / a heap block) that lock and unlock work on; an unlock that may have written uploads the locked part
//     (UpdateSurface / a Lock of the buffer).  The data classes keep the field offsets the rest of the plugin reads (+8 texture, +0xc vertex buffer,
//     +8 index buffer) and the vtable slots the exe calls.
// The engine sees the same Gl_api: the same lost / restored callbacks around every reset, wasDeviceReset after it, the same lock results.
// The device's maximum frame latency ([ClientImprovements] maxFrameLatency, default 1) is set once the device
// is made and kept through every ResetEx; maxFrameLatency=0 makes no call (the driver's default).
#include "Direct3d9Ex.h"
#include "Direct3d9Factory.h"            // the one place that makes the Direct3D 9 object
#include "Direct3d9Internal.h"
#include "Direct3d9Engine.h"
#include "Direct3d9GraphicsData.h"
#include "AutomatedDesktop.h"
#include "MemoryBlockManager.h"
#include "SurfaceConvert.h"

#include <dxgi.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace Direct3d9
{
    namespace Ex
    {
        bool active = false;
        bool flip = false;
    }
}

namespace
{
    using namespace Direct3d9;

    struct Settings
    {
        bool enabled = true;          // [ClientImprovements] enabled
        bool d3d9Ex = true;           // [ClientImprovements] d3d9Ex
        bool flipModel = true;        // [ClientImprovements] d3d9ExFlipModel
        bool keepSwapChain = true;    // [ClientImprovements] d3d9ExKeepSwapChain
        bool noDirectDraw = true;     // [ClientImprovements] d3d9ExNoDirectDraw
        int maxFrameLatency = 1;      // [ClientImprovements] maxFrameLatency: 0 = the driver's default (no call), 1 .. kMaxFrameLatency
        bool retryCreate = true;      // [ClientImprovements] d3d9ExRetryCreate
    };
    Settings s_settings;
    IDirect3D9Ex *s_d3dEx = nullptr;                 // == d3d while Ex::active (no reference of its own)
    bool s_flipRefused = false;                      // CreateDeviceEx refused the flip model: the copy swap effect from then on
    HRESULT s_flipRefusal = S_OK;
    char s_reason[192] = "plain Direct3D 9";
    bool s_defaultResourcesReleased = false;
    int s_modeSwitchDepth = 0;
    bool s_presentToWindowReported = false;
    const void *s_destinationTexture = nullptr;     // what setRenderTargetImpl chose as the destination of copyRenderTargetToNonRenderTargetTexture
    int s_destinationFace = 0, s_destinationLevel = 0;
    IDirect3DSurface9 *s_destinationSurface = nullptr;   // the scratch copy of that level (owned by Direct3d9Device.cpp's s_destinationSurface)

    // the display mode the swap chain was made for (the adapter's mode after CreateDeviceEx / every ResetEx), what S_PRESENT_MODE_CHANGED is compared with
    D3DDISPLAYMODEEX s_swapChainMode = {};
    bool s_swapChainModeKnown = false;
    unsigned s_presents = 0, s_modeChanged = 0, s_modeChangedResets = 0, s_modeChangedKept = 0;
    unsigned s_modeReads = 0;                        // GetAdapterDisplayModeEx calls for S_PRESENT_MODE_CHANGED, and the longest one
    double s_longestModeReadMs = 0.0;
    DWORD s_deviceCreatedTick = 0;
    // Present keeps returning S_PRESENT_MODE_CHANGED on every frame until the swap chain is reset; the display
    // mode is read again at most every kModeCheckMs while the answer was "keep presenting"
    const DWORD kModeCheckMs = 250;
    bool s_modeCheckValid = false;
    DWORD s_modeCheckTick = 0;
    int s_lastKeptAnswer = -1;
    // the frame the last Present showed, for a back buffer screen shot taken before the next frame starts (flip model + screenShotBackBuffer=1)
    IDirect3DSurface9 *s_presentedFrame = nullptr;   // D3DPOOL_DEFAULT render target of the back buffer's size and format
    bool s_presentedFrameValid = false;              // it holds the frame of the last Present
    bool s_betweenPresentAndBeginScene = false;      // the last device frame call was a Present (screenShot then shows the presented frame, as a copy swap chain)
    // what the copy cost: how often it was made and freed, its size (Recon_GetScreenShotCopy)
    unsigned s_presentedFrameCreated = 0, s_presentedFrameReleased = 0;
    UINT s_presentedFrameWidth = 0, s_presentedFrameHeight = 0;

    // [ClientImprovements] d3d9ExRetryCreate -- a new IDirect3D9Ex when CreateDeviceEx failed for every format on the first one.  The display of a monitor in
    // standby is gone for ~100 ms about every 9 s; a device mode switch of the desktop refuses CreateDeviceEx for up to ~0.6 s with the
    // display readable.  The retry waits for the display at most kRetryCreateMs and searches at most kRetryCreateSearches times with the display there; no new
    // object (and no new search) is started once kRetryCreateMs have passed.  So a machine whose driver never makes a 9Ex device pays, once at start-up, the
    // searches that start within kRetryCreateMs: kRetryCreateSearches x kRetryCreatePeriodMs when a failing search is quick, at most
    // kRetryCreateMs plus one search when it is slow (a failing search of every candidate can take more than a second on a gone object).
    const DWORD kRetryCreateMs = 5000;
    const DWORD kRetryCreatePeriodMs = 100;
    const unsigned kRetryCreateSearches = 10;
    bool s_retryStarted = false;
    DWORD s_retryStartTick = 0, s_retryWaitedMs = 0;
    unsigned s_retryObjects = 0, s_retrySearches = 0, s_retryDisplayWaits = 0, s_retryOutcome = 0;


    const int kResetRetries = 50;                    // x 100 ms
    const int kDisplayModeRetries = 50;              // x 100 ms

    // [ClientImprovements] maxFrameLatency -- IDirect3DDevice9Ex::SetMaximumFrameLatency, the number of frames the runtime lets the client queue ahead
    // of the GPU (Present waits once that many are queued).  Nothing in the original sets it, so with the key at 0 the driver's default applies.
    const int kMaxFrameLatency = 16;                 // the largest value the key gives (IDirect3DDevice9Ex takes 1 .. 20, DXGI 1 .. 16: the range both take)
    int s_frameLatencySet = 0;                       // the latency in effect on the device (0: none set, the driver's default)
    UINT s_driverFrameLatency = 0;                   // GetMaximumFrameLatency before the first SetMaximumFrameLatency
    bool s_driverFrameLatencyKnown = false;
    unsigned s_frameLatencyRestored = 0;             // ResetEx after which GetMaximumFrameLatency no longer answered the value set: set again
    unsigned s_frameLatencyChecks = 0;               // ResetEx after which it was checked

    // the key's value -> the latency set: 0 or less (a word reads as 0) = the driver's default, more than kMaxFrameLatency = kMaxFrameLatency
    int frameLatencyFromKey(int value)
    {
        if (value <= 0) return 0;
        return value > kMaxFrameLatency ? kMaxFrameLatency : value;
    }

    IDirect3DDevice9Ex *deviceEx() { return static_cast<IDirect3DDevice9Ex *>(device); }

    // "Direct3d9 [ClientImprovements] d3d9Ex: ..." into the client log (Report::setFlags(RF_log) + Report::printf, as the plugin's verbose lines).  Only
    // the 9Ex path reports: a plain device (key off, no Direct3DCreate9Ex) traces exactly the v1.0 service calls (its reason: Recon_GetDeviceInfo).
    void report(const char *format, ...)
    {
        va_list ap;
        va_start(ap, format);
        improvementReportV("d3d9Ex", format, ap);                // the plugin's one improvement log line (Direct3d9Support.cpp)
        va_end(ap);
    }

    // The lines of the video memory query (made before the device exists) and of the retried device search are written after the line that names the device,
    // which stays the first improvement line of the log
    char s_deferredReports[6][256];
    int s_deferredReportCount = 0;
    void reportLater(const char *format, ...)
    {
        if (s_deferredReportCount >= 6) return;
        char *text = s_deferredReports[s_deferredReportCount++];
        va_list ap;
        va_start(ap, format);
        _vsnprintf(text, sizeof(s_deferredReports[0]) - 1, format, ap);
        va_end(ap);
        text[sizeof(s_deferredReports[0]) - 1] = 0;
    }
    void flushDeferredReports()
    {
        for (int i = 0; i < s_deferredReportCount; ++i) report("%s", s_deferredReports[i]);
        s_deferredReportCount = 0;
    }

    // Test switch (diagnostics, off unless the variable is set; no original counterpart): SWG_D3D9EX_CREATE_WHILE_DISPLAY_GONE=1 makes install wait (at most
    // kGoneWaitMs) for the moment the display is gone -- a monitor in standby drops off the adapter for ~100 ms about every 9 s -- and use the IDirect3D9Ex made
    // then.  That is the condition of a client whose start lands in such a moment (about one start in a hundred while the monitors are in standby), on demand for
    // a smoke run of the client.  Without a gone moment in time (the monitors on) install goes on with a normal object and says so.
    const DWORD kGoneWaitMs = 30000;
    bool createWhileDisplayGoneRequested()
    {
        char value[8] = "";
        const DWORD n = GetEnvironmentVariableA("SWG_D3D9EX_CREATE_WHILE_DISPLAY_GONE", value, sizeof(value));
        return n == 1 && value[0] == '1';
    }
    IDirect3D9Ex *objectMadeWhileDisplayGone()
    {
        const DWORD start = GetTickCount();
        while (GetTickCount() - start < kGoneWaitMs)
        {
            IDirect3D9Ex *object = nullptr;
            if (FAILED(SWG_D3D9_CREATE_EX(&object)) || !object) return nullptr;
            // adapter 0 without a LUID is how a gone display shows (a mode read failing for a moment with the LUID there can leave a usable object)
            LUID luid = {};
            if (SUCCEEDED(object->GetAdapterLUID(D3DADAPTER_DEFAULT, &luid)) && !luid.LowPart && !luid.HighPart)
            {
                reportLater("SWG_D3D9EX_CREATE_WHILE_DISPLAY_GONE: the Direct3D 9Ex object was made while the display was gone (adapter 0 without a LUID), after %lu ms "
                            "of waiting", static_cast<unsigned long>(GetTickCount() - start));
                return object;
            }
            object->Release();
            Sleep(2);
        }
        reportLater("SWG_D3D9EX_CREATE_WHILE_DISPLAY_GONE: the display did not go away within %lu ms (the monitors are on?): a normal Direct3D 9Ex object",
                    static_cast<unsigned long>(kGoneWaitMs));
        return nullptr;
    }

    template <class T> struct ResourceList
    {
        T *head = nullptr;
        int count = 0;
        void add(T *t)
        {
            t->m_previous = nullptr;
            t->m_next = head;
            if (head) head->m_previous = t;
            head = t;
            ++count;
        }
        void remove(T *t)
        {
            if (t->m_previous) t->m_previous->m_next = t->m_next;
            else if (head == t) head = t->m_next;
            if (t->m_next) t->m_next->m_previous = t->m_previous;
            t->m_previous = t->m_next = nullptr;
            --count;
        }
    };

    MemoryBlockManager *s_vertexManager = nullptr;
    MemoryBlockManager *s_indexManager = nullptr;
    MemoryBlockManager *s_textureManager = nullptr;

    // ------------------------------------------------------------------------------------------------ static vertex buffer
    // The layout of Direct3d9_StaticVertexBufferData up to +0x10 (setVertexBufferImpl reads +8 descriptor, +0xc vertex buffer, +0x10 declaration).
    class StaticVertexBufferDataEx : public ::StaticVertexBufferGraphicsData
    {
    public:
        explicit StaticVertexBufferDataEx(const void *engineBuffer);
        ~StaticVertexBufferDataEx() override;
        static void *operator new(size_t) { return s_vertexManager->allocate(false); }
        static void operator delete(void *p) { s_vertexManager->free(p); }
        const void *getDescriptor() const override { return m_descriptor; }
        IDirect3DVertexBuffer9 *getVertexBuffer() const override { return m_vertexBuffer; }
        void *lock(bool readOnly) override { m_writeLocked = !readOnly; return m_copy; }
        void unlock() override { if (m_writeLocked) upload(); m_writeLocked = false; }
        void releaseDefault() { if (m_vertexBuffer) { m_vertexBuffer->Release(); m_vertexBuffer = nullptr; } }
        void restoreDefault() { createDefault(); upload(); }
    private:
        void createDefault()
        {
            const HRESULT hr = device->CreateVertexBuffer(m_size, D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &m_vertexBuffer, nullptr);
            if (FAILED(hr)) fatalHr("could not create VB %d", hr);
        }
        void upload()
        {
            void *p = nullptr;
            HRESULT hr = m_vertexBuffer->Lock(0, 0, &p, 0);
            if (FAILED(hr)) fatalHr("Could not lock static vb %d", hr);
            memcpy(p, m_copy, m_size);
            hr = m_vertexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock vb %d", hr);
        }
        const void *m_engineBuffer;                 // +4
        const void *m_descriptor;                   // +8
        IDirect3DVertexBuffer9 *m_vertexBuffer;     // +0xc  D3DPOOL_DEFAULT
        IDirect3DVertexDeclaration9 *m_declaration; // +0x10
        unsigned char *m_copy;                      // the system memory copy (what D3DPOOL_MANAGED kept)
        UINT m_size;
        bool m_writeLocked = false;
    public:
        StaticVertexBufferDataEx *m_previous = nullptr, *m_next = nullptr;
    };
    ResourceList<StaticVertexBufferDataEx> s_vertexBuffers;

    StaticVertexBufferDataEx::StaticVertexBufferDataEx(const void *engineBuffer) : m_engineBuffer(engineBuffer)
    {
        // the prefix setVertexBuffer reads (Direct3d9Engine.h DataLayout, the layout of Direct3d9_StaticVertexBufferData), on every architecture
        SWG_PORTABLE_LAYOUT(offsetof(StaticVertexBufferDataEx, m_descriptor) == DataLayout::staticVertexDescriptor &&
                            offsetof(StaticVertexBufferDataEx, m_vertexBuffer) == DataLayout::staticVertexBuffer &&
                            offsetof(StaticVertexBufferDataEx, m_declaration) == DataLayout::staticVertexDeclaration, "StaticVertexBufferDataEx prefix");
        const uint32_t *format = reinterpret_cast<const uint32_t *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::VertexBuffer::format);   // +4
        m_descriptor = vertexFormatDescriptor(format);
        m_vertexBuffer = nullptr;
        m_declaration = vertexDeclarationFor(&format, 1);
        const int vertices = *reinterpret_cast<const int *>(static_cast<const char *>(engineBuffer) + EngineObjectLayout::StaticVertexBuffer::numberOfVertices);   // +0x18
        m_size = static_cast<UINT>(*static_cast<const int8_t *>(m_descriptor) * vertices);
        m_copy = static_cast<unsigned char *>(calloc(m_size ? m_size : 1u, 1));
        createDefault();
        s_vertexBuffers.add(this);
    }
    StaticVertexBufferDataEx::~StaticVertexBufferDataEx()
    {
        s_vertexBuffers.remove(this);
        m_declaration->Release();
        releaseDefault();
        free(m_copy);
    }

    // ------------------------------------------------------------------------------------------------ static index buffer
    // The layout of Direct3d9_StaticIndexBufferData up to +8 (setIndexBufferImpl reads the index buffer at +8; +4 is the engine buffer).
    class StaticIndexBufferDataEx : public ::StaticIndexBufferGraphicsData
    {
    public:
        explicit StaticIndexBufferDataEx(const void *engineBuffer);
        ~StaticIndexBufferDataEx() override;
        static void *operator new(size_t) { return s_indexManager->allocate(false); }
        static void operator delete(void *p) { s_indexManager->free(p); }
        uint16_t *lock(bool readOnly) override { m_writeLocked = !readOnly; return m_copy; }
        void unlock() override { if (m_writeLocked) upload(); m_writeLocked = false; }
        void releaseDefault() { if (m_indexBuffer) { m_indexBuffer->Release(); m_indexBuffer = nullptr; } }
        void restoreDefault() { createDefault(); upload(); }
    private:
        UINT bytes() const { return static_cast<UINT>(*reinterpret_cast<const int *>(static_cast<const char *>(m_engineBuffer) + EngineObjectLayout::StaticIndexBuffer::numberOfIndices) * 2); }   // +8
        void createDefault()
        {
            const HRESULT hr = device->CreateIndexBuffer(bytes(), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &m_indexBuffer, nullptr);
            if (FAILED(hr)) fatalHr("Could not create IB %d", hr);
        }
        void upload()
        {
            void *p = nullptr;
            HRESULT hr = m_indexBuffer->Lock(0, bytes(), &p, 0);
            if (FAILED(hr)) fatalHr("Could not lock static IB %d", hr);
            memcpy(p, m_copy, bytes());
            hr = m_indexBuffer->Unlock();
            if (FAILED(hr)) fatalHr("Could not unlock IB %d", hr);
        }
        const void *m_engineBuffer;               // +4 (numberOfIndices at +8)
        IDirect3DIndexBuffer9 *m_indexBuffer;     // +8  D3DPOOL_DEFAULT
        uint16_t *m_copy;
        bool m_writeLocked = false;
    public:
        StaticIndexBufferDataEx *m_previous = nullptr, *m_next = nullptr;
    };
    ResourceList<StaticIndexBufferDataEx> s_indexBuffers;

    StaticIndexBufferDataEx::StaticIndexBufferDataEx(const void *engineBuffer) : m_engineBuffer(engineBuffer), m_indexBuffer(nullptr)
    {
        // the prefix setIndexBuffer reads (Direct3d9Engine.h DataLayout), on every architecture
        SWG_PORTABLE_LAYOUT(offsetof(StaticIndexBufferDataEx, m_indexBuffer) == DataLayout::staticIndexBuffer, "StaticIndexBufferDataEx prefix");
        const UINT size = bytes();
        m_copy = static_cast<uint16_t *>(calloc(size ? size : 2u, 1));
        createDefault();
        s_indexBuffers.add(this);
    }
    StaticIndexBufferDataEx::~StaticIndexBufferDataEx()
    {
        s_indexBuffers.remove(this);
        releaseDefault();
        free(m_copy);
    }

    // ------------------------------------------------------------------------------------------------ textures
    // A 9Ex texture is what D3DPOOL_MANAGED made of a texture: the texels in system memory (a heap block, every face and level packed, no page per
    // texture) and a D3DPOOL_DEFAULT copy that exists from the first time a stage binds the texture (setTextureStage -> Ex::materializeTexture) or
    // once it is a render target.  Lock and unlock work on the heap copy; an unlock that may have written uploads the rectangle when the device copy
    // exists (a one level D3DPOOL_SYSTEMMEM texture and UpdateSurface).  Why: a
    // D3DPOOL_SYSTEMMEM texture per texture costs as much as the managed copy, and creating every D3DPOOL_DEFAULT texture at once adds the driver's
    // cost of the textures that are never drawn.
    inline bool textureIsCubeMap(const void *texture) { return textureBytes(texture)[EngineObjectLayout::Texture::cube] != 0; }                       // Texture+0x15
    inline int textureLevels(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + EngineObjectLayout::Texture::mipmapLevelCount); }   // Texture+0x20

    // Texture::LockData as Direct3d9Texture.cpp reads it (the one definition is in Direct3d9Engine.h)
    typedef Direct3d9::TextureLockData LockData;
    SWG_ORIGINAL_LAYOUT(sizeof(LockData) == 0x2c, "Texture::LockData as the plugin reads it");

    bool isCompressed(D3DFORMAT f)
    {
        return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5;
    }
    // bytes of a pixel, or of a 4 x 4 block of a compressed format
    int unitBytes(D3DFORMAT f)
    {
        switch (f)
        {
            case D3DFMT_DXT1: return 8;
            case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5: return 16;
            case D3DFMT_R8G8B8: return 3;
            case D3DFMT_A4R4G4B4: case D3DFMT_A1R5G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_R5G6B5: case D3DFMT_A8L8: return 2;
            case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_L8: return 1;
            case D3DFMT_A16B16G16R16F: return 8;
            case D3DFMT_A32B32G32R32F: return 16;
            default: return 4;
        }
    }

    HRESULT levelSurface(IDirect3DBaseTexture9 *texture, bool cube, int face, int level, IDirect3DSurface9 **out)
    {
        if (!cube) return static_cast<IDirect3DTexture9 *>(texture)->GetSurfaceLevel(static_cast<UINT>(level), out);
        return static_cast<IDirect3DCubeTexture9 *>(texture)->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(face), static_cast<UINT>(level), out);
    }

    // The layout of Direct3d9_TextureData up to +0xc (the shader code binds the texture at +8); +0x10 is the heap copy of the texels.
    class TextureDataEx : public ::TextureGraphicsData
    {
    public:
        TextureDataEx(const void *engineTexture, const int *formats, int numberOfFormats);
        ~TextureDataEx() override;
        static void *operator new(size_t) { return s_textureManager->allocate(false); }
        static void operator delete(void *p) { s_textureManager->free(p); }
        int getNativeFormat() const override { return m_selectedFormat; }
        void lock(void *lockDataPointer) override;
        void unlock(void *lockDataPointer) override;

        IDirect3DBaseTexture9 *materialize();                              // the D3DPOOL_DEFAULT texture (created and filled on first use)
        void releaseDefault();                                              // a hung device: the texture goes (created again on the next bind)
        void restoreDefault();                                              // a render target is created again at once
        HRESULT copySurface(int face, int level, D3DPOOL pool, IDirect3DSurface9 **out) const;   // a surface of a level filled from the heap copy
        void storeSurface(int face, int level, IDirect3DSurface9 *surface, const RECT &rect);    // the rectangle of such a surface back into the heap copy
        void upload(int face, int level, const RECT &rect);                // the rectangle of the heap copy to the D3DPOOL_DEFAULT texture, if it exists
        bool hasCopy() const { return m_copy != nullptr; }
    private:
        HRESULT create(D3DPOOL pool, DWORD usage, UINT levels, UINT width, UINT height, IDirect3DBaseTexture9 **out) const;
        int width(int level) const { const int w = textureWidth(m_texture) >> level; return w > 0 ? w : 1; }
        int height(int level) const { const int h = (textureIsCubeMap(m_texture) ? textureWidth(m_texture) : textureHeight(m_texture)) >> level; return h > 0 ? h : 1; }
        int pitch(int level) const { return isCompressed(m_format) ? ((width(level) + 3) / 4) * unitBytes(m_format) : width(level) * unitBytes(m_format); }
        int rows(int level) const { return isCompressed(m_format) ? (height(level) + 3) / 4 : height(level); }
        int alignedWidth(int level) const { return isCompressed(m_format) ? (width(level) + 3) & ~3 : width(level); }     // whole 4 x 4 blocks
        int alignedHeight(int level) const { return isCompressed(m_format) ? (height(level) + 3) & ~3 : height(level); }
        void uploadAll();
        unsigned char *levelBits(int face, int level) const { return m_copy + static_cast<size_t>(face) * m_faceBytes + m_levelOffsets[static_cast<size_t>(level)]; }
        unsigned char *texelAddress(int face, int level, int x, int y) const
        {
            if (isCompressed(m_format)) return levelBits(face, level) + static_cast<size_t>(y / 4) * static_cast<size_t>(pitch(level)) + static_cast<size_t>(x / 4) * static_cast<size_t>(unitBytes(m_format));
            return levelBits(face, level) + static_cast<size_t>(y) * static_cast<size_t>(pitch(level)) + static_cast<size_t>(x) * static_cast<size_t>(unitBytes(m_format));
        }
        RECT blockRect(int level, const RECT &rect) const;                 // a rectangle of the level, grown to whole blocks, clamped to the blocks of the level
        void copyRect(int face, int level, const RECT &r, unsigned char *bits, int bitsPitch, bool toHeap) const;

        const void *m_texture;                   // +4  the engine Texture
        IDirect3DBaseTexture9 *m_d3dTexture;     // +8  D3DPOOL_DEFAULT (what the stages bind); NULL until the first bind
        int m_selectedFormat;                    // +0xc
        unsigned char *m_copy;                   // +0x10 the texels (NULL for a render target)
        D3DFORMAT m_format = D3DFMT_UNKNOWN;
        int m_levels = 0;
        size_t m_faceBytes = 0;
        std::vector<size_t> m_levelOffsets;
    public:
        TextureDataEx *m_previous = nullptr, *m_next = nullptr;
    };
    ResourceList<TextureDataEx> s_textures;

    HRESULT TextureDataEx::create(D3DPOOL pool, DWORD usage, UINT levels, UINT w, UINT h, IDirect3DBaseTexture9 **out) const
    {
        HRESULT hr;
        if (!textureIsCubeMap(m_texture))
        {
            IDirect3DTexture9 *texture = nullptr;
            hr = device->CreateTexture(w, h, levels, usage, m_format, pool, &texture, nullptr);
            *out = texture;
        }
        else
        {
            IDirect3DCubeTexture9 *texture = nullptr;
            hr = device->CreateCubeTexture(w, levels, usage, m_format, pool, &texture, nullptr);
            *out = texture;
        }
        return hr;
    }

    // as the v1.0 texture data: the first format the engine accepts that the device supports; a render target is created at once, a texture gets its heap copy
    TextureDataEx::TextureDataEx(const void *engineTexture, const int *formats, int numberOfFormats)
        : m_texture(engineTexture), m_d3dTexture(nullptr), m_selectedFormat(6), m_copy(nullptr)
    {
        // the members the stage code and exTexture read by offset (Direct3d9Engine.h DataLayout), on every architecture
        SWG_PORTABLE_LAYOUT(offsetof(TextureDataEx, m_d3dTexture) == DataLayout::textureD3dTexture && offsetof(TextureDataEx, m_copy) == DataLayout::textureExCopy,
                            "TextureDataEx layout");
        const bool renderTarget = textureIsRenderTarget(engineTexture);
        const bool cube = textureIsCubeMap(engineTexture);
        for (int i = 0; i < numberOfFormats; ++i)
        {
            const unsigned char *info = svc.textureFormatInfo(formats[i]);
            if (*info == 0) continue;
            m_selectedFormat = formats[i];
            m_format = static_cast<D3DFORMAT>(textureFormatToD3d(formats[i]));
            if (renderTarget)
            {
                const HRESULT hr = create(D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET, static_cast<UINT>(textureLevels(m_texture)), static_cast<UINT>(width(0)),
                                          static_cast<UINT>(textureHeight(m_texture)), &m_d3dTexture);
                if (FAILED(hr)) fatalHr(cube ? "CreateCubeTexture failed %d" : "CreateTexture failed %d", hr);
            }
            else
            {
                int levels = textureLevels(engineTexture);
                if (levels <= 0)                                   // 0 = the whole chain down to 1 x 1
                {
                    levels = 1;
                    while ((width(0) >> levels) > 0 || (height(0) >> levels) > 0) ++levels;
                }
                m_levels = levels;
                m_levelOffsets.resize(static_cast<size_t>(levels));
                size_t offset = 0;
                for (int level = 0; level < levels; ++level)
                {
                    m_levelOffsets[static_cast<size_t>(level)] = offset;
                    offset += static_cast<size_t>(pitch(level)) * static_cast<size_t>(rows(level));
                }
                m_faceBytes = offset;
                m_copy = static_cast<unsigned char *>(calloc(m_faceBytes * (cube ? 6u : 1u) + 1u, 1));
            }
            break;
        }
        s_textures.add(this);
    }

    TextureDataEx::~TextureDataEx()
    {
        s_textures.remove(this);
        if (m_d3dTexture)
        {
            clearTextureReferences(this);
            m_d3dTexture->Release();
            m_d3dTexture = nullptr;
        }
        free(m_copy);
    }

    RECT TextureDataEx::blockRect(int level, const RECT &rect) const
    {
        RECT r = rect;
        if (isCompressed(m_format))
        {
            r.left &= ~3L;
            r.top &= ~3L;
            r.right = (r.right + 3) & ~3L;
            r.bottom = (r.bottom + 3) & ~3L;
        }
        if (r.left < 0) r.left = 0;
        if (r.top < 0) r.top = 0;
        if (r.right > alignedWidth(level)) r.right = alignedWidth(level);
        if (r.bottom > alignedHeight(level)) r.bottom = alignedHeight(level);
        return r;
    }

    // rows of the rectangle between the heap copy and `bits` (a locked rectangle of the same level starting at r.left / r.top)
    void TextureDataEx::copyRect(int face, int level, const RECT &r, unsigned char *bits, int bitsPitch, bool toHeap) const
    {
        const bool compressed = isCompressed(m_format);
        const int unit = unitBytes(m_format);
        const int top = compressed ? r.top / 4 : r.top, bottom = compressed ? (r.bottom + 3) / 4 : r.bottom;
        const size_t rowBytes = static_cast<size_t>(compressed ? (r.right - r.left + 3) / 4 : r.right - r.left) * static_cast<size_t>(unit);
        for (int row = top; row < bottom; ++row)
        {
            unsigned char *heap = texelAddress(face, level, r.left, compressed ? row * 4 : row);
            unsigned char *other = bits + static_cast<ptrdiff_t>(row - top) * bitsPitch;
            if (toHeap) memcpy(heap, other, rowBytes);
            else memcpy(other, heap, rowBytes);
        }
    }

    IDirect3DBaseTexture9 *TextureDataEx::materialize()
    {
        if (m_d3dTexture || !m_copy) return m_d3dTexture;
        const bool cube = textureIsCubeMap(m_texture);
        const HRESULT hr = create(D3DPOOL_DEFAULT, 0, static_cast<UINT>(m_levels), static_cast<UINT>(width(0)), static_cast<UINT>(height(0)), &m_d3dTexture);
        if (FAILED(hr)) fatalHr(cube ? "CreateCubeTexture failed %d" : "CreateTexture failed %d", hr);
        uploadAll();
        return m_d3dTexture;
    }

    // the whole heap copy to the D3DPOOL_DEFAULT texture: every face and level into a D3DPOOL_SYSTEMMEM texture of the same chain, then UpdateTexture
    void TextureDataEx::uploadAll()
    {
        const bool cube = textureIsCubeMap(m_texture);
        IDirect3DBaseTexture9 *staging = nullptr;
        HRESULT hr = create(D3DPOOL_SYSTEMMEM, 0, static_cast<UINT>(m_levels), static_cast<UINT>(width(0)), static_cast<UINT>(height(0)), &staging);
        if (FAILED(hr)) fatalHr(cube ? "CreateCubeTexture failed %d" : "CreateTexture failed %d", hr);
        for (int face = 0; face < (cube ? 6 : 1); ++face)
            for (int level = 0; level < m_levels; ++level)
            {
                D3DLOCKED_RECT locked;
                if (!cube) hr = static_cast<IDirect3DTexture9 *>(staging)->LockRect(static_cast<UINT>(level), &locked, nullptr, 0);
                else hr = static_cast<IDirect3DCubeTexture9 *>(staging)->LockRect(static_cast<D3DCUBEMAP_FACES>(face), static_cast<UINT>(level), &locked, nullptr, 0);
                if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
                const RECT whole = { 0, 0, width(level), height(level) };
                copyRect(face, level, whole, static_cast<unsigned char *>(locked.pBits), locked.Pitch, false);
                if (!cube) hr = static_cast<IDirect3DTexture9 *>(staging)->UnlockRect(static_cast<UINT>(level));
                else hr = static_cast<IDirect3DCubeTexture9 *>(staging)->UnlockRect(static_cast<D3DCUBEMAP_FACES>(face), static_cast<UINT>(level));
                if (FAILED(hr)) fatalHr("failed to unlock rect %d", hr);
            }
        hr = device->UpdateTexture(staging, m_d3dTexture);
        if (FAILED(hr)) fatalHr("UpdateTexture failed %d", hr);
        staging->Release();
    }

    void TextureDataEx::releaseDefault()
    {
        if (m_d3dTexture)
        {
            clearTextureReferences(this);
            m_d3dTexture->Release();
            m_d3dTexture = nullptr;
        }
    }

    void TextureDataEx::restoreDefault()
    {
        if (m_copy || m_d3dTexture) return;                                // a texture is created again by its next bind
        const bool cube = textureIsCubeMap(m_texture);
        if (m_format == D3DFMT_UNKNOWN) return;
        const HRESULT hr = create(D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET, static_cast<UINT>(textureLevels(m_texture)), static_cast<UINT>(width(0)),
                                  static_cast<UINT>(textureHeight(m_texture)), &m_d3dTexture);
        if (FAILED(hr)) fatalHr(cube ? "CreateCubeTexture failed %d" : "CreateTexture failed %d", hr);
    }

    HRESULT TextureDataEx::copySurface(int face, int level, D3DPOOL pool, IDirect3DSurface9 **out) const
    {
        *out = nullptr;
        if (!m_copy) return D3DERR_INVALIDCALL;
        IDirect3DSurface9 *surface = nullptr;
        HRESULT hr = device->CreateOffscreenPlainSurface(static_cast<UINT>(alignedWidth(level)), static_cast<UINT>(alignedHeight(level)), m_format, pool, &surface, nullptr);
        if (FAILED(hr)) return hr;
        D3DLOCKED_RECT locked;
        hr = surface->LockRect(&locked, nullptr, 0);
        if (FAILED(hr))
        {
            surface->Release();
            return hr;
        }
        const RECT whole = { 0, 0, alignedWidth(level), alignedHeight(level) };
        copyRect(face, level, whole, static_cast<unsigned char *>(locked.pBits), locked.Pitch, false);
        surface->UnlockRect();
        *out = surface;
        return D3D_OK;
    }

    void TextureDataEx::storeSurface(int face, int level, IDirect3DSurface9 *surface, const RECT &rect)
    {
        if (!m_copy || !surface) return;
        const RECT r = blockRect(level, rect);
        if (r.right <= r.left || r.bottom <= r.top) return;
        D3DLOCKED_RECT locked;
        HRESULT hr = surface->LockRect(&locked, &r, D3DLOCK_READONLY);
        if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
        copyRect(face, level, r, static_cast<unsigned char *>(locked.pBits), locked.Pitch, true);
        surface->UnlockRect();
    }

    void TextureDataEx::upload(int face, int level, const RECT &rect)
    {
        if (!m_d3dTexture || !m_copy) return;                              // not drawn yet: the first bind takes the whole heap copy
        if (alignedWidth(level) != width(level) || alignedHeight(level) != height(level))
        {
            uploadAll();                                                    // a level smaller than a block: the chain (UpdateSurface wants whole blocks)
            return;
        }
        const RECT r = blockRect(level, rect);
        if (r.right <= r.left || r.bottom <= r.top) return;
        IDirect3DTexture9 *staging = nullptr;
        HRESULT hr = device->CreateTexture(static_cast<UINT>(width(level)), static_cast<UINT>(height(level)), 1, 0, m_format, D3DPOOL_SYSTEMMEM, &staging, nullptr);
        if (FAILED(hr)) fatalHr("CreateTexture failed %d", hr);
        D3DLOCKED_RECT locked;
        hr = staging->LockRect(0, &locked, &r, 0);
        if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
        copyRect(face, level, r, static_cast<unsigned char *>(locked.pBits), locked.Pitch, false);
        staging->UnlockRect(0);
        IDirect3DSurface9 *source = nullptr, *destination = nullptr;
        staging->GetSurfaceLevel(0, &source);
        hr = levelSurface(m_d3dTexture, textureIsCubeMap(m_texture), face, level, &destination);
        if (FAILED(hr)) fatalHr("GetSurfaceLevel failed %d", hr);
        const bool whole = r.left == 0 && r.top == 0 && r.right == width(level) && r.bottom == height(level);
        const POINT at = { r.left, r.top };
        hr = device->UpdateSurface(source, whole ? nullptr : &r, destination, whole ? nullptr : &at);
        if (FAILED(hr)) fatalHr("UpdateSurface failed %d", hr);
        destination->Release();
        source->Release();
        staging->Release();
    }

    // the v1.0 lock, on the heap copy
    void TextureDataEx::lock(void *lockDataPointer)
    {
        LockData &lockData = *static_cast<LockData *>(lockDataPointer);
        if (lockData.format == 0x11) lockData.format = m_selectedFormat;
        if (!m_copy)
        {
            // a render target: the original locks the D3DPOOL_DEFAULT texture itself (which the device refuses, as it refuses the original's)
            D3DLOCKED_RECT locked = {};
            RECT rect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
            HRESULT hr;
            if (!textureIsCubeMap(m_texture)) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->LockRect(static_cast<UINT>(lockData.level), &locked, &rect, lockData.readOnly ? D3DLOCK_READONLY : 0);
            else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->LockRect(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level), &locked, &rect, lockData.readOnly ? D3DLOCK_READONLY : 0);
            if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
            lockData.surface = nullptr;
            lockData.bits = locked.pBits;
            lockData.pitch = locked.Pitch;
            return;
        }
        const int face = textureIsCubeMap(m_texture) ? lockData.cubeFace : 0;
        if (lockData.format == m_selectedFormat)
        {
            lockData.surface = nullptr;
            lockData.bits = texelAddress(face, lockData.level, lockData.x, lockData.y);
            lockData.pitch = pitch(lockData.level);
            return;
        }
        // a different format than the texture's: a scratch surface of the requested format, converted from / to the level (as v1.0)
        int w = lockData.width, h = lockData.height;
        if (lockData.format == 7 || lockData.format == 8 || lockData.format == 9 || lockData.format == 10 || lockData.format == 11)
        {
            if (w < 4) w = 4;
            if (h < 4) h = 4;
        }
        IDirect3DSurface9 *staging = nullptr;
        HRESULT hr = device->CreateOffscreenPlainSurface(static_cast<UINT>(w), static_cast<UINT>(h), static_cast<D3DFORMAT>(textureFormatToD3d(lockData.format)), D3DPOOL_SCRATCH, &staging, nullptr);
        if (FAILED(hr)) fatalHr("CreateOffscreenPlainSurface failed %d", hr);
        lockData.surface = staging;
        if (!lockData.discard)
        {
            IDirect3DSurface9 *source = nullptr;
            hr = copySurface(face, lockData.level, D3DPOOL_SCRATCH, &source);
            if (FAILED(hr)) fatalHr("CreateOffscreenPlainSurface failed %d", hr);
            RECT sourceRect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
            hr = SurfaceCopy::loadSurfaceFromSurface(staging, nullptr, source, &sourceRect);
            if (hr == E_NOTIMPL)
                svc.reportPrintf("UNIMPLEMENTED Direct3d9_TextureData::lock: no reconstructed D3DX conversion from texture format %d to format %d", m_selectedFormat, lockData.format);
            else if (FAILED(hr))
                fatalHr("D3DXLoadSurfaceFromSurface failed %d", hr);
            source->Release();
        }
        RECT whole = { 0, 0, w, h };
        D3DLOCKED_RECT locked;
        hr = staging->LockRect(&locked, &whole, lockData.readOnly ? D3DLOCK_READONLY : 0);
        if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
        lockData.bits = locked.pBits;
        lockData.pitch = locked.Pitch;
    }

    // the v1.0 unlock on the heap copy, then the written rectangle goes to the D3DPOOL_DEFAULT texture (if it exists yet)
    void TextureDataEx::unlock(void *lockDataPointer)
    {
        LockData &lockData = *static_cast<LockData *>(lockDataPointer);
        const RECT lockedRect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
        const int face = textureIsCubeMap(m_texture) ? lockData.cubeFace : 0;
        IDirect3DSurface9 *staging = lockData.surface;
        if (!m_copy)
        {
            HRESULT hr;
            if (!textureIsCubeMap(m_texture)) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->UnlockRect(static_cast<UINT>(lockData.level));
            else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->UnlockRect(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level));
            if (FAILED(hr)) fatalHr("failed to unlock rect %d", hr);
            lockData.pitch = 0;
            lockData.bits = nullptr;
            lockData.surface = nullptr;
            return;
        }
        if (!staging)
        {
            if (!lockData.readOnly) upload(face, lockData.level, lockedRect);
            lockData.pitch = 0;
            lockData.bits = nullptr;
            lockData.surface = nullptr;
            return;
        }
        HRESULT hr = staging->UnlockRect();
        if (FAILED(hr)) fatalHr("UnlockRect failed %d", hr);
        const bool compressedNative = m_selectedFormat >= 7 && m_selectedFormat <= 11;
        if (!(lockData.readOnly && compressedNative))                             // the v1.0 rule of Direct3d9Texture.cpp
        {
            IDirect3DSurface9 *destination = nullptr;
            hr = copySurface(face, lockData.level, D3DPOOL_SCRATCH, &destination);
            if (FAILED(hr)) fatalHr("CreateOffscreenPlainSurface failed %d", hr);
            hr = SurfaceCopy::loadSurfaceFromSurface(destination, &lockedRect, staging, nullptr);
            if (hr == E_NOTIMPL)
                svc.reportPrintf("UNIMPLEMENTED Direct3d9_TextureData::unlock: no reconstructed D3DX conversion from format %d to texture format %d", lockData.format, m_selectedFormat);
            else if (FAILED(hr))
                fatalHr("D3DXLoadSurfaceFromSurface failed %d", hr);
            else
            {
                storeSurface(face, lockData.level, destination, lockedRect);
                upload(face, lockData.level, lockedRect);
            }
            destination->Release();
        }
        staging->Release();
        lockData.pitch = 0;
        lockData.bits = nullptr;
        lockData.surface = nullptr;
    }

    // ------------------------------------------------------------------------------------------------ all D3DPOOL_DEFAULT copies
    void releasePresentedFrame()
    {
        if (s_presentedFrame)
        {
            s_presentedFrame->Release();
            s_presentedFrame = nullptr;
            ++s_presentedFrameReleased;
        }
        s_presentedFrameValid = false;
    }

    // The copy is not used any more (why: a report line): its video memory goes now, the next Present that needs it makes it again
    void releaseUnusedPresentedFrame(const char *why)
    {
        if (!s_presentedFrame)
        {
            s_presentedFrameValid = false;
            return;
        }
        const double megabytes = static_cast<double>(s_presentedFrameWidth) * static_cast<double>(s_presentedFrameHeight) * 4.0 / (1024.0 * 1024.0);
        releasePresentedFrame();
        report("the screen shot copy of the presented frame (%ux%u, %.1f MB of video memory) is freed: %s; the next Present that needs it makes it again",
               s_presentedFrameWidth, s_presentedFrameHeight, megabytes, why);
    }

    void releaseDefaultResources()
    {
        releasePresentedFrame();                         // made again by the next Present that needs it
        if (s_defaultResourcesReleased) return;
        for (TextureDataEx *t = s_textures.head; t; t = t->m_next) t->releaseDefault();
        for (StaticVertexBufferDataEx *v = s_vertexBuffers.head; v; v = v->m_next) v->releaseDefault();
        for (StaticIndexBufferDataEx *i = s_indexBuffers.head; i; i = i->m_next) i->releaseDefault();
        s_defaultResourcesReleased = true;
    }
    void restoreDefaultResourcesIfReleased()
    {
        if (!s_defaultResourcesReleased) return;
        for (TextureDataEx *t = s_textures.head; t; t = t->m_next) t->restoreDefault();
        for (StaticVertexBufferDataEx *v = s_vertexBuffers.head; v; v = v->m_next) v->restoreDefault();
        for (StaticIndexBufferDataEx *i = s_indexBuffers.head; i; i = i->m_next) i->restoreDefault();
        s_defaultResourcesReleased = false;
        report("%d textures, %d vertex buffers and %d index buffers created again from their system memory copies", s_textures.count, s_vertexBuffers.count, s_indexBuffers.count);
    }

    // ------------------------------------------------------------------------------------------------ swap chain
    // after fillPresentParametersForMode: the 9Ex swap chain of the mode
    void applySwapChain(D3DPRESENT_PARAMETERS &pp)
    {
        Ex::flip = pp.Windowed && s_settings.flipModel && !s_flipRefused;
        if (Ex::flip)
        {
            pp.SwapEffect = D3DSWAPEFFECT_FLIPEX;
            pp.BackBufferCount = 2;
            pp.Flags = 0;                                    // no lockable back buffer under the flip model: screenShot copies the back buffer (readableBackBuffer)
        }
        else
        {
            pp.SwapEffect = pp.Windowed ? D3DSWAPEFFECT_COPY : D3DSWAPEFFECT_DISCARD;
            pp.BackBufferCount = 1;
            pp.Flags = config.screenShotBackBuffer ? 1u : 0u;   // D3DPRESENTFLAG_LOCKABLE_BACKBUFFER, as install sets it
        }
    }

    // the full screen mode of CreateDeviceEx / ResetEx: the display format of the back buffer, its size and refresh rate
    void fullscreenMode(const D3DPRESENT_PARAMETERS &pp, D3DDISPLAYMODEEX &mode)
    {
        memset(&mode, 0, sizeof(mode));
        mode.Size = sizeof(mode);
        mode.Width = pp.BackBufferWidth;
        mode.Height = pp.BackBufferHeight;
        mode.RefreshRate = pp.FullScreen_RefreshRateInHz;
        const int display = adapterFormatFor(static_cast<int>(pp.BackBufferFormat));
        mode.Format = static_cast<D3DFORMAT>(display ? display : static_cast<int>(pp.BackBufferFormat));
        mode.ScanLineOrdering = D3DSCANLINEORDERING_PROGRESSIVE;
    }

    // the adapter's current display mode (IDirect3D9Ex::GetAdapterDisplayModeEx)
    bool adapterMode(D3DDISPLAYMODEEX &mode)
    {
        memset(&mode, 0, sizeof(mode));
        mode.Size = sizeof(mode);
        D3DDISPLAYROTATION rotation = D3DDISPLAYROTATION_IDENTITY;
        return s_d3dEx && SUCCEEDED(s_d3dEx->GetAdapterDisplayModeEx(adapterOrdinal, &mode, &rotation));
    }

    // the display mode a new or reset swap chain was made for (only with [ClientImprovements] d3d9ExKeepSwapChain; without it no such call is made)
    void noteSwapChainMode()
    {
        if (s_settings.keepSwapChain) s_swapChainModeKnown = adapterMode(s_swapChainMode);
        s_modeCheckValid = false;                        // a new swap chain: the next S_PRESENT_MODE_CHANGED reads the mode
    }

    // S_PRESENT_MODE_CHANGED says the display configuration changed since the swap chain was made.  Direct3D 9Ex also returns it when the display goes away
    // and comes back without any change of mode: a monitor in standby drops off and comes back every ~9 s, with GetAdapterDisplayModeEx failing in between
    // resetting the swap chain for that would be wasted.
    // A windowed swap chain depends only on the desktop's format: the desktop's size and refresh rate are the v1.0 path's business
    // (WM_DISPLAYCHANGE -> displayModeChanged -> desktopCompatible, unchanged).  A full screen swap chain depends on the mode it set.  While the display mode cannot be
    // read (no display) there is nothing to reset to: the swap chain keeps presenting and the next S_PRESENT_MODE_CHANGED decides.  A windowed swap chain made while
    // the mode could not be read takes the first mode that can be read as its own.  NULL = keep presenting; otherwise why the swap chain is reset.
    const char *modeChangeNeedsReset(const D3DDISPLAYMODEEX &now, bool known)
    {
        if (!known) return nullptr;
        if (!presentParameters.Windowed)
        {
            D3DDISPLAYMODEEX own;
            fullscreenMode(presentParameters, own);
            if (now.Width != own.Width || now.Height != own.Height || now.Format != own.Format || (own.RefreshRate && now.RefreshRate != own.RefreshRate))
                return "the full screen mode changed";
            return nullptr;
        }
        if (!s_swapChainModeKnown)
        {
            s_swapChainMode = now;
            s_swapChainModeKnown = true;
            return nullptr;
        }
        if (now.Format != s_swapChainMode.Format) return "the display format changed";
        return nullptr;
    }

    // The device was made -- [ClientImprovements] maxFrameLatency is set (reported after the device's line, which stays the first improvement line of the
    // log); 0 makes no call at all (the driver's default)
    void applyFrameLatency()
    {
        s_frameLatencySet = 0;
        s_driverFrameLatencyKnown = false;
        s_frameLatencyRestored = s_frameLatencyChecks = 0;
        if (s_settings.maxFrameLatency <= 0)
        {
            report("maximum frame latency: the driver's default, not set ([ClientImprovements] maxFrameLatency=0)");
            return;
        }
        UINT before = 0;
        s_driverFrameLatencyKnown = SUCCEEDED(deviceEx()->GetMaximumFrameLatency(&before));
        s_driverFrameLatency = before;
        const HRESULT hr = deviceEx()->SetMaximumFrameLatency(static_cast<UINT>(s_settings.maxFrameLatency));
        char driver[32] = "unknown";
        if (s_driverFrameLatencyKnown) _snprintf(driver, sizeof(driver) - 1, "%u", before);
        if (FAILED(hr))
        {
            report("SetMaximumFrameLatency(%d) failed (%d): the driver's default (%s) stays ([ClientImprovements] maxFrameLatency)", s_settings.maxFrameLatency,
                   static_cast<int>(static_cast<unsigned>(hr) & 0xffffu), driver);
            return;
        }
        s_frameLatencySet = s_settings.maxFrameLatency;
        report("maximum frame latency %d (IDirect3DDevice9Ex::SetMaximumFrameLatency; the driver's default: %s) ([ClientImprovements] maxFrameLatency)", s_frameLatencySet,
               driver);
    }

    // After a ResetEx -- the latency is set again if the device no longer answers it (the documentation does not say whether ResetEx keeps it)
    void keepFrameLatency()
    {
        if (s_frameLatencySet <= 0) return;
        ++s_frameLatencyChecks;
        UINT current = 0;
        if (SUCCEEDED(deviceEx()->GetMaximumFrameLatency(&current)) && current == static_cast<UINT>(s_frameLatencySet)) return;
        ++s_frameLatencyRestored;
        deviceEx()->SetMaximumFrameLatency(static_cast<UINT>(s_frameLatencySet));
    }

    HRESULT resetSwapChain()
    {
        D3DDISPLAYMODEEX mode;
        const bool fullscreen = !presentParameters.Windowed;
        if (fullscreen) fullscreenMode(presentParameters, mode);
        const HRESULT hr = deviceEx()->ResetEx(&presentParameters, fullscreen ? &mode : nullptr);
        if (SUCCEEDED(hr))
        {
            noteSwapChainMode();
            s_betweenPresentAndBeginScene = false;       // a shot after a reset reads the back buffer
            keepFrameLatency();
            if (Hdr::active()) Hdr::afterReset();        // improvement: the swap chain's colour space and HDR metadata again
        }
        return hr;
    }

    // Flip model + [Direct3d9] screenShotBackBuffer=1.  A flip model back buffer does not keep the presented frame through Present (the copy swap chain's
    // does; a shot taken after the Present would read black): the back buffer of the frame about to be presented is copied on
    // the GPU into s_presentedFrame, so a screen shot taken after this Present and before the next frame (the Print Screen key runs in the input update between
    // them) shows this frame, as on v1.0.
    void keepFrameForScreenShot()
    {
        s_presentedFrameValid = false;
        IDirect3DSurface9 *back = nullptr;
        if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back) return;
        D3DSURFACE_DESC desc;
        back->GetDesc(&desc);
        if (s_presentedFrame)
        {
            D3DSURFACE_DESC kept;
            s_presentedFrame->GetDesc(&kept);
            if (kept.Width != desc.Width || kept.Height != desc.Height || kept.Format != desc.Format) releasePresentedFrame();   // a resize
        }
        if (!s_presentedFrame)
        {
            if (FAILED(device->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &s_presentedFrame, nullptr)))
                s_presentedFrame = nullptr;
            else
            {
                ++s_presentedFrameCreated;
                s_presentedFrameWidth = desc.Width;
                s_presentedFrameHeight = desc.Height;
            }
        }
        if (s_presentedFrame && SUCCEEDED(device->StretchRect(back, nullptr, s_presentedFrame, nullptr, D3DTEXF_NONE)))
            s_presentedFrameValid = true;
        back->Release();
    }

    bool retryable(HRESULT hr)
    {
        return hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICEHUNG || hr == D3DERR_DRIVERINTERNALERROR || hr == D3DERR_DEVICENOTRESET ||
               hr == D3DERR_OUTOFVIDEOMEMORY || hr == E_OUTOFMEMORY;
    }

    // ResetEx; a transient failure (the device is lost or hung while the desktop changes) is retried for up to 5 s
    HRESULT resetRetried()
    {
        HRESULT hr = resetSwapChain();
        int retries = 0;
        while (FAILED(hr) && retryable(hr) && retries < kResetRetries)
        {
            if (hr == D3DERR_DEVICEHUNG || hr == D3DERR_DRIVERINTERNALERROR)
                releaseDefaultResources();                   // a hung device lost its video memory: the copies are created again after the reset
            Sleep(100);
            ++retries;
            hr = resetSwapChain();
        }
        if (retries)
            report("ResetEx %s after %d retries (%d)", SUCCEEDED(hr) ? "succeeded" : "failed", retries, static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
        return hr;
    }

    // ResetEx retried; improvement (Direct3d9Hdr.h): when the parameters carry the HDR route's A16B16G16R16F back buffer and the ResetEx still fails,
    // the route falls back to SDR and the ResetEx is made once more with the game's format before the caller sees the result (never a Fatal for HDR)
    HRESULT resetWithRetry()
    {
        HRESULT hr = resetRetried();
        if (FAILED(hr) && Hdr::active() && Hdr::resetFailed(hr, presentParameters))
            hr = resetRetried();
        return hr;
    }

    void preparePresentParameters()
    {
        fillPresentParametersForMode();                      // windowed / full screen fields of the v1.0 device
        applySwapChain(presentParameters);
    }

    // the swap chain is reset in its present mode (S_PRESENT_MODE_CHANGED, a device that can be reset again)
    void resetSameMode(HRESULT cause)
    {
        report("Present returned %d: ResetEx of the swap chain", static_cast<int>(static_cast<unsigned>(cause) & 0xffffu));
        deviceLostHandlers();
        const HRESULT hr = resetWithRetry();
        if (FAILED(hr)) fatalHr("Reset failed after present %d", hr);
        restoreDefaultResourcesIfReleased();
        deviceRestoredHandlers();
    }

    // D3DERR_DEVICEHUNG: every D3DPOOL_DEFAULT object goes, the device is reset, the objects are created again from their system memory copies
    void recoverDevice(HRESULT cause)
    {
        report("Present returned %d: the device is recovered (ResetEx; textures and buffers from their system memory copies)", static_cast<int>(static_cast<unsigned>(cause) & 0xffffu));
        deviceLostHandlers();
        releaseDefaultResources();
        const HRESULT hr = resetWithRetry();
        if (FAILED(hr)) fatalHr("Reset failed after present %d", hr);
        restoreDefaultResourcesIfReleased();
        deviceRestoredHandlers();
    }
}

namespace Direct3d9
{
    namespace Ex
    {
        void readConfig()
        {
            s_settings.enabled = svc.getKeyBool("ClientImprovements", "enabled", true);
            s_settings.d3d9Ex = svc.getKeyBool("ClientImprovements", "d3d9Ex", true);
            s_settings.flipModel = svc.getKeyBool("ClientImprovements", "d3d9ExFlipModel", true);
            s_settings.keepSwapChain = svc.getKeyBool("ClientImprovements", "d3d9ExKeepSwapChain", true);
            s_settings.noDirectDraw = svc.getKeyBool("ClientImprovements", "d3d9ExNoDirectDraw", true);
            s_settings.maxFrameLatency = frameLatencyFromKey(svc.getKeyInt("ClientImprovements", "maxFrameLatency", 1));   // used on the 9Ex device only
            s_settings.retryCreate = svc.getKeyBool("ClientImprovements", "d3d9ExRetryCreate", true);   // used on the 9Ex path only
        }

        IDirect3D9 *createDirect3D()
        {
            active = false;
            flip = false;
            s_d3dEx = nullptr;
            s_flipRefused = false;
            s_flipRefusal = S_OK;
            s_defaultResourcesReleased = false;
            s_modeSwitchDepth = 0;
            s_presentToWindowReported = false;
            s_destinationTexture = nullptr;
            s_swapChainModeKnown = false;
            s_modeCheckValid = false;
            s_lastKeptAnswer = -1;
            s_deferredReportCount = 0;
            s_presents = s_modeChanged = s_modeChangedResets = s_modeChangedKept = 0;
            s_modeReads = 0;
            s_longestModeReadMs = 0.0;
            s_presentedFrame = nullptr;
            s_presentedFrameValid = false;
            s_betweenPresentAndBeginScene = false;
            s_frameLatencySet = 0;
            s_driverFrameLatencyKnown = false;
            s_frameLatencyRestored = s_frameLatencyChecks = 0;
            s_presentedFrameCreated = s_presentedFrameReleased = 0;
            s_presentedFrameWidth = s_presentedFrameHeight = 0;
            s_retryStarted = false;
            s_retryStartTick = s_retryWaitedMs = 0;
            s_retryObjects = s_retrySearches = s_retryDisplayWaits = s_retryOutcome = 0;
            if (!s_settings.enabled || !s_settings.d3d9Ex)
            {
                _snprintf(s_reason, sizeof(s_reason) - 1, "plain Direct3D 9 ([ClientImprovements] %s=0)", !s_settings.enabled ? "enabled" : "d3d9Ex");
                return nullptr;                              // the v1.0 path: nothing of this file runs
            }
            IDirect3D9Ex *object = createWhileDisplayGoneRequested() ? objectMadeWhileDisplayGone() : nullptr;   // test switch (off by default)
            const HRESULT hr = object ? S_OK : SWG_D3D9_CREATE_EX(&object);
            if (FAILED(hr) || !object)
            {
                _snprintf(s_reason, sizeof(s_reason) - 1, "plain Direct3D 9 (Direct3DCreate9Ex failed 0x%08x)", static_cast<unsigned>(hr));
                return nullptr;                              // the v1.0 path, silent (see report())
            }
            s_d3dEx = object;
            active = true;
            return object;
        }

        void abandon()
        {
            if (!active) return;
            _snprintf(s_reason, sizeof(s_reason) - 1, "plain Direct3D 9 (CreateDeviceEx failed for every format)");
            report("%s", s_reason);
            flushDeferredReports();
            if (s_d3dEx) s_d3dEx->Release();                 // (none when a retry's Direct3DCreate9Ex failed)
            s_d3dEx = nullptr;
            d3d = nullptr;
            active = false;
            flip = false;
        }

        // retried device search ------------------------------------------------------------------------------------------------------------------------------------------
        bool retryCreateWanted() { return active && s_settings.retryCreate; }

        bool retryCreate()
        {
            if (!active || !s_settings.retryCreate) return false;
            if (!s_retryStarted)
            {
                s_retryStarted = true;
                s_retryStartTick = GetTickCount();
            }
            else
                Sleep(kRetryCreatePeriodMs);                 // the last search failed with the display there: a moment for the display / the driver
            for (;;)
            {
                s_retryWaitedMs = GetTickCount() - s_retryStartTick;
                if (s_retryWaitedMs >= kRetryCreateMs || s_retrySearches >= kRetryCreateSearches) return false;
                // the object made while the display was gone stays unusable: a new one (the device search's d3d)
                if (s_d3dEx) s_d3dEx->Release();
                s_d3dEx = nullptr;
                d3d = nullptr;
                IDirect3D9Ex *object = nullptr;
                ++s_retryObjects;
                if (FAILED(SWG_D3D9_CREATE_EX(&object)) || !object) return false;
                s_d3dEx = object;
                d3d = object;
                D3DDISPLAYMODEEX mode;
                if (adapterMode(mode))
                {
                    ++s_retrySearches;
                    return true;
                }
                ++s_retryDisplayWaits;                       // the display is still gone (this object would be unusable as well)
                Sleep(kRetryCreatePeriodMs);
            }
        }

        void retryCreateFinished(bool found)
        {
            if (!s_retryStarted) return;
            s_retryWaitedMs = GetTickCount() - s_retryStartTick;
            s_retryOutcome = found ? 1u : 2u;
            if (found)
                reportLater("CreateDeviceEx failed for every format on the first Direct3D 9Ex object (made while the display was gone?): the device was made on a new one "
                            "after %u ms (%u new objects, %u waits for the display, %u device searches) ([ClientImprovements] d3d9ExRetryCreate)", s_retryWaitedMs,
                            s_retryObjects, s_retryDisplayWaits, s_retrySearches);
            else
                reportLater("CreateDeviceEx failed for every format, also on %u new Direct3D 9Ex objects in %u ms (%u waits for the display, %u device searches): the "
                            "plain Direct3D 9 device ([ClientImprovements] d3d9ExRetryCreate)", s_retryObjects, s_retryWaitedMs, s_retryDisplayWaits, s_retrySearches);
        }

        int createRetry(unsigned *objects, unsigned *waitedMs, unsigned *outcome)
        {
            if (objects) *objects = s_retryObjects;
            if (waitedMs) *waitedMs = s_retryWaitedMs;
            if (outcome) *outcome = s_retryOutcome;
            return static_cast<int>(s_retrySearches);
        }

        int screenShotCopy(unsigned *width, unsigned *height, unsigned *created, unsigned *released)
        {
            if (width) *width = s_presentedFrame ? s_presentedFrameWidth : 0;
            if (height) *height = s_presentedFrame ? s_presentedFrameHeight : 0;
            if (created) *created = s_presentedFrameCreated;
            if (released) *released = s_presentedFrameReleased;
            return s_presentedFrame ? 1 : 0;
        }

        HRESULT createDevice(UINT adapter, D3DDEVTYPE type, HWND deviceWindow, DWORD behavior, D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **out)
        {
            applySwapChain(*pp);
            D3DDISPLAYMODEEX mode;
            if (!pp->Windowed) fullscreenMode(*pp, mode);
            IDirect3DDevice9Ex *created = nullptr;
            HRESULT hr = s_d3dEx->CreateDeviceEx(adapter, type, deviceWindow, behavior, pp, pp->Windowed ? nullptr : &mode, &created);
            if (FAILED(hr) && flip)
            {
                s_flipRefused = true;                        // the driver does not take the flip model swap chain: the v1.0 copy swap effect
                s_flipRefusal = hr;
                applySwapChain(*pp);
                created = nullptr;
                hr = s_d3dEx->CreateDeviceEx(adapter, type, deviceWindow, behavior, pp, nullptr, &created);
                if (FAILED(hr))
                {
                    // the copy swap chain failed as well: the candidate (format, vertex processing) was the cause, not the flip model -- the next
                    // candidate of the device search tries the flip model again
                    s_flipRefused = false;
                    s_flipRefusal = S_OK;
                    applySwapChain(*pp);
                }
            }
            *out = created;
            if (SUCCEEDED(hr))
            {
                noteSwapChainMode();
                s_deviceCreatedTick = GetTickCount();
            }
            return hr;
        }

        void deviceCreated()
        {
            if (!active) return;
            char text[192];
            deviceInfo(text, sizeof(text));
            report("%s", text);
            flushDeferredReports();                          // the video memory query's lines after the device's
            applyFrameLatency();                             // [ClientImprovements] maxFrameLatency
            s_vertexManager = new MemoryBlockManager("Direct3d9Ex_StaticVertexBufferData", true, static_cast<int>(sizeof(StaticVertexBufferDataEx)), 0, 0, 0);
            s_indexManager = new MemoryBlockManager("Direct3d9Ex_StaticIndexBufferData", true, static_cast<int>(sizeof(StaticIndexBufferDataEx)), 0, 0, 0);
            s_textureManager = new MemoryBlockManager("Direct3d9Ex_TextureData", true, static_cast<int>(sizeof(TextureDataEx)), 0, 0, 0);
        }

        void removeDevice()
        {
            if (!active) return;
            if (s_modeChanged)                               // what the S_PRESENT_MODE_CHANGED results of this device cost
                report("S_PRESENT_MODE_CHANGED %u times in %u presents: %u ResetEx, %u kept presenting (no change of the display mode the swap chain depends on, or no "
                       "display to read it from); %u display mode reads, the longest %.2f ms", s_modeChanged, s_presents, s_modeChangedResets, s_modeChangedKept, s_modeReads,
                       s_longestModeReadMs);
            if (s_frameLatencyRestored)                      // what the ResetEx did to the latency
                report("maximum frame latency %d set again after %u of %u ResetEx (the device no longer answered it)", s_frameLatencySet, s_frameLatencyRestored,
                       s_frameLatencyChecks);
            releasePresentedFrame();                         // before the device goes
            delete s_vertexManager;
            s_vertexManager = nullptr;
            delete s_indexManager;
            s_indexManager = nullptr;
            if (!svc.isFataling())                           // as Direct3d9_TextureData::remove
            {
                delete s_textureManager;
                s_textureManager = nullptr;
            }
            s_vertexBuffers = ResourceList<StaticVertexBufferDataEx>();
            s_indexBuffers = ResourceList<StaticIndexBufferDataEx>();
            s_textures = ResourceList<TextureDataEx>();
            s_d3dEx = nullptr;
            active = false;
            flip = false;
        }

        HRESULT getAdapterDisplayMode(UINT adapter, D3DDISPLAYMODE *mode)
        {
            HRESULT hr = d3d->GetAdapterDisplayMode(adapter, mode);
            int retries = 0;
            while (FAILED(hr) && retries < kDisplayModeRetries)
            {
                Sleep(100);
                ++retries;
                hr = d3d->GetAdapterDisplayMode(adapter, mode);
            }
            if (retries)
            {
                // (before the device exists the line waits for the device's line, which stays the first improvement line of the log; a failure -- the
                // install's Fatal follows -- is written at once)
                if (device || FAILED(hr))
                    report("GetAdapterDisplayMode %s after %d retries (%d)", SUCCEEDED(hr) ? "succeeded" : "failed", retries, static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                else
                    reportLater("GetAdapterDisplayMode %s after %d retries (%d)", SUCCEEDED(hr) ? "succeeded" : "failed", retries,
                                static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
            }
            return hr;
        }

        // setWindowedMode on the 9Ex device: the mode that cannot be reset is left for the one that works
        void setWindowedMode(bool wantWindowed, bool force)
        {
            if (AutomatedDesktop::isHeadless() && !wantWindowed) return;
            bool switchFailed = false;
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
                preparePresentParameters();
                // to full screen (Alt+Enter): the flip model's screen shot copy (the back buffer's size) is not used there -- freed before the ResetEx
                if (!flip && s_presentedFrame) releaseUnusedPresentedFrame("the device goes full screen");
                deviceLostHandlers();
                HRESULT hr = resetWithRetry();
                if (FAILED(hr))
                {
                    const HRESULT first = hr;
                    report("ResetEx to the %s mode failed %d: back to the %s mode", wantWindowed ? "windowed" : "full screen",
                           static_cast<int>(static_cast<unsigned>(first) & 0xffffu), oldWindowed ? "windowed" : "full screen");
                    windowed = oldWindowed;
                    preparePresentParameters();
                    hr = resetWithRetry();
                    if (FAILED(hr) && !windowed)
                    {
                        report("ResetEx to the full screen mode failed %d: windowed", static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                        windowed = true;
                        preparePresentParameters();
                        hr = resetWithRetry();
                    }
                    if (FAILED(hr))
                        svc.fatal("Reset failed in setWindowedMode %d %d", static_cast<unsigned>(first) & 0xffffu, static_cast<unsigned>(hr) & 0xffffu);
                    switchFailed = true;
                }
                restoreDefaultResourcesIfReleased();
                positionWindow();
                if (windowed)
                    RedrawWindow(nullptr, nullptr, nullptr, 0x81);           // RDW_INVALIDATE | RDW_ALLCHILDREN
                deviceRestoredHandlers();
            }
            // the v1.0 check: a desktop the windowed device cannot use sends it to full screen (once: a full screen switch that failed is not retried here)
            if (!switchFailed && s_modeSwitchDepth == 0 && !desktopCompatible())
            {
                ++s_modeSwitchDepth;
                setWindowedModeImpl(false, false);
                --s_modeSwitchDepth;
            }
            windowedModeChanged(windowed);
        }

        // resize on the 9Ex device
        void resize(int width, int height)
        {
            deviceLostHandlers();
            screenWidth = width;
            presentParameters.BackBufferWidth = static_cast<UINT>(width);
            screenHeight = height;
            presentParameters.BackBufferHeight = static_cast<UINT>(height);
            const HRESULT hr = resetWithRetry();
            if (FAILED(hr)) fatalHr("Reset failed in resize %d", hr);
            restoreDefaultResourcesIfReleased();
            deviceRestoredHandlers();
        }

        // present on the 9Ex device
        bool present(bool windowedPresent, HWND hwnd, int width, int height)
        {
            if (displayModeChangedFlag)
            {
                if (desktopCompatible()) return false;
                setWindowedModeImpl(false, false);
                return false;
            }
            HRESULT hr;
            if (flip && windowed)
            {
                if (windowedPresent && hwnd && hwnd != window)
                {
                    // Gl_api::presentToWindow into another window: a flip model swap chain only presents into its own window (SwgClient never asks for it)
                    if (!s_presentToWindowReported)
                    {
                        s_presentToWindowReported = true;
                        svc.reportPrintf("UNIMPLEMENTED Direct3d9 [ClientImprovements] d3d9Ex: presentToWindow into another window with the flip model swap chain (set d3d9ExFlipModel=0)\n");
                    }
                    return false;
                }
                // The frame a screen shot after this Present shows.  Only for a window the player sees: Print Screen needs one, and the automated runs (a
                // hidden window: --smoke and the replays set screenShotBackBuffer=1 for their own shots, taken while the frame is drawn) present without the copy.
                // A minimised window is not seen either; the copy of a window that no longer needs it is freed (made again when it does)
                // (while the HDR output presents, the frame base still holds the presented frame and the shot reads it: no copy, Direct3d9Hdr.h)
                if (config.screenShotBackBuffer && IsWindowVisible(window) && !IsIconic(window) && !Hdr::presenting()) keepFrameForScreenShot();
                else releaseUnusedPresentedFrame("the window is hidden or minimised");
                hr = device->Present(nullptr, nullptr, nullptr, nullptr);
            }
            else
            {
                // a full screen or copy swap chain keeps the presented frame in its own back buffer: the flip model's copy is not used
                if (s_presentedFrame) releaseUnusedPresentedFrame(windowed ? "the swap chain presents by copy" : "the device is full screen");
                RECT source = { 0, 0, width, height };
                const RECT *sourcePointer = nullptr;
                if (windowedPresent) sourcePointer = &source;
                else hwnd = nullptr;
                hr = device->Present(sourcePointer, nullptr, hwnd, nullptr);
            }
            ++s_presents;
            if (hr == S_PRESENT_MODE_CHANGED)
            {
                ++s_modeChanged;
                if (s_settings.keepSwapChain)
                {
                    // the frame was presented (a success code); the swap chain is reset only when the mode it depends on really changed
                    const DWORD tick = GetTickCount();
                    if (s_modeCheckValid && tick - s_modeCheckTick < kModeCheckMs)
                    {
                        ++s_modeChangedKept;                     // the same answer as a moment ago (the result repeats on every frame until a reset)
                        s_betweenPresentAndBeginScene = true;
                        deviceWasReset = false;
                        return true;
                    }
                    D3DDISPLAYMODEEX now;
                    LARGE_INTEGER frequency, readStart, readEnd;
                    QueryPerformanceFrequency(&frequency);
                    QueryPerformanceCounter(&readStart);
                    const bool known = adapterMode(now);
                    QueryPerformanceCounter(&readEnd);
                    const double readMs = static_cast<double>(readEnd.QuadPart - readStart.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
                    ++s_modeReads;
                    if (readMs > s_longestModeReadMs) s_longestModeReadMs = readMs;
                    const char *reason = modeChangeNeedsReset(now, known);
                    const double seconds = static_cast<double>(tick - s_deviceCreatedTick) / 1000.0;
                    if (!reason)
                    {
                        s_modeCheckValid = true;
                        s_modeCheckTick = tick;
                        ++s_modeChangedKept;
                        const int answer = known ? 1 : 0;        // 0: no display, 1: the mode is the swap chain's (a report when the answer changes)
                        const bool answerChanged = answer != s_lastKeptAnswer;
                        s_lastKeptAnswer = answer;
                        if (s_modeChangedKept <= 4 || answerChanged || s_modeChangedKept % 1000 == 0)
                        {
                            char what[160];
                            if (known)
                                _snprintf(what, sizeof(what) - 1, "the display mode the swap chain was made for has not changed (%ux%u %u Hz format %d)", now.Width, now.Height,
                                          now.RefreshRate, static_cast<int>(now.Format));
                            else
                                _snprintf(what, sizeof(what) - 1, "the display mode cannot be read (no display: nothing to reset to)");
                            what[sizeof(what) - 1] = 0;
                            report("Present returned %d (S_PRESENT_MODE_CHANGED #%u, present %u, %.1f s after the device was created, window %s): %s: no ResetEx, the frame was "
                                   "presented", static_cast<int>(static_cast<unsigned>(hr) & 0xffffu), s_modeChanged, s_presents, seconds,
                                   IsWindowVisible(window) ? (IsIconic(window) ? "minimised" : "visible") : "hidden", what);
                        }
                        s_betweenPresentAndBeginScene = true;
                        deviceWasReset = false;
                        return true;
                    }
                    report("Present returned %d (S_PRESENT_MODE_CHANGED #%u, present %u, %.1f s after the device was created): %s (now %ux%u %u Hz format %d, the swap chain "
                           "was made for %ux%u %u Hz format %d)", static_cast<int>(static_cast<unsigned>(hr) & 0xffffu), s_modeChanged, s_presents, seconds, reason,
                           now.Width, now.Height, now.RefreshRate, static_cast<int>(now.Format), s_swapChainMode.Width, s_swapChainMode.Height, s_swapChainMode.RefreshRate,
                           static_cast<int>(s_swapChainMode.Format));
                }
                ++s_modeChangedResets;
                resetSameMode(hr);
                return false;
            }
            if (hr == D3DERR_DEVICEHUNG || hr == D3DERR_DRIVERINTERNALERROR)
            {
                recoverDevice(hr);
                return false;
            }
            if (hr == D3DERR_DEVICELOST)
            {
                // as v1.0: wait while the device cannot be reset, reset it when it can
                const HRESULT state = deviceEx()->CheckDeviceState(window);
                if (state == D3DERR_DEVICELOST)
                {
                    Sleep(50);
                    return false;
                }
                if (state == D3DERR_DEVICEREMOVED)
                    fatalHr("Direct3D 9Ex device removed %d", state);
                if (state == D3DERR_DEVICEHUNG) recoverDevice(state);
                else resetSameMode(hr);
                return false;
            }
            if (hr == D3DERR_DEVICEREMOVED)
                fatalHr("Direct3D 9Ex device removed %d", hr);   // the driver was stopped, updated or the adapter removed: the device cannot come back
            if (FAILED(hr))
                fatalHr("Present failed %d", hr);
            s_betweenPresentAndBeginScene = true;
            deviceWasReset = false;                          // S_OK, S_PRESENT_OCCLUDED (minimised, hidden or covered): the frame is done
            return true;
        }

        HRESULT resetForHdr() { return resetWithRetry(); }
        void restoreAfterReset() { restoreDefaultResourcesIfReleased(); }

        IDirect3DSurface9 *readableBackBuffer()
        {
            IDirect3DSurface9 *back = nullptr, *copy = nullptr;
            if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back) return nullptr;
            D3DSURFACE_DESC desc;
            back->GetDesc(&desc);
            if (SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr)) && copy)
            {
                if (FAILED(device->GetRenderTargetData(back, copy)))
                {
                    copy->Release();
                    copy = nullptr;
                }
            }
            back->Release();
            return copy;
        }

        // presented frame and video memory -------------------------------------------------------------------------------------------------------------------------------------------
        void beginScene() { s_betweenPresentAndBeginScene = false; }

        bool shotShowsPresentedFrame() { return flip && config.screenShotBackBuffer && s_betweenPresentAndBeginScene && s_presentedFrameValid; }

        IDirect3DSurface9 *presentedFrame()
        {
            if (!s_presentedFrame || !s_presentedFrameValid) return nullptr;
            D3DSURFACE_DESC desc;
            s_presentedFrame->GetDesc(&desc);
            IDirect3DSurface9 *copy = nullptr;
            if (FAILED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr)) || !copy) return nullptr;
            if (FAILED(device->GetRenderTargetData(s_presentedFrame, copy)))
            {
                copy->Release();
                return nullptr;
            }
            return copy;
        }

        // The video memory size install reports (Gl_api::getVideoMemoryInMegabytes, the 32 / 64 MB resolution limits, the dynamic vertex buffer size) without a
        // DirectDraw object.  The original asks DirectDraw (DDCAPS::dwVidMemTotal of the primary display driver).  On Windows 10 / 11 ddraw.dll takes that from
        // the kernel's segment sizes of the adapter (D3DKMTQueryAdapterInfo KMTQAITYPE_GETSEGMENTSIZE: dedicated video + dedicated system + shared system memory)
        // and caps the sum below 4 GB for a 32-bit process; DXGI's adapter description of a 32-bit process carries the same three numbers after the same cap
        // (for example 0xC0000000 + 0 + 0x3FFF0000 = DirectDraw's 0xFFFF0000 on a 12 GB card).  The primary display
        // driver is Direct3D adapter 0 (D3DADAPTER_DEFAULT); it is found in DXGI by its LUID.
        //
        // Why: DirectDrawCreate makes ddraw.dll create a kernel device and register a D3DKMT trim notification callback for it (DDRAW.dll+0x12700 on Windows
        // 11 24H2, called on a dxcore.dll thread pool thread).  Release unregisters it -- except for an object made while the display is gone (a monitor in
        // standby; DirectDraw then reports 0 MB): that registration stays, and the next trim notification calls ddraw's callback for the released object, which
        // calls through its cleared driver function at +0x7f0: EIP 0 with DDRAW.dll+0x12748 on the stack (reproduced by
        // w32_02_device_test --stress-seconds and --reproduce-ddraw-crash).  The original plugin makes the same query: v1.0 has the same crash.
        bool videoMemoryWithoutDirectDraw(int *megabytes)
        {
            if (!active || !s_settings.noDirectDraw || !megabytes) return false;
            // While the display is gone (a monitor in standby) Direct3D's adapter 0 has no LUID (0:0): DXGI's first adapter is then taken -- the adapter
            // of the primary output, or the first one when there is no output.  DirectDraw is never asked on this path: an object it made in that state is the
            // one whose trim notification stays registered after the Release (w32_02_device_test --stress-seconds).
            LUID luid = {};
            const bool haveLuid = SUCCEEDED(s_d3dEx->GetAdapterLUID(D3DADAPTER_DEFAULT, &luid)) && (luid.LowPart || luid.HighPart);
            // dxgi.dll is loaded by d3d9.dll on Windows 10 / 11 already; this reference is never released (no module of this process is unloaded under a callback)
            typedef HRESULT (WINAPI *CreateFactoryFunction)(REFIID, void **);
            const HMODULE dxgi = LoadLibraryA("dxgi.dll");
            const CreateFactoryFunction createFactory = dxgi ? reinterpret_cast<CreateFactoryFunction>(reinterpret_cast<void *>(GetProcAddress(dxgi, "CreateDXGIFactory1"))) : nullptr;
            IDXGIFactory1 *factory = nullptr;
            if (!createFactory || FAILED(createFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))) || !factory)
            {
                reportLater("d3d9ExNoDirectDraw: no DXGI factory: the video memory stays %d MB (as v1.0 when DirectDraw cannot report it)", *megabytes);
                return true;
            }
            bool found = false, first = false;
            DXGI_ADAPTER_DESC1 desc = {};
            IDXGIAdapter1 *adapter = nullptr;
            for (UINT i = 0; !found && SUCCEEDED(factory->EnumAdapters1(i, &adapter)) && adapter; ++i)
            {
                DXGI_ADAPTER_DESC1 d = {};
                if (SUCCEEDED(adapter->GetDesc1(&d)))
                {
                    if (haveLuid && d.AdapterLuid.LowPart == luid.LowPart && d.AdapterLuid.HighPart == luid.HighPart)
                    {
                        desc = d;
                        found = true;
                    }
                    else if (i == 0)
                    {
                        desc = d;
                        first = true;
                    }
                }
                adapter->Release();
                adapter = nullptr;
            }
            factory->Release();
            if (!found && !first)
            {
                reportLater("d3d9ExNoDirectDraw: DXGI lists no adapter: the video memory stays %d MB (as v1.0 when DirectDraw cannot report it)", *megabytes);
                return true;
            }
            if (!found)
                reportLater("d3d9ExNoDirectDraw: Direct3D's adapter %s (LUID %08lx:%08lx): DXGI's first adapter", haveLuid ? "is not listed by DXGI" : "has no LUID (no display?)",
                       static_cast<unsigned long>(luid.HighPart), static_cast<unsigned long>(luid.LowPart));
            unsigned long long bytes = static_cast<unsigned long long>(desc.DedicatedVideoMemory) + static_cast<unsigned long long>(desc.DedicatedSystemMemory) +
                                       static_cast<unsigned long long>(desc.SharedSystemMemory);
            if (bytes > 0xFFFFFFFFull) bytes = 0xFFFFFFFFull;                   // DDCAPS::dwVidMemTotal is a DWORD
            *megabytes = static_cast<int>(static_cast<unsigned>(bytes >> 20));
            reportLater("video memory %d MB from DXGI (%u + %u + %u MB of adapter %08lx:%08lx), no DirectDraw object ([ClientImprovements] d3d9ExNoDirectDraw)", *megabytes,
                   static_cast<unsigned>(desc.DedicatedVideoMemory >> 20), static_cast<unsigned>(desc.DedicatedSystemMemory >> 20),
                   static_cast<unsigned>(desc.SharedSystemMemory >> 20), static_cast<unsigned long>(desc.AdapterLuid.HighPart),
                   static_cast<unsigned long>(desc.AdapterLuid.LowPart));
            return true;
        }

        int frameLatency(int *configured, int *driverDefault, unsigned *restoredAfterReset)
        {
            if (configured) *configured = active ? s_settings.maxFrameLatency : 0;
            if (driverDefault) *driverDefault = active && s_driverFrameLatencyKnown ? static_cast<int>(s_driverFrameLatency) : -1;
            if (restoredAfterReset) *restoredAfterReset = s_frameLatencyRestored;
            return active ? s_frameLatencySet : 0;
        }

        void presentStatistics(unsigned *modeChanged, unsigned *resets, unsigned *kept, unsigned *presents)
        {
            if (modeChanged) *modeChanged = s_modeChanged;
            if (resets) *resets = s_modeChangedResets;
            if (kept) *kept = s_modeChangedKept;
            if (presents) *presents = s_presents;
        }

        ::StaticVertexBufferGraphicsData *createStaticVertexBufferData(const void *engineBuffer) { return new StaticVertexBufferDataEx(engineBuffer); }
        ::StaticIndexBufferGraphicsData *createStaticIndexBufferData(const void *engineBuffer) { return new StaticIndexBufferDataEx(engineBuffer); }
        ::TextureGraphicsData *createTextureData(const void *engineTexture, const int *formats, int numberOfFormats) { return new TextureDataEx(engineTexture, formats, numberOfFormats); }

        // All textures of a 9Ex device are TextureDataEx; +0x10 (the heap copy) is NULL for a render target.  (The test fixtures that hand the plugin a
        // graphics data image of their own have zeros there: they get the v1.0 behaviour.)
        static TextureDataEx *exTexture(const void *textureData)
        {
            if (!textureData || !*reinterpret_cast<void *const *>(static_cast<const char *>(textureData) + DataLayout::textureExCopy)) return nullptr;   // +0x10
            return const_cast<TextureDataEx *>(static_cast<const TextureDataEx *>(textureData));
        }

        IDirect3DBaseTexture9 *materializeTexture(const void *textureData)
        {
            TextureDataEx *texture = exTexture(textureData);
            return texture ? texture->materialize() : nullptr;
        }

        HRESULT renderTargetDestination(const void *engineTexture, int cubeFace, int mipmapLevel, IDirect3DSurface9 **surface)
        {
            TextureDataEx *texture = exTexture(textureGraphicsData(engineTexture));
            s_destinationTexture = nullptr;
            if (!texture) return D3DERR_INVALIDCALL;
            const HRESULT hr = texture->copySurface(cubeFace == 6 ? 0 : cubeFace, mipmapLevel, D3DPOOL_SCRATCH, surface);
            if (SUCCEEDED(hr))
            {
                s_destinationTexture = engineTexture;
                s_destinationFace = cubeFace == 6 ? 0 : cubeFace;
                s_destinationLevel = mipmapLevel;
                s_destinationSurface = *surface;
            }
            return hr;
        }

        void commitRenderTargetDestination(const RECT &rect)
        {
            if (!s_destinationTexture) return;
            if (TextureDataEx *texture = exTexture(textureGraphicsData(s_destinationTexture)))
            {
                texture->storeSurface(s_destinationFace, s_destinationLevel, s_destinationSurface, rect);
                texture->upload(s_destinationFace, s_destinationLevel, rect);
            }
            s_destinationTexture = nullptr;
            s_destinationSurface = nullptr;
        }

        IDirect3DSurface9 *cursorSurface(const void *engineTexture)
        {
            TextureDataEx *texture = exTexture(textureGraphicsData(engineTexture));
            IDirect3DSurface9 *surface = nullptr;
            if (texture && FAILED(texture->copySurface(0, 0, D3DPOOL_SYSTEMMEM, &surface)))
            {
                surface = nullptr;
                texture->materialize();                      // the caller's v1.0 GetSurfaceLevel needs the device texture (a cursor texture is never bound)
            }
            return surface;
        }

        int deviceInfo(char *text, int size)
        {
            const int flags = (active ? 1 : 0) | (active && flip ? 2 : 0) | (s_settings.enabled && s_settings.d3d9Ex ? 4 : 0);
            if (text && size > 0)
            {
                if (active)
                {
                    char how[128];
                    if (flip) _snprintf(how, sizeof(how) - 1, "flip model presentation (D3DSWAPEFFECT_FLIPEX, 2 back buffers)");
                    else if (!windowed) _snprintf(how, sizeof(how) - 1, "full screen (D3DSWAPEFFECT_DISCARD)");
                    else if (s_flipRefused) _snprintf(how, sizeof(how) - 1, "copy presentation (CreateDeviceEx refused the flip model: %d)", static_cast<int>(static_cast<unsigned>(s_flipRefusal) & 0xffffu));
                    else _snprintf(how, sizeof(how) - 1, "copy presentation ([ClientImprovements] d3d9ExFlipModel=0)");
                    how[sizeof(how) - 1] = 0;
                    _snprintf(text, static_cast<size_t>(size) - 1, "Direct3D 9Ex device, %s", how);
                }
                else
                    _snprintf(text, static_cast<size_t>(size) - 1, "%s", s_reason);
                text[size - 1] = 0;
            }
            return flags;
        }
    }
}
