// Direct3d9SmaaFrame.cpp -- see Direct3d9SmaaFrame.h (improvement, no counterpart in the original).
//
// The pass it drives implements SMAA 1x (Jimenez, Echevarria, Sousa, Gutierrez, Eurographics 2012) and MLAA
// (Reshetov, HPG 2009; Jimenez et al., GPU Pro 2, 2011) -- see Direct3d9Smaa.h.  No code from any other project.
#include "Direct3d9Internal.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9Smaa.h"
#include "Direct3d9SmaaFrame.h"
#include "Direct3d9StateCache.h"

#include "SmaaStatisticsApi.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace Direct3d9
{
    namespace SmaaFrame
    {
        namespace
        {
            using SmaaStatisticsApi::Statistics;

            Smaa s_smaa;
            Statistics s_statistics = {};       // the counters of this file (the pass's own and the state are filled at the query)
            bool s_asked = false;               // smaa (or aa=smaa) on this device
            int s_state = SmaaStatisticsApi::S_off;
            std::string s_reason;               // a refusal's or the unavailability's reason
            unsigned s_samples = 1;
            int s_stateReported = -1;           // the state of the last line (one line per new outcome, not per Reset)
            std::string s_failureReported;      // the last failure reason logged (one line per new reason)
            unsigned s_failureLines = 0;
            bool s_repeatReported = false, s_scissorReported = false;
            unsigned s_ranInSerial = 0;         // Lite: the scene serial of the last run (Scene::sceneSerial)
            unsigned s_postsAtCreate = 0;       // the post pass's calls before this device (the counters run since the plugin was loaded)
            bool s_ranInSerialValid = false;

            void report(const char *format, ...)
            {
                va_list ap;
                va_start(ap, format);
                improvementReportV("smaa", format, ap);
                va_end(ap);
            }

            void reportState()
            {
                if (s_state == s_stateReported)
                    return;
                s_stateReported = s_state;
                if (s_state == SmaaStatisticsApi::S_on)
                {
                    const Scene::Geometry g = Scene::geometry();
                    const bool sameSize = g.sceneW == g.backW && g.sceneH == g.backH;
                    if (Scene::mode() == Scene::Mode::Lite)
                        report("on (SMAA 1x on the 3D scene before the UI; threshold 0.10, local contrast 2.0, search 32 pixels each way; the scene target's Lite "
                               "mode: the back buffer copied at the marker, the result written back)");
                    else
                        report("on (SMAA 1x on the 3D scene before the UI; threshold 0.10, local contrast 2.0, search 32 pixels each way; at the scene's %ux%u "
                               "(%u %%), %s)",
                               g.sceneW, g.sceneH, g.scalePercent,
                               // as run() decides: the destination itself only in the back buffer's size and format (an HDR float scene
                               // at 100 % goes through the scene-size texture and the composite's copy)
                               !sameSize ? "before the scale filter" :
                               g.colorFormat == static_cast<D3DFORMAT>(backBufferFormat) ? "written into the back buffer" :
                               "into a scene-size texture, then copied (the float scene is not in the back buffer's format)");
                }
                else if (s_state == SmaaStatisticsApi::S_refused)
                    report("off with msaa %u (Direct3D 9 cannot read the samples)", s_samples);
                else if (s_state == SmaaStatisticsApi::S_unavailable)
                    report("not available (%s): off", s_reason.c_str());
            }

            // the device back to the plugin's caches after the pass (the scene target's handBack): everything run() may have changed (Direct3d9Smaa.h)
            void touchAll(Scene::Touched &touched)
            {
                for (size_t i = 0; i < Smaa::kRenderStateCount; ++i)
                    touched.renderState(static_cast<unsigned>(Smaa::kRenderStates[i]));
                for (unsigned stage = 0; stage < Smaa::kStages; ++stage)
                {
                    touched.stage(stage);
                    for (size_t i = 0; i < Smaa::kSamplerStateCount; ++i)
                        touched.sampler(stage, static_cast<unsigned>(Smaa::kSamplerStates[i]));
                }
                touched.shaders = true;
                touched.declaration = true;
                touched.targets = true;
                // what the hand-back binds again by the caches' raw pointers, held across the pass:
                // the pass's own bindings may drop the device's last reference of an object the game released after its last scene draw
                if (streamCache && streamCount > 0)
                    touched.hold(static_cast<IDirect3DVertexBuffer9 *>(streamCache[0].vertexBuffer));
                touched.hold(static_cast<IDirect3DVertexShader9 *>(currentVertexShader));
                touched.hold(static_cast<IDirect3DPixelShader9 *>(currentPixelShader));
                const void *declaration = nullptr;
                if (StateCache::knownDeclaration(declaration))
                    touched.hold(static_cast<IDirect3DVertexDeclaration9 *>(const_cast<void *>(declaration)));
                ++s_statistics.handBacks;
            }

            void reportFailure(const std::string &why)
            {
                if (why == s_failureReported || s_failureLines >= 8)
                    return;
                s_failureReported = why;
                ++s_failureLines;
                report("a run drew nothing (%s); tried again at the next frame%s", why.c_str(), s_failureLines == 8 ? "; no more such lines" : "");
            }

            class Post : public Scene::PostPass
            {
            public:
                IDirect3DTexture9 *run(IDirect3DTexture9 *in, const Scene::Destination &destination, Scene::Touched &touched) override
                {
                    ++s_statistics.posts;
                    const bool lite = Scene::mode() == Scene::Mode::Lite;
                    // what the composite does with the scene when SMAA draws nothing: Full -- the copy / filter reads it; Lite -- the back buffer still holds it
                    IDirect3DTexture9 *const passThrough = lite ? nullptr : in;
                    if (s_state != SmaaStatisticsApi::S_on || !in || !destination.surface)
                        return passThrough;
                    if (lite)
                    {
                        // a second composite of one BeginScene / EndScene pair would anti-alias the pixels the first one wrote into the back buffer again
                        const unsigned serial = Scene::sceneSerial();
                        if (s_ranInSerialValid && s_ranInSerial == serial)
                        {
                            ++s_statistics.skippedRepeat;
                            if (!s_repeatReported)
                            {
                                s_repeatReported = true;
                                report("a second composite in one frame (the back buffer read before the marker): in the Lite mode SMAA runs once a frame, the "
                                       "scene drawn after the read is not anti-aliased");
                            }
                            return nullptr;
                        }
                        s_ranInSerial = serial;
                        s_ranInSerialValid = true;
                    }
                    if (renderStateCache[D3DRS_SCISSORTESTENABLE])
                    {
                        // the passes turn the test off and the hand-back sets the game's rectangle again; the game is not known to leave it on here
                        ++s_statistics.scissorOn;
                        if (!s_scissorReported)
                        {
                            s_scissorReported = true;
                            report("the scissor test was on at the composite (the passes turn it off; the hand-back sets the game's rectangle again)");
                        }
                    }
                    // the destination itself when the scene has its size and format (Lite, forced 100 %); else the scene-size texture the filter reads
                    const Scene::Geometry g = Scene::geometry();
                    const bool direct = lite || (g.sceneW == destination.width && g.sceneH == destination.height &&
                                                 g.colorFormat == static_cast<D3DFORMAT>(backBufferFormat));
                    IDirect3DTexture9 *scratch = nullptr;
                    IDirect3DSurface9 *target = destination.surface, *scratchLevel = nullptr;
                    if (!direct)
                    {
                        scratch = Scene::scratch(0);
                        if (!scratch || FAILED(scratch->GetSurfaceLevel(0, &scratchLevel)) || !scratchLevel)
                        {
                            ++s_statistics.scratchMissing;
                            reportFailure("the scene-size texture of the scale filter could not be made");
                            return passThrough;
                        }
                        target = scratchLevel;
                    }
                    touchAll(touched);
                    const uint32_t drawsBefore = s_smaa.statistics().draws;
                    const bool ok = s_smaa.run(device, in, target);
                    // the pass's draws in the render statistics, as the composite's and the soft shadows' are
                    StateCache::count(RenderStatisticsApi::C_upgradePassDraws, s_smaa.statistics().draws - drawsBefore);
                    if (scratchLevel)
                        scratchLevel->Release();
                    if (!ok)
                    {
                        if (!s_smaa.available())
                        {
                            s_state = SmaaStatisticsApi::S_unavailable;
                            s_reason = s_smaa.reason();
                            reportState();
                            // the verdict stays for the device: the post pass goes, so the Lite mode stops copying the
                            // back buffer at every marker for nothing (this composite still copies the scene back below); create() does not register it again
                            Scene::setPostPass(nullptr);
                        }
                        else
                            reportFailure(s_smaa.lastFailure());
                        // nothing drawn into the destination: Full -- the scene is copied / filtered as without SMAA; Lite -- the scene's copy goes back into
                        // the back buffer (a pass that failed half way may have drawn into it)
                        return in;
                    }
                    if (direct)
                    {
                        ++s_statistics.intoDestination;
                        return nullptr;
                    }
                    ++s_statistics.intoScratch;
                    return scratch;
                }
            };
            Post s_post;

            // the scene target's client: the pass's DEFAULT objects before the target's own; at every create the msaa rule (after the device's fallback)
            class Client : public Scene::Client
            {
            public:
                void release() override
                {
                    ++s_statistics.clientReleases;
                    s_smaa.release();
                    s_ranInSerialValid = false;
                }
                void create() override
                {
                    ++s_statistics.clientCreates;
                    if (s_state == SmaaStatisticsApi::S_unavailable)
                        return;                                  // the verdict of this device stays
                    s_samples = Scene::samplesInUse();
                    if (s_samples >= 2)
                    {
                        // SMAA is off with msaa: the composite stays msaa's own (no post pass registered)
                        Scene::setPostPass(nullptr);
                        s_state = SmaaStatisticsApi::S_refused;
                    }
                    else
                    {
                        Scene::setPostPass(&s_post);
                        s_state = SmaaStatisticsApi::S_on;
                    }
                    reportState();
                }
            };
            Client s_client;
        }

        void deviceCreated()
        {
            s_asked = false;
            s_state = SmaaStatisticsApi::S_off;
            s_reason.clear();
            s_samples = 1;
            s_stateReported = -1;
            s_failureReported.clear();
            s_failureLines = 0;
            s_repeatReported = s_scissorReported = false;
            s_ranInSerialValid = false;
            s_postsAtCreate = s_statistics.posts;
            if (!sceneSettings().smaa)
                return;                                          // the key off, absent, or enabled=0 (nothing read): no call, no line
            s_asked = true;
            std::string why;
            // the plugin's copy of the device's caps (no Direct3D call; [Direct3d9] maxPixelShaderVersion may have lowered its shader versions, and a
            // limit below 3.0 refuses SMAA as well); the first run checks the device's own caps and formats again
            if (!Smaa::capabilitiesFit(caps, why) || !Scene::active() || !Scene::settings().post)
            {
                s_state = SmaaStatisticsApi::S_unavailable;
                s_reason = why.empty() ? "the scene target has no post pass for it" : why;   // (the second: not reached, settingsFor asks for it)
                reportState();
                Scene::withoutPost();                            // the target makes nothing for SMAA (and is off when nothing else asked for it)
                return;
            }
            Scene::addClient(&s_client);                         // create() registers the post pass, or refuses it with msaa 2 or more
        }

        void removeDevice()
        {
            Scene::setPostPass(nullptr);
            Scene::removeClient(&s_client);
            if (s_asked && s_statistics.posts > s_postsAtCreate)   // (refused or unavailable from the start: its one line said it all)
            {
                const Smaa::Statistics &p = s_smaa.statistics();
                report("%u run(s) (%u into the back buffer, %u into the scene-size texture), %u drew nothing, %u second composite(s) of a frame left out; the pass's "
                       "objects made %u time(s), released %u time(s); the first run's set-up %.2f ms (the self-check %.2f ms)",
                       p.runs, s_statistics.intoDestination, s_statistics.intoScratch, p.failures, s_statistics.skippedRepeat,
                       p.textureSetups, p.releases, p.setupMicroseconds / 1000.0, p.selfCheckMicroseconds / 1000.0);
            }
            s_smaa.destroy();
            s_asked = false;
            s_state = SmaaStatisticsApi::S_off;
            s_ranInSerialValid = false;
        }

        void fillStatistics(Statistics &out)
        {
            const Smaa::Statistics &p = s_smaa.statistics();
            out = s_statistics;
            out.size = sizeof out;
            out.state = s_state;
            out.samples = s_samples;
            out.liteMode = (s_asked && Scene::active() && Scene::mode() == Scene::Mode::Lite) ? 1 : 0;
            out.runs = p.runs;
            out.failures = p.failures;
            out.deviceSetups = p.deviceSetups;
            out.textureSetups = p.textureSetups;
            out.releases = p.releases;
            out.generatedFailures = p.generatedFailures;
            out.formatChecks = p.formatChecks;
            out.lastWidth = p.lastWidth;
            out.lastHeight = p.lastHeight;
            out.selfCheckPixels = p.selfCheckPixels;
            out.selfCheckDifferences = p.selfCheckDifferences;
            out.selfCheckWeighted = p.selfCheckWeighted;
            out.setupMicroseconds = p.setupMicroseconds;
            out.selfCheckMicroseconds = p.selfCheckMicroseconds;
            out.available = s_smaa.available() ? 1 : 0;
            const std::string &why = !s_reason.empty() ? s_reason : s_smaa.lastFailure();
            std::snprintf(out.reason, sizeof out.reason, "%s", why.c_str());
        }

        void setTestSwitches(bool skipSelfCheck, bool damageSearchTexture)
        {
            Smaa::TestSwitches t;
            t.skipSelfCheck = skipSelfCheck;
            t.damageSearchTexture = damageSearchTexture;
            s_smaa.setTestSwitches(t);
        }
    }
}

// Diagnostic export, not in the original: the counters of [ClientImprovements] smaa (SmaaStatisticsApi.h).  statistics->size must be sizeof(Statistics);
// returns 1, or 0 for a wrong size.
extern "C" __declspec(dllexport) int __cdecl Recon_GetSmaaStatistics(SmaaStatisticsApi::Statistics *statistics)
{
    if (!statistics || statistics->size != sizeof(SmaaStatisticsApi::Statistics))
        return 0;
    Direct3d9::SmaaFrame::fillStatistics(*statistics);
    return 1;
}

// Test hook, not in the original: the pass's test switches (the tracing mock has no pixels: the self-check skipped; the self-check's negative case).
// Called before the first frame of a device; the product never calls it.
extern "C" __declspec(dllexport) void __cdecl Recon_TestSmaa(int skipSelfCheck, int damageSearchTexture)
{
    Direct3d9::SmaaFrame::setTestSwitches(skipSelfCheck != 0, damageSearchTexture != 0);
}
