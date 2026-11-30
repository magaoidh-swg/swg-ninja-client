// no original counterpart: the SMAA 1x pass on a Direct3D 9 device.  See
// Direct3d9Smaa.h.
// Direct3d9Smaa.cpp
//
// Implements a published algorithm (Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological
// Antialiasing", Eurographics 2012; MLAA: Reshetov, HPG 2009; Jimenez et al., GPU Pro 2, 2011).  No code from any other project.
#include "Direct3d9Smaa.h"

#include "Direct3d9SmaaReference.h"
#include "Direct3d9SmaaShaders.h"
#include "Direct3d9SmaaTables.h"

#include <cstdio>
#include <cstring>

namespace Direct3d9
{
namespace
{
    // dxv_sm_shaders asserts every program of Direct3d9SmaaShaders.h uses fewer than 512 instruction slots, the least a ps_3_0 / vs_3_0 device offers
    const DWORD kProgramSlots = 512;

    // the self-check's edge pattern: 64 x 16 pixels
    const int kCheckWidth = 64, kCheckHeight = 16;

    template <typename T> void releaseObject(T *&object)
    {
        if (object)
        {
            object->Release();
            object = nullptr;
        }
    }

    // A fixed edge pattern for the self-check: edges at random (a fixed seed; about 3 in 10 of each kind, none on the image's own left column / top row,
    // where the edge pass never puts one), so the lines are short and every crossing code occurs at their ends, and one long top edge along row 8 whose
    // search runs most of its steps.
    smaa::reference::Edges selfCheckPattern()
    {
        smaa::reference::Edges e;
        e.width = kCheckWidth;
        e.height = kCheckHeight;
        e.left.assign(static_cast<size_t>(kCheckWidth) * kCheckHeight, 0);
        e.top.assign(e.left.size(), 0);
        uint32_t state = 0x5eed2026u;
        auto next = [&state]() {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return state;
        };
        for (int y = 0; y < kCheckHeight; ++y)
            for (int x = 0; x < kCheckWidth; ++x)
            {
                const size_t i = static_cast<size_t>(y) * kCheckWidth + static_cast<size_t>(x);
                e.left[i] = (x > 0 && next() % 10u < 3u) ? 1 : 0;
                e.top[i] = (y > 0 && next() % 10u < 3u) ? 1 : 0;
            }
        for (int x = 2; x < kCheckWidth - 2; ++x)
            e.top[static_cast<size_t>(8) * kCheckWidth + static_cast<size_t>(x)] = 1;
        return e;
    }

    // a format without alpha: the blend's destination is written with the colour write mask 0x7
    bool withoutAlpha(D3DFORMAT format)
    {
        return format == D3DFMT_X8R8G8B8 || format == D3DFMT_X8B8G8R8 || format == D3DFMT_R8G8B8 || format == D3DFMT_R5G6B5 || format == D3DFMT_X1R5G5B5 ||
               format == D3DFMT_X4R4G4B4;
    }

