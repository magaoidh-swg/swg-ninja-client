// mock_d3d9.cpp -- hand-written behaviour of the tracing Direct3D 9 mock (generated skeleton: mock_d3d9_generated.h).
#include "mock_d3d9.h"
#include "mock_d3d9_generated.h"
#include "mock_d3d9ex_generated.h"
#include "../../src/client/graphics/Direct3d9/DxvkExtensions.h"   // DXVK's extension interfaces (MockConfig::dxvkExtensions)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

// ---------------------------------------------------------------------------------------------------------------- trace
namespace
{
    std::vector<std::string> s_lines;
    std::map<const void *, std::pair<int, const char *>> s_objects;
    std::map<std::string, int> s_counts;
    int s_nextId = 1;
    bool s_enabled = true;
    int s_live = 0;
    IDirect3DDevice9 *s_lastDevice = nullptr;
    int s_exDevicesAlive = 0;                         // while a Direct3D 9Ex mock device lives, D3DPOOL_DEFAULT textures cannot be locked (as on a real device)
    MockDxvkState s_dxvkState;                        // the DXVK extension state (MockConfig::dxvkExtensions)
}
const MockDxvkState &mockDxvkState() { return s_dxvkState; }

namespace MockTrace
{
    void clear() { s_lines.clear(); s_counts.clear(); s_nextId = 1; s_dxvkState = MockDxvkState(); }
    const std::vector<std::string> &lines() { return s_lines; }
    void add(const std::string &line) { if (s_enabled) { s_lines.push_back(line); static const bool live = getenv("D3D9_TRACE_LIVE") != nullptr; if (live) puts(line.c_str()); } }
    void enable(bool on) { s_enabled = on; }
    bool enabled() { return s_enabled; }
    int idOf(const void *p) { auto it = s_objects.find(p); return it == s_objects.end() ? 0 : it->second.first; }
    const char *kindOf(const void *p) { auto it = s_objects.find(p); return it == s_objects.end() ? "?" : it->second.second; }
    int liveObjects() { return s_live; }
    std::string liveSummary()
    {
        std::map<std::string, int> kinds;
        for (auto it = s_objects.begin(); it != s_objects.end(); ++it) ++kinds[it->second.second];
        std::string text;
        for (auto it = kinds.begin(); it != kinds.end(); ++it) text += (text.empty() ? "" : ", ") + it->first + " x" + std::to_string(it->second);
        return text;
    }
}

int mockCallCount(const std::string &method) { auto it = s_counts.find(method); return it == s_counts.end() ? 0 : it->second; }
IDirect3DDevice9 *mockLastDevice() { return s_lastDevice; }

void MockObject::mockRegister(void *self)
{
    mockSelf = self;
    mockId = s_nextId++;
    s_objects[self] = std::make_pair(mockId, mockKind);
    ++s_live;
}
void MockObject::mockUnregister()
{
    if (mockSelf) { s_objects.erase(mockSelf); mockSelf = nullptr; --s_live; }
}
ULONG MockObject::mockAddRef()
{
    ++mockRefs;
    MockTrace::add(std::string(mockKind) + "#" + std::to_string(mockId) + ".AddRef");
    return (ULONG)mockRefs;
}
ULONG MockObject::mockRelease()
{
    --mockRefs;
    MockTrace::add(std::string(mockKind) + "#" + std::to_string(mockId) + ".Release");
    const ULONG r = (ULONG)mockRefs;
    if (mockRefs == 0) { onFinalRelease(); delete this; }
    return r;
}

Tracer::Tracer(MockObject *self, const char *method)
{
    const char *dot = strchr(method, '.');
    char b[96];
    sprintf(b, "%s#%d.%s", self->mockKind, self->mockId, dot ? dot + 1 : method);
    m_name = b;
    ++s_counts[method];
}
void Tracer::done() { MockTrace::add(m_name + "(" + m_text + ")"); }
void Tracer::ptr(const void *p)
{
    sep();
    if (!p) { m_text += "null"; return; }
    const int id = MockTrace::idOf(p);
    if (id) { m_text += std::string(MockTrace::kindOf(p)) + "#" + std::to_string(id); return; }
    m_text += "ptr";
}
void Tracer::a(const D3DVIEWPORT9 *p)
{
    sep(); char b[160];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "vp{%lu,%lu,%lu,%lu,%.9g,%.9g}", p->X, p->Y, p->Width, p->Height, p->MinZ, p->MaxZ); m_text += b;
}
void Tracer::a(const D3DMATRIX *p)
{
    sep(); char b[40];
    if (!p) { m_text += "null"; return; }
    m_text += "m{";
    for (int i = 0; i < 16; ++i) { sprintf(b, "%s%.9g", i ? "," : "", (&p->_11)[i]); m_text += b; }
    m_text += "}";
}
void Tracer::a(const RECT *p)
{
    sep(); char b[96];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "rect{%ld,%ld,%ld,%ld}", p->left, p->top, p->right, p->bottom); m_text += b;
}
void Tracer::a(const POINT *p)
{
    sep(); char b[64];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "pt{%ld,%ld}", p->x, p->y); m_text += b;
}
void Tracer::a(const D3DPRESENT_PARAMETERS *p)
{
    sep(); char b[400];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "pp{%ux%u,fmt%d,n%u,ms%d/%lu,swap%d,hwnd%p,win%d,ads%d,dsf%d,flags%lu,hz%u,int%u}", p->BackBufferWidth, p->BackBufferHeight,
            (int)p->BackBufferFormat, p->BackBufferCount, (int)p->MultiSampleType, p->MultiSampleQuality, (int)p->SwapEffect,
            (void *)p->hDeviceWindow, p->Windowed, p->EnableAutoDepthStencil, (int)p->AutoDepthStencilFormat, p->Flags,
            p->FullScreen_RefreshRateInHz, p->PresentationInterval);
    m_text += b;
}
void Tracer::a(const D3DLIGHT9 *p)
{
    sep(); char b[300];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "light{t%d,d%.9g,%.9g,%.9g,%.9g}", (int)p->Type, p->Diffuse.r, p->Diffuse.g, p->Diffuse.b, p->Diffuse.a); m_text += b;
}
void Tracer::a(const D3DMATERIAL9 *p)
{
    sep(); char b[300];
    if (!p) { m_text += "null"; return; }
    sprintf(b, "mat{d%.9g,%.9g,%.9g,%.9g}", p->Diffuse.r, p->Diffuse.g, p->Diffuse.b, p->Diffuse.a); m_text += b;
}
void Tracer::a(const D3DGAMMARAMP *p)
{
    sep(); char b[96];
    if (!p) { m_text += "null"; return; }
    unsigned h = 2166136261u;
    for (int i = 0; i < 256; ++i)
    {
        h = (h ^ p->red[i]) * 16777619u; h = (h ^ p->green[i]) * 16777619u; h = (h ^ p->blue[i]) * 16777619u;
    }
    sprintf(b, "gamma{%04x,%04x,%04x..%04x,hash%08x}", p->red[0], p->red[1], p->red[2], p->red[255], h); m_text += b;
}
void Tracer::floats4(const float *p, UINT count)
{
    sep(); char b[40];
    if (!p) { m_text += "null"; return; }
    m_text += "f4{";
    for (UINT i = 0; i < count * 4; ++i) { sprintf(b, "%s%.9g", i ? "," : "", p[i]); m_text += b; }
    m_text += "}";
}
void Tracer::shaderTokens(const DWORD *p)
{
    sep(); char b[64];
    if (!p) { m_text += "null"; return; }
    unsigned h = 2166136261u, n = 0;
    while (n < 65536) { h = (h ^ p[n]) * 16777619u; ++n; if (p[n - 1] == 0x0000FFFFu) break; }
    sprintf(b, "tokens{n%u,hash%08x,ver%08lx}", n, h, p[0]); m_text += b;
}
void Tracer::vertexElements(const D3DVERTEXELEMENT9 *p)
{
    sep(); char b[64];
    if (!p) { m_text += "null"; return; }
    m_text += "decl{";
    for (int i = 0; i < 64; ++i)
    {
        if (p[i].Stream == 0xFF) break;
        sprintf(b, "%s%u:%u:%u:%u:%u:%u", i ? "," : "", p[i].Stream, p[i].Offset, p[i].Type, p[i].Method, p[i].Usage, p[i].UsageIndex);
        m_text += b;
    }
    m_text += "}";
}

