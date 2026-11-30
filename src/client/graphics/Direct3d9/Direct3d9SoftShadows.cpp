// Direct3d9SoftShadows.cpp -- see Direct3d9SoftShadows.h (improvement, no counterpart in the original).
#include "Direct3d9Internal.h"
#include "Direct3d9Ex.h"
#include "Direct3d9GpuTiming.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9SoftShadows.h"
#include "Direct3d9SoftShadowPasses.h"
#include "Direct3d9StateCache.h"
#include "Direct3d9TestSwitches.h"
#include "Direct3d9Timing.h"

#include "ShadowAlphaApi.h"
#include "SoftShadowStatisticsApi.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

namespace Direct3d9
{
    namespace SoftShadows
    {
        bool active = false;
        bool armed = false;
        Marker marker = {};

        namespace
        {
            using SoftShadowStatisticsApi::Statistics;
            static_assert(SoftShadowPasses::R_count <= SoftShadowStatisticsApi::kReasons, "one counter per reason of the passes");
            const D3DFORMAT kIntz = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));
            const D3DFORMAT kResz = static_cast<D3DFORMAT>(MAKEFOURCC('R', 'E', 'S', 'Z'));

            SoftShadowPasses::Passes s_passes;
            Statistics s_statistics = {};       // the counters (`size`, the state and the objects are filled at the query)
            int s_state = SoftShadowStatisticsApi::S_off;
            int s_refusal = SoftShadowStatisticsApi::F_none;
            int s_radius = 0;
            int s_plainLogged = 0;
            bool s_blurZero = false;            // test switches (Recon_TestSoftShadows, Recon_TestSoftShadowCoverage; SWG_DV_SHADOW_BLUR_ZERO)
            bool s_checkCaches = false;
            D3DFORMAT s_coverageForced = D3DFMT_UNKNOWN;
            int s_resolve = SoftShadowStatisticsApi::R_none;   // this device's depth resolve (msaa above 1)
            int s_samples = 1;


            template <class T> void releaseObject(T *&p)
            {
                if (p)
                {
                    p->Release();
                    p = nullptr;
                }
            }

            // the texture the device holds at a stage when the plugin's cache names `textureData` (setTextureStage's rule)
            IDirect3DBaseTexture9 *deviceTextureOf(const void *textureData)
            {
                if (!textureData)
                    return nullptr;
                IDirect3DBaseTexture9 *texture =
                    *reinterpret_cast<IDirect3DBaseTexture9 *const *>(static_cast<const char *>(textureData) + DataLayout::textureD3dTexture);
                if (Ex::active && !texture)
                    texture = Ex::materializeTexture(textureData);
                return texture;
            }