    // A texture of the DEFAULT pool filled with A8R8G8B8 words: a SYSTEMMEM copy, then UpdateTexture (one path for a plain and a 9Ex device, which has no
    // managed pool).
    HRESULT makeFilledTexture(IDirect3DDevice9 *device, UINT width, UINT height, const std::vector<uint32_t> &words, IDirect3DTexture9 *&out)
    {
        out = nullptr;
        IDirect3DTexture9 *staging = nullptr;
        HRESULT hr = device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &staging, nullptr);
        if (FAILED(hr))
            return hr;
        D3DLOCKED_RECT locked = {};
        hr = staging->LockRect(0, &locked, nullptr, 0);
        if (SUCCEEDED(hr))
        {
            for (UINT y = 0; y < height; ++y)
                std::memcpy(static_cast<unsigned char *>(locked.pBits) + static_cast<size_t>(y) * static_cast<size_t>(locked.Pitch),
                            &words[static_cast<size_t>(y) * width], static_cast<size_t>(width) * 4u);
            staging->UnlockRect(0);
            hr = device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &out, nullptr);
            if (SUCCEEDED(hr))
            {
                hr = device->UpdateTexture(staging, out);
                if (FAILED(hr))
                    releaseObject(out);
            }
        }
        staging->Release();
        return hr;
    }

    // microseconds since `start` (QueryPerformanceCounter ticks), saturated at 32 bits
    uint32_t microsecondsSince(const LARGE_INTEGER &start)
    {
        LARGE_INTEGER now = {}, frequency = {};
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        if (frequency.QuadPart <= 0 || now.QuadPart < start.QuadPart)
            return 0;
        const double us = static_cast<double>(now.QuadPart - start.QuadPart) * 1.0e6 / static_cast<double>(frequency.QuadPart);
        return us >= 4294967295.0 ? 0xFFFFFFFFu : static_cast<uint32_t>(us + 0.5);
    }

    std::string hrNumber(HRESULT hr)
    {
        char text[16];
        std::snprintf(text, sizeof text, "0x%08lx", static_cast<unsigned long>(hr));
        return text;
    }
}

const D3DRENDERSTATETYPE Smaa::kRenderStates[] = {
    D3DRS_ZENABLE,          D3DRS_ZWRITEENABLE,     D3DRS_STENCILENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_SCISSORTESTENABLE,
    D3DRS_CLIPPLANEENABLE,  D3DRS_FOGENABLE,        D3DRS_SRGBWRITEENABLE, D3DRS_WRAP0,         D3DRS_WRAP1,            D3DRS_CULLMODE,
    D3DRS_FILLMODE,         D3DRS_COLORWRITEENABLE,
};
const size_t Smaa::kRenderStateCount = sizeof(kRenderStates) / sizeof(kRenderStates[0]);
const D3DSAMPLERSTATETYPE Smaa::kSamplerStates[] = {
    D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MAXMIPLEVEL, D3DSAMP_MAXANISOTROPY, D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV,
    D3DSAMP_BORDERCOLOR, D3DSAMP_SRGBTEXTURE,
};
const size_t Smaa::kSamplerStateCount = sizeof(kSamplerStates) / sizeof(kSamplerStates[0]);

Smaa::Smaa() = default;

Smaa::~Smaa()
{
    destroy();
}

bool Smaa::capabilitiesFit(const D3DCAPS9 &caps, std::string &reason)
{
    reason.clear();
    if ((caps.PixelShaderVersion & 0xFFFFu) < 0x0300u)
        reason = "no ps_3_0";
    else if ((caps.VertexShaderVersion & 0xFFFFu) < 0x0300u)
        reason = "no vs_3_0";
    else if (caps.MaxPixelShader30InstructionSlots < kProgramSlots || caps.MaxVertexShader30InstructionSlots < kProgramSlots)
        reason = "too few shader model 3 instruction slots";
    else if (!(caps.TextureAddressCaps & D3DPTADDRESSCAPS_BORDER))
        reason = "no border addressing";
    else if (!(caps.TextureAddressCaps & D3DPTADDRESSCAPS_CLAMP))
        reason = "no clamp addressing";
    else if ((caps.TextureFilterCaps & (D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR)) != (D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR))
        reason = "no linear filtering";
    else if ((caps.TextureFilterCaps & (D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT)) != (D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT))
        reason = "no point filtering";
    else if (caps.TextureCaps & D3DPTEXTURECAPS_POW2)
        reason = "textures limited to powers of two (POW2 cap)";
    return reason.empty();
}

bool Smaa::fail(const std::string &reason)
{
    m_available = false;
    m_reason = reason;
    m_lastFailure = reason;
    return false;
}

// a run that drew nothing for a reason that is not a verdict on the device: counted, said by lastFailure(), the next run tries again
bool Smaa::failRun(const std::string &why)
{
    ++m_statistics.failures;
    m_lastFailure = why;
    return false;
}