// ---------------------------------------------------------------------------------------------------------------- config
MockConfig g_mockConfig;
MockConfig::MockConfig() { resetToDefaults(); }
void MockConfig::resetToDefaults()
{
    memset(&caps, 0, sizeof(caps));
    caps.DeviceType = D3DDEVTYPE_HAL;
    caps.AdapterOrdinal = 0;
    caps.Caps2 = 0;
    caps.CursorCaps = D3DCURSORCAPS_COLOR;
    caps.DevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_PUREDEVICE | D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY;
    caps.DevCaps2 = D3DDEVCAPS2_STREAMOFFSET;
    caps.RasterCaps = D3DPRASTERCAPS_SCISSORTEST;
    caps.CubeTextureFilterCaps = 0x30000;
    caps.StencilCaps = D3DSTENCILCAPS_TWOSIDED;
    caps.MaxTextureWidth = caps.MaxTextureHeight = 4096;
    caps.MaxStreams = 16;
    caps.MaxSimultaneousTextures = 8;
    caps.VertexShaderVersion = D3DVS_VERSION(2, 0);
    caps.PixelShaderVersion = D3DPS_VERSION(2, 0);
    caps.MaxVertexShaderConst = 256;
    caps.MaxPrimitiveCount = 0xFFFFF;
    caps.MaxVertexIndex = 0xFFFFF;
    caps.NumSimultaneousRTs = 4;
    presentResults.clear(); testCooperativeLevelResults.clear(); resetResults.clear(); getRenderTargetDataResults.clear();
    unsupportedFormats.clear(); unsupportedDepthStencil.clear();
    adapterWidth = 1920; adapterHeight = 1080; adapterCount = 1; availableTextureMem = 0x10000000u; failCreateDevice = false;
    createDeviceFailures = 0; driverVersion = 0x0006000E000A0A8Bull; videoMemoryBytes = 0;
    realSurfaces = false;
    exAvailable = false; exRefuseFlip = false; checkDeviceStateResults.clear();
    adapterFormat = D3DFMT_X8R8G8B8; adapterRefreshRate = 60; adapterLuid.LowPart = 0; adapterLuid.HighPart = 0;
    adapterModeResult = D3D_OK; exModelsDisplayMode = false;
    exDefaultFrameLatency = 3; setMaximumFrameLatencyResult = D3D_OK; exResetKeepsFrameLatency = true;
    exGoneObjects = 0; exCreateDeviceExFailures = 0;
    defaultPoolAliveAtReset.clear(); defaultPoolAtResetSummary.clear();
    maxMultiSamples = 16;
    vendorId = 0x10DE;
    trackRenderTarget0 = false;
    answerStateGets = false;
    dxvkExtensions = false;
    dxvkObject = false;
    dxvkColorSpaces = { 0, 1000104002, 1000104008 };
    dxvkF16ResetFailures = 0;
    dxvkSetColorSpaceResult = D3D_OK;
    failTextureWidth = failTextureHeight = 0; failTextureCount = 0;
}

// the D3DPOOL_DEFAULT objects alive (MockConfig::defaultPoolAliveAtReset)
namespace
{
    std::map<const void *, std::string> s_defaultLive;
    int s_leakedLevelReferences = 0;
    void noteDefault(const void *object, D3DPOOL pool, const char *kind, UINT w, UINT h, int format)
    {
        if (pool != D3DPOOL_DEFAULT) return;
        char text[96];
        sprintf(text, "%s %ux%u format %d", kind, w, h, format);
        s_defaultLive[object] = text;
    }
    void forgetDefault(const void *object) { s_defaultLive.erase(object); }
}
int mockDefaultPoolLive() { return (int)s_defaultLive.size(); }
std::string mockDefaultPoolSummary()
{
    std::map<std::string, int> kinds;
    for (const auto &e : s_defaultLive) ++kinds[e.second];
    std::string text;
    for (const auto &k : kinds) text += (text.empty() ? "" : ", ") + k.first + " x" + std::to_string(k.second);
    return text.empty() ? std::string("none") : text;
}
int mockLeakedLevelReferences() { return s_leakedLevelReferences; }
static void noteReset()
{
    g_mockConfig.defaultPoolAliveAtReset.push_back(mockDefaultPoolLive());
    g_mockConfig.defaultPoolAtResetSummary.push_back(mockDefaultPoolSummary());
}

namespace
{
    HRESULT popResult(std::vector<HRESULT> &q)
    {
        if (q.empty()) return D3D_OK;
        const HRESULT r = q.front();
        q.erase(q.begin());
        return r;
    }

    UINT bytesPerPixel(D3DFORMAT f)
    {
        switch (f)
        {
            case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_D24S8: case D3DFMT_D24X8: case D3DFMT_D32: return 4;
            case D3DFMT_R5G6B5: case D3DFMT_A1R5G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_D16: return 2;
            case D3DFMT_A8: case D3DFMT_L8: return 1;
            default: return 4;
        }
    }
}

// ------------------------------------------------------------------------------------------------------- mock resources
static HRESULT mockGetDevice(IDirect3DDevice9 **pp)
{
    *pp = s_lastDevice;
    if (s_lastDevice) s_lastDevice->AddRef();
    return s_lastDevice ? D3D_OK : D3DERR_INVALIDCALL;
}

class MockSurface : public GenDirect3DSurface9
{
public:
    MockSurface(UINT w, UINT h, D3DFORMAT f, D3DPOOL pool, DWORD usage)
        : m_w(w), m_h(h), m_f(f), m_pool(pool), m_usage(usage), m_data((size_t)std::max<UINT>(w, 1) * std::max<UINT>(h, 1) * 4, 0)
    {
        noteDefault(this, pool, (usage & D3DUSAGE_DEPTHSTENCIL) ? "depth-stencil surface" : "surface", w, h, (int)f);
        if (g_mockConfig.realSurfaces)
        {
            // a colour pattern that depends only on the size and the format: gradients plus a little noise, so that every conversion has something to work on
            uint32_t seed = w * 2654435761u + h * 40503u + (uint32_t)f * 97u + 12345u;
            const UINT bpp = bytesPerPixel(f);
            for (UINT y = 0; y < h; ++y)
                for (UINT x = 0; x < w; ++x)
                {
                    seed = seed * 1664525u + 1013904223u;
                    const uint32_t noise = (seed >> 16) & 15;
                    const uint32_t r = (x * 255 / std::max<UINT>(w, 1)) ^ noise, g = (y * 255 / std::max<UINT>(h, 1)) + noise, b = ((x + y) * 3 + (seed >> 24)) & 255, a = 255 - ((x ^ y) & 127);
                    const uint32_t v = (a << 24) | ((r & 255) << 16) | ((g & 255) << 8) | b;
                    memcpy(&m_data[((size_t)y * w + x) * bpp], &v, bpp > 4 ? 4 : bpp);
                }
        }
    }
    ~MockSurface() override { forgetDefault(this); }
    void markOwned() { forgetDefault(this); }                           // a level surface of a texture: counted with the texture
    unsigned char *rawData() { return m_data.data(); }
    size_t rawSize() const { return m_data.size(); }
    HRESULT impl_GetDesc(D3DSURFACE_DESC *d) override
    {
        d->Format = m_f; d->Type = D3DRTYPE_SURFACE; d->Usage = m_usage; d->Pool = m_pool; d->MultiSampleType = D3DMULTISAMPLE_NONE;
        d->MultiSampleQuality = 0; d->Width = m_w; d->Height = m_h; return D3D_OK;
    }
    void markTextureLevel() { m_textureLevel = true; }
    bool exLockRefused() const { return s_exDevicesAlive > 0 && m_textureLevel && m_pool == D3DPOOL_DEFAULT && !(m_usage & D3DUSAGE_DYNAMIC); }
    UINT width() const { return m_w; }
    UINT height() const { return m_h; }
    D3DFORMAT format() const { return m_f; }
    HRESULT impl_LockRect(D3DLOCKED_RECT *r, const RECT *rect, DWORD) override
    {
        if (exLockRefused()) return D3DERR_INVALIDCALL;                  // a D3DPOOL_DEFAULT texture level cannot be locked (Direct3D 9Ex rule)
        r->Pitch = (INT)(m_w * bytesPerPixel(m_f));
        r->pBits = m_data.data();
        if (g_mockConfig.realSurfaces)
        {
            m_lockRect.left = m_lockRect.top = 0; m_lockRect.right = (LONG)m_w; m_lockRect.bottom = (LONG)m_h;
            if (rect) { m_lockRect = *rect; r->pBits = m_data.data() + (size_t)rect->top * r->Pitch + (size_t)rect->left * bytesPerPixel(m_f); }
        }
        return D3D_OK;
    }
    HRESULT impl_UnlockRect() override
    {
        if (g_mockConfig.realSurfaces)
        {
            // what was locked, as a hash: the data a plugin writes through a lock shows up in the trace
            const UINT bpp = bytesPerPixel(m_f);
            unsigned h = 2166136261u;
            for (LONG y = m_lockRect.top; y < m_lockRect.bottom && (UINT)y < m_h; ++y)
                for (size_t i = 0; i < (size_t)(m_lockRect.right - m_lockRect.left) * bpp; ++i)
                    h = (h ^ m_data[(size_t)y * m_w * bpp + (size_t)m_lockRect.left * bpp + i]) * 16777619u;
            char b[96];
            sprintf(b, "%s#%d.UnlockData(%08x)", mockKind, mockId, h);
            MockTrace::add(b);
        }
        return D3D_OK;
    }
    HRESULT impl_GetDevice(IDirect3DDevice9 **pp) override { return mockGetDevice(pp); }
private:
    UINT m_w, m_h; D3DFORMAT m_f; D3DPOOL m_pool; DWORD m_usage; std::vector<unsigned char> m_data; RECT m_lockRect = {}; bool m_textureLevel = false;
};

