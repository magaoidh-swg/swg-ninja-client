// Direct3d9SceneTarget.h -- the scene target of the Direct3D 9 plugin (improvement, no counterpart in the original): the 3D scene of a frame is drawn into
// surfaces of the plugin's own, then copied or filtered into the back buffer at the game's marker; the UI is drawn on top at the window's resolution.
// The SMAA, soft shadow and HDR code use the interface below.
//
// Written from the Direct3D 9 documentation only (render target textures, StretchRect, ColorFill, Reset rules); the same code runs on the system's
// Direct3D 9 and on DXVK.  No code from any other project.
//
// When it is active (configure(); renderScale other than 100, msaa above 1, shadowSoftness -- alone at 100 % the Lite mode, where only its INTZ depth
// replaces the window's --, smaa -- alone at 100 % the Lite mode, where the back buffer is copied at the marker for the SMAA pass (Direct3d9SmaaFrame.h) --,
// or a test switch; the HDR output's float scene switches it on too), a frame goes like this:
//   SCENE phase  api_beginScene binds the scene colour and the scene depth explicitly and re-applies the game's viewport, scissor rectangle, the 2D
//                transform constant c9 and the point sizes scaled.  Every draw and Clear into a scene image marks the scene dirty.  A render target
//                texture of exactly the back buffer's size drawn in this phase (the bloom's scene texture) is drawn into a proxy of the scene's size,
//                which the game's later binds of that texture sample instead; other render target textures get the window's depth buffer.
//   the marker   Recon_SceneLayer(E_uiBegins) (CuiIoWin::draw, after the bloom's composite): composite() copies (100 %) or filters (renderScaleFilter:
//                the separable bicubic / bilinear programs of Direct3d9SceneComposite.h) the scene into the back buffer, the window's depth and
//                stencil are cleared once, the back buffer and the window's depth are bound, and the game's state is put back with handBack().
//   UI phase     everything draws into the back buffer at the window's resolution, as without the scene target.
//   frames without the marker are composited at api_endScene (before EndScene), or earlier when the back buffer is read (a screenshot).
// With the target active, the viewport, scissor rectangle and the bias of c9 follow the BOUND target (a scene image or not), not the phase: the bloom moves
// between scaled and unscaled targets inside the scene phase, and the blueprint texture renderers run in BeginScene pairs of their own.
//
// Off (every key at its default, or enabled=0): nothing is made and every hook in the plugin is one test of active(), a bool: the plugin's Direct3D 9
// calls are exactly those of the plugin without this file (the tests check it).
//
// Coordinates.  A 3D draw into a scene image of size s x the window's is exactly a native render of that size (the viewport scaled).  2D
// draws (positions in window pixels through c9) use the AREA bias x' = (x + 0.5) s - 0.5, or for a stencil-tested 2D draw into a scaled scene image (the
// stencil shadows' darkening quad, whose edges lie on the clip planes) the EDGE bias x' = x s - 0.5.  At 100 % both biases are today's values.
//
// Test switches of the environment, read at configure, logged, never set by the product:
//   SWG_D3D9_SCENE_SCALE=<25 .. 400>        the scale (above 200: a supersampled reference)
//   SWG_D3D9_SCENE_FILTER=bilinear|bicubic|box
//   SWG_D3D9_SCENE_FORCE=1                  active at 100 % too (Full mode: the composite is an exact copy)
//   SWG_D3D9_SCENE_TEST_FILL=<RRGGBB>       the composite fills the back buffer with this colour instead of the scene (the UI layer alone)
//   SWG_D3D9_SCENE_NO_SHIFT=1               no sub-pixel shift in the composite's filter (the alignment case of the tests)
//   SWG_D3D9_SCENE_NO_STRETCH_FROM_TEXTURE=1  as if the device had no D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES: the 1:1 composite through the copy program
//   SWG_D3D9_SCENE_EDGE=area|edge|auto      the c9 bias of stencil-tested 2D draws into a scaled scene image (auto: edge)
//   SWG_D3D9_SCENE_MAX_EDGE=<pixels>        a lower limit of the scene's edge than the device's MaxTextureWidth / Height (the size limit case on a real device)
//   SWG_D3D9_SCENE_LITE=1                   with the target otherwise off: Lite mode at 100 % (for a post pass)
//   SWG_D3D9_SCENE_TRACE=1                  the first 400 render target bindings and draws (with the draw's kind: 2D or 3D, stencil, c9 bias), and a census of
//                                           the draws by phase and target at remove; with it: the 2D draws by their vertex program's use of c9, the
//                                           stencil-tested 2D draws after the shadow marker and not, the 2D shapes of the scene phase, the alpha-tested draws
//                                           into a scene image by the device's ALPHAFUNC, the UI-phase depth users, the Clears of a part of a target, and the
//                                           BeginScene pairs opened after a frame's marker
//   SWG_D3D9_SCENE_STATE_CHECK=1            at every marker, the device against the plugin's caches (Recon_TestSceneStateMismatches) when the marker
//                                           comes and after it: the disagreements logged (the first 80) and counted at remove
//   SWG_D3D9_MSAA=<1 .. 16>                 the sample count instead of the msaa key (another number: the next lower power of two)
//   SWG_D3D9_SCENE_MAX_SAMPLES=<n>          as if the device refused every sample count above n (the CheckDeviceMultiSampleType fallback on a real device)
//   SWG_D3D9_SCENE_FLOAT=1|2                the HDR measurement (Direct3d9HdrMeasure.h): the scene colour in A16B16G16R16F (Full mode, also at
//                                           100 %), composited by the copy program, which the 8 bit back buffer clamps; 2: the bloom's proxy too
//   SWG_DV_SCENE_FLOAT=1                    the scene colour (and the bloom's proxy) in A16B16G16R16F where the device can blend into it; Full mode, also at
//                                           100 % (the 1:1 composite is then the copy program: the formats differ)
//   SWG_DV_SCENE_DUMP=<folder>              at every back buffer read (a screenshot) the scene image as drawn, at its own size, single sampled (resolved
//                                           first), into <folder>/scene_<n>.npy: uint8 (height, width, 4) B G R A for the 8-bit formats, float16 R G B A for
//                                           A16B16G16R16F (a NumPy 1.0 file); one log line per dump
// Every switch is read through Direct3d9TestSwitches.h: none with [ClientImprovements] enabled=0.
//
// MSAA (msaa above 1).  The scene colour, the scene depth and the bloom's proxy are multisampled surfaces of the
// sample count the device allows for the scene's colour and depth formats together (CheckDeviceMultiSampleType; the next lower count, logged).  Textures are
// never multisampled, so the scene colour and the proxy each have a single sampled texture of the same size as their resolve, made with them: the proxy is
// resolved (StretchRect, same size) when the game leaves it after drawing into it, before anything samples it; the scene is resolved at most once per drawn
// scene (resolvedColor(); the composite and a post pass share it), then filtered as at 1 sample -- at the back buffer's size with nothing to run in between, the resolve into the back buffer IS the
// composite.  Every other render target (the bloom's small textures, a texture renderer's target) gets the window's depth, single sampled, as at 1 sample.
// The back buffer and the UI are never multisampled.  Centroid sampling stays unavailable on this renderer (msaaCentroid is read and logged by Direct3d9SceneSettings).
//
// Alpha to coverage (msaaAlphaToCoverage with msaa above 1).  Direct3D 9 has no alpha to coverage state; the drivers
// offer vendor switches that turn the alpha test into plain alpha to coverage, and DXVK implements both by the vendor it reports:
//   ATOC  D3DRS_ADAPTIVETESS_Y = 'ATOC' on, 0 off -- when the device answers CheckDeviceFormat(..., D3DRTYPE_SURFACE, 'ATOC') (NVIDIA, Intel; DXVK reporting
//         another vendor than AMD); taken first
//   A2M1  D3DRS_POINTSIZE = 'A2M1' on, 'A2M0' off, then the point size written again -- on an AMD adapter (0x1002) whose driver answers 'A2M1', or on DXVK
//         reporting AMD (DXVK honours it without answering the format)
//   none  logged as unavailable; the alpha test stays as it is
// The switch is chosen at every create and logged once per new outcome.  Rule (beforeDraw, right after prepareDraw has set the pass's blending): a draw
// into a scene image whose pass has the alpha test GREATER / GREATEREQUAL and no blending gets the switch on, every other draw (the UI, other targets, a
// blended or untested pass, a point list on the A2M1 route) gets it off; the composite, the marker, a draw hook and a Reset find it off.  The device's
// state is followed here (renderStateCache keeps the game's values), so the switch costs two calls per change of kind, none per draw.  Coverage is the
// plain alpha, not a sharpened alpha.  The draws are counted (Recon_TestSceneTarget, the summary line at remove).
// Test exports (Direct3d9.cpp): Recon_TestSceneTarget (SceneTargetTestApi.h) and Recon_TestReadScene (the single sampled scene colour).
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENETARGET_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENETARGET_H