// a texture of the scene's format can be sampled on this device (the format a render target texture of the caller already has: on every device tested
// it can; a device that answers otherwise fails the run)
bool Smaa::sceneFormatFits(D3DFORMAT format, std::string &why)
{
    ++m_statistics.formatChecks;
    IDirect3D9 *d3d = nullptr;
    HRESULT hr = m_device->GetDirect3D(&d3d);
    if (FAILED(hr) || !d3d)
    {
        why = "GetDirect3D failed (" + hrNumber(hr) + ")";
        return false;
    }
    D3DDEVICE_CREATION_PARAMETERS creation = {};
    m_device->GetCreationParameters(&creation);
    D3DDISPLAYMODE mode = {};
    const D3DFORMAT adapterFormat =
        SUCCEEDED(d3d->GetAdapterDisplayMode(creation.AdapterOrdinal, &mode)) && mode.Format != D3DFMT_UNKNOWN ? mode.Format : D3DFMT_X8R8G8B8;
    hr = d3d->CheckDeviceFormat(creation.AdapterOrdinal, creation.DeviceType, adapterFormat, 0, D3DRTYPE_TEXTURE, format);
    d3d->Release();
    if (FAILED(hr))
    {
        char text[96];
        std::snprintf(text, sizeof text, "the scene's format (%d) cannot be sampled", static_cast<int>(format));
        why = text;
        return false;
    }
    m_checkedFormat = format;
    return true;
}