class MockTexture : public GenDirect3DTexture9
{
public:
    MockTexture(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool)
        : m_w(w), m_h(h), m_levels(levels ? levels : (g_mockConfig.realSurfaces ? chainLength(w, h) : 1)), m_usage(usage), m_f(f), m_pool(pool)
    { noteDefault(this, pool, (usage & D3DUSAGE_DEPTHSTENCIL) ? "depth texture" : ((usage & D3DUSAGE_RENDERTARGET) ? "render target texture" : "texture"), w, h, (int)f); }
    static UINT chainLength(UINT w, UINT h) { UINT n = 0; for (UINT e = std::max(w, h); e; e >>= 1) ++n; return n ? n : 1; }   // levels == 0: the whole chain down to 1 x 1
    ~MockTexture() override
    {
        forgetDefault(this);
        for (size_t i = 0; i < m_levelSurfaces.size(); ++i)
        {
            if (m_levelSurfaces[i] && m_levelSurfaces[i]->mockRefs > 1) ++s_leakedLevelReferences;   // handed out and never released
            delete m_levelSurfaces[i];
        }
    }
    DWORD impl_GetLevelCount() override { return m_levels; }
    HRESULT impl_GetLevelDesc(UINT level, D3DSURFACE_DESC *d) override
    {
        d->Format = m_f; d->Type = D3DRTYPE_TEXTURE; d->Usage = m_usage; d->Pool = m_pool; d->MultiSampleType = D3DMULTISAMPLE_NONE;
        d->MultiSampleQuality = 0; d->Width = std::max<UINT>(m_w >> level, 1); d->Height = std::max<UINT>(m_h >> level, 1); return D3D_OK;
    }
    HRESULT impl_GetSurfaceLevel(UINT level, IDirect3DSurface9 **out) override
    {
        if (g_mockConfig.realSurfaces)
        {
            if (level >= m_levels) { *out = nullptr; return D3DERR_INVALIDCALL; }
            MockSurface *s = levelSurface(level);
            s->mockRefs++;                                              // handed out (the texture owns the surface; Release traces and counts)
            *out = s;
            return D3D_OK;
        }
        MockSurface *s = new MockSurface(std::max<UINT>(m_w >> level, 1), std::max<UINT>(m_h >> level, 1), m_f, m_pool, m_usage);
        s->markTextureLevel();
        *out = s;
        return D3D_OK;
    }
    HRESULT impl_UnlockRect(UINT level) override { return g_mockConfig.realSurfaces ? levelSurface(level)->impl_UnlockRect() : D3D_OK; }
    HRESULT impl_LockRect(UINT level, D3DLOCKED_RECT *r, const RECT *rect, DWORD flags) override
    {
        if (s_exDevicesAlive > 0 && m_pool == D3DPOOL_DEFAULT && !(m_usage & D3DUSAGE_DYNAMIC)) return D3DERR_INVALIDCALL;   // Direct3D 9Ex rule
        if (g_mockConfig.realSurfaces)
            return levelSurface(level)->impl_LockRect(r, rect, flags);
        const UINT w = std::max<UINT>(m_w >> level, 1), h = std::max<UINT>(m_h >> level, 1);
        if (m_data.size() < (size_t)w * h * 4) m_data.resize((size_t)w * h * 4);
        r->Pitch = (INT)(w * bytesPerPixel(m_f)); r->pBits = m_data.data(); return D3D_OK;
    }
    MockSurface *levelSurface(UINT level)
    {
        if (m_levelSurfaces.size() < m_levels) m_levelSurfaces.resize(m_levels, nullptr);
        if (!m_levelSurfaces[level])
        {
            m_levelSurfaces[level] = new MockSurface(std::max<UINT>(m_w >> level, 1), std::max<UINT>(m_h >> level, 1), m_f, m_pool, m_usage);
            m_levelSurfaces[level]->markTextureLevel();
            m_levelSurfaces[level]->markOwned();
        }
        return m_levelSurfaces[level];
    }
    D3DPOOL pool() const { return m_pool; }
private:
    UINT m_w, m_h, m_levels; DWORD m_usage; D3DFORMAT m_f; D3DPOOL m_pool; std::vector<unsigned char> m_data; std::vector<MockSurface *> m_levelSurfaces;
};

class MockCubeTexture : public GenDirect3DCubeTexture9
{
public:
    MockCubeTexture(UINT edge, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool) : m_edge(edge), m_levels(levels ? levels : 1), m_usage(usage), m_f(f), m_pool(pool)
    { noteDefault(this, pool, "cube texture", edge, edge, (int)f); }
    ~MockCubeTexture() override { forgetDefault(this); }
    DWORD impl_GetLevelCount() override { return m_levels; }
    HRESULT impl_LockRect(D3DCUBEMAP_FACES, UINT level, D3DLOCKED_RECT *r, const RECT *, DWORD) override
    {
        if (s_exDevicesAlive > 0 && m_pool == D3DPOOL_DEFAULT && !(m_usage & D3DUSAGE_DYNAMIC)) return D3DERR_INVALIDCALL;   // Direct3D 9Ex rule
        const UINT e = std::max<UINT>(m_edge >> level, 1);
        if (m_data.size() < (size_t)e * e * 4) m_data.resize((size_t)e * e * 4);
        r->Pitch = (INT)(e * bytesPerPixel(m_f)); r->pBits = m_data.data(); return D3D_OK;
    }
    HRESULT impl_GetCubeMapSurface(D3DCUBEMAP_FACES, UINT level, IDirect3DSurface9 **out) override
    {
        const UINT e = std::max<UINT>(m_edge >> level, 1);
        MockSurface *s = new MockSurface(e, e, m_f, m_pool, m_usage);
        s->markTextureLevel();
        *out = s;
        return D3D_OK;
    }
private:
    UINT m_edge, m_levels; DWORD m_usage; D3DFORMAT m_f; D3DPOOL m_pool; std::vector<unsigned char> m_data;
};

class MockVertexBuffer : public GenDirect3DVertexBuffer9
{
public:
    ~MockVertexBuffer() override { forgetDefault(this); }
    MockVertexBuffer(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool) : m_data(length ? length : 1, 0)
    {
        noteDefault(this, pool, "vertex buffer", length, 1, 0);
        m_desc.Format = D3DFMT_VERTEXDATA; m_desc.Type = D3DRTYPE_VERTEXBUFFER; m_desc.Usage = usage; m_desc.Pool = pool; m_desc.Size = length; m_desc.FVF = fvf;
    }
    HRESULT impl_Lock(UINT offset, UINT, void **pp, DWORD) override { *pp = m_data.data() + std::min<size_t>(offset, m_data.size() - 1); return D3D_OK; }
    HRESULT impl_GetDesc(D3DVERTEXBUFFER_DESC *d) override { *d = m_desc; return D3D_OK; }
private:
    std::vector<unsigned char> m_data; D3DVERTEXBUFFER_DESC m_desc;
};