            // State over the plugin's caches: every state the passes set goes through the plugin's own setters, so the caches stay true
            class PluginState : public SoftShadowPasses::State
            {
            public:
                DWORD renderState(D3DRENDERSTATETYPE state) const override { return renderStateCache[state]; }
                void setRenderState(D3DRENDERSTATETYPE state, DWORD value) override { setRenderStateCached(state, value); }
                DWORD samplerState(DWORD sampler, D3DSAMPLERSTATETYPE type) const override { return samplerCache[sampler][type]; }
                void setSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) override
                {
                    if (samplerCache[sampler][type] != value)
                        Direct3d9::setSamplerState(static_cast<int>(sampler), static_cast<int>(type), value);
                }
                // the device's viewport, as the scene target holds it: the game's, scaled for a scaled scene image (the marker's rule compares the game's
                // unscaled values, mark())
                D3DVIEWPORT9 viewport() const override
                {
                    D3DVIEWPORT9 vp = {};
                    Scene::deviceViewport(vp);
                    return vp;
                }
                bool viewportKnown() const override
                {
                    D3DVIEWPORT9 vp;
                    return Scene::active() && Scene::deviceViewport(vp);
                }
                bool sceneDepthBound() const override { return Scene::active() && Scene::isSceneDepth(Scene::boundDepth()); }
                void restoreTexture(DWORD stage) override { device->SetTexture(stage, deviceTextureOf(boundTexture[stage])); }
                void restoreShaders() override
                {
                    device->SetVertexShader(static_cast<IDirect3DVertexShader9 *>(currentVertexShader));
                    device->SetPixelShader(static_cast<IDirect3DPixelShader9 *>(currentPixelShader));
                }
                void restoreVertexDeclaration() override
                {
                    const void *declaration = nullptr;
                    if (StateCache::knownDeclaration(declaration))
                        device->SetVertexDeclaration(static_cast<IDirect3DVertexDeclaration9 *>(const_cast<void *>(declaration)));
                    else
                        device->SetVertexDeclaration(nullptr);   // (not reached: the game's quad set its declaration) the next setVertexBuffer sets its own
                }
                void restoreStream0() override
                {
                    if (streamCache && streamCount > 0)
                        device->SetStreamSource(0, static_cast<IDirect3DVertexBuffer9 *>(streamCache[0].vertexBuffer), static_cast<UINT>(streamCache[0].offset),
                                                static_cast<UINT>(streamCache[0].stride));
                }
                void restoreScissorRect() override
                {
                    if (Scene::active())
                        Scene::restoreScissor();
                }
                void restorePointSize() override
                {
                    if (Scene::active())
                        Scene::restorePointSize();
                    else
                        device->SetRenderState(D3DRS_POINTSIZE, renderStateCache[D3DRS_POINTSIZE]);   // (not reached: a multisampled scene is the target's)
                }
            };

            // the test switch checkCaches: every cache of the plugin before and after the passes
            struct Caches
            {
                unsigned renderStates[256];
                unsigned textureStages[8][33];
                unsigned samplers[16][14];
                const void *textures[16];
                StreamSource streams[16];
                const void *vertexShader, *pixelShader, *declaration;
                bool declarationKnown;
                int viewport[4];
                uint32_t viewportZ[2];
            };
            void snapshot(Caches &c)
            {
                std::memset(&c, 0, sizeof c);
                std::memcpy(c.renderStates, renderStateCache, sizeof c.renderStates);
                std::memcpy(c.textureStages, textureStageCache, sizeof c.textureStages);
                std::memcpy(c.samplers, samplerCache, sizeof c.samplers);
                std::memcpy(c.textures, boundTexture, sizeof c.textures);
                for (int i = 0; i < streamCount && i < 16; ++i)
                    c.streams[i] = streamCache[i];
                c.vertexShader = currentVertexShader;
                c.pixelShader = currentPixelShader;
                c.declarationKnown = StateCache::knownDeclaration(c.declaration);
                c.viewport[0] = viewportX;
                c.viewport[1] = viewportY;
                c.viewport[2] = viewportWidth;
                c.viewport[3] = viewportHeight;
                c.viewportZ[0] = viewportMinZBits;
                c.viewportZ[1] = viewportMaxZBits;
            }
            bool sameCaches(const Caches &a, const Caches &b)
            {
                return std::memcmp(a.renderStates, b.renderStates, sizeof a.renderStates) == 0 &&
                       std::memcmp(a.textureStages, b.textureStages, sizeof a.textureStages) == 0 &&
                       std::memcmp(a.samplers, b.samplers, sizeof a.samplers) == 0 && std::memcmp(a.textures, b.textures, sizeof a.textures) == 0 &&
                       std::memcmp(a.streams, b.streams, sizeof a.streams) == 0 && a.vertexShader == b.vertexShader && a.pixelShader == b.pixelShader &&
                       a.declaration == b.declaration && a.declarationKnown == b.declarationKnown &&
                       std::memcmp(a.viewport, b.viewport, sizeof a.viewport) == 0 && std::memcmp(a.viewportZ, b.viewportZ, sizeof a.viewportZ) == 0;
            }

            void report(const char *format, ...)
            {
                va_list ap;
                va_start(ap, format);
                improvementReportV("shadowSoftness", format, ap);
                va_end(ap);
            }

            void refuse(int refusal, const char *why)
            {
                active = false;
                armed = false;
                s_state = SoftShadowStatisticsApi::S_refused;
                s_refusal = refusal;
                report("shadowSoftness=%d refused (%s); the shadows are drawn as before", sceneSettings().shadowSoftness, why);
            }

            // the scene target's client: the passes' objects go before the target's own release; after each create, the INTZ depth must be there
            class SceneClient : public Scene::Client
            {
            public:
                void release() override { SoftShadows::release(); }
                void create() override
                {
                    if (!active)
                        return;
                    IDirect3DTexture9 *const texture = Scene::depthTexture();
                    if (!texture)
                    {
                        refuse(SoftShadowStatisticsApi::F_depthMade, "the scene target made no INTZ depth-stencil on this device");
                        return;
                    }
                    ++s_statistics.depthMade;                          // every create makes its objects anew
                    s_radius = SoftShadowPasses::radiusFor(sceneSettings().shadowSoftness, Scene::geometry().scalePercent);
                    s_samples = static_cast<int>(Scene::geometry().samples);
                }
            };
            SceneClient s_sceneClient;
        }

        void deviceCreated()
        {
            active = false;
            armed = false;
            s_state = SoftShadowStatisticsApi::S_off;
            s_refusal = SoftShadowStatisticsApi::F_none;
            s_radius = 0;
            s_plainLogged = 0;
            s_resolve = SoftShadowStatisticsApi::R_none;
            s_samples = 1;
            const SceneSettings &settings = sceneSettings();
            if (settings.shadowSoftness <= 0)
                return;   // the key at 0, absent, or enabled=0 (nothing read): no call, no line
            // the msaa the scene target was configured with (the key, or its test switch): above 1 only where the adapter offers RESZ by itself (no vendor
            // override); refused everywhere else, and the target makes no INTZ texture for it
            const unsigned samples = Scene::samplesAsked();
            if (samples > 1)
            {
                if (FAILED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat), D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE,
                                                  kResz)))
                {
                    char why[128];
                    std::snprintf(why, sizeof why, "no depth resolve at msaa %u: this adapter does not offer RESZ", samples);
                    refuse(SoftShadowStatisticsApi::F_msaa, why);
                    Scene::withoutSampledDepth();
                    return;
                }
                s_resolve = SoftShadowStatisticsApi::R_resz;
            }
            if (!stencilBufferPresent)
                refuse(SoftShadowStatisticsApi::F_stencil, "the depth-stencil has no stencil bits");
            else if ((caps.PixelShaderVersion & 0xffffu) < 0x300u || (caps.VertexShaderVersion & 0xffffu) < 0x300u)   // (installDevice keeps the low words)
                refuse(SoftShadowStatisticsApi::F_shaderModel, "no vs_3_0 / ps_3_0");
            else if (FAILED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat), D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE,
                                                   kIntz)))
                refuse(SoftShadowStatisticsApi::F_depthFormat, "no sampleable depth-stencil: INTZ is not offered");
            else if (!Scene::active() || !(samples > 1 ? Scene::settings().resolvedDepth : Scene::settings().sampledDepth))
                refuse(SoftShadowStatisticsApi::F_depthMade, "the scene target has no sampleable depth for it");   // (not reached: settingsFor asks for it)
            if (s_state == SoftShadowStatisticsApi::S_refused)
            {
                s_resolve = SoftShadowStatisticsApi::R_none;
                Scene::withoutSampledDepth();   // the target makes no INTZ depth for refused shadows (and is off when nothing else asked for it)
                return;
            }
            active = true;
            s_state = SoftShadowStatisticsApi::S_on;
            s_radius = SoftShadowPasses::radiusFor(settings.shadowSoftness, Scene::settings().scalePercent);
            s_samples = static_cast<int>(samples);
            Scene::addClient(&s_sceneClient);
            // the client measure's test switch: the blur left out at every quad, so a client run's frames must equal softness 0's (the proof that the
            // passes are the original quad where they do not blur).  Read only here -- the soft shadows on -- through the switches' one reader (never with
            // enabled=0); it only sets the flag Recon_TestSoftShadows sets, and never clears what that export set.
            if (TestSwitches::flag("SWG_DV_SHADOW_BLUR_ZERO"))
            {
                s_blurZero = true;
                TestSwitches::noteAlso("SWG_DV_SHADOW_BLUR_ZERO", "1");
                report("test switch SWG_DV_SHADOW_BLUR_ZERO=1: the soft passes leave the blur out (the frame must equal shadowSoftness=0's)");
            }
            if (samples > 1)
                report("soft stencil shadows on: blur radius %d scene pixels, msaa %u: the scene's multisampled depth-stencil resolved into an INTZ texture "
                       "at every shadow quad (RESZ, which this adapter offers: sample 0 of each pixel), the mask drawn per sample", s_radius, samples);
            else
                report("soft stencil shadows on: blur radius %d scene pixels, the scene's depth-stencil an INTZ texture (the scene target's, %s)", s_radius,
                       Scene::mode() == Scene::Mode::Lite ? "Lite mode: the window's size" : "the scene's size");
        }

        void removeDevice()
        {
            release();
            if (s_state == SoftShadowStatisticsApi::S_on)
                report("soft stencil shadows: %u quads soft, %u drawn as before, %u other stencil-tested fans%s", s_statistics.quads, s_statistics.plain,
                       s_statistics.stencilFans, s_resolve == SoftShadowStatisticsApi::R_resz ? ", the depth resolved at each (RESZ)" : "");
            Scene::removeClient(&s_sceneClient);
            active = false;
            armed = false;
        }

        int mark(const Marker &m)
        {
            ++s_statistics.markers;
            armed = active && markerArms(sceneSettings(), m, viewportX, viewportY, viewportWidth, viewportHeight);
            marker = armed ? m : Marker();
            if (armed)
                ++s_statistics.armed;
            return armed ? 1 : 0;
        }

        bool drawPrimitive(D3DPRIMITIVETYPE type, int, int primitiveCount)
        {
            if (!armed)
            {
                if (type == D3DPT_TRIANGLEFAN && primitiveCount == 2 && renderStateCache[D3DRS_STENCILENABLE])
                    ++s_statistics.stencilFans;   // a stencil-tested fan of two triangles the marker did not name
                return false;
            }
            armed = false;
            Caches before;
            if (s_checkCaches)
                snapshot(before);
            PluginState state;
            // the marker's rectangle is in the game's (window) pixels, as the viewport the rule compared it with; the passes draw it in the bound target's
            // pixels, as the device viewport (scaled for a scaled scene image, with the viewport's own rounding: the quad stays the viewport)
            SoftShadowPasses::Quad quad = { marker.argb, marker.x0, marker.y0, marker.width, marker.height };
            if (Scene::active())
                Scene::toBoundPixels(quad.x0, quad.y0, quad.width, quad.height);
            const unsigned passesBefore = s_passes.passesDrawn(), resolvesBefore = s_passes.depthResolves();
            s_passes.setCoverageFormat(s_coverageForced);
            SoftShadowPasses::Reason why;
            {
                // measurement: the passes' GPU time (SWG_DV_GPU_TIMING) and CPU time (the breakdown)
                const GpuTiming::Scope gpuTime(GpuTiming::P_shadows);
                const Timing::Scope cpuTime(RenderTimingApi::P_softShadowPasses);
                why = s_passes.draw(device, state, type, primitiveCount, quad, sceneDepth(), s_radius, s_blurZero);
            }
            s_statistics.passes += s_passes.passesDrawn() - passesBefore;
            s_statistics.depthResolves += s_passes.depthResolves() - resolvesBefore;
            StateCache::count(RenderStatisticsApi::C_upgradePassDraws, s_passes.passesDrawn() - passesBefore);   // the render statistics
            ++s_statistics.reasons[why < SoftShadowStatisticsApi::kReasons ? why : 0];
            if (s_checkCaches)
            {
                Caches after;
                snapshot(after);
                ++s_statistics.cacheChecks;
                if (!sameCaches(before, after))
                    ++s_statistics.cacheMismatches;
            }
            if (why == SoftShadowPasses::R_taken)
            {
                ++s_statistics.quads;
                return true;
            }
            ++s_statistics.plain;
            if (s_plainLogged < 4)
            {
                ++s_plainLogged;
                report("the marked shadow quad was drawn as before (%s)%s", SoftShadowPasses::reasonName(why), s_plainLogged == 4 ? "; no more such lines" : "");
            }
            return false;
        }

        SoftShadowPasses::Depth sceneDepth()
        {
            const Scene::Geometry g = Scene::geometry();
            const bool there = Scene::active() && Scene::depthTexture() != nullptr;
            // (D3DMULTISAMPLE_TYPE numbers the sample counts themselves: 2 .. 16)
            const D3DMULTISAMPLE_TYPE multiSample = g.samples > 1 ? static_cast<D3DMULTISAMPLE_TYPE>(g.samples) : D3DMULTISAMPLE_NONE;
            SoftShadowPasses::Depth depth = { there ? Scene::depthSurface() : nullptr, there ? Scene::depthTexture() : nullptr, g.sceneW, g.sceneH, multiSample,
                                              g.scalePercent, multiSample != D3DMULTISAMPLE_NONE && s_resolve == SoftShadowStatisticsApi::R_resz };
            return depth;
        }

        void release()
        {
            armed = false;
            const bool any = s_passes.objectsAlive() > 0;
            s_passes.release();
            if (any)
                ++s_statistics.releases;
        }
    }
}