#include "Direct3d9SceneSettings.h"

#include <d3d9.h>
#include <cstdint>
#include <string>

struct ReconSceneTargetInfo;   // SceneTargetTestApi.h

namespace Direct3d9
{
    namespace Scene
    {
        // ---- activation and settings -------------------------------------------------------------------------------------------------------------------
        enum class Filter { Bilinear, Bicubic, Box /* tests */ };
        enum class ColorFormat { Native, Float16 };
        enum class EdgeMode { Auto, Area, Edge };
        struct Settings
        {
            unsigned scalePercent = 100, samples = 1;
            Filter filter = Filter::Bicubic;
            bool alphaToCoverage = false;
            ColorFormat color = ColorFormat::Native;   // hdr: Float16 (the HDR output, where its route can use it)
            bool sampledDepth = false;                  // shadowSoftness > 0 at 1 sample: an INTZ scene depth (Lite mode at 100 %)
            bool resolvedDepth = false;                 // shadowSoftness > 0 at samples > 1: a 1-sample INTZ texture of the scene's size beside the
                                                        // multisampled depth, the destination of the soft shadows' depth resolve (RESZ; dropped by
                                                        // withoutSampledDepth where the adapter does not offer it)
            bool post = false;                          // smaa: the scene must be separate from the UI
            // test fields (the environment's switches)
            bool force = false;                         // active at 100 %, Full mode
            bool testFill = false;
            uint32_t testFillColor = 0;                 // 0x00RRGGBB
            bool noShift = false;
            bool noStretchFromTexture = false;          // the 1:1 composite through the copy program (as without CAN_STRETCHRECT_FROM_TEXTURES)
            EdgeMode edge = EdgeMode::Auto;
            unsigned maxEdge = 0;                       // 0: the device's limits only
            unsigned maxSamples = 0;                    // 0: the device's sample counts only (SWG_D3D9_SCENE_MAX_SAMPLES)
            bool floatProxy = false;                    // SWG_D3D9_SCENE_FLOAT=2: the bloom's proxy in the scene's float format too (else the game texture's)
        };