class MockIndexBuffer : public GenDirect3DIndexBuffer9
{
public:
    ~MockIndexBuffer() override { forgetDefault(this); }
    MockIndexBuffer(UINT length, DWORD usage, D3DFORMAT f, D3DPOOL pool) : m_data(length ? length : 1, 0)
    {
        noteDefault(this, pool, "index buffer", length, 1, (int)f);
        m_desc.Format = f; m_desc.Type = D3DRTYPE_INDEXBUFFER; m_desc.Usage = usage; m_desc.Pool = pool; m_desc.Size = length;
    }
    HRESULT impl_Lock(UINT offset, UINT, void **pp, DWORD) override { *pp = m_data.data() + std::min<size_t>(offset, m_data.size() - 1); return D3D_OK; }
    HRESULT impl_GetDesc(D3DINDEXBUFFER_DESC *d) override { *d = m_desc; return D3D_OK; }
private:
    std::vector<unsigned char> m_data; D3DINDEXBUFFER_DESC m_desc;
};

// ---- DXVK's extension interfaces (MockConfig::dxvkExtensions), as DXVK 3.2 answers them (DxvkExtensions.h says which object answers
// which interface).  The extension objects are mock objects of their own ("VkExtInterface#n", "VkExtSwapchain#n") so their calls are traced like any other.
namespace
{
    bool sameGuid(REFIID a, const GUID &b) { return memcmp(&a, &b, sizeof(GUID)) == 0; }
    bool colorSpaceSupported(int colorSpace) { return g_mockConfig.dxvkColorSpaces.count(colorSpace) != 0; }
    // the next Reset / ResetEx with an A16B16G16R16F back buffer fails (MockConfig::dxvkF16ResetFailures), or the device's formats were not unlocked
    bool refuseBackBuffer(const D3DPRESENT_PARAMETERS *pp, bool formatsUnlocked)
    {
        if (!g_mockConfig.dxvkExtensions || !pp || pp->BackBufferFormat != D3DFMT_A16B16G16R16F) return false;
        if (!formatsUnlocked) return true;
        if (g_mockConfig.dxvkF16ResetFailures < 0) return true;
        if (g_mockConfig.dxvkF16ResetFailures > 0) { --g_mockConfig.dxvkF16ResetFailures; return true; }
        return false;
    }
}