// The game side's marker of the stencil shadows' darkening quad (ShadowAlphaApi.h): called by ShadowVolume::renderShadowAlpha right before the quad's
// draw.  Arms that draw only while the soft shadows are on; makes no Direct3D call.
extern "C" __declspec(dllexport) int __cdecl Recon_ShadowAlpha(unsigned argb, int x0, int y0, int width, int height)
{
    const Direct3d9::SoftShadows::Marker m = { argb, x0, y0, width, height };
    if (Direct3d9::Scene::active())
        Direct3d9::Scene::shadowMarker();   // the scene target's census (SWG_D3D9_SCENE_TRACE): the next draw is the darkening quad; a bool store
    return Direct3d9::SoftShadows::mark(m);
}

static_assert(std::is_same<decltype(&Recon_ShadowAlpha), ShadowAlphaApi::ShadowAlphaFunction>::value, "Recon_ShadowAlpha is a ShadowAlphaApi::ShadowAlphaFunction");

// Diagnostic export (SoftShadowStatisticsApi.h): the counters since the plugin was loaded and the state of the current device.  No Direct3D call.
extern "C" __declspec(dllexport) int __cdecl Recon_GetSoftShadowStatistics(SoftShadowStatisticsApi::Statistics *out)
{
    using namespace Direct3d9::SoftShadows;
    if (!out || out->size != sizeof(SoftShadowStatisticsApi::Statistics))
        return 0;
    *out = s_statistics;
    out->size = sizeof(SoftShadowStatisticsApi::Statistics);
    out->state = s_state;
    out->refusal = s_refusal;
    out->softness = Direct3d9::sceneSettings().shadowSoftness;
    out->radius = s_radius;
    out->objectsAlive = static_cast<unsigned>(s_passes.objectsAlive());
    out->objectsMade = s_passes.objectsMade();
    // the scene target's INTZ depth while the soft shadows use it
    const bool depth = active && Direct3d9::Scene::active() && Direct3d9::Scene::depthTexture() != nullptr;
    out->depthAlive = depth ? 1u : 0u;
    out->coverageFormat = static_cast<int>(s_passes.coverageFormat());
    out->sceneDepthSurface = depth ? Direct3d9::Scene::depthSurface() : nullptr;
    out->sceneDepthTexture = depth ? Direct3d9::Scene::depthTexture() : nullptr;
    out->samples = s_samples;
    out->resolve = s_resolve;
    out->coverageForced = s_coverageForced == D3DFMT_A8R8G8B8 ? static_cast<int>(D3DFMT_A8R8G8B8) : 0;
    return 1;
}

