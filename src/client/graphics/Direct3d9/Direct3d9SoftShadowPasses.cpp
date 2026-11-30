// Direct3d9SoftShadowPasses.cpp -- see Direct3d9SoftShadowPasses.h (improvement, no counterpart in the original).
#include "Direct3d9SoftShadowPasses.h"
#include "Direct3d9SoftShadowsShaders.h"

#include "../../../shared/foundation/LayoutAssert.h"   // SWG_PORTABLE_LAYOUT

#include <cmath>
#include <initializer_list>
#include <type_traits>

namespace Direct3d9
{
    namespace SoftShadowPasses
    {
        namespace
        {
            // one vertex of a pass: clip x, y; the parameters (last texel x, y; 1 / width, 1 / height); the quad's colour
            struct Vertex
            {
                float x, y;
                float parameters[4];
                D3DCOLOR colour;
            };
            SWG_PORTABLE_LAYOUT(sizeof(Vertex) == 28, "the declaration's stride (the same on every architecture)");

            const D3DVERTEXELEMENT9 kElements[] = {
                { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
                { 0, 8, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
                { 0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
                D3DDECL_END()
            };

            // the render states the passes change; each is put back to the value read before the first pass
            const D3DRENDERSTATETYPE kStates[] = { D3DRS_STENCILFUNC, D3DRS_CCW_STENCILFUNC, D3DRS_STENCILWRITEMASK, D3DRS_STENCILENABLE, D3DRS_ZENABLE,
                                                   D3DRS_CULLMODE, D3DRS_COLORWRITEENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_SRGBWRITEENABLE };
            enum { S_stencilFunc, S_ccwStencilFunc, S_stencilWriteMask, S_stencilEnable, S_zEnable, S_cull, S_colorWrite, S_blend, S_srgbWrite, S_count };
            static_assert(std::extent<decltype(kStates)>::value == S_count, "one saved value per state");

            // the sampler states of stages 0 and 1 the passes set: POINT, no mip, CLAMP, no sRGB read
            const D3DSAMPLERSTATETYPE kSamplerTypes[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER,
                                                          D3DSAMP_SRGBTEXTURE };
            const DWORD kSamplerValues[] = { D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE, 0 };
            const int kSamplerCount = sizeof(kSamplerTypes) / sizeof(kSamplerTypes[0]);

            template <class T> void releaseObject(T *&p)
            {
                if (p)
                {
                    p->Release();
                    p = nullptr;
                }
            }

            bool keep(const State &state, D3DRENDERSTATETYPE s) { return state.renderState(s) == D3DSTENCILOP_KEEP; }

            // AMD's depth resolve: this value written into D3DRS_POINTSIZE copies the bound depth-stencil into the depth texture at sampler 0
            const DWORD kResz = 0x7fa05000u;

            // R16F can be a render target at this sample count on the device's adapter (CheckDeviceMultiSampleType)
            bool r16fAt(IDirect3DDevice9 *device, D3DMULTISAMPLE_TYPE multiSample, DWORD quality)
            {
                IDirect3D9 *d3d = nullptr;
                if (FAILED(device->GetDirect3D(&d3d)) || !d3d)
                    return false;
                D3DDEVICE_CREATION_PARAMETERS parameters = {};
                device->GetCreationParameters(&parameters);
                const D3DDEVTYPE type = parameters.DeviceType ? parameters.DeviceType : D3DDEVTYPE_HAL;
                DWORD levels = 0;
                const HRESULT hr = d3d->CheckDeviceMultiSampleType(parameters.AdapterOrdinal, type, D3DFMT_R16F, TRUE, multiSample, &levels);
                d3d->Release();
                return SUCCEEDED(hr) && (levels == 0 || quality < levels);
            }
        }

        const char *reasonName(Reason reason)
        {
            switch (reason)
            {
            case R_taken: return "taken";
            case R_primitive: return "primitive";
            case R_stencil: return "stencil";
            case R_depthTest: return "depth test";
            case R_blend: return "blend";
            case R_alphaTest: return "alpha test";
            case R_fog: return "fog";
            case R_scissor: return "scissor";
            case R_depth: return "depth";
            case R_viewport: return "viewport";
            case R_target: return "target";
            case R_device: return "device";
            case R_fill: return "fill mode";
            default: return "?";
            }
        }

        Reason rule(const State &state, D3DPRIMITIVETYPE type, int primitiveCount, const Depth &depth)
        {
            if (type != D3DPT_TRIANGLEFAN || primitiveCount != 2)
                return R_primitive;
            if (!state.renderState(D3DRS_STENCILENABLE) || !keep(state, D3DRS_STENCILFAIL) || !keep(state, D3DRS_STENCILZFAIL) || !keep(state, D3DRS_STENCILPASS))
                return R_stencil;
            if (state.renderState(D3DRS_TWOSIDEDSTENCILMODE) &&
                (!keep(state, D3DRS_CCW_STENCILFAIL) || !keep(state, D3DRS_CCW_STENCILZFAIL) || !keep(state, D3DRS_CCW_STENCILPASS)))
                return R_stencil;
            if (state.renderState(D3DRS_ZENABLE) != D3DZB_FALSE &&
                (state.renderState(D3DRS_ZFUNC) != D3DCMP_ALWAYS || state.renderState(D3DRS_ZWRITEENABLE) != FALSE))
                return R_depthTest;
            if (!state.renderState(D3DRS_ALPHABLENDENABLE) || state.renderState(D3DRS_SRCBLEND) != D3DBLEND_SRCALPHA ||
                state.renderState(D3DRS_DESTBLEND) != D3DBLEND_INVSRCALPHA || state.renderState(D3DRS_BLENDOP) != D3DBLENDOP_ADD ||
                state.renderState(D3DRS_SEPARATEALPHABLENDENABLE))
                return R_blend;
            if (state.renderState(D3DRS_ALPHATESTENABLE))
                return R_alphaTest;
            if (state.renderState(D3DRS_FOGENABLE))
                return R_fog;
            if (state.renderState(D3DRS_SCISSORTESTENABLE))
                return R_scissor;
            if (state.renderState(D3DRS_FILLMODE) != D3DFILL_SOLID)
                return R_fill;
            if (!depth.surface || !depth.texture || (depth.multiSample != D3DMULTISAMPLE_NONE && !depth.resz) || !state.sceneDepthBound())
                return R_depth;
            if (!state.viewportKnown())
                return R_viewport;
            return R_taken;
        }

        int radiusFor(int softness, unsigned scalePercent)
        {
            const int r = static_cast<int>(std::floor(static_cast<double>(softness) * static_cast<double>(scalePercent) / 100.0 + 0.5));
            return r < 1 ? 1 : (r > 8 ? 8 : r);
        }

        Passes::~Passes() { release(); }

        void Passes::releaseTargets()
        {
            releaseObject(m_maskMs);
            releaseObject(m_covSurface);
            releaseObject(m_tmpSurface);
            releaseObject(m_softSurface);
            releaseObject(m_cov);
            releaseObject(m_tmp);
            releaseObject(m_soft);
            m_width = m_height = 0;
            m_multiSample = D3DMULTISAMPLE_NONE;
            m_quality = 0;
            m_format = D3DFMT_UNKNOWN;
        }

        void Passes::setCoverageFormat(D3DFORMAT forced)
        {
            const bool force = forced == D3DFMT_A8R8G8B8;
            if (force != m_forceA8R8G8B8)
                releaseTargets();   // (no call when nothing was made) made again in the other format at the next quad
            m_forceA8R8G8B8 = force;
        }

        void Passes::release()
        {
            releaseTargets();
            releaseObject(m_vs);
            releaseObject(m_mask);
            releaseObject(m_inside);
            releaseObject(m_outside);
            for (int a = 0; a < 2; ++a)
                for (int r = 0; r < 8; ++r)
                    releaseObject(m_blur[a][r]);
            releaseObject(m_declaration);
        }

        int Passes::objectsAlive() const
        {
            int n = 0;
            for (const void *p : { static_cast<const void *>(m_cov), static_cast<const void *>(m_tmp), static_cast<const void *>(m_soft),
                                   static_cast<const void *>(m_covSurface), static_cast<const void *>(m_tmpSurface), static_cast<const void *>(m_softSurface),
                                   static_cast<const void *>(m_vs), static_cast<const void *>(m_mask), static_cast<const void *>(m_inside),
                                   static_cast<const void *>(m_outside), static_cast<const void *>(m_declaration), static_cast<const void *>(m_maskMs) })
                n += p ? 1 : 0;
            for (int a = 0; a < 2; ++a)
                for (int r = 0; r < 8; ++r)
                    n += m_blur[a][r] ? 1 : 0;
            return n;
        }

        bool Passes::ensureTargets(IDirect3DDevice9 *device, UINT width, UINT height, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, bool blur)
        {
            if (m_width != width || m_height != height || m_multiSample != multiSample || m_quality != quality)
            {
                releaseTargets();
                m_width = width;
                m_height = height;
                m_multiSample = multiSample;
                m_quality = quality;
            }
            // one format for every coverage target (the resolve of maskMs into cov copies, it does not convert): R16F where it can be a render target --
            // with maskMs at the depth's sample count too --, else A8R8G8B8 (the mask and the coverage stay exact, the blur in steps of 1/255)
            if (m_format == D3DFMT_UNKNOWN)
                m_format = m_forceA8R8G8B8 || (multiSample != D3DMULTISAMPLE_NONE && !r16fAt(device, multiSample, quality)) ? D3DFMT_A8R8G8B8 : D3DFMT_R16F;
            auto make = [&](IDirect3DTexture9 *&texture, IDirect3DSurface9 *&surface) {
                if (texture)
                    return true;
                const HRESULT hr = device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, m_format, D3DPOOL_DEFAULT, &texture, nullptr);
                if (FAILED(hr) || !texture)
                {
                    texture = nullptr;
                    return false;
                }
                ++m_made;
                if (FAILED(texture->GetSurfaceLevel(0, &surface)) || !surface)
                {
                    surface = nullptr;
                    return false;
                }
                ++m_made;
                return true;
            };
            bool made = make(m_cov, m_covSurface) && (!blur || (make(m_tmp, m_tmpSurface) && make(m_soft, m_softSurface)));
            if (made && multiSample != D3DMULTISAMPLE_NONE && !m_maskMs)
            {
                if (FAILED(device->CreateRenderTarget(width, height, m_format, multiSample, quality, FALSE, &m_maskMs, nullptr)) || !m_maskMs)
                {
                    m_maskMs = nullptr;
                    made = false;
                }
                else
                    ++m_made;
            }
            if (!made && m_format == D3DFMT_R16F)
            {
                // R16F could not be made here: everything again in A8R8G8B8
                releaseTargets();
                m_width = width;
                m_height = height;
                m_multiSample = multiSample;
                m_quality = quality;
                m_format = D3DFMT_A8R8G8B8;
                return ensureTargets(device, width, height, multiSample, quality, blur);
            }
            return made;
        }

        bool Passes::ensurePrograms(IDirect3DDevice9 *device, int radius, bool blur)
        {
            using namespace SoftShadowShaders;
            auto pixel = [&](IDirect3DPixelShader9 *&shader, int program) {
                if (shader)
                    return true;
                if (FAILED(device->CreatePixelShader(reinterpret_cast<const DWORD *>(kPrograms[program].words), &shader)) || !shader)
                {
                    shader = nullptr;
                    return false;
                }
                ++m_made;
                return true;
            };
            if (!m_vs)
            {
                if (FAILED(device->CreateVertexShader(reinterpret_cast<const DWORD *>(kPrograms[P_vertex].words), &m_vs)) || !m_vs)
                {
                    m_vs = nullptr;
                    return false;
                }
                ++m_made;
            }
            if (!m_declaration)
            {
                if (FAILED(device->CreateVertexDeclaration(kElements, &m_declaration)) || !m_declaration)
                {
                    m_declaration = nullptr;
                    return false;
                }
                ++m_made;
            }
            if (!pixel(m_mask, P_mask) || !pixel(m_inside, P_compositeInside) || !pixel(m_outside, P_compositeOutside))
                return false;
            if (blur && (!pixel(m_blur[0][radius - 1], blurProgram(0, radius)) || !pixel(m_blur[1][radius - 1], blurProgram(1, radius))))
                return false;
            return true;
        }

        void Passes::drawRect(IDirect3DDevice9 *device, float x0, float y0, float x1, float y1, const float parameters[4], unsigned argb)
        {
            Vertex v[4];
            const float xs[4] = { x0, x1, x0, x1 }, ys[4] = { y0, y0, y1, y1 };
            for (int i = 0; i < 4; ++i)
            {
                v[i].x = xs[i];
                v[i].y = ys[i];
                for (int k = 0; k < 4; ++k)
                    v[i].parameters[k] = parameters[k];
                v[i].colour = argb;
            }
            device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vertex));
            ++m_passes;
        }