class MockVkExtInterface : public DxvkExt::ID3D9VkExtInterface, public MockObject
{
public:
    explicit MockVkExtInterface(bool *unlocked) : m_unlocked(unlocked)
    {
        mockKind = "VkExtInterface";
        mockRegister(static_cast<void *>(static_cast<DxvkExt::ID3D9VkExtInterface *>(this)));
    }
    ~MockVkExtInterface() override { mockUnregister(); }
    ULONG STDMETHODCALLTYPE AddRef() override { return mockAddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return mockRelease(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **pp) override { if (pp) *pp = nullptr; return E_NOINTERFACE; }
    void STDMETHODCALLTYPE UnlockAdditionalFormats() override
    {
        Tracer t(this, "VkExtInterface.UnlockAdditionalFormats");
        t.done();
        ++s_dxvkState.unlockCalls;
        if (m_unlocked) *m_unlocked = true;
    }
private:
    bool *m_unlocked;   // the object's flag (the object outlives its extension in every use of the plugin)
};

class MockVkExtSwapchain : public DxvkExt::ID3D9VkExtSwapchain, public MockObject
{
public:
    MockVkExtSwapchain()
    {
        mockKind = "VkExtSwapchain";
        mockRegister(static_cast<void *>(static_cast<DxvkExt::ID3D9VkExtSwapchain *>(this)));
    }
    ~MockVkExtSwapchain() override { mockUnregister(); }
    ULONG STDMETHODCALLTYPE AddRef() override { return mockAddRef(); }
    ULONG STDMETHODCALLTYPE Release() override { return mockRelease(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **pp) override { if (pp) *pp = nullptr; return E_NOINTERFACE; }
    BOOL STDMETHODCALLTYPE CheckColorSpaceSupport(DxvkExt::VkColorSpace colorSpace) override
    {
        Tracer t(this, "VkExtSwapchain.CheckColorSpaceSupport");
        t.a(static_cast<int>(colorSpace));
        t.done();
        return colorSpaceSupported(colorSpace) ? TRUE : FALSE;
    }
    HRESULT STDMETHODCALLTYPE SetColorSpace(DxvkExt::VkColorSpace colorSpace) override
    {
        Tracer t(this, "VkExtSwapchain.SetColorSpace");
        t.a(static_cast<int>(colorSpace));
        t.done();
        ++s_dxvkState.setColorSpaceCalls;
        if (!colorSpaceSupported(colorSpace)) return D3DERR_INVALIDCALL;
        if (FAILED(g_mockConfig.dxvkSetColorSpaceResult)) return g_mockConfig.dxvkSetColorSpaceResult;
        s_dxvkState.colorSpace = colorSpace;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE SetHDRMetaData(const DxvkExt::VkHdrMetadata *metadata) override
    {
        Tracer t(this, "VkExtSwapchain.SetHDRMetaData");
        if (!metadata)
        {
            t.a(static_cast<const void *>(nullptr));
            t.done();
            return D3DERR_INVALIDCALL;
        }
        char b[240];
        sprintf(b, "md{sType%u,maxLum%.9g,minLum%.9g,maxCLL%.9g,maxFALL%.9g,R%.4g/%.4g,W%.4g/%.4g}", metadata->sType, metadata->maxLuminance,
                metadata->minLuminance, metadata->maxContentLightLevel, metadata->maxFrameAverageLightLevel, metadata->displayPrimaryRed.x,
                metadata->displayPrimaryRed.y, metadata->whitePoint.x, metadata->whitePoint.y);
        t.a(static_cast<const void *>(nullptr));
        t.done();
        MockTrace::add(std::string("  ") + b);
        ++s_dxvkState.metadataCalls;
        s_dxvkState.maxContentLightLevel = metadata->maxContentLightLevel;
        s_dxvkState.maxFrameAverageLightLevel = metadata->maxFrameAverageLightLevel;
        s_dxvkState.maxLuminance = metadata->maxLuminance;
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentOutputDesc(DxvkExt::OutputMetadata *out) override
    {
        Tracer t(this, "VkExtSwapchain.GetCurrentOutputDesc");
        t.done();
        if (!out) return D3DERR_INVALIDCALL;
        memset(out, 0, sizeof *out);
        out->minLuminance = 0.0005f; out->maxLuminance = 400.0f; out->maxFullFrameLuminance = 254.0f;
        return D3D_OK;
    }
    void STDMETHODCALLTYPE UnlockAdditionalFormats() override { Tracer t(this, "VkExtSwapchain.UnlockAdditionalFormats"); t.done(); }
};

class MockSwapChain : public GenDirect3DSwapChain9
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **pp) override
    {
        if (pp) *pp = nullptr;
        if (!sameGuid(iid, DxvkExt::IID_ID3D9VkExtSwapchain)) return E_NOINTERFACE;
        MockTrace::add(std::string(mockKind) + "#" + std::to_string(mockId) + ".QueryInterface(ID3D9VkExtSwapchain)");
        if (pp) *pp = static_cast<DxvkExt::ID3D9VkExtSwapchain *>(new MockVkExtSwapchain());
        return S_OK;
    }
};

// the device of both Direct3D objects (a template over the generated plain / 9Ex device bases)
template <class Base> class MockDeviceT : public Base
{
public:
    bool m_formatsUnlocked = false;                     // copied from the object when the device was made (as DXVK)
    HRESULT impl_GetSwapChain(UINT index, IDirect3DSwapChain9 **pp) override
    {
        if (!g_mockConfig.dxvkExtensions) return Base::impl_GetSwapChain(index, pp);
        if (!pp || index != 0) return D3DERR_INVALIDCALL;
        *pp = new MockSwapChain();
        return D3D_OK;
    }
    explicit MockDeviceT(IDirect3D9 *d3d, const D3DPRESENT_PARAMETERS &pp) : m_d3d(d3d), m_pp(pp) {}
    HRESULT impl_GetDeviceCaps(D3DCAPS9 *c) override { *c = g_mockConfig.caps; return D3D_OK; }
    UINT impl_GetAvailableTextureMem() override { return g_mockConfig.availableTextureMem; }
    HRESULT impl_TestCooperativeLevel() override { return popResult(g_mockConfig.testCooperativeLevelResults); }
    HRESULT impl_Reset(D3DPRESENT_PARAMETERS *pp) override { if (refuseBackBuffer(pp, m_formatsUnlocked)) return D3DERR_INVALIDCALL; noteReset(); const HRESULT r = popResult(g_mockConfig.resetResults); if (SUCCEEDED(r)) { m_pp = *pp; forgetTarget0(); clearState(); } return r; }
    // MockConfig::answerStateGets: the states set since the device was made or reset, answered by the Get* calls
    HRESULT impl_SetRenderState(D3DRENDERSTATETYPE state, DWORD value) override { if (g_mockConfig.answerStateGets) m_renderStates[state] = value; return D3D_OK; }
    HRESULT impl_GetRenderState(D3DRENDERSTATETYPE state, DWORD *value) override
    {
        if (!g_mockConfig.answerStateGets) return D3D_OK;
        const auto it = m_renderStates.find(state);
        if (!value || it == m_renderStates.end()) return D3DERR_INVALIDCALL;
        *value = it->second;
        return D3D_OK;
    }
    HRESULT impl_SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override
    {
        if (g_mockConfig.answerStateGets) m_samplerStates[(sampler << 8) | static_cast<DWORD>(type)] = value;
        return D3D_OK;
    }
    HRESULT impl_GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD *value) override
    {
        if (!g_mockConfig.answerStateGets) return D3D_OK;
        const auto it = m_samplerStates.find((sampler << 8) | static_cast<DWORD>(type));
        if (!value || it == m_samplerStates.end()) return D3DERR_INVALIDCALL;
        *value = it->second;
        return D3D_OK;
    }
    HRESULT impl_SetTexture(DWORD stage, IDirect3DBaseTexture9 *texture) override { if (g_mockConfig.answerStateGets) hold(m_textures[stage], texture); return D3D_OK; }
    HRESULT impl_GetTexture(DWORD stage, IDirect3DBaseTexture9 **texture) override
    {
        if (!g_mockConfig.answerStateGets) return D3D_OK;
        if (!texture) return D3DERR_INVALIDCALL;
        const auto it = m_textures.find(stage);
        *texture = it == m_textures.end() ? nullptr : it->second;
        if (*texture) (*texture)->AddRef();
        return D3D_OK;
    }
    HRESULT impl_SetVertexShader(IDirect3DVertexShader9 *shader) override { if (g_mockConfig.answerStateGets) hold(m_vertexShader, shader); return D3D_OK; }
    HRESULT impl_GetVertexShader(IDirect3DVertexShader9 **shader) override
    {
        if (!g_mockConfig.answerStateGets) return D3D_OK;
        if (!shader) return D3DERR_INVALIDCALL;
        *shader = m_vertexShader;
        if (*shader) (*shader)->AddRef();
        return D3D_OK;
    }
    HRESULT impl_SetPixelShader(IDirect3DPixelShader9 *shader) override { if (g_mockConfig.answerStateGets) hold(m_pixelShader, shader); return D3D_OK; }
    HRESULT impl_GetPixelShader(IDirect3DPixelShader9 **shader) override
    {
        if (!g_mockConfig.answerStateGets) return D3D_OK;
        if (!shader) return D3DERR_INVALIDCALL;
        *shader = m_pixelShader;
        if (*shader) (*shader)->AddRef();
        return D3D_OK;
    }
    template <class T> static void hold(T *&slot, T *object)
    {
        if (object) object->AddRef();
        if (slot) slot->Release();
        slot = object;
    }
    void clearState()   // a Reset puts every state back to its default; the device lets go of what it held
    {
        m_renderStates.clear();
        m_samplerStates.clear();
        for (auto &t : m_textures)
            if (t.second) t.second->Release();
        m_textures.clear();
        hold(m_vertexShader, static_cast<IDirect3DVertexShader9 *>(nullptr));
        hold(m_pixelShader, static_cast<IDirect3DPixelShader9 *>(nullptr));
    }
    void forgetTarget0() { if (m_target0) { m_target0->Release(); m_target0 = nullptr; } }   // after a Reset the back buffer is a new surface
    HRESULT impl_Present(const RECT *, const RECT *, HWND, const RGNDATA *) override { return popResult(g_mockConfig.presentResults); }
    HRESULT impl_GetRenderTargetData(IDirect3DSurface9 *src, IDirect3DSurface9 *dst) override
    {
        const HRESULT r = popResult(g_mockConfig.getRenderTargetDataResults);
        if (SUCCEEDED(r) && g_mockConfig.realSurfaces && src && dst)
        {
            MockSurface *from = static_cast<MockSurface *>(src), *to = static_cast<MockSurface *>(dst);
            memcpy(to->rawData(), from->rawData(), std::min(from->rawSize(), to->rawSize()));
        }
        return r;
    }
    HRESULT impl_GetDirect3D(IDirect3D9 **pp) override { *pp = m_d3d; m_d3d->AddRef(); return D3D_OK; }
    HRESULT impl_GetRenderTarget(DWORD index, IDirect3DSurface9 **pp) override
    {
        if (g_mockConfig.trackRenderTarget0 && index == 0)
        {
            if (!m_target0)   // the back buffer: one surface until the next Reset; the device's own, so not counted as an application object at a Reset
            {
                MockSurface *const backBuffer = new MockSurface(m_pp.BackBufferWidth, m_pp.BackBufferHeight, m_pp.BackBufferFormat == D3DFMT_UNKNOWN ? D3DFMT_X8R8G8B8 : m_pp.BackBufferFormat, D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET);
                backBuffer->markOwned();
                m_target0 = backBuffer;
            }
            m_target0->AddRef();
            *pp = m_target0;
            return D3D_OK;
        }
        *pp = new MockSurface(m_pp.BackBufferWidth, m_pp.BackBufferHeight, m_pp.BackBufferFormat == D3DFMT_UNKNOWN ? D3DFMT_X8R8G8B8 : m_pp.BackBufferFormat, D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET);
        return D3D_OK;
    }
    HRESULT impl_SetRenderTarget(DWORD index, IDirect3DSurface9 *surface) override
    {
        if (g_mockConfig.trackRenderTarget0 && index == 0)
        {
            if (surface) surface->AddRef();
            if (m_target0) m_target0->Release();
            m_target0 = surface;
        }
        return D3D_OK;
    }
    HRESULT impl_GetDepthStencilSurface(IDirect3DSurface9 **pp) override { *pp = new MockSurface(m_pp.BackBufferWidth, m_pp.BackBufferHeight, m_pp.AutoDepthStencilFormat, D3DPOOL_DEFAULT, D3DUSAGE_DEPTHSTENCIL); return D3D_OK; }
    HRESULT impl_GetBackBuffer(UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9 **pp) override { *pp = new MockSurface(m_pp.BackBufferWidth, m_pp.BackBufferHeight, m_pp.BackBufferFormat == D3DFMT_UNKNOWN ? D3DFMT_X8R8G8B8 : m_pp.BackBufferFormat, D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET); return D3D_OK; }
    HRESULT impl_GetDisplayMode(UINT, D3DDISPLAYMODE *m) override { m->Width = g_mockConfig.adapterWidth; m->Height = g_mockConfig.adapterHeight; m->RefreshRate = 60; m->Format = D3DFMT_X8R8G8B8; return D3D_OK; }
    HRESULT impl_CreateTexture(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DTexture9 **pp, HANDLE *) override
    {
        if (g_mockConfig.failTextureCount > 0 && pool == D3DPOOL_DEFAULT && w == g_mockConfig.failTextureWidth && h == g_mockConfig.failTextureHeight)
        {
            --g_mockConfig.failTextureCount;
            *pp = nullptr;
            return D3DERR_OUTOFVIDEOMEMORY;
        }
        *pp = new MockTexture(w, h, levels, usage, f, pool);
        return D3D_OK;
    }
    HRESULT impl_CreateCubeTexture(UINT e, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DCubeTexture9 **pp, HANDLE *) override
    { *pp = new MockCubeTexture(e, levels, usage, f, pool); return D3D_OK; }
    HRESULT impl_CreateVertexBuffer(UINT len, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9 **pp, HANDLE *) override
    { *pp = new MockVertexBuffer(len, usage, fvf, pool); return D3D_OK; }
    HRESULT impl_CreateIndexBuffer(UINT len, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DIndexBuffer9 **pp, HANDLE *) override
    { *pp = new MockIndexBuffer(len, usage, f, pool); return D3D_OK; }
    HRESULT impl_CreateOffscreenPlainSurface(UINT w, UINT h, D3DFORMAT f, D3DPOOL pool, IDirect3DSurface9 **pp, HANDLE *) override
    { *pp = new MockSurface(w, h, f, pool, 0); return D3D_OK; }
    HRESULT impl_CreateRenderTarget(UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9 **pp, HANDLE *) override
    { *pp = new MockSurface(w, h, f, D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET); return D3D_OK; }
    HRESULT impl_CreateDepthStencilSurface(UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9 **pp, HANDLE *) override
    { *pp = new MockSurface(w, h, f, D3DPOOL_DEFAULT, D3DUSAGE_DEPTHSTENCIL); return D3D_OK; }
    HRESULT impl_CreateVertexDeclaration(const D3DVERTEXELEMENT9 *, IDirect3DVertexDeclaration9 **pp) override { *pp = new GenDirect3DVertexDeclaration9(); return D3D_OK; }
    HRESULT impl_CreateVertexShader(const DWORD *, IDirect3DVertexShader9 **pp) override { *pp = new GenDirect3DVertexShader9(); return D3D_OK; }
    HRESULT impl_CreatePixelShader(const DWORD *, IDirect3DPixelShader9 **pp) override { *pp = new GenDirect3DPixelShader9(); return D3D_OK; }
    void onFinalRelease() override
    {
        if (m_target0) { m_target0->Release(); m_target0 = nullptr; }
        clearState();
        if (s_lastDevice == static_cast<IDirect3DDevice9 *>(this)) s_lastDevice = nullptr;
        m_d3d->Release();
    }
protected:
    IDirect3D9 *m_d3d; D3DPRESENT_PARAMETERS m_pp; IDirect3DSurface9 *m_target0 = nullptr;
    std::map<DWORD, DWORD> m_renderStates, m_samplerStates;                 // MockConfig::answerStateGets
    std::map<DWORD, IDirect3DBaseTexture9 *> m_textures;
    IDirect3DVertexShader9 *m_vertexShader = nullptr;
    IDirect3DPixelShader9 *m_pixelShader = nullptr;
};
typedef MockDeviceT<GenDirect3DDevice9> MockDevice;

template <class Base> class MockDirect3DT : public Base
{
public:
    bool m_formatsUnlocked = false;                     // ID3D9VkExtInterface::UnlockAdditionalFormats was called
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **pp) override
    {
        if (pp) *pp = nullptr;
        if (!g_mockConfig.dxvkExtensions && !g_mockConfig.dxvkObject) return E_NOINTERFACE;
        // as DXVK's object: its own interfaces (the plugin's factory asks a DXVK object for IDirect3D9Ex, Direct3d9Factory.cpp createEx)
        const bool isEx = std::is_base_of<IDirect3D9Ex, Base>::value;
        if (sameGuid(iid, __uuidof(IUnknown)) || sameGuid(iid, __uuidof(IDirect3D9)) || (isEx && sameGuid(iid, __uuidof(IDirect3D9Ex))))
        {
            this->AddRef();
            if (pp) *pp = static_cast<Base *>(this);
            return S_OK;
        }
        if (!g_mockConfig.dxvkExtensions || !sameGuid(iid, DxvkExt::IID_ID3D9VkExtInterface)) return E_NOINTERFACE;
        MockTrace::add(std::string(this->mockKind) + "#" + std::to_string(this->mockId) + ".QueryInterface(ID3D9VkExtInterface)");
        if (pp) *pp = static_cast<DxvkExt::ID3D9VkExtInterface *>(new MockVkExtInterface(&m_formatsUnlocked));
        return S_OK;
    }
    UINT impl_GetAdapterCount() override { return g_mockConfig.adapterCount; }
    HRESULT impl_GetAdapterIdentifier(UINT, DWORD, D3DADAPTER_IDENTIFIER9 *id) override
    {
        memset(id, 0, sizeof(*id));
        strcpy(id->Driver, "mockd3d9.dll"); strcpy(id->Description, "Mock Direct3D 9 Adapter"); strcpy(id->DeviceName, "\\\\.\\DISPLAY1");
        id->DriverVersion.QuadPart = (LONGLONG)g_mockConfig.driverVersion; id->VendorId = g_mockConfig.vendorId; id->DeviceId = 0x0322; id->SubSysId = 0x12345678; id->Revision = 0xA1;
        id->WHQLLevel = 1; return D3D_OK;
    }
    UINT impl_GetAdapterModeCount(UINT, D3DFORMAT) override { return 2; }
    HRESULT impl_EnumAdapterModes(UINT, D3DFORMAT f, UINT mode, D3DDISPLAYMODE *m) override
    { m->Width = mode ? 1920 : 640; m->Height = mode ? 1080 : 480; m->RefreshRate = 60; m->Format = f; return D3D_OK; }
    HRESULT impl_GetAdapterDisplayMode(UINT, D3DDISPLAYMODE *m) override { m->Width = g_mockConfig.adapterWidth; m->Height = g_mockConfig.adapterHeight; m->RefreshRate = 60; m->Format = D3DFMT_X8R8G8B8; return D3D_OK; }
    HRESULT impl_CheckDeviceType(UINT, D3DDEVTYPE, D3DFORMAT a, D3DFORMAT b, BOOL) override
    { return g_mockConfig.unsupportedFormats.count((int)a) || g_mockConfig.unsupportedFormats.count((int)b) ? D3DERR_NOTAVAILABLE : D3D_OK; }
    HRESULT impl_CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT f) override
    { return g_mockConfig.unsupportedFormats.count((int)f) ? D3DERR_NOTAVAILABLE : D3D_OK; }
    HRESULT impl_CheckDepthStencilMatch(UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT ds) override
    { return g_mockConfig.unsupportedDepthStencil.count((int)ds) ? D3DERR_NOTAVAILABLE : D3D_OK; }
    // MockConfig::maxMultiSamples
    HRESULT impl_CheckDeviceMultiSampleType(UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE type, DWORD *) override
    { return (int)type > g_mockConfig.maxMultiSamples ? D3DERR_NOTAVAILABLE : D3D_OK; }
    HRESULT impl_GetDeviceCaps(UINT, D3DDEVTYPE, D3DCAPS9 *c) override { *c = g_mockConfig.caps; return D3D_OK; }
    HMONITOR impl_GetAdapterMonitor(UINT) override { POINT pt = {0, 0}; return MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY); }
    HRESULT impl_CreateDevice(UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *pp, IDirect3DDevice9 **out) override
    {
        if (g_mockConfig.failCreateDevice || g_mockConfig.createDeviceFailures > 0)
        {
            if (g_mockConfig.createDeviceFailures > 0) --g_mockConfig.createDeviceFailures;
            *out = nullptr;
            return D3DERR_NOTAVAILABLE;
        }
        MockDevice *d = new MockDevice(this, *pp);
        d->m_formatsUnlocked = m_formatsUnlocked;
        this->AddRef();                                               // the device holds the object (released in onFinalRelease)
        s_lastDevice = d;
        *out = d;
        return D3D_OK;
    }
};
typedef MockDirect3DT<GenDirect3D9> MockDirect3D;