        // The settings of the scene target from the keys (SceneSettings) and the environment's test switches.  renderScale and msaa (samples, and
        // msaaAlphaToCoverage for the alpha to coverage switch) make the target; shadowSoftness above 0 asks for the sampleable scene depth (sampledDepth) when the scene
        // has 1 sample -- alone at 100 % it is the Lite mode: only the INTZ depth replaces the window's --, and with msaa above 1 for the INTZ texture of
        // the depth resolve (resolvedDepth), which the soft shadows drop again where the adapter offers no resolve.
        // smaa (or aa=smaa) -> post (SMAA, Direct3d9SmaaFrame.h).  The HDR output adds hdr -> Float16
        // (only where its route is not "unavailable": hdr alone on the system's Direct3D 9 must not make a float scene).  `switches` (optional)
        // receives the names of the test switches that applied.
        Settings settingsFor(const SceneSettings &keys, std::string *switches = nullptr);
        // Once per install, before the first create(): the settings in use until the next install (logged when active)
        void configure(const Settings &settings);
        // The soft shadows were refused on this device (no stencil bits, no shader model 3, no INTZ, msaa above 1 without RESZ; SoftShadows::deviceCreated,
        // before the first create): neither the sampleable depth nor the resolve's INTZ texture is made, and the target is off when nothing else asked
        // for it (logged).
        void withoutSampledDepth();
        // the HDR output presents with hdrHighlights while the target is on for its own keys: the scene colour in A16B16G16R16F from the next create
        // (Full mode; the sample count is checked against that format, a 1:1 composite takes the copy program, a multisampled one resolves first).  Called
        // while nothing is created (between configure() and the first create(), or between a release() and the next create(): the HDR output's afterReset
        // at install or at a later route change to scRGB), and only on DXVK's HDR route: hdr alone on the system's Direct3D 9 never makes a float scene.
        void floatScene();
        // SMAA is not available on this device (the capability check of SmaaFrame::deviceCreated, before the first create): no post pass will run, and
        // the target is off when nothing else asked for it (logged).
        void withoutPost();
        // the api_beginScene calls while active (one per BeginScene / EndScene pair): a post pass that must run once per frame tells two composites of
        // one pair (a back buffer read before the marker, then the marker) from two frames
        unsigned sceneSerial();
        // The [ClientImprovements] key(s) that make the target active, for its log lines: "renderScale", "msaa", "shadowSoftness" (alone: the Lite mode),
        // "hdr", joined by " + " ("renderScale" when none: the test switches)
        const char *reportKey();
        // false: every hook returns at once (a bool read; no Direct3D call anywhere)
        extern bool g_active;
        inline bool active() { return g_active; }
        // Active = scale != 100 || samples > 1 || color != Native || sampledDepth || post || force
        bool settingsActive(const Settings &settings);
        // Lite: 100 %, 1 sample, native colour and not forced -- nothing is redirected; the back buffer is copied into the scene colour at the marker for
        // the post passes.  Full: everything else.
        enum class Mode { Off, Lite, Full };
        Mode mode();
        const Settings &settings();