        Reason Passes::draw(IDirect3DDevice9 *device, State &state, D3DPRIMITIVETYPE type, int primitiveCount, const Quad &quad, const Depth &depth, int radius,
                            bool blurZero)
        {
            const Reason why = rule(state, type, primitiveCount, depth);
            if (why != R_taken)
                return why;
            if (radius < 1)
                radius = 1;
            if (radius > 8)
                radius = 8;
            IDirect3DSurface9 *target = nullptr;
            if (FAILED(device->GetRenderTarget(0, &target)) || !target)
                return R_target;
            const bool multisampled = depth.multiSample != D3DMULTISAMPLE_NONE;
            D3DSURFACE_DESC targetDesc, depthDesc = {};
            if (FAILED(target->GetDesc(&targetDesc)) || targetDesc.Width > depth.width || targetDesc.Height > depth.height ||
                (multisampled && (FAILED(depth.surface->GetDesc(&depthDesc)) || targetDesc.MultiSampleType != depthDesc.MultiSampleType)))
            {
                target->Release();
                return R_target;
            }
            const bool blur = !blurZero;
            if (!ensureTargets(device, depth.width, depth.height, multisampled ? depthDesc.MultiSampleType : D3DMULTISAMPLE_NONE,
                               multisampled ? depthDesc.MultiSampleQuality : 0, blur) ||
                !ensurePrograms(device, radius, blur))
            {
                target->Release();
                release();
                return R_device;
            }

            // the values to put back (the caller's caches: no Get* call of the device)
            DWORD saved[S_count];
            for (int i = 0; i < S_count; ++i)
                saved[i] = state.renderState(kStates[i]);
            DWORD savedSamplers[2][kSamplerCount];
            for (DWORD s = 0; s < 2; ++s)
                for (int i = 0; i < kSamplerCount; ++i)
                    savedSamplers[s][i] = state.samplerState(s, kSamplerTypes[i]);
            const D3DVIEWPORT9 viewport = state.viewport();
            const DWORD func = saved[S_stencilFunc];
            const bool twoSided = state.renderState(D3DRS_TWOSIDEDSTENCILMODE) != 0;

            // the quad's rectangle in the clip space of the device viewport (2d.vsh's transform of window pixels)
            const double vw = viewport.Width ? static_cast<double>(viewport.Width) : 1.0, vh = viewport.Height ? static_cast<double>(viewport.Height) : 1.0;
            const float qx0 = static_cast<float>(2.0 * (static_cast<double>(quad.x0) - viewport.X) / vw - 1.0);
            const float qx1 = static_cast<float>(2.0 * (static_cast<double>(quad.x0 + quad.width) - viewport.X) / vw - 1.0);
            const float qy0 = static_cast<float>(1.0 - 2.0 * (static_cast<double>(quad.y0) - viewport.Y) / vh);
            const float qy1 = static_cast<float>(1.0 - 2.0 * (static_cast<double>(quad.y0 + quad.height) - viewport.Y) / vh);
            const float parameters[4] = { static_cast<float>(depth.width - 1), static_cast<float>(depth.height - 1), 1.0f / static_cast<float>(depth.width),
                                          1.0f / static_cast<float>(depth.height) };

            if (multisampled)
            {
                // 0. the multisampled depth into the INTZ texture (AMD's RESZ): the texture at sampler 0, a dummy point drawn with no depth test, no stencil
                // test and no colour writes (into the quad's own target, with its depth), then the code in the point size; the point size the device held
                // is written again at once (State::restorePointSize: the code is no size, and the next resolve must be a change of the state again)
                device->SetTexture(0, depth.texture);
                state.setRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
                state.setRenderState(D3DRS_STENCILENABLE, FALSE);
                state.setRenderState(D3DRS_COLORWRITEENABLE, 0);
                state.setRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                state.setRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
                device->SetVertexDeclaration(m_declaration);
                device->SetVertexShader(m_vs);
                device->SetPixelShader(m_mask);
                Vertex point = {};
                point.colour = quad.argb;
                device->DrawPrimitiveUP(D3DPT_POINTLIST, 1, &point, sizeof(Vertex));
                ++m_passes;
                device->SetRenderState(D3DRS_POINTSIZE, kResz);
                state.restorePointSize();
                ++m_resolves;
                state.setRenderState(D3DRS_STENCILENABLE, saved[S_stencilEnable]);
            }

            // 1. the mask: 1 where the quad's own stencil test passes (write mask 0), into the coverage target of the depth's size (multisampled: maskMs,
            // the stencil test per sample)
            device->SetRenderTarget(0, multisampled ? m_maskMs : m_covSurface);   // (also resets the viewport and the scissor rectangle)
            device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
            device->SetViewport(&viewport);
            state.setRenderState(D3DRS_COLORWRITEENABLE, 0xF);
            state.setRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            state.setRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
            state.setRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            state.setRenderState(D3DRS_STENCILWRITEMASK, 0);
            if (twoSided)
                state.setRenderState(D3DRS_CCW_STENCILFUNC, func);
            device->SetVertexDeclaration(m_declaration);
            device->SetVertexShader(m_vs);
            device->SetPixelShader(m_mask);
            drawRect(device, qx0, qy0, qx1, qy1, parameters, quad.argb);

            // 2. msaa 1: the mask is the coverage; multisampled: the samples' average (the resolve of maskMs into cov)
            if (multisampled)
                device->StretchRect(m_maskMs, nullptr, m_covSurface, nullptr, D3DTEXF_NONE);
            // 3. the blur, without a depth-stencil bound (the INTZ texture is never sampled while bound; a multisampled depth does not go with the blur's
            // single sampled targets)
            for (DWORD s = 0; s < 2; ++s)
                for (int i = 0; i < kSamplerCount; ++i)
                    state.setSamplerState(s, kSamplerTypes[i], kSamplerValues[i]);
            IDirect3DTexture9 *soft = m_cov;
            if (blur)
            {
                device->SetDepthStencilSurface(nullptr);
                state.setRenderState(D3DRS_STENCILENABLE, FALSE);
                state.setRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
                device->SetTexture(0, m_cov);
                device->SetTexture(1, depth.texture);
                device->SetRenderTarget(0, m_tmpSurface);
                device->SetPixelShader(m_blur[0][radius - 1]);
                drawRect(device, -1.0f, 1.0f, 1.0f, -1.0f, parameters, quad.argb);
                device->SetRenderTarget(0, m_softSurface);
                device->SetTexture(0, m_tmp);
                device->SetPixelShader(m_blur[1][radius - 1]);
                drawRect(device, -1.0f, 1.0f, 1.0f, -1.0f, parameters, quad.argb);
                soft = m_soft;
            }
            // the composite's textures before the depth is bound again: the depth texture leaves s1 first
            device->SetTexture(0, m_cov);
            device->SetTexture(1, soft);
            if (blur)
                device->SetDepthStencilSurface(depth.surface);

            // 4. the composite into the quad's target, with the quad's own blend, colour writes and stencil test
            device->SetRenderTarget(0, target);
            device->SetViewport(&viewport);
            for (int i : { S_stencilEnable, S_zEnable, S_colorWrite, S_blend, S_srgbWrite, S_stencilWriteMask })
                state.setRenderState(kStates[i], saved[i]);
            device->SetPixelShader(m_inside);
            drawRect(device, qx0, qy0, qx1, qy1, parameters, quad.argb);
            const DWORD outside = inverseFunction(func);
            state.setRenderState(D3DRS_STENCILFUNC, outside);
            if (twoSided)
                state.setRenderState(D3DRS_CCW_STENCILFUNC, outside);
            device->SetPixelShader(m_outside);
            drawRect(device, qx0, qy0, qx1, qy1, parameters, quad.argb);

            // 5. everything back
            for (int i = 0; i < S_count; ++i)
                state.setRenderState(kStates[i], saved[i]);
            for (DWORD s = 0; s < 2; ++s)
                for (int i = 0; i < kSamplerCount; ++i)
                    state.setSamplerState(s, kSamplerTypes[i], savedSamplers[s][i]);
            state.restoreTexture(0);
            state.restoreTexture(1);
            state.restoreShaders();
            state.restoreVertexDeclaration();
            state.restoreStream0();
            state.restoreScissorRect();
            target->Release();
            return R_taken;
        }
    }
}