// MockConfig::exModelsDisplayMode -- a full screen 9Ex swap chain sets the display's mode, a windowed one gives the desktop's back
namespace
{
    bool s_desktopSaved = false;
    UINT s_desktopWidth = 0, s_desktopHeight = 0, s_desktopRefresh = 0;
    D3DFORMAT s_desktopFormat = D3DFMT_UNKNOWN;
    void modelDisplayMode(const D3DPRESENT_PARAMETERS &pp, const D3DDISPLAYMODEEX *mode)
    {
        if (!g_mockConfig.exModelsDisplayMode) { s_desktopSaved = false; return; }
        if (mode)
        {
            if (!s_desktopSaved)
            {
                s_desktopSaved = true;
                s_desktopWidth = g_mockConfig.adapterWidth; s_desktopHeight = g_mockConfig.adapterHeight;
                s_desktopRefresh = g_mockConfig.adapterRefreshRate; s_desktopFormat = g_mockConfig.adapterFormat;
            }
            g_mockConfig.adapterWidth = mode->Width; g_mockConfig.adapterHeight = mode->Height;
            g_mockConfig.adapterRefreshRate = mode->RefreshRate ? mode->RefreshRate : 60; g_mockConfig.adapterFormat = mode->Format;
        }
        else if (pp.Windowed && s_desktopSaved)
        {
            s_desktopSaved = false;
            g_mockConfig.adapterWidth = s_desktopWidth; g_mockConfig.adapterHeight = s_desktopHeight;
            g_mockConfig.adapterRefreshRate = s_desktopRefresh; g_mockConfig.adapterFormat = s_desktopFormat;
        }
    }
}