bool Smaa::setUpDevice(IDirect3DDevice9 *device, D3DFORMAT sceneFormat)
{
    ++m_statistics.deviceSetups;
    D3DCAPS9 caps = {};
    HRESULT hr = device->GetDeviceCaps(&caps);
    if (FAILED(hr))
        return fail("GetDeviceCaps failed (" + hrNumber(hr) + ")");
    std::string why;
    if (!capabilitiesFit(caps, why))
        return fail(why);

    // the formats: A8R8G8B8 render-target textures (edges, weights), A8R8G8B8 textures (the generated ones); the scene's format sampled (below)
    IDirect3D9 *d3d = nullptr;
    hr = device->GetDirect3D(&d3d);
    if (FAILED(hr) || !d3d)
        return fail("GetDirect3D failed (" + hrNumber(hr) + ")");
    D3DDEVICE_CREATION_PARAMETERS creation = {};
    device->GetCreationParameters(&creation);
    D3DDISPLAYMODE mode = {};
    const D3DFORMAT adapterFormat =
        SUCCEEDED(d3d->GetAdapterDisplayMode(creation.AdapterOrdinal, &mode)) && mode.Format != D3DFMT_UNKNOWN ? mode.Format : D3DFMT_X8R8G8B8;
    const HRESULT targets =
        d3d->CheckDeviceFormat(creation.AdapterOrdinal, creation.DeviceType, adapterFormat, D3DUSAGE_RENDERTARGET, D3DRTYPE_TEXTURE, D3DFMT_A8R8G8B8);
    const HRESULT tables = d3d->CheckDeviceFormat(creation.AdapterOrdinal, creation.DeviceType, adapterFormat, 0, D3DRTYPE_TEXTURE, D3DFMT_A8R8G8B8);
    d3d->Release();
    if (FAILED(targets))
        return fail("no A8R8G8B8 render-target textures");
    if (FAILED(tables))
        return fail("no A8R8G8B8 textures");
    if (!sceneFormatFits(sceneFormat, why))
        return fail(why);

    const smaa::shaders::Program *const programs = smaa::shaders::kPrograms;   // vertex, edges, weights, blend, copy
    hr = device->CreateVertexShader(reinterpret_cast<const DWORD *>(programs[0].words), &m_vertexShader);
    IDirect3DPixelShader9 **const pixel[] = { &m_edgesShader, &m_weightsShader, &m_blendShader, &m_copyShader };
    for (int i = 0; i < 4 && SUCCEEDED(hr); ++i)
        hr = device->CreatePixelShader(reinterpret_cast<const DWORD *>(programs[i + 1].words), pixel[i]);
    if (FAILED(hr))
        return fail("the programs could not be made (" + hrNumber(hr) + ")");

    // POSITION float4 (x, y, u, v), TEXCOORD0 float4 (w, h, 1 / w, 1 / h): 32 bytes a vertex (Direct3d9Smaa.hlsl)
    const D3DVERTEXELEMENT9 elements[] = {
        { 0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END(),
    };
    hr = device->CreateVertexDeclaration(elements, &m_declaration);
    if (FAILED(hr))
        return fail("the vertex declaration could not be made (" + hrNumber(hr) + ")");

    if (m_areaWords.empty())
        m_areaWords = smaa::areaTexture();
    m_searchWords = smaa::searchTexture();
    if (m_switches.damageSearchTexture)
        for (uint32_t &word : m_searchWords)
            word &= 0xFF00FF00u;   // both searches' results 0: every step "goes on"
    m_deviceReady = true;
    if (!makeGeneratedTextures(why))
        return fail(why);   // at the first run a verdict on the device (after a Reset: retried, run())
    if (!m_switches.skipSelfCheck)
    {
        LARGE_INTEGER start = {};
        QueryPerformanceCounter(&start);
        const bool passed = selfCheck();
        m_statistics.selfCheckMicroseconds = microsecondsSince(start);
        if (!passed)
            return false;
    }
    return true;
}

bool Smaa::makeGeneratedTextures(std::string &why)
{
    HRESULT hr = m_areaTexture ? D3D_OK : makeFilledTexture(m_device, smaa::kAreaWidth, smaa::kAreaHeight, m_areaWords, m_areaTexture);
    if (FAILED(hr))
    {
        why = "the area texture could not be made (" + hrNumber(hr) + ")";
        return false;
    }
    hr = m_searchTexture ? D3D_OK : makeFilledTexture(m_device, smaa::kCodes, smaa::kCodes, m_searchWords, m_searchTexture);
    if (FAILED(hr))
    {
        why = "the search texture could not be made (" + hrNumber(hr) + ")";
        return false;
    }
    return true;
}

bool Smaa::makeTargets(UINT width, UINT height)
{
    releaseObject(m_edgeTexture);
    releaseObject(m_weightTexture);
    m_width = m_height = 0;
    HRESULT hr = m_device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_edgeTexture, nullptr);
    if (SUCCEEDED(hr))
        hr = m_device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_weightTexture, nullptr);
    if (FAILED(hr))
    {
        releaseObject(m_edgeTexture);
        releaseObject(m_weightTexture);
        return false;
    }
    m_width = width;
    m_height = height;
    ++m_statistics.textureSetups;
    return true;
}

// stage `stage` reads `texture` (NULL: nothing) at texel centres: POINT / CLAMP, or for the search LINEAR / BORDER with transparent black past the image;
// no mip levels, no anisotropy, no sRGB decode (the passes work on the stored, encoded values)
void Smaa::bindSampler(DWORD stage, IDirect3DBaseTexture9 *texture, bool linearBorder)
{
    m_device->SetTexture(stage, texture);
    if (!texture)
        return;
    const DWORD filter = linearBorder ? D3DTEXF_LINEAR : D3DTEXF_POINT;
    const DWORD address = linearBorder ? D3DTADDRESS_BORDER : D3DTADDRESS_CLAMP;
    m_device->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
    m_device->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
    m_device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    m_device->SetSamplerState(stage, D3DSAMP_MAXMIPLEVEL, 0);
    m_device->SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, 1);
    m_device->SetSamplerState(stage, D3DSAMP_ADDRESSU, address);
    m_device->SetSamplerState(stage, D3DSAMP_ADDRESSV, address);
    m_device->SetSamplerState(stage, D3DSAMP_BORDERCOLOR, 0);
    m_device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, 0);
}