        // the size of the scene of one axis: round(back * percent / 100), at least 1, at most 16384
        unsigned sceneExtent(unsigned back, unsigned percent);
        // the largest percent (at most `percent`) whose extents fit maxW x maxH: the size limit
        unsigned percentWithin(unsigned backW, unsigned backH, unsigned percent, unsigned maxW, unsigned maxH);
        // round(v * scene / back) in integers (one edge of a rectangle)
        long scaleEdge(long v, unsigned scene, unsigned back);

        // ---- accessors ----------------------------------------------------------------------------------------------------------------------------------
        struct Geometry
        {
            unsigned backW = 0, backH = 0, sceneW = 0, sceneH = 0;
            double sx = 1.0, sy = 1.0;                  // sceneW / backW, sceneH / backH
            unsigned samples = 1, quality = 0;
            D3DFORMAT colorFormat = D3DFMT_UNKNOWN;
            unsigned scalePercent = 100;                // in use (after the size limits)
        };
        Geometry geometry();
        // The sample counts, for the upgrades that must not run with a multisampled scene: SMAA does not run
        // with msaa 2 or higher -- ask samplesInUse() >= 2 in Client::create() (after the scene target's create, so after the device's fallback); the soft
        // shadows refuse shadowSoftness with msaa above 1 -- the key asked for: samplesAsked() > 1 (known from configure() on, before any device exists;
        // samplesInUse() then tells whether the scene really is multisampled on this device).
        unsigned samplesAsked();                        // the msaa key (or SWG_D3D9_MSAA): 1, 2, 4, 8 (16 by the test switch)
        unsigned samplesInUse();                        // after CheckDeviceMultiSampleType and the memory budget; before the first create: samplesAsked()
        IDirect3DSurface9 *colorSurface();              // the surface the scene is drawn into (Full mode, multisampled at samples > 1; Lite: the copy's surface)
        IDirect3DSurface9 *depthSurface();              // the scene's depth-stencil surface
        IDirect3DTexture9 *depthTexture();              // INTZ, null unless sampledDepth / resolvedDepth: at 1 sample depthSurface() is its level 0, at samples > 1
                                                        // a separate 1-sample texture (the destination of the soft shadows' depth resolve)
        bool isSceneDepth(IDirect3DSurface9 *surface);
        IDirect3DSurface9 *boundDepth();                // the depth-stencil the device holds now (the scene's, the Lite INTZ one, the window's), null: none
        // What the device holds as its viewport, in the bound target's pixels (the game's viewport scaled for a scaled scene image).  False when it is not
        // known: a render target switch of the game's reset it to the whole target and no setViewport came since (or nothing is created).
        bool deviceViewport(D3DVIEWPORT9 &viewport);
        // a rectangle in the game's (window) pixels into the bound target's pixels: scaled with the viewport's own rounding for a scaled scene image
        void toBoundPixels(int &x, int &y, int &width, int &height);
        // a pass of the plugin's own switched render target 0 and put it back (Direct3D reset the scissor rectangle): the device's rectangle set again
        void restoreScissor();
        // a pass of the plugin's own wrote D3DRS_POINTSIZE (the soft shadows' RESZ code): the point size the device held (scaled, or the A2M1 route's code)
        // written again
        void restorePointSize();
        bool scenePhase();
        bool targetIsScene();                           // the bound colour target is the scene colour or the proxy
        // (the HDR measurement) what render target 0 is: 0 the back buffer, 1 the scene colour, 2 the bloom's proxy, 3 another target of the game's
        int boundTarget();
        IDirect3DSurface9 *proxySurface();              // the surface the bloom's scene is drawn into (null: no proxy)
        // the single sampled scene colour: the texture itself at 1 sample; at samples > 1 its resolve (StretchRect from the multisampled colour, at most
        // once per drawn scene: a draw or Clear into the scene makes the next call resolve again).  Null when the scene colour is no texture.
        IDirect3DTexture9 *resolvedColor();
        IDirect3DTexture9 *scratch(int i);              // i = 0, 1: scene-size render target textures in the scene's format, made on first use, freed with the rest
        void scaleRect(RECT &rect);