static_assert(std::is_same<decltype(&Recon_GetSoftShadowStatistics), SoftShadowStatisticsApi::GetStatisticsFunction>::value, "the statistics export's type");

// Test export (SoftShadowStatisticsApi.h): blurZero leaves the blur out (soft = cov: the frame must equal the original quad's), checkCaches compares every
// cache of the plugin before and after each quad's passes.  Never called by the game.
extern "C" __declspec(dllexport) void __cdecl Recon_TestSoftShadows(int blurZero, int checkCaches)
{
    Direct3d9::SoftShadows::s_blurZero = blurZero != 0;
    Direct3d9::SoftShadows::s_checkCaches = checkCaches != 0;
}

static_assert(std::is_same<decltype(&Recon_TestSoftShadows), SoftShadowStatisticsApi::TestFunction>::value, "the test export's type");

// Test export (SoftShadowStatisticsApi.h): D3DFMT_A8R8G8B8 (21) forces the coverage targets' fallback format (a device that cannot render R16F, none
// among the devices tested); 0 gives the choice back to the passes.  The targets are made again at the next quad.  Never called by the game.
extern "C" __declspec(dllexport) void __cdecl Recon_TestSoftShadowCoverage(int format)
{
    Direct3d9::SoftShadows::s_coverageForced = format == static_cast<int>(D3DFMT_A8R8G8B8) ? D3DFMT_A8R8G8B8 : D3DFMT_UNKNOWN;
}

static_assert(std::is_same<decltype(&Recon_TestSoftShadowCoverage), SoftShadowStatisticsApi::TestCoverageFunction>::value, "the coverage export's type");