// the states every draw of the pass shares; render target 0, the colour write mask and the pixel program are set per draw
void Smaa::setPassStates()
{
    m_device->SetDepthStencilSurface(nullptr);
    m_device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    m_device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    m_device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    m_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    m_device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
    m_device->SetRenderState(D3DRS_FOGENABLE, FALSE);
    m_device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    // a wrap state changes how TEXCOORDn is interpolated, also for vs_3_0 / ps_3_0
    m_device->SetRenderState(D3DRS_WRAP0, 0);
    m_device->SetRenderState(D3DRS_WRAP1, 0);
    m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    m_device->SetVertexShader(m_vertexShader);
    m_device->SetVertexDeclaration(m_declaration);
}

// One full-screen quad into `target` (width x height).  SetRenderTarget makes the viewport the whole target and the scissor rectangle too (Direct3D 9's
// rule).  The corners carry Direct3D 9's half pixel (x = -1 - 1/w .. 1 - 1/w, y = 1 + 1/h .. -1 + 1/h) and their uv 0 .. 1, so a pixel centre gets
// uv = ((x + 0.5) / w, (y + 0.5) / h); TEXCOORD0 is (w, h, 1 / w, 1 / h) at every corner.
bool Smaa::draw(IDirect3DPixelShader9 *program, IDirect3DSurface9 *target, UINT width, UINT height, DWORD colorWriteMask)
{
    HRESULT hr = m_device->SetRenderTarget(0, target);
    if (FAILED(hr))
        return false;
    m_device->SetRenderState(D3DRS_COLORWRITEENABLE, colorWriteMask);
    m_device->SetPixelShader(program);
    const float w = static_cast<float>(width), h = static_cast<float>(height), iw = 1.0f / w, ih = 1.0f / h;
    const float corners[4][8] = {
        { -1.0f - iw, 1.0f + ih, 0.0f, 0.0f, w, h, iw, ih },
        { 1.0f - iw, 1.0f + ih, 1.0f, 0.0f, w, h, iw, ih },
        { -1.0f - iw, -1.0f + ih, 0.0f, 1.0f, w, h, iw, ih },
        { 1.0f - iw, -1.0f + ih, 1.0f, 1.0f, w, h, iw, ih },
    };
    hr = m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(corners[0]));
    if (SUCCEEDED(hr))
        ++m_statistics.draws;
    return SUCCEEDED(hr);
}

bool Smaa::drawInto(IDirect3DPixelShader9 *program, IDirect3DTexture9 *target, UINT width, UINT height)
{
    IDirect3DSurface9 *surface = nullptr;
    if (FAILED(target->GetSurfaceLevel(0, &surface)))
        return false;
    const bool ok = draw(program, surface, width, height, 0xF);
    surface->Release();
    return ok;
}