        // ---- call points --------------------------------------------------------------------------------------------------------------------------------
        // What a plugin-owned pass changed on the device, for handBack.  A pass writes no vertex shader constant; its pixel shader constants go through
        // setPixelShaderConstantF (so the fastRendering shadow stays true) and are named here (c7 is the game's alpha fade constant, uploaded again).
        struct Touched
        {
            uint32_t renderStates[8] = {};              // bit per D3DRENDERSTATETYPE (0 .. 255)
            uint16_t samplers[16] = {};                 // bit per D3DSAMPLERSTATETYPE (1 .. 13) per sampler
            uint16_t textureStages = 0;                 // bit per stage whose texture the pass set
            bool shaders = false;                       // vertex / pixel shader
            bool declaration = false;                   // the vertex declaration, stream 0 (DrawPrimitiveUP leaves stream 0 unset)
            bool targets = false;                       // render target 0, depth-stencil, viewport, scissor rectangle
            unsigned pixelConstantFirst = 0, pixelConstantCount = 0;
            // objects the caches name that the hand-back binds again, held by a reference across the pass: a pass
            // that unbinds the device's last reference of an object the game has already released (stream 0's buffer, a program, the declaration) would
            // otherwise free it, and the hand-back would bind a freed object.  The composite releases them after the hand-back.
            IUnknown *held[4] = {};
            unsigned heldCount = 0;
            void hold(IUnknown *object)
            {
                if (object && heldCount < 4)
                {
                    object->AddRef();
                    held[heldCount++] = object;
                }
            }
            void renderState(unsigned s) { if (s < 256) renderStates[s >> 5] |= 1u << (s & 31); }
            void sampler(unsigned i, unsigned t) { if (i < 16 && t < 16) samplers[i] = static_cast<uint16_t>(samplers[i] | (1u << t)); }
            void stage(unsigned i) { if (i < 16) textureStages = static_cast<uint16_t>(textureStages | (1u << i)); }
        };
        // Puts the device back to what the plugin's caches say for everything `touched` names, without changing a cache: render
        // and sampler states re-sent from renderStateCache / samplerCache, the touched stages' cached textures (the 9Ex copy, the bloom's proxy), the
        // cached programs, the declaration the shadow knows (none when unknown) and the cached stream 0; then the target of the phase (or the one bound
        // before the pass) bound, and the game's viewport, scissor rectangle, c9 and point sizes re-applied for that target's scale.  The plugin's next
        // calls are then those of the same frame without the pass.
        // A hand-back that ends the scene phase also clears the window's depth and stencil (once per frame, Full mode).
        void handBack(const Touched &touched);

        // The composite's destination (the back buffer, or the HDR output's frame base)
        struct Destination
        {
            IDirect3DSurface9 *surface = nullptr;
            unsigned width = 0, height = 0;
        };
        // A post pass (SMAA): called inside the composite after the resolve, before the copy / filter, once per composited frame whatever the trigger.
        // It either writes the destination itself (same size as the scene; answer nullptr: the copy / filter is skipped) or writes a texture of the
        // scene's size (scratch()) and answers it: the copy / filter then reads that.  It names what it changed in `touched`.
        class PostPass
        {
        public:
            virtual ~PostPass() {}
            virtual IDirect3DTexture9 *run(IDirect3DTexture9 *in, const Destination &destination, Touched &touched) = 0;
        };
        void setPostPass(PostPass *pass);              // one at a time; null: none

