// Direct3d9SceneTarget.cpp -- see Direct3d9SceneTarget.h (improvement, no counterpart in the original).
#include "Direct3d9Internal.h"
#include "Direct3d9Ex.h"
#include "Direct3d9GpuTiming.h"
#include "Direct3d9SceneComposite.h"
#include "Direct3d9SceneSettings.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9StateCache.h"
#include "Direct3d9TestSwitches.h"
#include "Direct3d9Timing.h"

#include "SceneLayerApi.h"
#include "SceneTargetTestApi.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace Direct3d9
{
    bool scissorEnabled = false;
    int scissorX = 0, scissorY = 0, scissorWidth = 0, scissorHeight = 0;

    namespace Scene
    {
        bool g_active = false;

        namespace
        {
            enum class Phase { None, Scene, Ui };
            // what render target 0 is: the back buffer, the scene colour, the bloom's proxy, or another target of the game's (a texture)
            enum class Bound { Back, Scene, Proxy, Other };
            // what the depth-stencil is: the window's automatic one, the scene's, the Lite mode's INTZ one, none, or one the plugin set for a texture
            enum class Depth { Window, Scene, Lite, None };
            enum class Trigger { Marker, EndScene, Read };
            enum class Bias { Plain, Area, Edge };

            Settings s_settings;
            Mode s_mode = Mode::Off;
            Phase s_phase = Phase::None;
            Bound s_bound = Bound::Back;
            Depth s_depthBound = Depth::Window;
            bool s_created = false;
            bool s_dirty = false, s_proxyDirty = false;
            bool s_windowDepthClearedThisFrame = false;   // the marker's Clear of the window depth (Full mode)
            bool s_gameUiDepthCleared = false;            // the game cleared the depth in the UI phase of this frame
            bool s_trace = false;
            bool s_liteSwitch = false;
            unsigned s_sceneSerial = 0;                   // beginScene calls (sceneSerial(): one BeginScene / EndScene pair from the next)
            std::string s_dumpFolder;                           // SWG_DV_SCENE_DUMP: where the scene image goes at every back buffer read
            unsigned s_dumps = 0;
            bool s_dumpProblemReported = false;

            // the device's objects
            IDirect3DSurface9 *s_back = nullptr, *s_windowDepth = nullptr;     // the plugin's references (not ours): valid from create() to release()
            IDirect3DTexture9 *s_colorTex = nullptr;                           // the scene colour (a texture when StretchRect from textures is allowed)
            IDirect3DSurface9 *s_color = nullptr;                              // the surface drawn into: its level 0, a plain render target surface, or
                                                                               // (samples > 1) a multisampled render target surface
            IDirect3DSurface9 *s_colorResolve = nullptr;                       // samples > 1: the single sampled resolve (s_colorTex's level 0, or a surface)
            bool s_colorResolved = false;                                      // samples > 1: the resolve holds the scene as drawn (no draw since)
            IDirect3DTexture9 *s_depthTex = nullptr;                           // INTZ (sampledDepth at 1 sample: s_depth is its level; resolvedDepth at
                                                                               // samples > 1: the resolve's 1-sample texture beside the multisampled s_depth)
            IDirect3DSurface9 *s_depth = nullptr;                              // the scene's depth-stencil (Full; multisampled with the colour), or the INTZ level (Lite)
            IDirect3DTexture9 *s_proxyTex = nullptr;                           // what the game's binds of the bloom texture sample
            IDirect3DSurface9 *s_proxySurface = nullptr;                       // what is drawn into: s_proxyTex's level 0, or (samples > 1) a multisampled surface
            IDirect3DSurface9 *s_proxyLevel = nullptr;                         // samples > 1: s_proxyTex's level 0, the proxy's resolve
            bool s_samplesLowered = false;                                     // the device or the budget gave fewer samples than asked
            bool s_floatRefusedReported = false;                               // the float scene's refusal logged once per install
            bool s_floatForHdr = false;                                        // the float scene is the HDR highlights' (floatScene), not a test switch's
            unsigned s_samplesReported = 0;                                    // the count of the last fallback line (one line per change, not per Reset)
            const void *s_proxyKey = nullptr;                                  // the texture data of the game's texture the proxy stands for
            IDirect3DTexture9 *s_scratch[2] = {};
            bool s_colorIsTexture = false;
            bool s_stretchFromTexture = false;                                 // D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES (and no test switch against it)
            bool s_programs = false;                                           // the composite's programs exist on this device (Direct3d9SceneComposite.h)
            std::string s_compositeText;                                       // what the composite does, for the create line
            unsigned s_stretchComposites = 0;                                  // composites made with StretchRect (the exact copy, or the linear fallback)
            Geometry s_geometry;
            bool s_sizeLimited = false;
            unsigned s_maxEdgeW = 0, s_maxEdgeH = 0;

            // the point sizes the device holds (D3DRS_POINTSIZE, _MIN, _MAX); renderStateCache keeps the game's values
            const unsigned kPointStates[3] = { D3DRS_POINTSIZE, D3DRS_POINTSIZE_MIN, D3DRS_POINTSIZE_MAX };
            unsigned s_pointHeld[3] = {};
            Bias s_c9 = Bias::Plain;                                           // the bias the c9 on the device was computed with
            // what Direct3D 9 holds as viewport / scissor rectangle, in the game's coordinates: a SetRenderTarget(0) resets both to the whole target
            bool s_viewportWhole = true, s_scissorWhole = true;
            int s_vpX = 0, s_vpY = 0, s_vpW = 0, s_vpH = 0;
            uint32_t s_vpMinZ = 0, s_vpMaxZ = 0x3f800000u;
            int s_scX = 0, s_scY = 0, s_scW = 0, s_scH = 0;

            // alpha to coverage: the vendor switch of this device, chosen at every create.  None: msaaAlphaToCoverage not asked, the
            // scene not multisampled, or no switch answers on this device.  Atoc: D3DRS_ADAPTIVETESS_Y = 'ATOC' (NVIDIA, Intel; DXVK with another vendor
            // than AMD); renderStateCache keeps the game's 0 for that state, s_a2cHeld says what the device holds.  A2m1: D3DRS_POINTSIZE = 'A2M1' (AMD;
            // DXVK reporting AMD), switched off with 'A2M0' and the point size written again: while it is on, s_pointHeld[0] holds the FourCC.
            enum class A2c { None, Atoc, A2m1 };
            const unsigned kAtoc = MAKEFOURCC('A', 'T', 'O', 'C'), kA2m1 = MAKEFOURCC('A', '2', 'M', '1'), kA2m0 = MAKEFOURCC('A', '2', 'M', '0');
            A2c s_a2c = A2c::None;
            bool s_a2cHeld = false;                                            // the device holds the switch on
            std::string s_a2cReported;                                         // the text of the last route line (one line per new outcome, not per Reset)

            PostPass *s_postPass = nullptr;
            DrawHook *s_drawHook = nullptr;
            std::vector<Client *> s_clients;
            std::string s_reportKey = "renderScale";                           // the key(s) its lines are reported under (reportKey())

            ReconSceneTargetInfo s_counters = {};                              // the counters part of the test export
            unsigned s_traceBindings = 0, s_traceDraws = 0;
            // the census (SWG_D3D9_SCENE_TRACE): draws by phase (scene, ui) x target (back, scene, proxy, other) x kind (3D, 2D, unknown) x stencil (off, on)
            unsigned s_census[2][4][3][2] = {};
            // the rest of the census of the game's frames (SWG_D3D9_SCENE_TRACE only): what a client
            // run's thousands of frames hold beyond the trace's first 400 lines.  Reported at remove.
            struct Census
            {
                unsigned c9[2][4];             // 2D draws by phase (scene, ui) x the vertex program's use of c9 (c9Use: reads it, reads no c9, none, relative only)
                unsigned stencil2d[2];         // stencil-tested 2D draws of the scene phase: [0] right after the shadow marker (the darkening quad), [1] any other
                unsigned alpha[9][2];          // alpha-tested draws into a scene image: the device's ALPHAFUNC (1 .. 8) x blending (0 off, 1 on)
                unsigned alphaRefZero[9][2];   // ... of them with ALPHAREF 0
                unsigned alphaRefMin[9][2], alphaRefMax[9][2];
                unsigned uiDepth[3][2];        // UI-phase draws depth-tested before a depth Clear of the UI's own: kind (3D, 2D, unknown) x depth writes (off, on)
                unsigned uiDepthFunc[9];       // ... by the device's ZFUNC
                unsigned clears[2][4][2];      // Clears by phase x target x (0: the viewport is the whole target, 1: a part of it)
                unsigned frames, pairs, pairsAfterMarker, drawsAfterMarker, compositesAfterMarker;
            };
            Census s_cs = {};
            struct Shape
            {
                int target, type, count, stencil, marked, c9, vx, vy, vw, vh, scissor;   // scissor: 1 the scissor test leaves out a part
                unsigned n;
            };
            std::vector<Shape> s_shapes;                                       // the 2D draws of the scene phase by shape (the first 48 shapes)
            std::vector<std::string> s_partClears;                             // the first Clears of a part of a target (described)
            bool s_shadowMarked = false;                                       // the shadow marker came and no draw since (the next draw is its quad)
            bool s_frameMarked = false;                                        // the marker came in this frame (since the last Present)
            bool s_lateScene = false;                                          // the BeginScene pair open now came after the frame's marker
            const void *s_c9Program = nullptr;                                 // c9Use's last answer, for this program (cleared at every BeginScene)
            int s_c9ProgramUse = 1;
            // SWG_D3D9_SCENE_STATE_CHECK=1: Recon_TestSceneStateMismatches around every marker -- the device against the plugin's caches when the
            // marker comes (what the game left) and after the marker's composite, hand-back and target switch
            bool s_stateCheck = false;
            unsigned s_stateChecks[2] = {}, s_stateChecksDisagreeing[2] = {}, s_stateDisagreements[2] = {}, s_stateLines = 0;

            void report(const char *format, ...)
            {
                va_list ap;
                va_start(ap, format);
                improvementReportV(s_reportKey.c_str(), format, ap);
                va_end(ap);
            }

            // the keys that make these settings active (shadowSoftness alone is not renderScale)
            std::string keysOf(const Settings &s)
            {
                std::string k;
                auto add = [&](const char *name) { k += (k.empty() ? "" : " + ") + std::string(name); };
                if (s.scalePercent != 100 || s.force)
                    add("renderScale");
                if (s.samples > 1)
                    add("msaa");
                if (s.sampledDepth || s.resolvedDepth)
                    add("shadowSoftness");
                if (s.post && sceneSettings().smaa)
                    add("smaa");                                     // smaa alone at 100 % is the Lite mode too, not renderScale
                if (s.color != ColorFormat::Native && s_floatForHdr)
                    add("hdr");                                      // (the HDR highlights' float scene; a test switch's float scene stays renderScale's)
                return k.empty() ? std::string("renderScale") : k;   // (the post pass of the test switch SWG_D3D9_SCENE_LITE alone)
            }

            // a test switch of the environment (Direct3d9TestSwitches.h: none is read with [ClientImprovements] enabled=0)
            bool envFlag(const char *name, std::string &text)
            {
                return TestSwitches::read(name, text);
            }

            template <class T> void releaseAndClear(T *&p)
            {
                if (p)
                {
                    p->Release();
                    p = nullptr;
                }
            }

            const char *boundName(Bound b)
            {
                switch (b)
                {
                case Bound::Scene: return "scene";
                case Bound::Proxy: return "proxy";
                case Bound::Other: return "other";
                default: return "back buffer";
                }
            }
            const char *phaseName() { return s_phase == Phase::Scene ? "scene" : (s_phase == Phase::Ui ? "ui" : "none"); }

            void fatalIfFailed(HRESULT hr, const char *what)
            {
                if (FAILED(hr))
                {
                    char text[160];
                    std::snprintf(text, sizeof text, "scene target: %s failed %%d", what);
                    fatalHr(text, hr);
                }
            }

            // a StretchRect / ColorFill of the scene target's own: counted for the render statistics (RenderStatisticsApi C_upgradePassCopies)
            void copied(HRESULT hr, const char *what)
            {
                StateCache::count(RenderStatisticsApi::C_upgradePassCopies);
                fatalIfFailed(hr, what);
            }

            bool boundScaled()
            {
                return s_mode == Mode::Full && s_created && (s_bound == Bound::Scene || s_bound == Bound::Proxy) &&
                       (s_geometry.sceneW != s_geometry.backW || s_geometry.sceneH != s_geometry.backH);
            }
            bool boundMultisampled() { return s_mode == Mode::Full && s_created && (s_bound == Bound::Scene || s_bound == Bound::Proxy) && s_geometry.samples > 1; }

            void traceBinding(const char *why)
            {
                if (!s_trace || s_traceBindings >= 400)
                    return;
                ++s_traceBindings;
                report("scene target trace: bind #%u (%s): render target %s, depth %s, phase %s", s_traceBindings, why, boundName(s_bound),
                       s_depthBound == Depth::Scene ? "scene" : (s_depthBound == Depth::Window ? "window" : (s_depthBound == Depth::Lite ? "lite INTZ" : "none")),
                       phaseName());
            }

            // (census) how the bound vertex program uses c9, the 2D transform constant: 0 it reads c9, 1 it reads no c9, 2 no vertex program is bound,
            // 3 it reads the constants only relative to a0 (c9 perhaps).  The Direct3D 9 token format: an instruction token (bit 31 clear) followed by its
            // parameter tokens (bit 31 set; from version 2.0 on their count is also in bits 24 .. 27), comments (0xFFFE, the count in bits 16 .. 30), def /
            // defi / defb with their literal tokens; a parameter's register type is bits 28 .. 30 with bits 11 .. 12 above them (2 = a constant), its number
            // bits 0 .. 10, bit 13 the relative address mode.
            int c9Use()
            {
                IDirect3DVertexShader9 *vs = nullptr;
                if (FAILED(device->GetVertexShader(&vs)) || !vs)
                    return 2;
                if (vs == s_c9Program)
                {
                    vs->Release();
                    return s_c9ProgramUse;
                }
                std::vector<DWORD> t;
                UINT bytes = 0;
                if (SUCCEEDED(vs->GetFunction(nullptr, &bytes)) && bytes >= 8)
                {
                    t.resize(bytes / 4);
                    if (FAILED(vs->GetFunction(t.data(), &bytes)))
                        t.clear();
                }
                s_c9Program = vs;
                vs->Release();
                bool direct = false, relative = false;
                const unsigned major = t.empty() ? 0u : (t[0] >> 8) & 0xffu;
                size_t i = 1;
                while (i < t.size() && t[i] != 0x0000ffffu)
                {
                    const DWORD op = t[i] & 0xffffu;
                    if (op == 0xfffeu) { i += 1 + ((t[i] >> 16) & 0x7fffu); continue; }   // a comment
                    if (op == 0x51u || op == 0x30u) { i += 6; continue; }                 // def / defi: the register and four literals
                    if (op == 0x2fu) { i += 3; continue; }                                // defb: the register and one literal
                    size_t n = 0;
                    if (major >= 2)
                        n = (t[i] >> 24) & 0xfu;
                    else
                        while (i + 1 + n < t.size() && (t[i + 1 + n] & 0x80000000u))
                            ++n;
                    for (size_t k = 1; k <= n && i + k < t.size(); ++k)
                    {
                        const DWORD p = t[i + k];
                        if (!(p & 0x80000000u) || ((((p >> 28) & 7u) | ((p >> 8) & 0x18u)) != 2u))
                            continue;
                        if (p & 0x2000u)
                            relative = true;
                        else if ((p & 0x7ffu) == 9u)
                            direct = true;
                    }
                    i += 1 + n;
                }
                s_c9ProgramUse = t.empty() ? 1 : (direct ? 0 : (relative ? 3 : 1));
                return s_c9ProgramUse;
            }

            // (census) the scissor test is on with a rectangle of the game's that leaves out a part of the bound target (a target of another
            // size counts as a part whenever the game set a rectangle since its switch)
            bool scissorPartOfTarget()
            {
                if (renderStateCache[D3DRS_SCISSORTESTENABLE] == 0 || s_scissorWhole)
                    return false;
                if (s_bound == Bound::Other)
                    return true;
                return !(s_scX <= 0 && s_scY <= 0 && static_cast<long long>(s_scX) + s_scW >= static_cast<long long>(s_geometry.backW) &&
                         static_cast<long long>(s_scY) + s_scH >= static_cast<long long>(s_geometry.backH));
            }

            // SWG_D3D9_SCENE_STATE_CHECK: the device against the caches (testStateMismatches); `where` 0 when the marker comes, 1 after it
            void stateCheck(int where, unsigned marker)
            {
                static const char *const kWhere[2] = { "when the marker came", "after the marker" };
                static const char *const kKind[6] = { "?", "render state", "sampler state", "texture (the stage is empty in the cache)", "vertex shader",
                                                      "pixel shader" };
                ReconStateMismatch entries[24];
                const int n = testStateMismatches(entries, 24);
                ++s_stateChecks[where];
                if (n <= 0)
                    return;
                ++s_stateChecksDisagreeing[where];
                s_stateDisagreements[where] += static_cast<unsigned>(n);
                for (int i = 0; i < n && i < 24 && s_stateLines < 80; ++i, ++s_stateLines)
                {
                    const ReconStateMismatch &e = entries[i];
                    report("scene target state check, marker %u, %s: %s %u%s: device %llu, cache %llu", marker, kWhere[where], kKind[e.kind < 6 ? e.kind : 0],
                           e.kind == 2 ? e.index / 256 : e.index, e.kind == 2 ? (" type " + std::to_string(e.index % 256)).c_str() : "",
                           static_cast<unsigned long long>(e.device), static_cast<unsigned long long>(e.cache));
                }
            }

            // ---- the device state that follows the bound target's scale -----------------------------------------------------------------------------
            void scaledRect(int x, int y, int w, int h, long &x0, long &y0, long &x1, long &y1)
            {
                x0 = scaleEdge(x, s_geometry.sceneW, s_geometry.backW);
                y0 = scaleEdge(y, s_geometry.sceneH, s_geometry.backH);
                x1 = scaleEdge(static_cast<long>(x) + w, s_geometry.sceneW, s_geometry.backW);
                y1 = scaleEdge(static_cast<long>(y) + h, s_geometry.sceneH, s_geometry.backH);
                if (w > 0 && x1 <= x0) x1 = x0 + 1;    // a viewport of at least one pixel
                if (h > 0 && y1 <= y0) y1 = y0 + 1;
            }

            // c9: the screen space -> clip space scale / bias of the 2D vertex programs, from the game's viewport (viewportX ..)
            void uploadC9(Bias bias)
            {
                float c9[4];
                if (bias == Bias::Plain)
                {
                    // the plugin's own formula (setViewportImpl), unchanged: the window's pixels or another target's
                    const int x = viewportX, y = viewportY, w = viewportWidth, h = viewportHeight;
                    c9[0] = static_cast<float>(2.0 / static_cast<double>(w));
                    c9[1] = static_cast<float>(-2.0 / static_cast<double>(h));
                    c9[2] = static_cast<float>(-1.0 - static_cast<double>(x + x) / static_cast<double>(w));
                    c9[3] = static_cast<float>(static_cast<double>(y + y) / static_cast<double>(h) + 1.0);
                }
                else
                {
                    // the scaled viewport (VX, VW) and the scale: area x' = (x + 0.5) sx - 0.5, edge x' = x sx - 0.5
                    long x0, y0, x1, y1;
                    scaledRect(viewportX, viewportY, viewportWidth, viewportHeight, x0, y0, x1, y1);
                    const double sx = s_geometry.sx, sy = s_geometry.sy;
                    const double vx = static_cast<double>(x0), vy = static_cast<double>(y0);
                    const double vw = static_cast<double>(x1 - x0), vh = static_cast<double>(y1 - y0);
                    const double ox = bias == Bias::Area ? 0.5 * sx - 0.5 : -0.5;
                    const double oy = bias == Bias::Area ? 0.5 * sy - 0.5 : -0.5;
                    c9[0] = static_cast<float>(2.0 * sx / vw);
                    c9[1] = static_cast<float>(-2.0 * sy / vh);
                    c9[2] = static_cast<float>(2.0 * (ox - vx) / vw - 1.0);
                    c9[3] = static_cast<float>(1.0 - 2.0 * (oy - vy) / vh);
                }
                setVertexShaderConstantF(9, c9, 1);
                s_c9 = bias;
            }

            Bias biasForDraws()
            {
                if (!boundScaled() && !boundMultisampled())
                    return Bias::Plain;
                if (s_settings.edge == EdgeMode::Area)
                    return Bias::Area;
                if (s_settings.edge == EdgeMode::Edge)
                    return Bias::Edge;
                return renderStateCache[D3DRS_STENCILENABLE] ? Bias::Edge : Bias::Area;
            }

            unsigned scaledPointSize(unsigned bits)
            {
                if (!boundScaled())
                    return bits;
                float f;
                std::memcpy(&f, &bits, 4);
                f = static_cast<float>(static_cast<double>(f) * s_geometry.sy);
                unsigned out;
                std::memcpy(&out, &f, 4);
                return out;
            }

            // the alpha to coverage switch on or off on the device (only with a route; the caller knows it changes).  Off on the A2M1 route leaves the point
            // size unknown: applyPointSizes writes it next
            void a2cSwitch(bool on)
            {
                if (s_a2c == A2c::Atoc)
                    fatalIfFailed(renderDevice->SetRenderState(D3DRS_ADAPTIVETESS_Y, on ? kAtoc : 0u), "SetRenderState (ATOC)");
                else
                {
                    fatalIfFailed(renderDevice->SetRenderState(D3DRS_POINTSIZE, on ? kA2m1 : kA2m0), "SetRenderState (A2M1)");
                    s_pointHeld[0] = on ? kA2m1 : kA2m0;
                }
                s_a2cHeld = on;
                ++s_counters.a2cSwitches;
            }

            void applyPointSizes()
            {
                // AMD's switch lives in the point size: off first ('A2M0'), then the real size below (a real point size alone does not turn the driver's
                // switch off on AMD's own driver; on DXVK it would)
                if (s_a2cHeld && s_a2c == A2c::A2m1)
                    a2cSwitch(false);
                for (int i = 0; i < 3; ++i)
                {
                    const unsigned want = scaledPointSize(renderStateCache[kPointStates[i]]);
                    if (want != s_pointHeld[i])
                    {
                        const HRESULT hr = renderDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(kPointStates[i]), want);
                        fatalIfFailed(hr, "SetRenderState (point size)");
                        s_pointHeld[i] = want;
                    }
                }
            }

            // the switch off when the device holds it on (and on the A2M1 route the game's point size, scaled, written again)
            void a2cOff()
            {
                if (!s_a2cHeld)
                    return;
                a2cSwitch(false);
                if (s_a2c == A2c::A2m1)
                    applyPointSizes();
            }

            // a draw into a scene image (multisampled whenever a route exists) whose pass has the alpha test GREATER / GREATEREQUAL and no
            // blending gets the switch on; every other draw has it off.  Point lists never on the A2M1 route (the FourCC sits in their point size).
            void alphaToCoverageRule(D3DPRIMITIVETYPE type)
            {
                const unsigned func = renderStateCache[D3DRS_ALPHAFUNC];
                const bool want = (s_bound == Bound::Scene || s_bound == Bound::Proxy) && renderStateCache[D3DRS_ALPHATESTENABLE] != 0 &&
                                  (func == static_cast<unsigned>(D3DCMP_GREATER) || func == static_cast<unsigned>(D3DCMP_GREATEREQUAL)) && renderStateCache[D3DRS_ALPHABLENDENABLE] == 0 &&
                                  !(s_a2c == A2c::A2m1 && type == D3DPT_POINTLIST);
                if (want && !s_a2cHeld)
                    a2cSwitch(true);
                else if (!want)
                    a2cOff();
                if (want)
                    ++s_counters.a2cDraws;
            }

            // the route of this device (create): ATOC when the device answers its format; else A2M1 when the adapter is AMD's (0x1002) and its
            // driver answers 'A2M1', or the object is DXVK's (DXVK honours A2M1 for AMD without answering the format); else none.  `line` gets the log text
            A2c chooseA2c(unsigned samples, std::string &line)
            {
                line.clear();
                if (s_mode != Mode::Full || !s_settings.alphaToCoverage)
                    return A2c::None;
                if (samples <= 1)
                {
                    line = "unavailable: the scene is not multisampled on this device (msaa " + std::to_string(s_settings.samples) +
                           " asked, 1 sample): alpha-tested draws keep the alpha test";
                    return A2c::None;
                }
                if (!d3d)
                    return A2c::None;
                const D3DFORMAT adapter = static_cast<D3DFORMAT>(adapterFormat);
                if (SUCCEEDED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, adapter, 0, D3DRTYPE_SURFACE, static_cast<D3DFORMAT>(kAtoc))))
                {
                    line = "on: alpha-tested draws without blending into the multisampled scene through the ATOC switch (D3DRS_ADAPTIVETESS_Y; the device "
                           "answers the ATOC format); plain coverage from the alpha";
                    return A2c::Atoc;
                }
                D3DADAPTER_IDENTIFIER9 id = {};
                const unsigned vendor = SUCCEEDED(d3d->GetAdapterIdentifier(adapterOrdinal, 0, &id)) ? id.VendorId : adapterIdentifier.VendorId;
                char text[320];
                if (vendor == 0x1002)
                {
                    const bool dxvk = rendererObjectIsDxvk(d3d, nullptr);
                    if (dxvk || SUCCEEDED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, adapter, 0, D3DRTYPE_SURFACE, static_cast<D3DFORMAT>(kA2m1))))
                    {
                        std::snprintf(text, sizeof text, "on: alpha-tested draws without blending into the multisampled scene through AMD's A2M1 switch "
                                                         "(D3DRS_POINTSIZE; vendor 0x%04x, %s); plain coverage from the alpha",
                                      vendor, dxvk ? "DXVK" : "the driver answers the A2M1 format");
                        line = text;
                        return A2c::A2m1;
                    }
                }
                std::snprintf(text, sizeof text, "unavailable on this device (no ATOC format%s, vendor 0x%04x): alpha-tested draws keep the alpha test",
                              vendor == 0x1002 ? ", no A2M1 format" : "", vendor);
                line = text;
                return A2c::None;
            }

            // the viewport the device gets for the game's (s_vp*): scaled for a scaled scene image
            D3DVIEWPORT9 viewportForDevice()
            {
                D3DVIEWPORT9 vp;
                if (boundScaled())
                {
                    long x0, y0, x1, y1;
                    scaledRect(s_vpX, s_vpY, s_vpW, s_vpH, x0, y0, x1, y1);
                    vp.X = static_cast<DWORD>(x0);
                    vp.Y = static_cast<DWORD>(y0);
                    vp.Width = static_cast<DWORD>(x1 - x0);
                    vp.Height = static_cast<DWORD>(y1 - y0);
                }
                else
                {
                    vp.X = static_cast<DWORD>(s_vpX);
                    vp.Y = static_cast<DWORD>(s_vpY);
                    vp.Width = static_cast<DWORD>(s_vpW);
                    vp.Height = static_cast<DWORD>(s_vpH);
                }
                std::memcpy(&vp.MinZ, &s_vpMinZ, 4);
                std::memcpy(&vp.MaxZ, &s_vpMaxZ, 4);
                return vp;
            }
            void applyViewportToDevice()
            {
                const D3DVIEWPORT9 vp = viewportForDevice();
                fatalIfFailed(device->SetViewport(&vp), "SetViewport");
            }

            void applyScissorToDevice()
            {
                RECT rect;
                if (boundScaled())
                {
                    long x0, y0, x1, y1;
                    scaledRect(s_scX, s_scY, s_scW, s_scH, x0, y0, x1, y1);
                    rect.left = x0;
                    rect.top = y0;
                    rect.right = x1;
                    rect.bottom = y1;
                }
                else
                {
                    rect.left = s_scX;
                    rect.top = s_scY;
                    rect.right = s_scX + s_scW;
                    rect.bottom = s_scY + s_scH;
                }
                fatalIfFailed(device->SetScissorRect(&rect), "SetScissorRect");
            }

            // after the scene target itself changed render target 0: Direct3D reset the viewport and the scissor rectangle to the whole target; what the
            // device held before (in the game's coordinates) is set again for the new target's scale, and c9 and the point sizes follow the scale
            void reapplyAfterOwnSwitch()
            {
                if (!s_viewportWhole)
                    applyViewportToDevice();
                if (!s_scissorWhole)
                    applyScissorToDevice();
                uploadC9(biasForDraws());
                applyPointSizes();
            }

            // the game's own switch (setRenderTargetImpl, restoreDefaultRenderTarget): Direct3D reset the viewport and the scissor rectangle, as without the
            // scene target; c9 and the point sizes follow the new target's scale
            void afterGameSwitch()
            {
                s_viewportWhole = s_scissorWhole = true;
                const Bias b = biasForDraws();
                if (b != s_c9)
                    uploadC9(b);
                applyPointSizes();
            }

            IDirect3DSurface9 *phaseColor() { return (s_mode == Mode::Full && s_phase == Phase::Scene) ? s_color : s_back; }
            Depth phaseDepthKind()
            {
                if (s_mode == Mode::Full && s_phase == Phase::Scene)
                    return s_depth ? Depth::Scene : Depth::None;
                if (s_mode == Mode::Lite && s_depth)
                    return Depth::Lite;
                return s_windowDepth ? Depth::Window : Depth::None;
            }
            IDirect3DSurface9 *depthOf(Depth d)
            {
                switch (d)
                {
                case Depth::Scene:
                case Depth::Lite: return s_depth;
                case Depth::Window: return s_windowDepth;
                default: return nullptr;
                }
            }

            void bindColor(IDirect3DSurface9 *surface, Bound kind)
            {
                fatalIfFailed(device->SetRenderTarget(0, surface), "SetRenderTarget");
                s_bound = kind;
            }
            // `force`: the device may hold another depth than s_depthBound says (a pass of the hand-back set its own, e.g. none for a target larger than
            // the window's depth)
            void bindDepth(Depth d, bool force = false)
            {
                if (!force && s_depthBound == d)
                    return;
                fatalIfFailed(device->SetDepthStencilSurface(depthOf(d)), "SetDepthStencilSurface");
                s_depthBound = d;
            }

            // ---- objects ---------------------------------------------------------------------------------------------------------------------------------
            unsigned bytesOf(D3DFORMAT f)
            {
                switch (f)
                {
                case D3DFMT_A16B16G16R16F: return 8;
                case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_D16: return 2;
                default: return 4;
                }
            }

            int objectsAlive()
            {
                int n = 0;
                for (const void *p : { static_cast<const void *>(s_colorTex), static_cast<const void *>(s_color), static_cast<const void *>(s_depthTex),
                                       static_cast<const void *>(s_depth), static_cast<const void *>(s_proxyTex), static_cast<const void *>(s_proxySurface),
                                       static_cast<const void *>(s_colorResolve), static_cast<const void *>(s_proxyLevel),
                                       static_cast<const void *>(s_scratch[0]), static_cast<const void *>(s_scratch[1]),
                                       static_cast<const void *>(Composite::intermediate()) })
                    if (p)
                        ++n;
                return n;
            }

            void releaseProxy()
            {
                if (s_proxyTex || s_proxySurface)
                    ++s_counters.proxiesDropped;
                releaseAndClear(s_proxyLevel);
                releaseAndClear(s_proxySurface);
                releaseAndClear(s_proxyTex);
                s_proxyKey = nullptr;
                s_proxyDirty = false;
            }

            D3DMULTISAMPLE_TYPE multisampleType(unsigned samples)
            {
                return samples > 1 ? static_cast<D3DMULTISAMPLE_TYPE>(samples) : D3DMULTISAMPLE_NONE;
            }

            // the device allows `samples` for a render target / depth-stencil of this format (CheckDeviceMultiSampleType, quality level 0 is enough)
            bool samplesAllowed(D3DFORMAT format, unsigned samples)
            {
                if (samples <= 1)
                    return true;
                if (!d3d)
                    return false;
                DWORD levels = 0;
                return SUCCEEDED(d3d->CheckDeviceMultiSampleType(adapterOrdinal, D3DDEVTYPE_HAL, format, presentParameters.Windowed, multisampleType(samples), &levels));
            }

            // the game left the proxy after drawing into it: at samples > 1 its samples are resolved into the texture the game's binds sample, before anything
            // samples it.  At 1 sample the texture is what was drawn into.
            void leaveProxy()
            {
                if (s_bound != Bound::Proxy || !s_proxyDirty || !s_proxyLevel || !s_proxySurface)
                    return;
                copied(device->StretchRect(s_proxySurface, nullptr, s_proxyLevel, nullptr, D3DTEXF_NONE), "StretchRect (the proxy's resolve)");
                ++s_counters.proxyResolves;
                s_proxyDirty = false;
            }

            bool makeProxy(const void *key, IDirect3DBaseTexture9 *real)
            {
                releaseProxy();
                D3DFORMAT format = static_cast<D3DFORMAT>(backBufferFormat);
                if (real && real->GetType() == D3DRTYPE_TEXTURE)
                {
                    D3DSURFACE_DESC desc;
                    if (SUCCEEDED(static_cast<IDirect3DTexture9 *>(real)->GetLevelDesc(0, &desc)))
                        format = desc.Format;
                }
                if (s_settings.floatProxy && s_geometry.colorFormat == D3DFMT_A16B16G16R16F)
                    format = D3DFMT_A16B16G16R16F;                       // (SWG_D3D9_SCENE_FLOAT=2) the bloom's scene unclamped too
                const unsigned samples = s_geometry.samples;
                if (!samplesAllowed(format, samples))
                {
                    // the proxy is drawn with the scene's depth, so it must have the scene's samples: without them the bloom's scene stays at the window's size
                    report("scene target: the bloom's scene texture (format %d) cannot have %u samples on this device: drawn at the window's size, not as a proxy",
                           static_cast<int>(format), samples);
                    return false;
                }
                HRESULT hr = device->CreateTexture(s_geometry.sceneW, s_geometry.sceneH, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &s_proxyTex, nullptr);
                if (SUCCEEDED(hr) && s_proxyTex)
                    hr = s_proxyTex->GetSurfaceLevel(0, samples > 1 ? &s_proxyLevel : &s_proxySurface);
                if (SUCCEEDED(hr) && samples > 1)
                    hr = device->CreateRenderTarget(s_geometry.sceneW, s_geometry.sceneH, format, multisampleType(samples), 0, FALSE, &s_proxySurface, nullptr);
                if (FAILED(hr) || !s_proxyTex || !s_proxySurface)
                {
                    report("scene target: the proxy of the bloom's scene texture could not be made (%d): drawn at the window's size",
                           static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                    releaseAndClear(s_proxyLevel);
                    releaseAndClear(s_proxySurface);
                    releaseAndClear(s_proxyTex);
                    return false;
                }
                s_proxyKey = key;
                ++s_counters.proxiesMade;
                if (samples > 1)
                    ++s_counters.proxiesMultisampled;
                if (s_counters.proxiesMade <= 3)
                    report("scene target: a render target texture of the window's size (%ux%u, the bloom's scene) is drawn and sampled at %ux%u%s", s_geometry.backW,
                           s_geometry.backH, s_geometry.sceneW, s_geometry.sceneH,
                           samples > 1 ? (", drawn multisampled and resolved into a texture when the game leaves it") : "");
                // a stage that holds the game's texture keeps the real one on the device (setTextureStage skips an unchanged texture): set the proxy there
                for (int stage = 0; stage < 16; ++stage)
                {
                    if (Direct3d9::boundTexture[stage] == key)
                    {
                        fatalIfFailed(renderDevice->SetTexture(static_cast<DWORD>(stage), s_proxyTex), "SetTexture (proxy)");
                        ++s_counters.proxyStageRebinds;
                    }
                }
                return true;
            }

            void releaseObjects()
            {
                releaseProxy();
                releaseAndClear(s_scratch[0]);
                releaseAndClear(s_scratch[1]);
                releaseAndClear(s_colorResolve);
                releaseAndClear(s_color);
                releaseAndClear(s_colorTex);
                s_colorResolved = false;
                releaseAndClear(s_depth);
                releaseAndClear(s_depthTex);
            }

            bool intzUsable()
            {
                const D3DFORMAT intz = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));
                return d3d && SUCCEEDED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat), D3DUSAGE_DEPTHSTENCIL,
                                                                D3DRTYPE_TEXTURE, intz));
            }

            // the scene colour of `w` x `h`: a render target texture (its level 0 is drawn into; the composite's programs sample it), or a plain render
            // target surface when the device has neither the programs nor StretchRect from a texture (D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES)
            // At samples > 1 the scene is drawn into a multisampled render target surface (textures are never multisampled) and the texture (or surface) above
            // is its single sampled resolve, the same size.
            HRESULT makeColor(unsigned w, unsigned h, D3DFORMAT format)
            {
                const bool multisampled = s_geometry.samples > 1;
                IDirect3DSurface9 **single = multisampled ? &s_colorResolve : &s_color;
                HRESULT hr;
                if (s_colorIsTexture)
                {
                    hr = device->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &s_colorTex, nullptr);
                    if (SUCCEEDED(hr) && s_colorTex)
                        hr = s_colorTex->GetSurfaceLevel(0, single);
                }
                else
                    hr = device->CreateRenderTarget(w, h, format, D3DMULTISAMPLE_NONE, 0, FALSE, single, nullptr);
                if (SUCCEEDED(hr) && *single && multisampled)
                    hr = device->CreateRenderTarget(w, h, format, multisampleType(s_geometry.samples), 0, FALSE, &s_color, nullptr);
                return (SUCCEEDED(hr) && s_color && *single) ? D3D_OK : (FAILED(hr) ? hr : E_FAIL);
            }

            // the single sampled scene colour as drawn: at samples > 1 the resolve (StretchRect at the same size), once per drawn scene
            IDirect3DSurface9 *singleSampledColor()
            {
                if (s_geometry.samples <= 1 || !s_colorResolve)
                    return s_color;
                if (!s_colorResolved && s_color)
                {
                    copied(device->StretchRect(s_color, nullptr, s_colorResolve, nullptr, D3DTEXF_NONE), "StretchRect (the scene's resolve)");
                    ++s_counters.colorResolves;
                    s_colorResolved = true;
                }
                return s_colorResolve;
            }

            HRESULT makeDepth(unsigned w, unsigned h)
            {
                if (!s_windowDepth || !depthBufferPresent)
                    return D3D_OK;                                   // the back buffer has no depth buffer: neither has the scene
                // (resolvedDepth with the samples lowered to 1 by the device: the INTZ texture is the depth itself, as with sampledDepth)
                if ((s_settings.sampledDepth || s_settings.resolvedDepth) && s_geometry.samples == 1)
                {
                    if (intzUsable())
                    {
                        const D3DFORMAT intz = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));
                        HRESULT hr = device->CreateTexture(w, h, 1, D3DUSAGE_DEPTHSTENCIL, intz, D3DPOOL_DEFAULT, &s_depthTex, nullptr);
                        if (SUCCEEDED(hr) && s_depthTex)
                            hr = s_depthTex->GetSurfaceLevel(0, &s_depth);
                        if (SUCCEEDED(hr) && s_depth)
                            return D3D_OK;
                        releaseAndClear(s_depth);
                        releaseAndClear(s_depthTex);
                        report("scene target: the INTZ scene depth could not be made (%d): a depth surface without a texture",
                               static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                    }
                    else
                        report("scene target: the device has no INTZ depth texture: the scene depth cannot be sampled");
                }
                else if (s_settings.resolvedDepth)
                {
                    // the multisampled depth-stencil below stays the scene's; a 1-sample INTZ texture of the same size receives its resolve
                    if (intzUsable())
                    {
                        const D3DFORMAT intz = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));
                        const HRESULT hr = device->CreateTexture(w, h, 1, D3DUSAGE_DEPTHSTENCIL, intz, D3DPOOL_DEFAULT, &s_depthTex, nullptr);
                        if (FAILED(hr) || !s_depthTex)
                        {
                            releaseAndClear(s_depthTex);
                            report("scene target: the INTZ texture of the depth resolve could not be made (%d)", static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                        }
                    }
                    else
                        report("scene target: the device has no INTZ depth texture: the multisampled depth cannot be resolved for sampling");
                }
                else if (s_settings.sampledDepth)
                    report("scene target: the scene is multisampled (%u samples): no INTZ scene depth (textures are never multisampled)", s_geometry.samples);
                if (s_mode == Mode::Lite)
                    return D3D_OK;                                   // Lite: the window's depth stays (only an INTZ one replaces it)
                const HRESULT hr = device->CreateDepthStencilSurface(w, h, static_cast<D3DFORMAT>(depthStencilFormat), multisampleType(s_geometry.samples), 0, FALSE,
                                                                     &s_depth, nullptr);
                return (SUCCEEDED(hr) && s_depth) ? D3D_OK : (FAILED(hr) ? hr : E_FAIL);
            }

            bool copyByProgram();

            std::string describe()
            {
                const double mb = 1024.0 * 1024.0;
                // (at samples > 1 the multisampled surface and its single sampled resolve)
                const double colour = static_cast<double>(s_geometry.sceneW) * s_geometry.sceneH * bytesOf(s_geometry.colorFormat) *
                                      (s_geometry.samples + (s_geometry.samples > 1 ? 1 : 0)) / mb;
                const bool resolveTexture = s_depthTex && s_geometry.samples > 1;   // the resolve's INTZ texture beside the multisampled depth (4 bytes a pixel)
                const double depth = (s_depth ? static_cast<double>(s_geometry.sceneW) * s_geometry.sceneH * bytesOf(static_cast<D3DFORMAT>(depthStencilFormat)) *
                                                    s_geometry.samples / mb
                                              : 0.0) +
                                     (resolveTexture ? static_cast<double>(s_geometry.sceneW) * s_geometry.sceneH * 4.0 / mb : 0.0);
                char text[768];
                const bool sameSize = s_geometry.sceneW == s_geometry.backW && s_geometry.sceneH == s_geometry.backH;
                std::string how;
                const bool multisampled = s_geometry.samples > 1;
                if (sameSize && multisampled && s_geometry.colorFormat == static_cast<D3DFORMAT>(backBufferFormat))
                    how = "the resolve itself (StretchRect of the samples into the back buffer)";
                else if (sameSize)
                    how = std::string(multisampled ? "the resolve, then " : "") +
                          (s_colorIsTexture && copyByProgram() ? (s_geometry.colorFormat != static_cast<D3DFORMAT>(backBufferFormat)
                                                                      ? "the copy program (the float scene into the back buffer's format)"
                                                                      : "an exact copy (the copy program)")
                                                               : "an exact copy (StretchRect)");
                else if (s_programs && Composite::intermediate())
                    how = std::string(multisampled ? "the resolve (StretchRect, same size), then " : "") + s_compositeText + (s_settings.noShift ? ", no shift (test)" : "");
                else
                    how = std::string(multisampled ? "the resolve (StretchRect, same size), then " : "") + "StretchRect with linear filtering";
                char samplesText[96];
                if (s_settings.samples > 1 && s_geometry.samples != s_settings.samples)
                    std::snprintf(samplesText, sizeof samplesText, "%u sample(s) (msaa %u asked)", s_geometry.samples, s_settings.samples);
                else
                    std::snprintf(samplesText, sizeof samplesText, "%u sample(s)", s_geometry.samples);
                const char *colourKind = multisampled ? (s_colorIsTexture ? "a multisampled render target and its resolve, a render target texture"
                                                                          : "a multisampled render target and its resolve, a render target surface")
                                                      : (s_colorIsTexture ? "a render target texture" : "a render target surface");
                if (s_mode == Mode::Lite && !s_color)
                {
                    // shadowSoftness alone: nothing redirected, nothing composited; only the depth is the scene target's
                    std::snprintf(text, sizeof text, "scene target: back buffer %ux%u, Lite mode: the scene drawn into the back buffer, depth %.1f MB%s; no "
                                  "composite", s_geometry.backW, s_geometry.backH, depth, s_depthTex ? " (INTZ, sampled)" : " (none made)");
                    return text;
                }
                std::snprintf(text, sizeof text, "scene target: back buffer %ux%u -> scene %ux%u (%u %%%s), %s, %s mode; colour %.1f MB (%s), depth %.1f MB%s; "
                              "composite: %s%s%s%s",
                              s_geometry.backW, s_geometry.backH, s_geometry.sceneW, s_geometry.sceneH, s_geometry.scalePercent,
                              s_sizeLimited ? ", lowered for the size limits" : "", samplesText, s_mode == Mode::Lite ? "Lite" : "Full", colour,
                              colourKind, depth,
                              resolveTexture ? " (and a 1-sample INTZ texture, the soft shadows' depth resolve)" : (s_depthTex ? " (INTZ, sampled)" : ""), how.c_str(),
                              s_settings.force ? "; forced (test)" : "", s_settings.testFill ? "; test fill (test)" : "",
                              s_geometry.colorFormat != D3DFMT_A16B16G16R16F ? "" : s_floatForHdr ? "; float scene A16B16G16R16F (hdrHighlights)" : "; float scene A16B16G16R16F (test)");
                return text;
            }

            // ---- the scene dump (SWG_DV_SCENE_DUMP) ---------------------------------------------------------------------------------------------------
            // A NumPy .npy file (format version 1.0: the magic, the header dictionary padded to 64 bytes, the rows as they are): 8-bit formats as uint8
            // (height, width, 4) in the bytes' order B, G, R, A (X8R8G8B8: A written as 255), A16B16G16R16F as float16 (height, width, 4) in R, G, B, A.
            bool writeNpy(const std::string &path, const char *descr, unsigned w, unsigned h, unsigned bytesPerPixel, const D3DLOCKED_RECT &locked, bool opaque)
            {
                char dict[160];
                std::snprintf(dict, sizeof dict, "{'descr': '%s', 'fortran_order': False, 'shape': (%u, %u, 4), }", descr, h, w);
                std::string header = dict;
                while ((10 + header.size() + 1) % 64 != 0)
                    header += ' ';
                header += '\n';
                std::FILE *f = nullptr;
                if (fopen_s(&f, path.c_str(), "wb") != 0 || !f)
                    return false;
                const unsigned char magic[8] = { 0x93, 'N', 'U', 'M', 'P', 'Y', 1, 0 };
                const unsigned short length = static_cast<unsigned short>(header.size());
                bool ok = std::fwrite(magic, 1, 8, f) == 8 && std::fwrite(&length, 2, 1, f) == 1 && std::fwrite(header.data(), 1, header.size(), f) == header.size();
                std::vector<unsigned char> row(static_cast<size_t>(w) * bytesPerPixel);
                for (unsigned y = 0; ok && y < h; ++y)
                {
                    std::memcpy(row.data(), static_cast<const unsigned char *>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch, row.size());
                    if (opaque)
                        for (unsigned x = 0; x < w; ++x)
                            row[static_cast<size_t>(x) * 4 + 3] = 255;
                    ok = std::fwrite(row.data(), 1, row.size(), f) == row.size();
                }
                ok = std::fclose(f) == 0 && ok;
                return ok;
            }

            void dumpProblem(const char *what)
            {
                if (s_dumpProblemReported)
                    return;
                s_dumpProblemReported = true;
                report("scene dump (SWG_DV_SCENE_DUMP): %s; no more such lines", what);
            }

            // at a back buffer read: the scene image as drawn (the resolve at samples > 1), at its own size, into <folder>/scene_<n>.npy
            void dumpScene()
            {
                if (!s_created || !s_color)
                {
                    dumpProblem("no scene image to dump (Lite mode without a copy of the scene)");
                    return;
                }
                IDirect3DSurface9 *source = singleSampledColor();
                D3DSURFACE_DESC desc = {};
                if (!source || FAILED(source->GetDesc(&desc)))
                {
                    dumpProblem("the scene image could not be described");
                    return;
                }
                const bool half = desc.Format == D3DFMT_A16B16G16R16F;
                const bool bytes = desc.Format == D3DFMT_A8R8G8B8 || desc.Format == D3DFMT_X8R8G8B8;
                if (!half && !bytes)
                {
                    dumpProblem("the scene's format is neither 8-bit RGB nor A16B16G16R16F");
                    return;
                }
                IDirect3DSurface9 *copy = nullptr;
                if (FAILED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr)) || !copy)
                {
                    dumpProblem("no system memory surface for the copy");
                    return;
                }
                char name[64];
                std::snprintf(name, sizeof name, "\\scene_%04u.npy", s_dumps + 1);
                const std::string path = s_dumpFolder + name;
                bool written = false;
                if (SUCCEEDED(device->GetRenderTargetData(source, copy)))
                {
                    D3DLOCKED_RECT locked;
                    if (SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
                    {
                        // a pitch shorter than a row of the format is not read (the tracing mock gives 4 bytes a pixel to every format it does not know)
                        if (locked.Pitch >= static_cast<INT>(desc.Width * (half ? 8u : 4u)))
                            written = writeNpy(path, half ? "<f2" : "|u1", desc.Width, desc.Height, half ? 8u : 4u, locked, desc.Format == D3DFMT_X8R8G8B8);
                        copy->UnlockRect();
                    }
                }
                copy->Release();
                if (!written)
                {
                    dumpProblem(("the scene image could not be read or written to " + path).c_str());
                    return;
                }
                ++s_dumps;
                report("scene dump %u: %s (%ux%u, %s, %u sample(s)%s)", s_dumps, path.c_str(), desc.Width, desc.Height, half ? "A16B16G16R16F as float16 R G B A" :
                       "8-bit as uint8 B G R A", s_geometry.samples, s_geometry.samples > 1 ? ", resolved" : "");
            }

            // ---- the composite -----------------------------------------------------------------------------------------------------------------------
            bool anyTouched(const Touched &t)
            {
                for (uint32_t w : t.renderStates)
                    if (w) return true;
                for (uint16_t s : t.samplers)
                    if (s) return true;
                return t.textureStages || t.shaders || t.declaration || t.targets || t.pixelConstantCount;
            }

            IDirect3DSurface9 *s_savedColor = nullptr, *s_savedDepth = nullptr;   // the game's own target, while a pass runs with one bound

            // the Direct3D texture setTextureStage bound for the texture data the cache names at `stage` (its 9Ex copy; the bloom's proxy): the hand-back
            IDirect3DBaseTexture9 *cachedStageTexture(unsigned stage)
            {
                const void *data = Direct3d9::boundTexture[stage];
                if (!data)
                    return nullptr;
                IDirect3DBaseTexture9 *texture =
                    *reinterpret_cast<IDirect3DBaseTexture9 *const *>(static_cast<const char *>(data) + DataLayout::textureD3dTexture);
                if (Ex::active && !texture)
                    texture = Ex::materializeTexture(data);
                return (data == s_proxyKey && s_proxyTex) ? s_proxyTex : texture;
            }

            // the 1:1 copy is the copy program, not StretchRect: the device cannot StretchRect from a texture, or the scene's format is not the back buffer's
            bool copyByProgram()
            {
                return !(s_stretchFromTexture && s_geometry.colorFormat == static_cast<D3DFORMAT>(backBufferFormat));
            }

            // a texture of the destination's size into the destination, 1:1: StretchRect where the device offers it from a texture (same format), else the
            // copy program (the cap is missing); `level` is the texture's level 0
            void copyInto(IDirect3DTexture9 *texture, IDirect3DSurface9 *level, const Destination &destination, Touched &touched)
            {
                if (copyByProgram() && texture && Composite::copy(texture, destination.width, destination.height, destination.surface, touched))
                    return;
                copied(device->StretchRect(level, nullptr, destination.surface, nullptr, D3DTEXF_NONE), "StretchRect (an exact copy into the back buffer)");
                ++s_stretchComposites;
            }

            // the post pass, timed (SWG_DV_GPU_TIMING and the breakdown)
            IDirect3DTexture9 *runPostPass(IDirect3DTexture9 *in, const Destination &destination, Touched &touched)
            {
                const GpuTiming::Scope gpuTime(GpuTiming::P_post);
                const Timing::Scope cpuTime(RenderTimingApi::P_postPass);
                return s_postPass->run(in, destination, touched);
            }

            bool composite(Trigger trigger)
            {
                if (!s_created || !s_dirty)
                    return false;
                // measurement: the composite's GPU time (SWG_DV_GPU_TIMING), its CPU time (the breakdown) and its count in the render statistics --
                // not for the Lite mode of shadowSoftness alone, whose composite has nothing to do (no copy of the scene, no post pass).  Nor for
                // a Lite mode whose post pass went away (SMAA found unavailable at its first run): the scene's copy was only ever its input
                const bool work = !(s_mode == Mode::Lite && !(s_color && s_postPass));
                const GpuTiming::Scope gpuTime(GpuTiming::P_composite, work);
                const Timing::Scope cpuTime(RenderTimingApi::P_sceneComposite, work);
                if (work)
                    StateCache::count(RenderStatisticsApi::C_upgradeComposites);
                a2cOff();                                                    // the composite's passes and copies never with the switch on
                Touched touched;
                Destination destination;
                destination.surface = s_back;
                destination.width = s_geometry.backW;
                destination.height = s_geometry.backH;
                const bool sameSize = s_geometry.sceneW == s_geometry.backW && s_geometry.sceneH == s_geometry.backH;
                // msaa at the back buffer's size, its format, no post pass: the resolve of the samples into the back buffer is the whole composite
                const bool resolveIsComposite = s_mode == Mode::Full && s_geometry.samples > 1 && sameSize && !s_postPass && !s_settings.testFill &&
                                                s_geometry.colorFormat == static_cast<D3DFORMAT>(backBufferFormat);
                // the composite's own passes (the filter, or the copy program: copyInto's own condition) change the targets too
                const bool passes = s_programs && !s_settings.testFill && !resolveIsComposite && (!sameSize || copyByProgram());
                if (s_bound == Bound::Other && (s_postPass || passes))
                {
                    // a pass may change the targets: the one the game has bound comes back afterwards (handBack)
                    device->GetRenderTarget(0, &s_savedColor);
                    device->GetDepthStencilSurface(&s_savedDepth);
                }
                if (s_mode == Mode::Lite)
                {
                    // the scene is in the back buffer: its copy is what the post passes read (none left: no copy -- the Lite mode's colour exists only for
                    // the post pass, and a post pass that found itself unavailable unregisters)
                    if (s_color && s_postPass)
                        copied(device->StretchRect(s_back, nullptr, s_color, nullptr, D3DTEXF_NONE), "StretchRect (the back buffer into the scene colour)");
                    if (s_postPass && s_colorTex)
                    {
                        IDirect3DTexture9 *out = runPostPass(s_colorTex, destination, touched);
                        if (out)
                        {
                            IDirect3DSurface9 *level = nullptr;
                            if (SUCCEEDED(out->GetSurfaceLevel(0, &level)) && level)
                            {
                                copyInto(out, level, destination, touched);
                                level->Release();
                            }
                        }
                    }
                }
                else if (resolveIsComposite)
                {
                    copied(device->StretchRect(s_color, nullptr, s_back, nullptr, D3DTEXF_NONE), "StretchRect (the scene's resolve into the back buffer)");
                    ++s_stretchComposites;
                    ++s_counters.compositeResolves;
                }
                else
                {
                    // at samples > 1 everything below reads the single sampled resolve (StretchRect at the same size; never a stretching
                    // StretchRect from a multisampled surface); the test fill reads nothing
                    IDirect3DTexture9 *sourceTexture = s_colorTex;
                    IDirect3DSurface9 *source = s_settings.testFill ? s_color : singleSampledColor();
                    IDirect3DSurface9 *passLevel = nullptr;
                    bool copy = true;
                    if (s_postPass && s_colorTex)
                    {
                        IDirect3DTexture9 *out = runPostPass(resolvedColor(), destination, touched);
                        if (!out)
                            copy = false;                                        // the pass wrote the destination itself
                        else if (out != s_colorTex && SUCCEEDED(out->GetSurfaceLevel(0, &passLevel)) && passLevel)
                        {
                            source = passLevel;
                            sourceTexture = out;
                        }
                    }
                    if (s_settings.testFill)
                    {
                        // the UI layer alone: the back buffer is one colour where the scene would be
                        const D3DCOLOR c = D3DCOLOR_XRGB((s_settings.testFillColor >> 16) & 255, (s_settings.testFillColor >> 8) & 255, s_settings.testFillColor & 255);
                        copied(device->ColorFill(s_back, nullptr, c), "ColorFill (the test fill)");
                    }
                    else if (copy && sameSize)
                        copyInto(sourceTexture, source, destination, touched);   // forced 100 %: an exact copy
                    else if (copy)
                    {
                        // the filters of Direct3d9SceneComposite.h; StretchRect with linear filtering when the device has no programs
                        if (!sourceTexture || !Composite::filter(sourceTexture, s_geometry.sceneW, s_geometry.sceneH, s_back, s_geometry.backW, s_geometry.backH,
                                                                 s_settings.filter, !s_settings.noShift, touched))
                        {
                            copied(device->StretchRect(source, nullptr, s_back, nullptr, D3DTEXF_LINEAR), "StretchRect (the scene into the back buffer)");
                            ++s_stretchComposites;
                        }
                    }
                    if (passLevel)
                        passLevel->Release();
                }
                s_dirty = false;
                if (s_trace && s_lateScene)
                    ++s_cs.compositesAfterMarker;                            // (census) in a BeginScene pair opened after the frame's marker
                switch (trigger)
                {
                case Trigger::Marker: ++s_counters.compositesMarker; break;
                case Trigger::EndScene: ++s_counters.compositesEndScene; break;
                default: ++s_counters.compositesRead; break;
                }
                if (anyTouched(touched))
                    handBack(touched);
                // the objects a pass held for the hand-back (Touched::hold): the device holds them again now
                for (unsigned i = 0; i < touched.heldCount; ++i)
                    touched.held[i]->Release();
                releaseAndClear(s_savedColor);
                releaseAndClear(s_savedDepth);
                return true;
            }
        }

        // ---- settings ------------------------------------------------------------------------------------------------------------------------------------
        unsigned sceneExtent(unsigned back, unsigned percent)
        {
            const uint64_t v = (static_cast<uint64_t>(back) * percent + 50) / 100;
            return static_cast<unsigned>((std::min<uint64_t>)((std::max<uint64_t>)(v, 1), 16384));
        }

        unsigned percentWithin(unsigned backW, unsigned backH, unsigned percent, unsigned maxW, unsigned maxH)
        {
            unsigned p = percent;
            while (p > 1 && (sceneExtent(backW, p) > maxW || sceneExtent(backH, p) > maxH))
                --p;
            return p;
        }

        long scaleEdge(long v, unsigned scene, unsigned back)
        {
            // round(v * scene / back) with integers: floor((2 v scene + back) / (2 back))
            if (back == 0)
                return v;
            const int64_t num = 2 * static_cast<int64_t>(v) * scene + back, den = 2 * static_cast<int64_t>(back);
            const int64_t q = num >= 0 ? num / den : -((-num + den - 1) / den);
            return static_cast<long>(q);
        }

        bool settingsActive(const Settings &s)
        {
            return s.scalePercent != 100 || s.samples > 1 || s.color != ColorFormat::Native || s.sampledDepth || s.post || s.force;
        }

        Settings settingsFor(const SceneSettings &keys, std::string *switches)
        {
            Settings s;
            s.scalePercent = static_cast<unsigned>(keys.scalePercent > 0 ? keys.scalePercent : 100);
            s.filter = keys.filter == SceneSettings::Bilinear ? Filter::Bilinear : Filter::Bicubic;
            // msaa: the sample count the settings read (1, 2, 4, 8; enabled=0 reads 1); msaaAlphaToCoverage only with it (the settings read it only then);
            // shadowSoftness: sampledDepth, below; smaa (or aa=smaa): post -- the scene separate from the UI, at 100 % the Lite mode
            // (Direct3d9SmaaFrame.h; with msaa 2 or more the pass is refused at create, and the target is what msaa makes of it).  hdr is
            // the HDR output's (Float16 -- only where the HDR route can use it, never for hdr alone on the system's Direct3D 9, whose route is
            // "unavailable").
            s.samples = keys.samples > 1 ? static_cast<unsigned>(keys.samples) : 1u;
            s.alphaToCoverage = s.samples > 1 && keys.alphaToCoverage;
            s.post = keys.smaa;
            std::string applied;
            auto note = [&](const char *name, const std::string &value) { applied += (applied.empty() ? "" : ", ") + std::string(name) + "=" + value; };
            std::string v;
            if (envFlag("SWG_D3D9_SCENE_SCALE", v))
            {
                const int p = std::atoi(v.c_str());
                if (p >= 25 && p <= 400)
                {
                    s.scalePercent = static_cast<unsigned>(p);
                    note("SWG_D3D9_SCENE_SCALE", v);
                }
            }
            if (envFlag("SWG_D3D9_SCENE_FILTER", v))
            {
                if (_stricmp(v.c_str(), "bilinear") == 0) s.filter = Filter::Bilinear;
                else if (_stricmp(v.c_str(), "bicubic") == 0) s.filter = Filter::Bicubic;
                else if (_stricmp(v.c_str(), "box") == 0) s.filter = Filter::Box;
                note("SWG_D3D9_SCENE_FILTER", v);
            }
            if (envFlag("SWG_D3D9_SCENE_FORCE", v) && v == "1")
            {
                s.force = true;
                note("SWG_D3D9_SCENE_FORCE", v);
            }
            if (envFlag("SWG_D3D9_SCENE_TEST_FILL", v) && v.size() == 6)
            {
                s.testFill = true;
                s.testFillColor = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 16)) & 0xffffffu;
                note("SWG_D3D9_SCENE_TEST_FILL", v);
            }
            if (envFlag("SWG_D3D9_SCENE_NO_SHIFT", v) && v == "1")
            {
                s.noShift = true;
                note("SWG_D3D9_SCENE_NO_SHIFT", v);
            }
            if (envFlag("SWG_D3D9_SCENE_NO_STRETCH_FROM_TEXTURE", v) && v == "1")
            {
                s.noStretchFromTexture = true;
                note("SWG_D3D9_SCENE_NO_STRETCH_FROM_TEXTURE", v);
            }
            if (envFlag("SWG_D3D9_SCENE_EDGE", v))
            {
                if (_stricmp(v.c_str(), "area") == 0) s.edge = EdgeMode::Area;
                else if (_stricmp(v.c_str(), "edge") == 0) s.edge = EdgeMode::Edge;
                else s.edge = EdgeMode::Auto;
                note("SWG_D3D9_SCENE_EDGE", v);
            }
            if (envFlag("SWG_D3D9_SCENE_MAX_EDGE", v))
            {
                const int e = std::atoi(v.c_str());
                if (e > 0)
                {
                    s.maxEdge = static_cast<unsigned>(e);
                    note("SWG_D3D9_SCENE_MAX_EDGE", v);
                }
            }
            if (envFlag("SWG_D3D9_SCENE_LITE", v) && v == "1")
            {
                s.post = true;                                   // Lite mode at 100 % (without smaa no post pass is registered: the frame is unchanged)
                note("SWG_D3D9_SCENE_LITE", v);
            }
            if (envFlag("SWG_D3D9_MSAA", v))
            {
                const int n = std::atoi(v.c_str());
                if (n >= 1 && n <= 16)
                {
                    unsigned p = 1;
                    while (p * 2 <= static_cast<unsigned>(n))
                        p *= 2;                                  // the next lower power of two
                    s.samples = p;
                    note("SWG_D3D9_MSAA", v);
                }
            }
            if (envFlag("SWG_D3D9_SCENE_MAX_SAMPLES", v))
            {
                const int n = std::atoi(v.c_str());
                if (n >= 1)
                {
                    s.maxSamples = static_cast<unsigned>(n);
                    note("SWG_D3D9_SCENE_MAX_SAMPLES", v);
                }
            }
            if (envFlag("SWG_D3D9_SCENE_TRACE", v) && v == "1")
                note("SWG_D3D9_SCENE_TRACE", v);
            if (envFlag("SWG_D3D9_SCENE_STATE_CHECK", v) && v == "1")
                note("SWG_D3D9_SCENE_STATE_CHECK", v);
            if (envFlag("SWG_D3D9_SCENE_FLOAT", v) && (v == "1" || v == "2"))
            {
                s.color = ColorFormat::Float16;                  // the HDR measurement's float scene; Full mode at 100 % (configure)
                s.floatProxy = v == "2";
                note("SWG_D3D9_SCENE_FLOAT", v);
            }
            if (envFlag("SWG_DV_SCENE_FLOAT", v) && v == "1")
            {
                s.color = ColorFormat::Float16;                  // the float scene without an HDR output (as SWG_D3D9_SCENE_FLOAT=1): Full mode
                note("SWG_DV_SCENE_FLOAT", v);
            }
            if (envFlag("SWG_DV_SCENE_DUMP", v))
                note("SWG_DV_SCENE_DUMP", v);
            // shadowSoftness: the sampleable INTZ scene depth at 1 sample; with msaa above 1 the INTZ texture of the depth resolve, which
            // the soft shadows drop at device creation (withoutSampledDepth) where the adapter offers no RESZ -- the refusal then adds no object and no
            // draw, only that one CheckDeviceFormat question
            s.sampledDepth = keys.shadowSoftness > 0 && s.samples <= 1;
            s.resolvedDepth = keys.shadowSoftness > 0 && s.samples > 1;
            if (switches)
                *switches = applied;
            return s;
        }

        void configure(const Settings &settings)
        {
            s_settings = settings;
            g_active = settingsActive(settings);
            s_floatForHdr = false;                                       // (before keysOf: the HDR output asks for its float scene later, floatScene)
            s_reportKey = keysOf(settings);
            const bool lite = !settings.force && settings.scalePercent == 100 && settings.samples <= 1 && settings.color == ColorFormat::Native;
            s_mode = !g_active ? Mode::Off : (lite ? Mode::Lite : Mode::Full);
            std::string v;
            s_trace = g_active && envFlag("SWG_D3D9_SCENE_TRACE", v) && v == "1";
            s_stateCheck = g_active && envFlag("SWG_D3D9_SCENE_STATE_CHECK", v) && v == "1";
            s_liteSwitch = g_active && envFlag("SWG_D3D9_SCENE_LITE", v) && v == "1";
            s_dumpFolder.clear();
            if (g_active && envFlag("SWG_DV_SCENE_DUMP", v))
                s_dumpFolder = v;
            s_dumps = 0;
            s_dumpProblemReported = s_floatRefusedReported = s_floatForHdr = false;
            s_counters = ReconSceneTargetInfo();
            s_stretchComposites = 0;
            Composite::resetCounters();
            std::memset(s_census, 0, sizeof s_census);
            s_cs = Census();
            for (int f = 0; f < 9; ++f)
                s_cs.alphaRefMin[f][0] = s_cs.alphaRefMin[f][1] = 0xffffffffu;
            s_shapes.clear();
            s_partClears.clear();
            s_shadowMarked = s_frameMarked = s_lateScene = false;
            s_c9Program = nullptr;
            for (int w = 0; w < 2; ++w)
                s_stateChecks[w] = s_stateChecksDisagreeing[w] = s_stateDisagreements[w] = 0;
            s_stateLines = 0;
            s_traceBindings = s_traceDraws = 0;
            s_phase = Phase::None;
            s_bound = Bound::Back;
            s_depthBound = Depth::Window;
            s_created = false;
            s_samplesLowered = false;
            s_floatRefusedReported = false;
            s_samplesReported = 0;
            s_a2c = A2c::None;
            s_a2cHeld = false;
            s_a2cReported.clear();
            s_geometry = Geometry();
            s_geometry.samples = g_active ? settings.samples : 1u;
        }

        void floatScene()
        {
            if (!g_active || s_settings.color == ColorFormat::Float16)
                return;
            s_settings.color = ColorFormat::Float16;
            s_floatForHdr = true;
            s_mode = Mode::Full;                                         // (Lite is 100 %, 1 sample, native colour: the float scene is Full mode)
            s_reportKey = keysOf(s_settings);                            // "... + hdr" from here on
            report("scene target: the scene colour in A16B16G16R16F for the HDR highlights (Full mode)");
        }

        void withoutSampledDepth()
        {
            if (!s_settings.sampledDepth && !s_settings.resolvedDepth)
                return;
            s_settings.sampledDepth = false;
            s_settings.resolvedDepth = false;
            const bool was = g_active;
            g_active = settingsActive(s_settings);
            if (!g_active)
            {
                s_mode = Mode::Off;
                s_geometry.samples = 1;
                s_trace = s_liteSwitch = s_stateCheck = false;
            }
            if (was && !g_active)
                report("scene target off: shadowSoftness was refused on this device, nothing else asks for the scene target");
            s_reportKey = keysOf(s_settings);   // (after the line above: it is shadowSoftness's)
        }

        void withoutPost()
        {
            if (!s_settings.post || s_liteSwitch)
                return;                                                  // (SWG_D3D9_SCENE_LITE asked for the post's Lite mode by itself: kept)
            s_settings.post = false;
            const bool was = g_active;
            g_active = settingsActive(s_settings);
            if (!g_active)
            {
                s_mode = Mode::Off;
                s_geometry.samples = 1;
                s_trace = s_stateCheck = false;
            }
            if (was && !g_active)
                report("scene target off: smaa is not available on this device, nothing else asks for the scene target");
            s_reportKey = keysOf(s_settings);   // (after the line above: it is smaa's)
        }

        unsigned sceneSerial() { return s_sceneSerial; }
        const char *reportKey() { return s_reportKey.c_str(); }

        Mode mode() { return s_mode; }
        const Settings &settings() { return s_settings; }

        // ---- accessors --------------------------------------------------------------------------------------------------------------------------------
        Geometry geometry() { return s_geometry; }
        unsigned samplesAsked() { return g_active ? (s_settings.samples > 1 ? s_settings.samples : 1u) : 1u; }
        unsigned samplesInUse() { return !g_active ? 1u : (s_created ? s_geometry.samples : samplesAsked()); }
        IDirect3DSurface9 *colorSurface() { return s_color; }
        IDirect3DSurface9 *depthSurface() { return s_depth; }
        IDirect3DTexture9 *depthTexture() { return s_depthTex; }
        bool isSceneDepth(IDirect3DSurface9 *surface) { return surface && surface == s_depth; }
        IDirect3DSurface9 *boundDepth() { return s_created ? depthOf(s_depthBound) : nullptr; }
        bool deviceViewport(D3DVIEWPORT9 &viewport)
        {
            if (!s_created || s_viewportWhole)
                return false;
            viewport = viewportForDevice();
            return true;
        }
        void toBoundPixels(int &x, int &y, int &width, int &height)
        {
            if (!boundScaled())
                return;
            long x0, y0, x1, y1;
            scaledRect(x, y, width, height, x0, y0, x1, y1);
            x = static_cast<int>(x0);
            y = static_cast<int>(y0);
            width = static_cast<int>(x1 - x0);
            height = static_cast<int>(y1 - y0);
        }
        void restoreScissor()
        {
            if (s_created && !s_scissorWhole)
                applyScissorToDevice();
        }
        void restorePointSize()
        {
            // what the device held before the pass wrote its code: s_pointHeld[0] (after create; the scaled size, or the A2M1 route's own code)
            const unsigned held = s_created ? s_pointHeld[0] : renderStateCache[D3DRS_POINTSIZE];
            fatalIfFailed(renderDevice->SetRenderState(D3DRS_POINTSIZE, held), "SetRenderState (point size after a depth resolve)");
        }
        bool scenePhase() { return g_active && s_phase == Phase::Scene; }
        bool targetIsScene() { return g_active && s_created && (s_bound == Bound::Scene || s_bound == Bound::Proxy); }
        int boundTarget() { return (g_active && s_created) ? static_cast<int>(s_bound) : 0; }
        IDirect3DSurface9 *proxySurface() { return (g_active && s_created) ? s_proxySurface : nullptr; }
        IDirect3DTexture9 *resolvedColor()
        {
            if (!s_created || !s_colorTex)
                return nullptr;
            singleSampledColor();                                        // samples > 1: the resolve into s_colorTex's level 0, once per drawn scene
            return s_colorTex;
        }
        IDirect3DTexture9 *scratch(int i)
        {
            if (i < 0 || i > 1 || !s_created)
                return nullptr;
            if (!s_scratch[i])
            {
                const HRESULT hr = device->CreateTexture(s_geometry.sceneW, s_geometry.sceneH, 1, D3DUSAGE_RENDERTARGET, s_geometry.colorFormat, D3DPOOL_DEFAULT,
                                                         &s_scratch[i], nullptr);
                if (FAILED(hr))
                    s_scratch[i] = nullptr;
            }
            return s_scratch[i];
        }
        void scaleRect(RECT &rect)
        {
            if (!s_created)
                return;
            rect.left = scaleEdge(rect.left, s_geometry.sceneW, s_geometry.backW);
            rect.right = scaleEdge(rect.right, s_geometry.sceneW, s_geometry.backW);
            rect.top = scaleEdge(rect.top, s_geometry.sceneH, s_geometry.backH);
            rect.bottom = scaleEdge(rect.bottom, s_geometry.sceneH, s_geometry.backH);
        }

        void setPostPass(PostPass *pass) { s_postPass = pass; }
        void setDrawHook(DrawHook *hook) { s_drawHook = hook; }
        void addClient(Client *client)
        {
            if (client && std::find(s_clients.begin(), s_clients.end(), client) == s_clients.end())
                s_clients.push_back(client);
        }
        void removeClient(Client *client) { s_clients.erase(std::remove(s_clients.begin(), s_clients.end(), client), s_clients.end()); }

        // ---- hand-back ----------------------------------------------------------------------------------------------------------------------------------
        void handBack(const Touched &t)
        {
            ++s_counters.handBacks;
            for (unsigned s = 0; s < 256; ++s)
            {
                if (!(t.renderStates[s >> 5] & (1u << (s & 31))))
                    continue;
                if (s == D3DRS_POINTSIZE || s == D3DRS_POINTSIZE_MIN || s == D3DRS_POINTSIZE_MAX)
                {
                    for (int i = 0; i < 3; ++i)
                        if (kPointStates[i] == s)
                            s_pointHeld[i] = ~renderStateCache[s];       // unknown: applyPointSizes below writes it
                    continue;
                }
                setRenderState(s, renderStateCache[s]);
            }
            for (unsigned i = 0; i < 16; ++i)
                for (unsigned type = 1; type <= 13; ++type)
                    if (t.samplers[i] & (1u << type))
                        setSamplerState(static_cast<int>(i), static_cast<int>(type), samplerCache[i][type]);
            // the device's bindings are put back to what the caches name, the caches are not changed: the
            // plugin's next calls are exactly those of a frame without the pass (a cache that forgot its object would make the next draw set it again)
            for (unsigned stage = 0; stage < 16; ++stage)
            {
                if (!(t.textureStages & (1u << stage)))
                    continue;
                fatalIfFailed(renderDevice->SetTexture(stage, cachedStageTexture(stage)), "SetTexture (hand-back)");
            }
            if (t.shaders)
            {
                // the cached programs, null included: a game pass whose program is null (fixed function) compares its null with the cache's and makes no
                // call, so the device must not keep the pass's program
                fatalIfFailed(renderDevice->SetVertexShader(static_cast<IDirect3DVertexShader9 *>(currentVertexShader)), "SetVertexShader (hand-back)");
                fatalIfFailed(renderDevice->SetPixelShader(static_cast<IDirect3DPixelShader9 *>(currentPixelShader)), "SetPixelShader (hand-back)");
            }
            if (t.declaration)
            {
                // the declaration the shadow names (every SetVertexDeclaration of the plugin goes through it); unknown: the device gets none and the next
                // draw sets its own, as it would anyway.  Stream 0 (DrawPrimitiveUP left it unset): the cached buffer
                const void *declaration = nullptr;
                const bool known = StateCache::knownDeclaration(declaration);
                fatalIfFailed(renderDevice->SetVertexDeclaration(known ? static_cast<IDirect3DVertexDeclaration9 *>(const_cast<void *>(declaration)) : nullptr),
                              "SetVertexDeclaration (hand-back)");
                if (streamCache && streamCount > 0)
                    fatalIfFailed(renderDevice->SetStreamSource(0, static_cast<IDirect3DVertexBuffer9 *>(streamCache[0].vertexBuffer),
                                                                static_cast<UINT>(streamCache[0].offset), static_cast<UINT>(streamCache[0].stride)),
                                  "SetStreamSource (hand-back)");
            }
            if (t.pixelConstantCount && t.pixelConstantFirst <= 7 && t.pixelConstantFirst + t.pixelConstantCount > 7)
                alphaFadeBloomDirty = true;                              // c7: the game's alpha fade / bloom constant, uploaded again at the next draw
            // the target of the phase (or the game's own one), and what follows the bound target's scale.  A pass that changed the targets may have left
            // another depth-stencil on the device than s_depthBound says: it is set again whatever the cache says
            const bool force = t.targets;
            switch (s_bound)
            {
            case Bound::Scene: bindColor(s_color, Bound::Scene); bindDepth(phaseDepthKind(), force); break;
            case Bound::Proxy: bindColor(s_proxySurface, Bound::Proxy); bindDepth(s_depth ? Depth::Scene : Depth::None, force); break;
            case Bound::Back: bindColor(s_back, Bound::Back); bindDepth(phaseDepthKind(), force); break;
            default:
                if (s_savedColor)
                {
                    fatalIfFailed(device->SetRenderTarget(0, s_savedColor), "SetRenderTarget (hand-back)");
                    fatalIfFailed(device->SetDepthStencilSurface(s_savedDepth), "SetDepthStencilSurface (hand-back)");
                }
                break;
            }
            reapplyAfterOwnSwitch();
        }

        // ---- the device's life --------------------------------------------------------------------------------------------------------------------
        void create(IDirect3DSurface9 *backBuffer, IDirect3DSurface9 *windowDepth)
        {
            if (!g_active)
                return;
            releaseObjects();
            s_back = backBuffer;
            s_windowDepth = windowDepth;
            D3DSURFACE_DESC desc = {};
            if (!s_back || FAILED(s_back->GetDesc(&desc)))
            {
                desc.Width = presentParameters.BackBufferWidth;
                desc.Height = presentParameters.BackBufferHeight;
                desc.Format = static_cast<D3DFORMAT>(backBufferFormat);
            }
            Geometry g;
            g.backW = desc.Width;
            g.backH = desc.Height;
            g.colorFormat = desc.Format;
            g.samples = 1;
            if (s_mode == Mode::Full && s_settings.color == ColorFormat::Float16)
            {
                // the float scene -- the HDR highlights (floatScene), the HDR measurement (SWG_D3D9_SCENE_FLOAT) or the test switch SWG_DV_SCENE_FLOAT: a 16-bit
                // float render target texture the game's blended passes can draw into, else the back buffer's format (one line per install)
                const D3DFORMAT f = D3DFMT_A16B16G16R16F;
                if (d3d && SUCCEEDED(d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat),
                                                            D3DUSAGE_RENDERTARGET | D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING, D3DRTYPE_TEXTURE, f)))
                    g.colorFormat = f;
                else if (!s_floatRefusedReported)
                {
                    report("scene target: the device has no blendable A16B16G16R16F render target texture: the scene keeps the back buffer's format %d",
                           static_cast<int>(desc.Format));
                    s_floatRefusedReported = true;
                }
            }
            // msaa: the count the device allows for the scene's colour and depth formats together, else the next lower one (logged)
            const bool depthToo = s_windowDepth && depthBufferPresent;
            if (s_mode == Mode::Full && s_settings.samples > 1)
            {
                unsigned n = s_settings.samples;
                if (s_settings.maxSamples)
                    while (n > 1 && n > s_settings.maxSamples)
                        n /= 2;
                while (n > 1 && !(samplesAllowed(g.colorFormat, n) && (!depthToo || samplesAllowed(static_cast<D3DFORMAT>(depthStencilFormat), n))))
                    n /= 2;
                g.samples = n;
            }
            // the device's own limits (GetDeviceCaps: the plugin's caps copy is edited by [Direct3d9] maxPixelShaderVersion), a test's lower one
            D3DCAPS9 dc = {};
            device->GetDeviceCaps(&dc);
            s_stretchFromTexture = (dc.DevCaps2 & D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES) != 0 && !s_settings.noStretchFromTexture;
            s_maxEdgeW = dc.MaxTextureWidth ? dc.MaxTextureWidth : 16384u;
            s_maxEdgeH = dc.MaxTextureHeight ? dc.MaxTextureHeight : 16384u;
            if (s_settings.maxEdge)
            {
                s_maxEdgeW = (std::min)(s_maxEdgeW, s_settings.maxEdge);
                s_maxEdgeH = (std::min)(s_maxEdgeH, s_settings.maxEdge);
            }
            unsigned percent = s_mode == Mode::Lite ? 100u : s_settings.scalePercent;
            s_sizeLimited = false;
            if (s_mode == Mode::Full)
            {
                const unsigned fit = percentWithin(g.backW, g.backH, percent, (std::max)(s_maxEdgeW, g.backW), (std::max)(s_maxEdgeH, g.backH));
                if (fit != percent)
                {
                    report("scene target: %u %% of %ux%u is %ux%u, above the device's limit of %ux%u: %u %% (%ux%u)", percent, g.backW, g.backH,
                           sceneExtent(g.backW, percent), sceneExtent(g.backH, percent), s_maxEdgeW, s_maxEdgeH, fit, sceneExtent(g.backW, fit), sceneExtent(g.backH, fit));
                    percent = fit;
                    s_sizeLimited = true;
                }
                // the memory budget: the scene colour, its depth, the bloom's proxy and the composite's 16-bit float intermediate (back buffer width x scene
                // height) within half the memory the device says is free
                const uint64_t available = device->GetAvailableTextureMem();
                const unsigned perPixel = bytesOf(g.colorFormat) * 2 + (depthBufferPresent ? bytesOf(static_cast<D3DFORMAT>(depthStencilFormat)) : 0);
                // (the colour, the proxy and the depth at the scene's samples; at samples > 1 the two single sampled resolves of the colour and the proxy)
                auto bytesAt = [&](unsigned p) {
                    return static_cast<uint64_t>(sceneExtent(g.backW, p)) * sceneExtent(g.backH, p) *
                               (static_cast<uint64_t>(perPixel) * g.samples + (g.samples > 1 ? bytesOf(g.colorFormat) * 2u : 0u)) +
                           static_cast<uint64_t>(g.backW) * sceneExtent(g.backH, p) * 8u;
                };
                if (available > 0 && percent > 100 && bytesAt(percent) > available / 2)
                {
                    unsigned p = percent;
                    while (p > 100 && bytesAt(p) > available / 2)
                        --p;
                    report("scene target: %u %% needs %.1f MB, more than half of the %.1f MB the device has free: %u %%", percent,
                           static_cast<double>(bytesAt(percent)) / (1024.0 * 1024.0), static_cast<double>(available) / (1024.0 * 1024.0), p);
                    percent = p;
                    s_sizeLimited = true;
                }
                if (available > 0 && g.samples > 1 && bytesAt(percent) > available / 2)
                {
                    // still too much at this scale: fewer samples
                    const unsigned before = g.samples;
                    const uint64_t need = bytesAt(percent);
                    while (g.samples > 1 && bytesAt(percent) > available / 2)
                        g.samples /= 2;
                    report("scene target: %u %% with %u samples needs %.1f MB, more than half of the %.1f MB the device has free: %u sample(s)", percent, before,
                           static_cast<double>(need) / (1024.0 * 1024.0), static_cast<double>(available) / (1024.0 * 1024.0), g.samples);
                }
            }
            if (s_mode == Mode::Full && s_settings.samples > 1)
            {
                s_samplesLowered = g.samples != s_settings.samples;
                if (s_samplesLowered && g.samples != s_samplesReported)
                {
                    // one line per new outcome rather than at every Reset
                    char limit[64] = "";
                    if (s_settings.maxSamples)
                        std::snprintf(limit, sizeof limit, ", SWG_D3D9_SCENE_MAX_SAMPLES=%u (test)", s_settings.maxSamples);
                    report("scene target: msaa %u asked, %u%s (the device's sample counts for colour format %d%s%s)", s_settings.samples, g.samples,
                           g.samples > 1 ? " samples taken" : ": none above 1", static_cast<int>(g.colorFormat),
                           depthToo ? (std::string(" with depth format ") + std::to_string(static_cast<int>(depthStencilFormat))).c_str() : "", limit);
                }
                s_samplesReported = g.samples;
            }
            g.scalePercent = percent;
            g.sceneW = s_mode == Mode::Full ? sceneExtent(g.backW, percent) : g.backW;
            g.sceneH = s_mode == Mode::Full ? sceneExtent(g.backH, percent) : g.backH;
            g.sx = static_cast<double>(g.sceneW) / static_cast<double>(g.backW ? g.backW : 1);
            g.sy = static_cast<double>(g.sceneH) / static_cast<double>(g.backH ? g.backH : 1);
            s_geometry = g;

            // the composite's programs (once per device) and its intermediate; the scene colour is a texture whenever something samples it
            // (Lite mode without a post pass -- shadowSoftness alone -- composites nothing: no program is made)
            s_programs = (s_mode == Mode::Full || s_settings.post) && Composite::create(g, s_settings.filter, s_compositeText);
            s_colorIsTexture = s_stretchFromTexture || s_programs;
            HRESULT hr = D3D_OK;
            if (s_mode == Mode::Full || s_settings.post)
                hr = makeColor(g.sceneW, g.sceneH, g.colorFormat);
            if (SUCCEEDED(hr))
                hr = makeDepth(g.sceneW, g.sceneH);
            if (FAILED(hr))
            {
                report("scene target: its surfaces of %ux%u could not be made (%d): the scene target is off", g.sceneW, g.sceneH,
                       static_cast<int>(static_cast<unsigned>(hr) & 0xffffu));
                releaseObjects();
                Composite::remove();
                g_active = false;
                s_mode = Mode::Off;
                return;
            }
            s_created = true;
            ++s_counters.creates;
            // a new device (install) or one after Reset: the back buffer and the window's depth are bound, the caches hold what the device holds
            s_phase = Phase::Ui;
            s_bound = Bound::Back;
            s_depthBound = s_windowDepth ? Depth::Window : Depth::None;
            s_dirty = s_proxyDirty = false;
            for (int i = 0; i < 3; ++i)
                s_pointHeld[i] = renderStateCache[kPointStates[i]];
            s_viewportWhole = s_scissorWhole = true;
            s_c9 = Bias::Plain;
            if (s_mode == Mode::Lite && s_depth)
                bindDepth(Depth::Lite);                                  // Lite: the INTZ depth replaces the window's for the whole frame
            if (s_geometry.samples > 1)
            {
                // Measured: DXVK 3.2 rasterises with ONE sample into a multisampled target until its rasterizer state is bound
                // again after a change -- a device whose game passes never change a rasterizer state (cull mode, fill mode, depth bias, ...) draws the
                // whole scene without antialiasing.  D3DRS_MULTISAMPLEANTIALIAS is one of those states and decides the rasterizer's sample count: sent
                // once the other way and back, the next draw binds the rasterizer state with the target's samples.  The cache keeps the game's value
                // (the initial states' TRUE); the system's Direct3D 9 sees the value it holds again.
                const unsigned v = renderStateCache[D3DRS_MULTISAMPLEANTIALIAS];
                fatalIfFailed(renderDevice->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, v ? FALSE : TRUE), "SetRenderState (MULTISAMPLEANTIALIAS)");
                fatalIfFailed(renderDevice->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, v), "SetRenderState (MULTISAMPLEANTIALIAS)");
            }
            report("%s", describe().c_str());
            {
                // msaaAlphaToCoverage's switch for this device (a new device or one after Reset holds it off); nothing asked, no call
                std::string line;
                s_a2c = chooseA2c(s_geometry.samples, line);
                s_a2cHeld = false;
                if (!line.empty() && line != s_a2cReported)
                    improvementReport("msaaAlphaToCoverage", "%s", line.c_str());
                s_a2cReported = line;
            }
            for (Client *c : s_clients)
                c->create();
        }

        void release()
        {
            if (!g_active)
                return;
            for (auto it = s_clients.rbegin(); it != s_clients.rend(); ++it)
                (*it)->release();
            if (s_created && device)
            {
                // a Reset needs every reference of the device to these surfaces gone: the window's targets are bound before they are released
                if (s_bound != Bound::Back && s_back)
                    bindColor(s_back, Bound::Back);
                if (s_depthBound != Depth::Window && s_windowDepth)
                    bindDepth(Depth::Window);
            }
            if (s_created)
                ++s_counters.releases;
            releaseObjects();
            Composite::release();
            s_a2cHeld = false;                                           // a Reset sets every render state back to its default (the switch off)
            s_back = s_windowDepth = nullptr;
            s_created = false;
            s_dirty = s_proxyDirty = false;                              // a frame interrupted by a Reset loses its scene
            s_bound = Bound::Back;
            s_depthBound = Depth::Window;
        }

        void remove()
        {
            if (!g_active)
                return;
            report("scene target: %u composite(s) at the marker, %u at the end of a frame without it, %u at a back buffer read; %u marker(s), %u of them "
                   "after a frame that drew no scene; %u proxy(ies) made; %u UI-phase draw(s) depth-tested before a depth Clear of the UI",
                   s_counters.compositesMarker, s_counters.compositesEndScene, s_counters.compositesRead, s_counters.markers, s_counters.cleanMarkers,
                   s_counters.proxiesMade, s_counters.uiDepthTestedDraws);
            if (s_settings.alphaToCoverage)
                improvementReport("msaaAlphaToCoverage", "%u draw(s) with alpha to coverage (%s), %u switch(es) of the device", s_counters.a2cDraws,
                                  s_a2c == A2c::Atoc ? "ATOC" : (s_a2c == A2c::A2m1 ? "A2M1" : "unavailable"), s_counters.a2cSwitches);
            if (s_trace)
            {
                static const char *const kTargets[4] = { "back buffer", "scene", "proxy", "other" };
                static const char *const kKinds[3] = { "3D", "2D", "unknown" };
                for (int p = 0; p < 2; ++p)
                    for (int t = 0; t < 4; ++t)
                        for (int k = 0; k < 3; ++k)
                            for (int st = 0; st < 2; ++st)
                                if (s_census[p][t][k][st])
                                    report("scene target census: phase %s, target %s, %s draws, stencil %s: %u", p ? "ui" : "scene", kTargets[t], kKinds[k],
                                           st ? "on" : "off", s_census[p][t][k][st]);
                // the rest of the census
                report("scene target census: %u frame(s), %u BeginScene pair(s), %u of them opened after the frame's marker (%u draw(s) and %u composite(s) in "
                       "those)", s_cs.frames, s_cs.pairs, s_cs.pairsAfterMarker, s_cs.drawsAfterMarker, s_cs.compositesAfterMarker);
                for (int p = 0; p < 2; ++p)
                    report("scene target census: 2D draws of the %s phase: %u through c9, %u with a vertex program that reads no c9, %u without a vertex program, "
                           "%u reading the constants only relative to a0", p ? "ui" : "scene", s_cs.c9[p][0], s_cs.c9[p][1], s_cs.c9[p][2], s_cs.c9[p][3]);
                report("scene target census: stencil-tested 2D draws of the scene phase: %u right after the shadow marker (the darkening quad), %u other",
                       s_cs.stencil2d[0], s_cs.stencil2d[1]);
                static const char *const kC9[4] = { "through c9", "a program without c9", "no vertex program", "relative constants" };
                for (const Shape &s : s_shapes)
                    report("scene target census: 2D shape of the scene phase: target %s, type %d x %d, stencil %s, %s, %s, viewport %d %d %d %d, scissor %s: %u",
                           kTargets[s.target], s.type, s.count, s.stencil ? "on" : "off", s.marked ? "after the shadow marker" : "no marker", kC9[s.c9],
                           s.vx, s.vy, s.vw, s.vh, s.scissor ? "a part" : "off or whole", s.n);
                static const char *const kFunc[9] = { "?", "NEVER", "LESS", "EQUAL", "LESSEQUAL", "GREATER", "NOTEQUAL", "GREATEREQUAL", "ALWAYS" };
                for (int f = 1; f < 9; ++f)
                    if (s_cs.alpha[f][0] || s_cs.alpha[f][1])
                        report("scene target census: alpha-tested draws into a scene image, ALPHAFUNC %s: %u without blending (ALPHAREF %u .. %u, %u of them 0), "
                               "%u blended (ALPHAREF %u .. %u, %u of them 0)", kFunc[f], s_cs.alpha[f][0], s_cs.alpha[f][0] ? s_cs.alphaRefMin[f][0] : 0u,
                               s_cs.alphaRefMax[f][0], s_cs.alphaRefZero[f][0], s_cs.alpha[f][1], s_cs.alpha[f][1] ? s_cs.alphaRefMin[f][1] : 0u,
                               s_cs.alphaRefMax[f][1], s_cs.alphaRefZero[f][1]);
                std::string funcs;
                for (int f = 1; f < 9; ++f)
                    if (s_cs.uiDepthFunc[f])
                        funcs += std::string(funcs.empty() ? "" : ", ") + kFunc[f] + " " + std::to_string(s_cs.uiDepthFunc[f]);
                report("scene target census: UI-phase draws depth-tested before a depth Clear of the UI: 3D %u (%u writing depth), 2D %u (%u writing depth), "
                       "unknown %u (%u writing depth); ZFUNC: %s", s_cs.uiDepth[0][0] + s_cs.uiDepth[0][1], s_cs.uiDepth[0][1],
                       s_cs.uiDepth[1][0] + s_cs.uiDepth[1][1], s_cs.uiDepth[1][1], s_cs.uiDepth[2][0] + s_cs.uiDepth[2][1], s_cs.uiDepth[2][1],
                       funcs.empty() ? "none" : funcs.c_str());
                for (int p = 0; p < 2; ++p)
                    for (int t = 0; t < 4; ++t)
                        if (s_cs.clears[p][t][0] || s_cs.clears[p][t][1])
                            report("scene target census: Clears, phase %s, target %s: %u of the whole target, %u of a part of it", p ? "ui" : "scene", kTargets[t],
                                   s_cs.clears[p][t][0], s_cs.clears[p][t][1]);
                for (const std::string &c : s_partClears)
                    report("scene target census: a Clear of a part: %s", c.c_str());
            }
            if (s_stateCheck)
                report("scene target state check: %u check(s) when the marker came, %u disagreeing (%u entries); %u after the marker, %u disagreeing (%u entries)",
                       s_stateChecks[0], s_stateChecksDisagreeing[0], s_stateDisagreements[0], s_stateChecks[1], s_stateChecksDisagreeing[1],
                       s_stateDisagreements[1]);
            Composite::remove();                                         // the programs and the declaration (kept over Resets)
            g_active = false;
            s_mode = Mode::Off;
            s_phase = Phase::None;
        }

        void afterRestoreRenderStates()
        {
            if (!s_created)
                return;
            // restoreRenderStates wrote the cached (unscaled) values: the device holds those now
            for (int i = 0; i < 3; ++i)
                s_pointHeld[i] = renderStateCache[kPointStates[i]];
            applyPointSizes();
        }

        // ---- the frame ------------------------------------------------------------------------------------------------------------------------------
        void beginScene()
        {
            ++s_sceneSerial;
            if (s_trace)
            {
                ++s_cs.pairs;                                            // (census) a pair opened after the frame's marker: counted, and its work
                s_lateScene = s_frameMarked;
                if (s_lateScene)
                    ++s_cs.pairsAfterMarker;
                s_c9Program = nullptr;
            }
            if (!s_created)
                return;
            s_phase = Phase::Scene;
            s_windowDepthClearedThisFrame = false;
            s_gameUiDepthCleared = false;
            if (s_mode == Mode::Full)
            {
                // restoreDefaultRenderTarget does nothing while the plugin's default flag is set (it is, after the UI phase): the scene is bound here
                if (s_bound != Bound::Scene || s_depthBound != phaseDepthKind())
                {
                    leaveProxy();
                    bindColor(s_color, Bound::Scene);
                    bindDepth(phaseDepthKind());
                    traceBinding("beginScene");
                    reapplyAfterOwnSwitch();
                }
            }
            else if (s_mode == Mode::Lite && s_depth)
                bindDepth(Depth::Lite);
        }

        void endScene()
        {
            if (s_created && s_phase == Phase::Scene)
                composite(Trigger::EndScene);
        }

        void beforeRead()
        {
            if (s_created && s_phase == Phase::Scene)
                composite(Trigger::Read);
            if (!s_dumpFolder.empty())
                dumpScene();                                             // SWG_DV_SCENE_DUMP
        }

        int marker(int event)
        {
            if (!g_active || event != SceneLayerApi::E_uiBegins)
                return 0;
            ++s_counters.markers;
            if (s_trace)
                s_frameMarked = true;
            if (!s_created || s_phase != Phase::Scene)
                return 0;
            if (s_stateCheck)
                stateCheck(0, s_counters.markers);                      // what the game left: the device against the caches
            leaveProxy();                                                // (a marker with the proxy still bound: its samples resolved before the UI)
            a2cOff();                                                    // the UI phase starts with the switch off
            const bool composited = composite(Trigger::Marker);
            if (!composited)
                ++s_counters.cleanMarkers;
            s_phase = Phase::Ui;
            if (s_mode == Mode::Full)
            {
                // the UI phase: the back buffer and the window's depth, which no longer holds the scene's depth and is never cleared by the game (its Clear at
                // the frame's start went to the scene's): cleared once here, so a depth-tested UI draw sees "nothing in front"
                bindColor(s_back, Bound::Back);
                bindDepth(phaseDepthKind());
                traceBinding("marker");
                const DWORD flags = (depthBufferPresent ? D3DCLEAR_ZBUFFER : 0u) | (stencilBufferPresent ? D3DCLEAR_STENCIL : 0u);
                if (flags && s_windowDepth && !s_windowDepthClearedThisFrame)
                {
                    fatalIfFailed(device->Clear(0, nullptr, flags, 0, 1.0f, 0), "Clear (the window's depth at the marker)");
                    s_windowDepthClearedThisFrame = true;
                    ++s_counters.uiDepthClears;
                }
                reapplyAfterOwnSwitch();
            }
            if (s_stateCheck)
                stateCheck(1, s_counters.markers);                      // after the composite, the hand-back and the switch to the window's targets
            return composited ? 1 : 0;
        }

        void presented()
        {
            if (!s_trace)
                return;
            ++s_cs.frames;                                               // (census) the frame ends
            s_frameMarked = s_lateScene = false;
        }

        void shadowMarker()
        {
            if (s_trace)
                s_shadowMarked = true;                                   // (census) the next draw is the darkening quad
        }

        // ---- the render target switches ------------------------------------------------------------------------------------------------------------
        void defaultTargets(IDirect3DSurface9 *&color, IDirect3DSurface9 *&depth)
        {
            if (!s_created)
                return;
            color = phaseColor();
            depth = depthOf(phaseDepthKind());
        }

        void boundDefault()
        {
            if (!s_created)
                return;
            leaveProxy();                                                // msaa: the proxy's samples into its texture before anything samples it
            s_bound = (s_mode == Mode::Full && s_phase == Phase::Scene) ? Bound::Scene : Bound::Back;
            s_depthBound = phaseDepthKind();
            traceBinding("default");
            afterGameSwitch();
        }

        bool bindTexture(const void *texture, int cubeFace, int mipmapLevel)
        {
            if (!s_created || s_mode != Mode::Full || s_phase != Phase::Scene)
                return false;
            // the bloom's shape: a render target texture, level 0 of a 2D texture, exactly the back buffer's size
            if (cubeFace != 6 || mipmapLevel != 0 || !textureIsRenderTarget(texture))
                return false;
            if (static_cast<unsigned>(textureWidth(texture)) != s_geometry.backW || static_cast<unsigned>(textureHeight(texture)) != s_geometry.backH)
                return false;
            const void *key = textureGraphicsData(texture);
            if (!key)
                return false;
            leaveProxy();                                                // (bound again after a draw: what was drawn is resolved first)
            if (key != s_proxyKey && !makeProxy(key, textureD3dTexture(texture)))
                return false;
            bindColor(s_proxySurface, Bound::Proxy);
            bindDepth(s_depth ? Depth::Scene : Depth::None);
            traceBinding("the bloom's texture -> proxy");
            afterGameSwitch();
            return true;
        }

        void boundTexture(bool renderTargetTexture)
        {
            if (!s_created)
                return;
            leaveProxy();                                                // msaa: before the bloom's downsample samples the proxy
            s_bound = Bound::Other;
            if (renderTargetTexture)
            {
                // the plugin changes only target 0 for a render target texture: in Full mode the depth with it is the window's (single sampled, large enough),
                // never the scene's (another size); Lite keeps its own
                if (s_mode == Mode::Full)
                    bindDepth(s_windowDepth ? Depth::Window : Depth::None);
            }
            else
                s_depthBound = Depth::None;                               // the plugin set no depth for the shared target
            traceBinding(renderTargetTexture ? "render target texture" : "texture (shared target)");
            afterGameSwitch();
        }

        IDirect3DBaseTexture9 *textureForStage(const void *textureData, IDirect3DBaseTexture9 *d3dTexture)
        {
            return (textureData && textureData == s_proxyKey && s_proxyTex) ? s_proxyTex : d3dTexture;
        }

        void textureReleased(const void *textureData)
        {
            if (!textureData || textureData != s_proxyKey)
                return;
            if (s_bound == Bound::Proxy && s_created)
            {
                bindColor(phaseColor(), (s_mode == Mode::Full && s_phase == Phase::Scene) ? Bound::Scene : Bound::Back);
                bindDepth(phaseDepthKind());
                reapplyAfterOwnSwitch();
            }
            releaseProxy();                                              // a new texture at the same address is judged again at its next bind (the stages that
                                                                         // hold it are set to NULL by clearTextureReferences)
        }

        // ---- viewport, scissor, point sizes ----------------------------------------------------------------------------------------------------------
        void setViewport()
        {
            s_vpX = viewportX;
            s_vpY = viewportY;
            s_vpW = viewportWidth;
            s_vpH = viewportHeight;
            s_vpMinZ = viewportMinZBits;
            s_vpMaxZ = viewportMaxZBits;
            s_viewportWhole = false;
            applyViewportToDevice();
            uploadC9(biasForDraws());
        }

        void setScissor()
        {
            if (!scissorEnabled)
                return;
            s_scX = scissorX;
            s_scY = scissorY;
            s_scW = scissorWidth;
            s_scH = scissorHeight;
            s_scissorWhole = false;
            applyScissorToDevice();
        }

        void setPointSize(unsigned state, unsigned value)
        {
            renderStateCache[state] = value;                              // the game's value; the device gets it scaled for a scaled target
            applyPointSizes();
        }

        void beforeClear(unsigned flags)
        {
            if (!s_created)
                return;
            if (s_bound == Bound::Scene || s_bound == Bound::Proxy)
            {
                s_dirty = true;
                if (s_bound == Bound::Scene)
                    s_colorResolved = false;
                ++s_counters.sceneClears;
                if (s_bound == Bound::Proxy)
                    s_proxyDirty = true;
            }
            else if (s_mode == Mode::Lite && s_bound == Bound::Back && s_phase == Phase::Scene)
                s_dirty = true;
            if (s_phase == Phase::Ui && (flags & D3DCLEAR_ZBUFFER))
                s_gameUiDepthCleared = true;
            if (s_trace && s_phase != Phase::None)
            {
                // (census) a Clear covers the viewport: a part of the target is a rectangle of whole window pixels, which the composite's shift moves
                // when it goes into a scaled scene image
                // and the scissor rectangle: Direct3D 9 clips a Clear to it when the scissor test is on
                const bool knownSize = s_bound != Bound::Other;
                const bool viewportWhole = s_viewportWhole || (knownSize && s_vpX == 0 && s_vpY == 0 && static_cast<unsigned>(s_vpW) == s_geometry.backW &&
                                                               static_cast<unsigned>(s_vpH) == s_geometry.backH);
                const bool scissorPart = scissorPartOfTarget();
                const bool whole = viewportWhole && !scissorPart;
                ++s_cs.clears[s_phase == Phase::Ui ? 1 : 0][static_cast<int>(s_bound)][whole ? 0 : 1];
                if (!whole && s_partClears.size() < 24)
                {
                    char text[240];
                    std::snprintf(text, sizeof text, "phase %s, target %s, viewport %d %d %d %d, scissor %s, flags %s%s%s, frame %u", phaseName(),
                                  boundName(s_bound), s_vpX, s_vpY, s_vpW, s_vpH, scissorPart ? "a part" : "off or whole", (flags & 1u) ? "colour " : "",
                                  (flags & 2u) ? "depth " : "", (flags & 4u) ? "stencil" : "", s_cs.frames);
                    s_partClears.push_back(text);
                }
            }
        }

        bool beforeDraw(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount, bool indexed)
        {
            if (!s_created)
                return false;
            const Bias b = biasForDraws();
            if (b != s_c9)
                uploadC9(b);
            if (s_bound == Bound::Scene)
            {
                s_dirty = true;
                s_colorResolved = false;
                ++s_counters.sceneDraws;
            }
            else if (s_bound == Bound::Proxy)
            {
                s_dirty = true;                                          // the bloom's scene goes into the frame through the proxy
                s_proxyDirty = true;
                ++s_counters.proxyDraws;
            }
            else if (s_mode == Mode::Lite && s_bound == Bound::Back && s_phase == Phase::Scene)
                s_dirty = true;
            if (b == Bias::Edge)
                ++s_counters.edgeDraws;
            else if (b == Bias::Area)
                ++s_counters.areaDraws;
            if (s_phase == Phase::Ui && !s_gameUiDepthCleared && renderStateCache[D3DRS_ZENABLE] != 0 && renderStateCache[D3DRS_ZFUNC] != D3DCMP_ALWAYS)
                ++s_counters.uiDepthTestedDraws;
            if (s_trace && s_phase != Phase::None)
            {
                // the draw's kind: a 2D draw has a transformed (FLOAT4) position (Direct3d9Buffers.cpp); asked from the device here, in the trace only
                int kind = 2;
                IDirect3DVertexDeclaration9 *declaration = nullptr;
                if (SUCCEEDED(device->GetVertexDeclaration(&declaration)) && declaration)
                {
                    D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
                    UINT count = 0;
                    if (SUCCEEDED(declaration->GetDeclaration(nullptr, &count)) && count > 0 && count <= MAXD3DDECLLENGTH + 1 &&
                        SUCCEEDED(declaration->GetDeclaration(elements, &count)))
                    {
                        kind = 0;
                        for (UINT i = 0; i < count && elements[i].Stream != 0xff; ++i)
                            if (elements[i].Usage == D3DDECLUSAGE_POSITION && elements[i].UsageIndex == 0 && elements[i].Type == D3DDECLTYPE_FLOAT4)
                                kind = 1;
                    }
                    declaration->Release();
                }
                const int stencil = renderStateCache[D3DRS_STENCILENABLE] ? 1 : 0;
                ++s_census[s_phase == Phase::Ui ? 1 : 0][static_cast<int>(s_bound)][kind][stencil];
                // the rest of the census: c9, the darkening quad, the 2D shapes, the alpha tests, the UI's depth users, the late BeginScene pairs
                const bool marked = s_shadowMarked;
                s_shadowMarked = false;
                const int p = s_phase == Phase::Ui ? 1 : 0;
                if (s_lateScene)
                    ++s_cs.drawsAfterMarker;
                if (kind == 1)
                {
                    const int use = c9Use();
                    ++s_cs.c9[p][use];
                    if (p == 0)
                    {
                        if (stencil)
                            ++s_cs.stencil2d[marked ? 0 : 1];
                        const Shape key = { static_cast<int>(s_bound), static_cast<int>(type), primitiveCount, stencil, marked ? 1 : 0, use,
                                            viewportX, viewportY, viewportWidth, viewportHeight, scissorPartOfTarget() ? 1 : 0, 0u };
                        bool found = false;
                        for (Shape &s : s_shapes)
                            if (s.target == key.target && s.type == key.type && s.count == key.count && s.stencil == key.stencil && s.marked == key.marked &&
                                s.c9 == key.c9 && s.vx == key.vx && s.vy == key.vy && s.vw == key.vw && s.vh == key.vh &&
                                s.scissor == key.scissor)
                            {
                                ++s.n;
                                found = true;
                                break;
                            }
                        if (!found && s_shapes.size() < 48)
                        {
                            s_shapes.push_back(key);
                            s_shapes.back().n = 1;
                        }
                    }
                }
                if (p == 0 && (s_bound == Bound::Scene || s_bound == Bound::Proxy) && renderStateCache[D3DRS_ALPHATESTENABLE] != 0)
                {
                    const unsigned f = renderStateCache[D3DRS_ALPHAFUNC] < 9 ? renderStateCache[D3DRS_ALPHAFUNC] : 0u;
                    const int blended = renderStateCache[D3DRS_ALPHABLENDENABLE] != 0 ? 1 : 0;
                    ++s_cs.alpha[f][blended];
                    const unsigned ref = renderStateCache[D3DRS_ALPHAREF];
                    s_cs.alphaRefMin[f][blended] = (std::min)(s_cs.alphaRefMin[f][blended], ref);
                    s_cs.alphaRefMax[f][blended] = (std::max)(s_cs.alphaRefMax[f][blended], ref);
                    if (ref == 0)
                        ++s_cs.alphaRefZero[f][blended];
                }
                if (p == 1 && !s_gameUiDepthCleared && renderStateCache[D3DRS_ZENABLE] != 0 && renderStateCache[D3DRS_ZFUNC] != D3DCMP_ALWAYS)
                {
                    ++s_cs.uiDepth[kind][renderStateCache[D3DRS_ZWRITEENABLE] != 0 ? 1 : 0];
                    ++s_cs.uiDepthFunc[renderStateCache[D3DRS_ZFUNC] < 9 ? renderStateCache[D3DRS_ZFUNC] : 0u];
                }
                if (s_traceDraws < 400)
                {
                    ++s_traceDraws;
                    report("scene target trace: draw #%u: %s, type %d x %d, phase %s, target %s, %s, stencil %s, c9 %s, viewport %d %d %d %d", s_traceDraws,
                           indexed ? "indexed" : "plain", static_cast<int>(type), primitiveCount, phaseName(), boundName(s_bound),
                           kind == 1 ? "2D" : (kind == 0 ? "3D" : "kind unknown"), stencil ? "on" : "off",
                           b == Bias::Edge ? "edge" : (b == Bias::Area ? "area" : "plain"), viewportX, viewportY, viewportWidth, viewportHeight);
                }
            }
            if (s_drawHook && s_phase == Phase::Scene && (s_bound == Bound::Scene || s_bound == Bound::Proxy))
            {
                a2cOff();                                                // a hook's own draw never with the switch on
                DrawInfo info = { type, startVertex, primitiveCount, indexed, viewportX, viewportY, viewportWidth, viewportHeight };
                if (s_drawHook->draw(info))
                    return true;
            }
            // msaaAlphaToCoverage: the vendor switch for this draw, right after prepareDraw set the pass's blending
            if (s_a2c != A2c::None)
                alphaToCoverageRule(type);
            return false;
        }

        // ---- test exports -------------------------------------------------------------------------------------------------------------------------
        int testInfo(ReconSceneTargetInfo *info)
        {
            if (!info || info->size < sizeof(uint32_t) * 2)
                return 0;
            ReconSceneTargetInfo full = s_counters;
            full.size = sizeof(ReconSceneTargetInfo);
            full.active = (g_active || s_mode != Mode::Off || s_counters.creates) ? (g_active ? 1 : 0) : 0;
            full.mode = s_mode == Mode::Full ? 2 : (s_mode == Mode::Lite ? 1 : 0);
            full.scalePercentAsked = static_cast<int32_t>(s_settings.scalePercent);
            full.scalePercent = static_cast<int32_t>(s_geometry.scalePercent);
            full.samples = static_cast<int32_t>(s_geometry.samples);
            full.filter = s_settings.filter == Filter::Bilinear ? 0 : (s_settings.filter == Filter::Bicubic ? 1 : 2);
            full.forced = s_settings.force ? 1 : 0;
            full.testFill = s_settings.testFill ? 1 : 0;
            full.noShift = s_settings.noShift ? 1 : 0;
            full.edgeMode = s_settings.edge == EdgeMode::Area ? 1 : (s_settings.edge == EdgeMode::Edge ? 2 : 0);
            full.created = s_created ? 1 : 0;
            full.backWidth = s_geometry.backW;
            full.backHeight = s_geometry.backH;
            full.sceneWidth = s_geometry.sceneW;
            full.sceneHeight = s_geometry.sceneH;
            full.sizeLimited = s_sizeLimited ? 1 : 0;
            full.maxEdgeWidth = s_maxEdgeW;
            full.maxEdgeHeight = s_maxEdgeH;
            full.colorIsTexture = s_colorIsTexture ? 1 : 0;
            full.objectsAlive = objectsAlive();
            full.phase = s_phase == Phase::Scene ? 1u : (s_phase == Phase::Ui ? 2u : 0u);
            if (s_proxyKey && s_proxyTex && renderDevice)
            {
                for (int stage = 0; stage < 16; ++stage)
                {
                    if (Direct3d9::boundTexture[stage] != s_proxyKey)
                        continue;
                    ++full.proxyStagesHeld;
                    IDirect3DBaseTexture9 *held = nullptr;
                    if (SUCCEEDED(renderDevice->GetTexture(static_cast<DWORD>(stage), &held)) && held)
                    {
                        if (held == s_proxyTex)
                            ++full.proxyStagesOnDevice;
                        held->Release();
                    }
                }
            }
            const Composite::Counters &cc = Composite::counters();
            full.compositePrograms = s_programs ? 1 : 0;
            full.stretchFromTexture = s_stretchFromTexture ? 1 : 0;
            full.compositeFilters = cc.filterComposites;
            full.compositeCopies = cc.copyComposites;
            full.compositeStretches = s_stretchComposites;
            full.compositePasses = cc.passes;
            full.tapsX = cc.tapsX;
            full.tapsY = cc.tapsY;
            IDirect3DTexture9 *const mid = Composite::intermediate();
            full.intermediateFloat = mid ? (Composite::intermediateIsFloat() ? 1 : 0) : -1;
            if (mid)
            {
                D3DSURFACE_DESC desc;
                if (SUCCEEDED(mid->GetLevelDesc(0, &desc)))
                {
                    full.intermediateWidth = desc.Width;
                    full.intermediateHeight = desc.Height;
                }
            }
            full.samplesAsked = static_cast<int32_t>(s_settings.samples);
            full.samplesLowered = s_samplesLowered ? 1 : 0;
            full.a2cAsked = s_settings.alphaToCoverage ? 1 : 0;
            full.a2cRoute = s_a2c == A2c::Atoc ? 1 : (s_a2c == A2c::A2m1 ? 2 : 0);
            full.a2cHeld = s_a2cHeld ? 1 : 0;
            const size_t n = (std::min<size_t>)(info->size, sizeof full);
            const uint32_t asked = info->size;
            std::memcpy(info, &full, n);
            info->size = asked;
            return 1;
        }

        int testDumps() { return static_cast<int>(s_dumps); }

        int testReadScene(uint32_t *argb, int capacity, int *width, int *height)
        {
            if (width) *width = static_cast<int>(s_geometry.sceneW);
            if (height) *height = static_cast<int>(s_geometry.sceneH);
            if (!s_created || !s_color || !argb)
                return 0;
            const int w = static_cast<int>(s_geometry.sceneW), h = static_cast<int>(s_geometry.sceneH);
            if (capacity < w * h)
                return 0;
            if (bytesOf(s_geometry.colorFormat) != 4)
                return 0;
            IDirect3DSurface9 *copy = nullptr;
            if (FAILED(device->CreateOffscreenPlainSurface(s_geometry.sceneW, s_geometry.sceneH, s_geometry.colorFormat, D3DPOOL_SYSTEMMEM, &copy, nullptr)) || !copy)
                return 0;
            int ok = 0;
            // (at samples > 1 the resolve; GetRenderTargetData does not read a multisampled surface)
            if (SUCCEEDED(device->GetRenderTargetData(singleSampledColor(), copy)))
            {
                D3DLOCKED_RECT locked;
                if (SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
                {
                    const bool opaque = s_geometry.colorFormat == D3DFMT_X8R8G8B8;
                    for (int y = 0; y < h; ++y)
                    {
                        const uint32_t *row = reinterpret_cast<const uint32_t *>(static_cast<const char *>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch);
                        for (int x = 0; x < w; ++x)
                            argb[static_cast<size_t>(y) * w + x] = opaque ? (row[x] | 0xff000000u) : row[x];
                    }
                    copy->UnlockRect();
                    ok = 1;
                }
            }
            copy->Release();
            return ok;
        }

        int testStateMismatches(void *entries, int capacity)
        {
            if (!renderDevice)
                return 0;
            ReconStateMismatch *const out = static_cast<ReconStateMismatch *>(entries);
            int n = 0;
            auto add = [&](uint32_t kind, uint32_t index, uint64_t onDevice, uint64_t cached) {
                if (out && n < capacity)
                    out[n] = { kind, index, onDevice, cached };
                ++n;
            };
            // the values of D3DRENDERSTATETYPE (d3d9types.h); the system's runtime answers the others with a marker value instead of an error
            static const unsigned char kStates[][2] = { { 7, 9 }, { 14, 16 }, { 19, 20 }, { 22, 29 }, { 34, 38 }, { 48, 48 }, { 52, 60 }, { 128, 137 }, { 139, 143 },
                                                        { 145, 148 }, { 151, 152 }, { 154, 163 }, { 165, 168 }, { 170, 176 }, { 178, 195 }, { 198, 209 } };
            for (const auto &range : kStates)
                for (unsigned s = range[0]; s <= range[1]; ++s)
                {
                    DWORD v = 0;
                    if (FAILED(renderDevice->GetRenderState(static_cast<D3DRENDERSTATETYPE>(s), &v)))
                        continue;                                            // not a render state of this runtime
                    unsigned want = renderStateCache[s];
                    for (int i = 0; i < 3; ++i)
                        if (kPointStates[i] == s && s_created)
                            want = s_pointHeld[i];                           // the scaled point sizes: the scene target's own value
                    if (s == D3DRS_ADAPTIVETESS_Y && s_a2cHeld && s_a2c == A2c::Atoc)
                        want = kAtoc;                                        // the switch the device holds; the cache keeps the game's 0
                    if (v != want)
                        add(1, s, v, want);
                }
            for (unsigned sampler = 0; sampler < 16; ++sampler)
                for (unsigned type = 1; type <= 13; ++type)
                {
                    DWORD v = 0;
                    if (SUCCEEDED(renderDevice->GetSamplerState(sampler, static_cast<D3DSAMPLERSTATETYPE>(type), &v)) && v != samplerCache[sampler][type])
                        add(2, sampler * 256 + type, v, samplerCache[sampler][type]);
                }
            for (unsigned stage = 0; stage < 16; ++stage)
            {
                if (Direct3d9::boundTexture[stage])
                    continue;
                IDirect3DBaseTexture9 *held = nullptr;
                if (SUCCEEDED(renderDevice->GetTexture(stage, &held)) && held)
                {
                    add(3, stage, reinterpret_cast<uintptr_t>(held), 0);
                    held->Release();
                }
            }
            IDirect3DVertexShader9 *vs = nullptr;
            if (SUCCEEDED(renderDevice->GetVertexShader(&vs)))
            {
                if (static_cast<void *>(vs) != currentVertexShader)
                    add(4, 0, reinterpret_cast<uintptr_t>(vs), reinterpret_cast<uintptr_t>(currentVertexShader));
                if (vs)
                    vs->Release();
            }
            IDirect3DPixelShader9 *ps = nullptr;
            if (SUCCEEDED(renderDevice->GetPixelShader(&ps)))
            {
                if (static_cast<void *>(ps) != currentPixelShader)
                    add(5, 0, reinterpret_cast<uintptr_t>(ps), reinterpret_cast<uintptr_t>(currentPixelShader));
                if (ps)
                    ps->Release();
            }
            return n;
        }
    }
}