// The search decode self-check: the weight pass on a fixed 64 x 16 edge pattern, read back, against the CPU reference of the pass as the shader
// computes it (reference::weightsAsShader with the correct tables).  The exact decode needs 3 bits of sub-texel precision in the bilinear fetch; a driver
// with less, or a damaged search texture, gives other weights.  One stall, once per device.
bool Smaa::selfCheck()
{
    const smaa::reference::Edges pattern = selfCheckPattern();
    const std::vector<uint32_t> expected =
        smaa::reference::weightTexels(smaa::reference::weightsAsShader(pattern, smaa::searchTexture(), m_areaWords));
    IDirect3DTexture9 *edges = nullptr, *target = nullptr;
    IDirect3DSurface9 *targetSurface = nullptr, *copy = nullptr;
    HRESULT hr = makeFilledTexture(m_device, kCheckWidth, kCheckHeight, smaa::reference::edgeTexels(pattern), edges);
    if (SUCCEEDED(hr))
        hr = m_device->CreateTexture(kCheckWidth, kCheckHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &target, nullptr);
    if (SUCCEEDED(hr))
        hr = target->GetSurfaceLevel(0, &targetSurface);
    if (SUCCEEDED(hr))
        hr = m_device->CreateOffscreenPlainSurface(kCheckWidth, kCheckHeight, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr);
    bool drawn = false;
    if (SUCCEEDED(hr))
    {
        // the caller's render target 0 is set again after the draw: the check's target is freed below, and a render target binding would keep that
        // DEFAULT pool texture alive past release() (a plain device's Reset fails while one lives) when the check fails and run() draws nothing more
        IDirect3DSurface9 *callerTarget = nullptr;
        m_device->GetRenderTarget(0, &callerTarget);
        setPassStates();
        bindSampler(0, edges, false);
        bindSampler(1, edges, true);
        bindSampler(2, m_areaTexture, false);
        bindSampler(3, m_searchTexture, false);
        drawn = draw(m_weightsShader, targetSurface, kCheckWidth, kCheckHeight, 0xF);
        for (DWORD stage = 0; stage < kStages; ++stage)
            m_device->SetTexture(stage, nullptr);   // the pattern is freed below; nothing of the check stays bound
        if (callerTarget)
        {
            m_device->SetRenderTarget(0, callerTarget);
            callerTarget->Release();
        }
        if (drawn)
            hr = m_device->GetRenderTargetData(targetSurface, copy);
    }
    int differences = -1, weighted = 0;
    if (drawn && SUCCEEDED(hr))
    {
        D3DLOCKED_RECT locked = {};
        hr = copy->LockRect(&locked, nullptr, D3DLOCK_READONLY);
        if (SUCCEEDED(hr))
        {
            differences = 0;
            for (int y = 0; y < kCheckHeight; ++y)
            {
                const uint32_t *row = reinterpret_cast<const uint32_t *>(static_cast<const unsigned char *>(locked.pBits) +
                                                                         static_cast<size_t>(y) * static_cast<size_t>(locked.Pitch));
                for (int x = 0; x < kCheckWidth; ++x)
                {
                    const uint32_t want = expected[static_cast<size_t>(y) * kCheckWidth + static_cast<size_t>(x)];
                    differences += row[x] != want ? 1 : 0;
                    weighted += want != 0 ? 1 : 0;
                }
            }
            copy->UnlockRect();
        }
    }
    releaseObject(copy);
    releaseObject(targetSurface);
    releaseObject(target);
    releaseObject(edges);
    if (differences < 0)
        return fail("the search decode self-check could not run (" + hrNumber(hr) + ")");
    m_statistics.selfCheckPixels = kCheckWidth * kCheckHeight;
    m_statistics.selfCheckDifferences = differences;
    m_statistics.selfCheckWeighted = weighted;
    if (differences != 0)
    {
        char text[96];
        std::snprintf(text, sizeof text, "the search decode self-check failed (%d of %d pixels differ)", differences, kCheckWidth * kCheckHeight);
        return fail(text);
    }
    return true;
}