        // A draw hook (the soft shadows): from drawPrimitive / drawIndexedPrimitive in the scene phase into a scene image, before the device call.
        struct DrawInfo
        {
            D3DPRIMITIVETYPE type;
            int startVertex, primitiveCount;
            bool indexed;
            int viewportX, viewportY, viewportWidth, viewportHeight;   // the game's viewport
        };
        class DrawHook
        {
        public:
            virtual ~DrawHook() {}
            virtual bool draw(const DrawInfo &info) = 0;   // true: taken (the plugin leaves the game's draw out)
        };
        void setDrawHook(DrawHook *hook);

        // The clients' device objects: release() before the scene target's own, create() after its own (DEFAULT resources only; size-bound objects
        // remade).  Register before install.
        class Client
        {
        public:
            virtual ~Client() {}
            virtual void release() = 0;
            virtual void create() = 0;
        };
        void addClient(Client *client);
        void removeClient(Client *client);

        // ---- the plugin's hooks (each is called only when active()) ----------------------------------------------------------------------------------
        // install (after the render target support) and deviceRestoredHandlers (after createRenderTargetResources): the objects of this device.  The back
        // buffer and the window's depth are the plugin's references (render target support), used until release()
        void create(IDirect3DSurface9 *backBuffer, IDirect3DSurface9 *windowDepth);
        // deviceLostHandlers (before the render target support lets go of the back buffer: a Reset needs the window's targets bound again first) and
        // removeDevice: every DEFAULT object and every surface reference
        void release();
        void remove();                                 // removeDevice: the census / summary line; active() is false afterwards
        void afterRestoreRenderStates();               // deviceRestoredHandlers: the restore wrote the cached (unscaled) point sizes
        void beginScene();                             // api_beginScene, after BeginScene
        void endScene();                               // api_endScene, before EndScene: the frames without the marker
        void beforeRead();                             // a back buffer read (screenShot): composite first
        int marker(int event);                         // Recon_SceneLayer
        void presented();                              // api_present / api_presentToWindow: the frame ends (the trace's census only)
        void shadowMarker();                           // Recon_ShadowAlpha: the next draw is the darkening quad (the trace's census only)
        // restoreDefaultRenderTarget: the targets of the phase (the scene's in the scene phase, the window's in the UI phase)
        void defaultTargets(IDirect3DSurface9 *&color, IDirect3DSurface9 *&depth);
        void boundDefault();                           // the plugin bound the default targets
        // setRenderTargetImpl with a texture: true when the scene target bound it (the proxy); false: the plugin binds it as today and then calls
        // boundTexture(isRenderTarget)
        bool bindTexture(const void *texture, int cubeFace, int mipmapLevel);
        void boundTexture(bool renderTargetTexture);
        // setTextureStage: the Direct3D texture to bind for this texture data (the proxy's for the bloom texture)
        IDirect3DBaseTexture9 *textureForStage(const void *textureData, IDirect3DBaseTexture9 *d3dTexture);
        void textureReleased(const void *textureData); // clearTextureReferences: the proxy goes with its texture
        void setViewport();                            // setViewportImpl, after the game's values are stored: the device's viewport and c9
        void setScissor();                             // setScissorRectImpl: the device's rectangle
        void setPointSize(unsigned state, unsigned value);   // api_setPointSize / Min / Max: the cache keeps the game's value, the device gets it scaled
        void beforeClear(unsigned flags);              // api_clearViewport
        // drawPrimitive / drawIndexedPrimitive after prepareDraw: the c9 bias of the draw, dirty, the UI-phase depth counter, the trace, then the DrawHook:
        // true when it took the draw (the plugin leaves the game's draw out); else the alpha to coverage switch of the draw
        bool beforeDraw(D3DPRIMITIVETYPE type, int startVertex, int primitiveCount, bool indexed);

        // ---- test exports -------------------------------------------------------------------------------------------------------------------------------
        int testInfo(ReconSceneTargetInfo *info);
        int testReadScene(uint32_t *argb, int capacity, int *width, int *height);
        // the render states, sampler states, empty texture stages and shaders where the device (Get*) and the plugin's caches disagree (the hand-back
        // after the composite's passes); entries of SceneTargetTestApi.h's ReconStateMismatch; the count (more than `capacity` are counted, not written)
        int testStateMismatches(void *entries, int capacity);
        // the scene dumps (SWG_DV_SCENE_DUMP) written since the last configure()
        int testDumps();
    }

    // the game's scissor rectangle as the plugin holds it (setScissorRectImpl; the scene target re-applies it scaled)
    extern bool scissorEnabled;
    extern int scissorX, scissorY, scissorWidth, scissorHeight;
}

#endif