// the Direct3D 9Ex object and device (MockConfig::exAvailable); they keep the 9Ex rules the plugin must follow
class MockDeviceEx : public MockDeviceT<GenDirect3DDevice9Ex>
{
    typedef MockDeviceT<GenDirect3DDevice9Ex> Base;
public:
    MockDeviceEx(IDirect3D9 *d3d, const D3DPRESENT_PARAMETERS &pp) : Base(d3d, pp) { ++s_exDevicesAlive; }
    ~MockDeviceEx() override { --s_exDevicesAlive; }
    static bool managed(D3DPOOL pool) { return pool == D3DPOOL_MANAGED; }          // Direct3D 9Ex has no managed pool
    HRESULT impl_CreateTexture(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DTexture9 **pp, HANDLE *share) override
    { if (managed(pool)) { *pp = nullptr; return D3DERR_INVALIDCALL; } return Base::impl_CreateTexture(w, h, levels, usage, f, pool, pp, share); }
    HRESULT impl_CreateCubeTexture(UINT e, UINT levels, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DCubeTexture9 **pp, HANDLE *share) override
    { if (managed(pool)) { *pp = nullptr; return D3DERR_INVALIDCALL; } return Base::impl_CreateCubeTexture(e, levels, usage, f, pool, pp, share); }
    HRESULT impl_CreateVertexBuffer(UINT len, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9 **pp, HANDLE *share) override
    { if (managed(pool)) { *pp = nullptr; return D3DERR_INVALIDCALL; } return Base::impl_CreateVertexBuffer(len, usage, fvf, pool, pp, share); }
    HRESULT impl_CreateIndexBuffer(UINT len, DWORD usage, D3DFORMAT f, D3DPOOL pool, IDirect3DIndexBuffer9 **pp, HANDLE *share) override
    { if (managed(pool)) { *pp = nullptr; return D3DERR_INVALIDCALL; } return Base::impl_CreateIndexBuffer(len, usage, f, pool, pp, share); }
    HRESULT impl_Present(const RECT *source, const RECT *destination, HWND window, const RGNDATA *dirty) override
    {
        if (m_pp.SwapEffect == D3DSWAPEFFECT_FLIPEX && (source || destination || window)) return D3DERR_INVALIDCALL;   // no rectangles / other window with FLIPEX
        return Base::impl_Present(source, destination, window, dirty);
    }
    HRESULT impl_ResetEx(D3DPRESENT_PARAMETERS *pp, D3DDISPLAYMODEEX *mode) override
    {
        if (!pp || (!pp->Windowed) != (mode != nullptr)) return D3DERR_INVALIDCALL;   // a display mode exactly for full screen
        if (pp->SwapEffect == D3DSWAPEFFECT_FLIPEX && (pp->Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER)) return D3DERR_INVALIDCALL;
        if (refuseBackBuffer(pp, m_formatsUnlocked)) return D3DERR_INVALIDCALL;
        noteReset();
        const HRESULT r = popResult(g_mockConfig.resetResults);
        if (SUCCEEDED(r)) { m_pp = *pp; modelDisplayMode(*pp, mode); forgetTarget0(); clearState(); }
        if (SUCCEEDED(r) && !g_mockConfig.exResetKeepsFrameLatency) m_frameLatency = g_mockConfig.exDefaultFrameLatency;
        return r;
    }
    HRESULT impl_CheckDeviceState(HWND) override { return popResult(g_mockConfig.checkDeviceStateResults); }
    // the device's maximum frame latency
    HRESULT impl_SetMaximumFrameLatency(UINT latency) override
    {
        if (FAILED(g_mockConfig.setMaximumFrameLatencyResult)) return g_mockConfig.setMaximumFrameLatencyResult;
        if (latency > 20) return D3DERR_INVALIDCALL;
        m_frameLatency = latency ? latency : g_mockConfig.exDefaultFrameLatency;
        return D3D_OK;
    }
    HRESULT impl_GetMaximumFrameLatency(UINT *latency) override
    {
        if (!latency) return D3DERR_INVALIDCALL;
        *latency = m_frameLatency;
        return D3D_OK;
    }
    UINT m_frameLatency = g_mockConfig.exDefaultFrameLatency;
    HRESULT impl_GetBackBuffer(UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9 **pp) override
    {
        // a back buffer without D3DPRESENTFLAG_LOCKABLE_BACKBUFFER cannot be locked (the lock rule of a D3DPOOL_DEFAULT texture level)
        MockSurface *s = new MockSurface(m_pp.BackBufferWidth, m_pp.BackBufferHeight, m_pp.BackBufferFormat == D3DFMT_UNKNOWN ? D3DFMT_X8R8G8B8 : m_pp.BackBufferFormat,
                                         D3DPOOL_DEFAULT, D3DUSAGE_RENDERTARGET);
        if (!(m_pp.Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER)) s->markTextureLevel();
        *pp = s;
        return D3D_OK;
    }
    // copies between real surface memories (MockConfig::realSurfaces): a system memory copy uploaded to a D3DPOOL_DEFAULT texture
    HRESULT impl_UpdateSurface(IDirect3DSurface9 *source, const RECT *sourceRect, IDirect3DSurface9 *destination, const POINT *at) override
    {
        if (!source || !destination) return D3DERR_INVALIDCALL;
        if (g_mockConfig.realSurfaces)
        {
            MockSurface *from = static_cast<MockSurface *>(source), *to = static_cast<MockSurface *>(destination);
            RECT r = { 0, 0, (LONG)from->width(), (LONG)from->height() };
            if (sourceRect) r = *sourceRect;
            const LONG x0 = at ? at->x : r.left, y0 = at ? at->y : r.top;
            const UINT bpp = bytesPerPixel(from->format());
            for (LONG y = r.top; y < r.bottom; ++y)
                for (LONG x = r.left; x < r.right; ++x)
                {
                    const LONG tx = x0 + (x - r.left), ty = y0 + (y - r.top);
                    if (tx < 0 || ty < 0 || (UINT)tx >= to->width() || (UINT)ty >= to->height()) continue;
                    memcpy(to->rawData() + ((size_t)ty * to->width() + (size_t)tx) * bpp, from->rawData() + ((size_t)y * from->width() + (size_t)x) * bpp, bpp);
                }
        }
        return D3D_OK;
    }
    HRESULT impl_UpdateTexture(IDirect3DBaseTexture9 *source, IDirect3DBaseTexture9 *destination) override
    {
        if (!source || !destination) return D3DERR_INVALIDCALL;
        MockTexture *from = dynamic_cast<MockTexture *>(source), *to = dynamic_cast<MockTexture *>(destination);   // 2D textures (no traced GetType)
        if (g_mockConfig.realSurfaces && from && to)
        {
            for (UINT level = 0; level < from->impl_GetLevelCount() && level < to->impl_GetLevelCount(); ++level)
            {
                MockSurface *a = from->levelSurface(level), *b = to->levelSurface(level);
                memcpy(b->rawData(), a->rawData(), std::min(a->rawSize(), b->rawSize()));
            }
        }
        return D3D_OK;
    }
};

