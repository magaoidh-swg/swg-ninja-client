// Direct3d9SceneComposite.cpp -- see Direct3d9SceneComposite.h (improvement, no counterpart in the original).
#include "Direct3d9Internal.h"
#include "Direct3d9SceneComposite.h"
#include "Direct3d9SceneCompositeShaders.h"
#include "Direct3d9StateCache.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Direct3d9
{
    namespace Scene
    {
        namespace Composite
        {
            namespace
            {
                constexpr size_t kProgramCount = sizeof(compositeShaders::kPrograms) / sizeof(compositeShaders::kPrograms[0]);

                bool s_checked = false;                         // this device's capabilities were asked (once per device)
                bool s_usable = false;                          // vs_3_0 and ps_3_0, the vertex program, the declaration and the copy made
                IDirect3DVertexShader9 *s_vertex = nullptr;
                IDirect3DPixelShader9 *s_pixel[kProgramCount] = {};
                bool s_pixelFailed[kProgramCount] = {};
                IDirect3DVertexDeclaration9 *s_declaration = nullptr;
                IDirect3DTexture9 *s_mid = nullptr;             // the intermediate (D3DPOOL_DEFAULT): back buffer width x scene height
                bool s_midFloat = false;
                Counters s_counters;
                unsigned s_missingReported[3] = {};             // per filter, a bit per tap count already logged as missing (until remove)

                template <class T> void releaseAndClear(T *&p)
                {
                    if (p)
                    {
                        p->Release();
                        p = nullptr;
                    }
                }

                void fatalIfFailed(HRESULT hr, const char *what)
                {
                    if (FAILED(hr))
                    {
                        char text[160];
                        std::snprintf(text, sizeof text, "scene target composite: %s failed %%d", what);
                        fatalHr(text, hr);
                    }
                }

                int filterIndex(Filter f) { return f == Filter::Box ? 0 : (f == Filter::Bilinear ? 1 : 2); }
                double radius(Filter f) { return f == Filter::Box ? 0.5 : (f == Filter::Bilinear ? 1.0 : 2.0); }

                // the index in kPrograms of the program of (filter, taps): -2 = the copy; -1 when there is none
                int programIndex(int filter, unsigned taps)
                {
                    for (size_t i = 0; i < kProgramCount; ++i)
                        if (compositeShaders::kPrograms[i].filter == filter && (filter == -2 || compositeShaders::kPrograms[i].taps == static_cast<int>(taps)))
                            return static_cast<int>(i);
                    return -1;
                }

                IDirect3DPixelShader9 *pixelProgram(int index)
                {
                    if (index < 0 || static_cast<size_t>(index) >= kProgramCount || !s_usable)
                        return nullptr;
                    if (!s_pixel[index] && !s_pixelFailed[index])
                    {
                        const compositeShaders::Program &p = compositeShaders::kPrograms[index];
                        const HRESULT hr = device->CreatePixelShader(reinterpret_cast<const DWORD *>(p.words), &s_pixel[index]);
                        if (FAILED(hr) || !s_pixel[index])
                        {
                            s_pixel[index] = nullptr;
                            s_pixelFailed[index] = true;
                            improvementReport("renderScale", "scene target: the composite program %s could not be made (%d): StretchRect instead", p.entry,
                                              static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                        }
                    }
                    return s_pixel[index];
                }

                // a render state for the pass: set when the device (= the plugin's cache) holds another value; named in `touched` for the hand-back
                void passState(Touched &touched, unsigned state, unsigned value)
                {
                    if (touched.renderStates[state >> 5] & (1u << (state & 31)))
                        return;                                         // set by this composite already (every pass uses the same values)
                    if (renderStateCache[state] == value)
                        return;
                    fatalIfFailed(renderDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(state), value), "SetRenderState");
                    touched.renderState(state);
                }

                void passSampler(Touched &touched, unsigned type, unsigned value)
                {
                    if (touched.samplers[0] & (1u << type))
                        return;
                    if (samplerCache[0][type] == value)
                        return;
                    fatalIfFailed(renderDevice->SetSamplerState(0, static_cast<D3DSAMPLERSTATETYPE>(type), value), "SetSamplerState");
                    touched.sampler(0, type);
                }

                // what every pass needs: no depth, no blending, tests or clipping of the game's, fill solid, the programs, POINT / CLAMP fetches on sampler 0
                void beginPasses(Touched &touched)
                {
                    if (!touched.targets)
                    {
                        // a target larger than the window's depth (the intermediate above 100 %) must have none on real Direct3D 9
                        fatalIfFailed(device->SetDepthStencilSurface(nullptr), "SetDepthStencilSurface (none)");
                        touched.targets = true;
                    }
                    passState(touched, D3DRS_ZENABLE, D3DZB_FALSE);
                    passState(touched, D3DRS_STENCILENABLE, FALSE);
                    passState(touched, D3DRS_ALPHABLENDENABLE, FALSE);
                    passState(touched, D3DRS_ALPHATESTENABLE, FALSE);
                    passState(touched, D3DRS_SCISSORTESTENABLE, FALSE);
                    passState(touched, D3DRS_COLORWRITEENABLE, 0xfu);
                    passState(touched, D3DRS_CULLMODE, D3DCULL_NONE);
                    passState(touched, D3DRS_FOGENABLE, FALSE);
                    passState(touched, D3DRS_DITHERENABLE, FALSE);     // the game's shader passes set it: no dither in an exact copy / filter
                    passState(touched, D3DRS_SRGBWRITEENABLE, FALSE);
                    passState(touched, D3DRS_CLIPPLANEENABLE, 0);
                    passState(touched, D3DRS_CLIPPING, TRUE);
                    passState(touched, D3DRS_FILLMODE, D3DFILL_SOLID);
                    passState(touched, D3DRS_ADAPTIVETESS_Y, 0);   // (a value of the game's in the cache; the device's switch itself is below)
                    // The vendor alpha to coverage switches (ATOC, and AMD's A2M1 in the point size) are off here: the scene target's composite() turns
                    // them off before it calls filter() or copy() (a2cOff, which also writes the point size again).  renderStateCache keeps the
                    // game's point size, never the A2M1 code, so a test of the cache for it here could never be true.
                    passSampler(touched, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
                    passSampler(touched, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
                    passSampler(touched, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
                    passSampler(touched, D3DSAMP_MINFILTER, D3DTEXF_POINT);
                    passSampler(touched, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
                    passSampler(touched, D3DSAMP_MIPMAPLODBIAS, 0);
                    passSampler(touched, D3DSAMP_MAXMIPLEVEL, 0);
                    passSampler(touched, D3DSAMP_SRGBTEXTURE, 0);
                    if (!touched.shaders)
                    {
                        fatalIfFailed(device->SetVertexShader(s_vertex), "SetVertexShader");
                        touched.shaders = true;
                    }
                    if (!touched.declaration)
                    {
                        fatalIfFailed(device->SetVertexDeclaration(s_declaration), "SetVertexDeclaration");
                        touched.declaration = true;
                    }
                }

                // one pass: the oversized triangle into `target`, the pixel program reading `source` on sampler 0 with c32 / c33
                void pass(IDirect3DTexture9 *source, IDirect3DSurface9 *target, IDirect3DPixelShader9 *program, const float (&constants)[8], Touched &touched)
                {
                    fatalIfFailed(device->SetRenderTarget(0, target), "SetRenderTarget");
                    fatalIfFailed(renderDevice->SetTexture(0, source), "SetTexture");
                    touched.stage(0);
                    fatalIfFailed(device->SetPixelShader(program), "SetPixelShader");
                    setPixelShaderConstantF(32, constants, 2);
                    touched.pixelConstantFirst = 32;
                    touched.pixelConstantCount = 2;
                    // clip -1 lies on the first column's centre in Direct3D 9: one triangle past the edges covers every centre with no half pixel term
                    static const float kTriangle[3][4] = { { -1.0f, 1.0f, 0.0f, 1.0f }, { 3.0f, 1.0f, 0.0f, 1.0f }, { -1.0f, -3.0f, 0.0f, 1.0f } };
                    fatalIfFailed(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, kTriangle, sizeof kTriangle[0]), "DrawPrimitiveUP");
                    ++s_counters.passes;
                    StateCache::count(RenderStatisticsApi::C_upgradePassDraws);   // the render statistics
                }

                bool deviceHasPrograms(std::string &why)
                {
                    D3DCAPS9 deviceCaps = {};
                    if (FAILED(device->GetDeviceCaps(&deviceCaps)))
                    {
                        why = "the device's capabilities could not be read";
                        return false;
                    }
                    if (deviceCaps.VertexShaderVersion < D3DVS_VERSION(3, 0) || deviceCaps.PixelShaderVersion < D3DPS_VERSION(3, 0))
                    {
                        char text[160];
                        std::snprintf(text, sizeof text, "the device offers vertex programs %lu.%lu and pixel programs %lu.%lu, the filters need 3.0",
                                      (deviceCaps.VertexShaderVersion >> 8) & 255, deviceCaps.VertexShaderVersion & 255, (deviceCaps.PixelShaderVersion >> 8) & 255,
                                      deviceCaps.PixelShaderVersion & 255);
                        why = text;
                        return false;
                    }
                    return true;
                }
            }

            unsigned taps(Filter filter, double ratio)
            {
                const double r = radius(filter) * (std::max)(1.0, ratio);
                return 2u * static_cast<unsigned>(std::ceil(r - 1e-9)) + 2u;
            }

            double kernelWeight(Filter filter, double d)
            {
                d = std::fabs(d);
                if (filter == Filter::Box)
                    return d < 0.5 ? 1.0 : (d == 0.5 ? 0.5 : 0.0);
                if (filter == Filter::Bilinear)
                    return d < 1.0 ? 1.0 - d : 0.0;
                // Mitchell and Netravali, equation 8, B = 0, C = 1/2
                const double b = 0.0, c = 0.5;
                if (d < 1.0)
                    return ((12.0 - 9.0 * b - 6.0 * c) * d * d * d + (-18.0 + 12.0 * b + 6.0 * c) * d * d + (6.0 - 2.0 * b)) / 6.0;
                if (d < 2.0)
                    return ((-b - 6.0 * c) * d * d * d + (6.0 * b + 30.0 * c) * d * d + (-12.0 * b - 48.0 * c) * d + (8.0 * b + 24.0 * c)) / 6.0;
                return 0.0;
            }

            bool create(const Geometry &g, Filter f, std::string &why)
            {
                why.clear();
                if (!s_checked)
                {
                    s_checked = true;
                    s_usable = false;
                    std::string missing;
                    if (deviceHasPrograms(missing))
                    {
                        static const D3DVERTEXELEMENT9 kElements[] = { { 0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
                                                                       D3DDECL_END() };
                        HRESULT hr = device->CreateVertexDeclaration(kElements, &s_declaration);
                        if (SUCCEEDED(hr))
                            hr = device->CreateVertexShader(reinterpret_cast<const DWORD *>(compositeShaders::kVertex), &s_vertex);
                        if (FAILED(hr) || !s_declaration || !s_vertex)
                        {
                            char text[96];
                            std::snprintf(text, sizeof text, "the vertex program could not be made (%d)", static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                            missing = text;
                            releaseAndClear(s_vertex);
                            releaseAndClear(s_declaration);
                        }
                        else
                            s_usable = true;
                    }
                    if (!s_usable)
                        improvementReport("renderScale", "scene target: no composite programs (%s): the scene is stretched with StretchRect (linear filtering)",
                                          missing.c_str());
                }
                if (!s_usable)
                {
                    why = "StretchRect with linear filtering (no vs_3_0 / ps_3_0 programs)";
                    return false;
                }
                // the programs of this size (made now rather than in the first composite); a Reset to another size may need others, made at their first use
                pixelProgram(programIndex(-2, 1));
                const bool scaled = g.sceneW != g.backW || g.sceneH != g.backH;
                const unsigned tx = taps(f, static_cast<double>(g.sceneW) / g.backW), ty = taps(f, static_cast<double>(g.sceneH) / g.backH);
                if (scaled)
                {
                    pixelProgram(programIndex(filterIndex(f), tx));
                    pixelProgram(programIndex(filterIndex(f), ty));
                    releaseAndClear(s_mid);
                    s_midFloat = d3d && SUCCEEDED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat), D3DUSAGE_RENDERTARGET,
                                                                         D3DRTYPE_TEXTURE, D3DFMT_A16B16G16R16F));
                    HRESULT hr = device->CreateTexture(g.backW, g.sceneH, 1, D3DUSAGE_RENDERTARGET, s_midFloat ? D3DFMT_A16B16G16R16F : D3DFMT_A8R8G8B8,
                                                       D3DPOOL_DEFAULT, &s_mid, nullptr);
                    if ((FAILED(hr) || !s_mid) && s_midFloat)
                    {
                        s_midFloat = false;
                        hr = device->CreateTexture(g.backW, g.sceneH, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_mid, nullptr);
                    }
                    if (FAILED(hr) || !s_mid)
                    {
                        s_mid = nullptr;
                        improvementReport("renderScale", "scene target: the composite's intermediate of %ux%u could not be made (%d): StretchRect instead", g.backW,
                                          g.sceneH, static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                    }
                    else if (!s_midFloat)
                        improvementReport("renderScale", "scene target: no 16-bit float render target texture: the composite's intermediate is A8R8G8B8 "
                                                         "(the bicubic filter's overshoot is clipped between its two passes)");
                }
                const char *name = f == Filter::Box ? "box" : (f == Filter::Bilinear ? "bilinear" : "bicubic");
                char text[256];
                if (!scaled)
                    std::snprintf(text, sizeof text, "the scene's size is the back buffer's: an exact copy");
                else if (s_mid)
                    std::snprintf(text, sizeof text, "%s, %u x %u taps in two passes through a %s intermediate of %ux%u (%.1f MB)", name, tx, ty,
                                  s_midFloat ? "16-bit float" : "8-bit", g.backW, g.sceneH,
                                  static_cast<double>(g.backW) * g.sceneH * (s_midFloat ? 8.0 : 4.0) / (1024.0 * 1024.0));
                else
                    std::snprintf(text, sizeof text, "StretchRect with linear filtering (no intermediate)");
                why = text;
                return true;
            }

            void release() { releaseAndClear(s_mid); }

            void remove()
            {
                releaseAndClear(s_mid);
                for (size_t i = 0; i < kProgramCount; ++i)
                {
                    releaseAndClear(s_pixel[i]);
                    s_pixelFailed[i] = false;
                }
                releaseAndClear(s_vertex);
                releaseAndClear(s_declaration);
                s_checked = s_usable = false;
                for (unsigned &r : s_missingReported)
                    r = 0;
            }

            bool programsReady() { return s_usable; }
            bool intermediateIsFloat() { return s_mid && s_midFloat; }
            IDirect3DTexture9 *intermediate() { return s_mid; }

            bool filter(IDirect3DTexture9 *source, unsigned sw, unsigned sh, IDirect3DSurface9 *destination, unsigned dw, unsigned dh, Filter f, bool shift,
                        Touched &touched)
            {
                if (!s_usable || !s_mid || !source || !destination || !sw || !sh || !dw || !dh)
                    return false;
                const double rx = static_cast<double>(sw) / dw, ry = static_cast<double>(sh) / dh;
                const unsigned tx = taps(f, rx), ty = taps(f, ry);
                const int ix = programIndex(filterIndex(f), tx), iy = programIndex(filterIndex(f), ty);
                if (ix < 0 || iy < 0)
                {
                    // no program of this many taps (none is missing for the keys' 50 .. 200 % or the test switch's 25 .. 400 %): logged once per count, then the
                    // caller's StretchRect with linear filtering
                    const unsigned missing = ix < 0 ? tx : ty;
                    const unsigned bit = 1u << (missing < 31 ? missing : 31);
                    const int fi = filterIndex(f);
                    if (!(s_missingReported[fi] & bit))
                    {
                        s_missingReported[fi] |= bit;
                        improvementReport("renderScale", "scene target: no composite program of %u taps for the %s filter: StretchRect with linear filtering instead",
                                          missing, f == Filter::Box ? "box" : (f == Filter::Bilinear ? "bilinear" : "bicubic"));
                    }
                    return false;
                }
                IDirect3DPixelShader9 *const px = pixelProgram(ix);
                IDirect3DPixelShader9 *const py = pixelProgram(iy);
                if (!px || !py)
                    return false;
                IDirect3DSurface9 *mid = nullptr;
                if (FAILED(s_mid->GetSurfaceLevel(0, &mid)) || !mid)
                    return false;
                beginPasses(touched);
                // x: the scene (sw x sh) into the intermediate (dw x sh); c32 = (ratio, 1 / footprint, last along, last across),
                // c33 = (shift, 1 / source width, 1 / source height, axis)
                const float passX[8] = { static_cast<float>(rx), static_cast<float>(1.0 / (std::max)(1.0, rx)), static_cast<float>(sw - 1), static_cast<float>(sh - 1),
                                         static_cast<float>(shift ? 0.5 - 0.5 * rx : 0.0), static_cast<float>(1.0 / sw), static_cast<float>(1.0 / sh), 0.0f };
                pass(source, mid, px, passX, touched);
                // y: the intermediate (dw x sh) into the destination (dw x dh)
                const float passY[8] = { static_cast<float>(ry), static_cast<float>(1.0 / (std::max)(1.0, ry)), static_cast<float>(sh - 1), static_cast<float>(dw - 1),
                                         static_cast<float>(shift ? 0.5 - 0.5 * ry : 0.0), static_cast<float>(1.0 / dw), static_cast<float>(1.0 / sh), 1.0f };
                pass(s_mid, destination, py, passY, touched);
                mid->Release();
                ++s_counters.filterComposites;
                s_counters.tapsX = tx;
                s_counters.tapsY = ty;
                return true;
            }

            bool copy(IDirect3DTexture9 *source, unsigned w, unsigned h, IDirect3DSurface9 *destination, Touched &touched)
            {
                if (!s_usable || !source || !destination || !w || !h)
                    return false;
                IDirect3DPixelShader9 *const program = pixelProgram(programIndex(-2, 1));
                if (!program)
                    return false;
                beginPasses(touched);
                const float constants[8] = { 1.0f, 1.0f, static_cast<float>(w - 1), static_cast<float>(h - 1), 0.0f, static_cast<float>(1.0 / w),
                                             static_cast<float>(1.0 / h), 0.0f };
                pass(source, destination, program, constants, touched);
                ++s_counters.copyComposites;
                return true;
            }

            const Counters &counters() { return s_counters; }
            void resetCounters() { s_counters = Counters(); }
        }
    }
}