bool Smaa::run(IDirect3DDevice9 *device, IDirect3DTexture9 *scene, IDirect3DSurface9 *destination)
{
    if (!device || !scene || !destination)
        return failRun("no device, scene or destination");
    if (device != m_device)
    {
        destroy();
        m_device = device;
    }
    if (!m_available)
        return failRun(m_reason);
    D3DSURFACE_DESC sceneDesc = {}, destinationDesc = {};
    if (FAILED(scene->GetLevelDesc(0, &sceneDesc)) || FAILED(destination->GetDesc(&destinationDesc)) || sceneDesc.Width != destinationDesc.Width ||
        sceneDesc.Height != destinationDesc.Height)
        return failRun("the destination is not of the scene's size");
    // the destination must not be the scene itself: the blend reads its neighbours from the scene while it writes the destination
    IDirect3DSurface9 *sceneLevel = nullptr;
    const bool sceneIsDestination = SUCCEEDED(scene->GetSurfaceLevel(0, &sceneLevel)) && sceneLevel == destination;
    if (sceneLevel)
        sceneLevel->Release();
    if (sceneIsDestination)
        return failRun("the destination is the scene itself");
    const UINT width = sceneDesc.Width, height = sceneDesc.Height;
    if (!m_deviceReady)
    {
        LARGE_INTEGER start = {};
        QueryPerformanceCounter(&start);
        const bool ready = setUpDevice(device, sceneDesc.Format);
        m_statistics.setupMicroseconds = microsecondsSince(start);
        if (!ready)
            return failRun(m_reason);
    }
    std::string why;
    // a scene of another format than the one checked (a float scene after an 8-bit one): checked before it is sampled; not a verdict on the device
    if (sceneDesc.Format != m_checkedFormat && !sceneFormatFits(sceneDesc.Format, why))
        return failRun(why);
    if ((!m_areaTexture || !m_searchTexture) && !makeGeneratedTextures(why))   // after release(): retried at the next run, never a verdict
    {
        ++m_statistics.generatedFailures;
        return failRun(why);
    }
    if ((!m_edgeTexture || m_width != width || m_height != height) && !makeTargets(width, height))
        return failRun("the edge and weight textures could not be made");   // not a verdict on the device (out of memory at this size?): the next run tries again

    setPassStates();
    // pass 1: edges of the scene
    bindSampler(0, scene, false);
    for (DWORD stage = 1; stage < kStages; ++stage)
        bindSampler(stage, nullptr, false);
    bool ok = drawInto(m_edgesShader, m_edgeTexture, width, height);
    const DWORD mask = withoutAlpha(destinationDesc.Format) ? 0x7u : 0xFu;
    if (ok && m_output == OutputEdges)
    {
        bindSampler(0, m_edgeTexture, false);   // the edge texture as it is
        ok = draw(m_copyShader, destination, width, height, mask);
    }
    else if (ok)
    {
        // pass 2: weights from the edges, the area and the search textures
        bindSampler(0, m_edgeTexture, false);
        bindSampler(1, m_edgeTexture, true);
        bindSampler(2, m_areaTexture, false);
        bindSampler(3, m_searchTexture, false);
        ok = drawInto(m_weightsShader, m_weightTexture, width, height);
        if (ok && m_output == OutputWeights)
        {
            bindSampler(0, m_weightTexture, false);
            for (DWORD stage = 1; stage < kStages; ++stage)
                bindSampler(stage, nullptr, false);
            ok = draw(m_copyShader, destination, width, height, mask);
        }
        else if (ok)
        {
            // pass 3: the scene blended with its neighbours by the weights, into the destination
            bindSampler(0, scene, false);
            bindSampler(1, m_weightTexture, false);
            bindSampler(2, nullptr, false);
            bindSampler(3, nullptr, false);
            ok = draw(m_blendShader, destination, width, height, mask);
        }
    }
    m_statistics.lastWidth = width;
    m_statistics.lastHeight = height;
    if (!ok)
        return failRun("a pass could not be drawn");
    m_lastFailure.clear();
    ++m_statistics.runs;
    return true;
}

void Smaa::release()
{
    const bool any = m_areaTexture || m_searchTexture || m_edgeTexture || m_weightTexture;
    releaseObject(m_areaTexture);
    releaseObject(m_searchTexture);
    releaseObject(m_edgeTexture);
    releaseObject(m_weightTexture);
    m_width = m_height = 0;
    if (any)
        ++m_statistics.releases;
}

void Smaa::destroy()
{
    release();
    releaseObject(m_vertexShader);
    releaseObject(m_edgesShader);
    releaseObject(m_weightsShader);
    releaseObject(m_blendShader);
    releaseObject(m_copyShader);
    releaseObject(m_declaration);
    m_device = nullptr;
    m_deviceReady = false;
    m_available = true;
    m_reason.clear();
    m_lastFailure.clear();
    m_checkedFormat = D3DFMT_UNKNOWN;
}
}