class MockDirect3DEx : public MockDirect3DT<GenDirect3D9Ex>
{
public:
    // an object made while the display was gone (MockConfig::exGoneObjects) stays unusable
    bool m_madeWhileGone = false;
    // the desktop's mode and the adapter's LUID (MockConfig)
    HRESULT impl_GetAdapterDisplayModeEx(UINT, D3DDISPLAYMODEEX *m, D3DDISPLAYROTATION *rotation) override
    {
        if (!m) return D3DERR_INVALIDCALL;
        if (m_madeWhileGone) return D3DERR_DEVICELOST;
        if (FAILED(g_mockConfig.adapterModeResult)) return g_mockConfig.adapterModeResult;
        m->Width = g_mockConfig.adapterWidth; m->Height = g_mockConfig.adapterHeight; m->RefreshRate = g_mockConfig.adapterRefreshRate;
        m->Format = g_mockConfig.adapterFormat; m->ScanLineOrdering = D3DSCANLINEORDERING_PROGRESSIVE;
        if (rotation) *rotation = D3DDISPLAYROTATION_IDENTITY;
        return D3D_OK;
    }
    HRESULT impl_GetAdapterLUID(UINT, LUID *luid) override
    {
        if (!luid) return D3DERR_INVALIDCALL;
        if (m_madeWhileGone) { luid->LowPart = 0; luid->HighPart = 0; return D3D_OK; }
        *luid = g_mockConfig.adapterLuid;
        return D3D_OK;
    }
    HRESULT impl_CreateDeviceEx(UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *pp, D3DDISPLAYMODEEX *mode, IDirect3DDevice9Ex **out) override
    {
        *out = nullptr;
        if (m_madeWhileGone) return E_OUTOFMEMORY;                    // what the real object made in a gone window answers, every time
        if (g_mockConfig.exCreateDeviceExFailures != 0)               // the 9Ex device only (the plain CreateDevice is not affected)
        {
            if (g_mockConfig.exCreateDeviceExFailures > 0) --g_mockConfig.exCreateDeviceExFailures;
            return D3DERR_NOTAVAILABLE;
        }
        if (g_mockConfig.failCreateDevice || g_mockConfig.createDeviceFailures > 0)
        {
            if (g_mockConfig.createDeviceFailures > 0) --g_mockConfig.createDeviceFailures;
            return D3DERR_NOTAVAILABLE;
        }
        if (!pp || (!pp->Windowed) != (mode != nullptr)) return D3DERR_INVALIDCALL;
        if (pp->SwapEffect == D3DSWAPEFFECT_FLIPEX &&
            (g_mockConfig.exRefuseFlip || (pp->Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER) || pp->MultiSampleType != D3DMULTISAMPLE_NONE))
            return D3DERR_INVALIDCALL;
        MockDeviceEx *d = new MockDeviceEx(this, *pp);
        d->m_formatsUnlocked = m_formatsUnlocked;
        this->AddRef();
        s_lastDevice = d;
        *out = d;
        s_desktopSaved = false;                                       // a new device starts on the desktop
        modelDisplayMode(*pp, mode);
        return D3D_OK;
    }
};

HRESULT WINAPI MockDirect3DCreate9Ex(UINT sdkVersion, IDirect3D9Ex **out)
{
    if (!g_mockConfig.exAvailable)
    {
        if (out) *out = nullptr;
        return D3DERR_NOTAVAILABLE;                                   // no trace line: the plugin falls back to Direct3DCreate9, traced as the original's
    }
    MockTrace::add("Direct3DCreate9Ex(" + std::to_string(sdkVersion) + ")");
    MockDirect3DEx *object = new MockDirect3DEx();
    if (g_mockConfig.exGoneObjects > 0)                               // made while the display was gone
    {
        --g_mockConfig.exGoneObjects;
        object->m_madeWhileGone = true;
    }
    *out = object;
    return D3D_OK;
}

bool mockTextureLevelBytes(IDirect3DBaseTexture9 *texture, unsigned level, std::vector<unsigned char> &bytes)
{
    MockTexture *t = texture ? dynamic_cast<MockTexture *>(texture) : nullptr;
    if (!t || !g_mockConfig.realSurfaces || level >= t->impl_GetLevelCount()) return false;
    MockSurface *s = t->levelSurface(level);
    bytes.assign(s->rawData(), s->rawData() + s->rawSize());
    return true;
}

IDirect3D9 *WINAPI MockDirect3DCreate9(UINT sdkVersion)
{
    MockTrace::add("Direct3DCreate9(" + std::to_string(sdkVersion) + ")");
    return new MockDirect3D();
}

// IDirectDraw mock: only GetCaps (video memory) is meaningful
#include <ddraw.h>
namespace
{
    class MockDirectDraw : public IDirectDraw
    {
    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **pp) override { if (pp) *pp = nullptr; return E_NOINTERFACE; }
        ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refs; }
        ULONG STDMETHODCALLTYPE Release() override { const ULONG r = --m_refs; if (!r) { MockTrace::add("DirectDraw.Release"); delete this; } return r; }
        HRESULT STDMETHODCALLTYPE Compact() override { return DD_OK; }
        HRESULT STDMETHODCALLTYPE CreateClipper(DWORD, LPDIRECTDRAWCLIPPER *, IUnknown *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE CreatePalette(DWORD, LPPALETTEENTRY, LPDIRECTDRAWPALETTE *, IUnknown *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE CreateSurface(LPDDSURFACEDESC, LPDIRECTDRAWSURFACE *, IUnknown *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE DuplicateSurface(LPDIRECTDRAWSURFACE, LPDIRECTDRAWSURFACE *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE EnumDisplayModes(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMMODESCALLBACK) override { return DD_OK; }
        HRESULT STDMETHODCALLTYPE EnumSurfaces(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMSURFACESCALLBACK) override { return DD_OK; }
        HRESULT STDMETHODCALLTYPE FlipToGDISurface() override { return DD_OK; }
        HRESULT STDMETHODCALLTYPE GetCaps(LPDDCAPS hal, LPDDCAPS) override
        {
            MockTrace::add("DirectDraw.GetCaps");
            if (hal) hal->dwVidMemTotal = g_mockConfig.videoMemoryBytes;
            return DD_OK;
        }
        HRESULT STDMETHODCALLTYPE GetDisplayMode(LPDDSURFACEDESC) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE GetFourCCCodes(LPDWORD, LPDWORD) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE GetGDISurface(LPDIRECTDRAWSURFACE *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE GetMonitorFrequency(LPDWORD) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE GetScanLine(LPDWORD) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE GetVerticalBlankStatus(LPBOOL) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE Initialize(GUID *) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE RestoreDisplayMode() override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE SetDisplayMode(DWORD, DWORD, DWORD) override { return E_FAIL; }
        HRESULT STDMETHODCALLTYPE WaitForVerticalBlank(DWORD, HANDLE) override { return E_FAIL; }
    private:
        ULONG m_refs = 1;
    };
}

HRESULT WINAPI MockDirectDrawCreate(void *, void **out, void *)
{
    MockTrace::add("DirectDrawCreate()");
    if (g_mockConfig.videoMemoryBytes == 0)
    {
        if (out) *out = nullptr;
        return (HRESULT)0x80004005;                                   // E_FAIL: no DirectDraw -> video memory stays at the plugin's default
    }
    if (out) *out = new MockDirectDraw();
    return DD_OK;
}

int mockPatchImports(HMODULE m)
{
    unsigned char *base = (unsigned char *)m;
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return 0;
    int patched = 0;
    for (const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); d->Name; ++d)
    {
        const char *dll = (const char *)(base + d->Name);
        const bool isD3d = _stricmp(dll, "d3d9.dll") == 0, isDd = _stricmp(dll, "ddraw.dll") == 0;
        if (!isD3d && !isDd) continue;
        const IMAGE_THUNK_DATA *names = (const IMAGE_THUNK_DATA *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat)
        {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const char *fn = (const char *)((const IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData))->Name;
            void *repl = nullptr;
            if (isD3d && !strcmp(fn, "Direct3DCreate9")) repl = (void *)&MockDirect3DCreate9;
            if (isD3d && !strcmp(fn, "Direct3DCreate9Ex")) repl = (void *)&MockDirect3DCreate9Ex;   // never the real 9Ex object under the mock
            if (isDd && !strcmp(fn, "DirectDrawCreate")) repl = (void *)&MockDirectDrawCreate;
            if (!repl) continue;
            DWORD old;
            VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old);
            iat->u1.Function = (ULONG_PTR)repl;
            VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
            if (repl != (void *)&MockDirect3DCreate9Ex) ++patched;   // (not counted: the count is traced and the original does not import it)
        }
    }
    return patched;
}
