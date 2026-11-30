// Direct3d9SoftShadowPasses.h -- [ClientImprovements] shadowSoftness: the soft passes over the stencil shadows' darkening quad, as a core that knows nothing
// of the plugin (improvement, no counterpart in the original).
//
// The core gets the device, the quad (the game's marker: its colour and rectangle), the scene's sampleable depth-stencil and a small state interface
// (State): the plugin implements State over its caches (Direct3d9SoftShadows.cpp), a test over a plain device (tests/dxvk_visuals/ss2).  The core never asks
// the device for a render, sampler or texture state (a pure device need not answer them): it reads them from State and sets them through State, so the
// plugin's caches stay true.  The only Get* calls are GetRenderTarget (the target the quad draws into) and GetDesc.
//
// The passes, at the quad's draw (after the plugin's prepareDraw, instead of the device's DrawPrimitive):
//   check      the quad's states (rule()): a fan of 2 triangles; stencil on with fail / zfail / pass KEEP (both faces when two-sided);
//              no depth test (ZENABLE off, or ZFUNC ALWAYS without depth writes); blend SrcAlpha / InvSrcAlpha / ADD without separate alpha; no alpha test,
//              no fog, no scissor test; solid fill (the passes draw solid rectangles); the scene depth bound; the device viewport the one the plugin holds;
//              the target no larger than the depth.  Otherwise the quad is drawn as before (the caller draws it) and the reason counted.
//   mask       our R16F (else A8R8G8B8) target `cov` of the depth's size, cleared to 0, a rectangle of the quad's pixels with the quad's own stencil test
//              (write mask 0) writes 1.  With one sample the mask is the coverage.
//   blur       radius > 0: the depth-stencil unbound and the stencil test off; `tmp` <- x pass over `cov` with the depth (INTZ) at s1; `soft` <- y pass
//   composite  the quad's target and depth back, its own blend and stencil states; s0 = cov, s1 = soft (cov again when the blur is left out); "inside" with
//              the quad's stencil function, "outside" with its inverse (9 - func): alpha = a * saturate(m + (soft - cov)), alpha <= 0 discarded
//   restore    every state the passes changed: render and sampler states through State (to the values read before the first pass), the textures of s0 / s1,
//              the shaders, the declaration and stream 0 (DrawPrimitiveUP clears it), the target, the depth-stencil, the viewport and the scissor rectangle
// With the blur left out (blurZero) the frame is the original quad's, pixel for pixel: the proof that the passes and the game's quad agree.
//
// A multisampled scene: Direct3D 9 cannot sample a multisampled depth, and its only depth resolve is
// AMD's RESZ, which some adapters offer by themselves (for example DXVK on an AMD integrated GPU, which reports AMD).  The caller decides whether
// the adapter offers it (Depth::resz); without it a multisampled depth is refused (R_depth) and the quad is drawn as before.  With it, before the mask:
//   resolve    the INTZ texture at sampler 0, a dummy point with no depth test, no stencil test and no colour writes, then D3DRS_POINTSIZE = RESZ: the
//              bound multisampled depth-stencil goes into the 1-sample INTZ texture -- sample 0 of every pixel, not an average -- and the
//              device's point size is put back (State::restorePointSize)
//   mask       into `maskMs`, a multisampled render target of the depth's sample count, so the quad's stencil test runs per sample; then StretchRect of
//              maskMs into `cov` (the resolve: the samples' average, the pixel's coverage in steps of 1 / N)
//   blur, composite   as above; the composite draws into the quad's multisampled target with the multisampled depth, so "inside" and "outside" are
//              decided per sample again: with the blur left out the frame is the original quad's under msaa too
// The coverage targets are R16F where R16F can be a render target (with maskMs: at the depth's sample count, CheckDeviceMultiSampleType), else A8R8G8B8
// for all of them (the mask and the coverage stay exact at 1 sample, the blur in steps of 1/255); a test switch (setCoverageFormat) forces A8R8G8B8.
//
// Objects (D3DPOOL_DEFAULT): made at the first quad that is taken, remade when the depth's size changes, all released by release() (the plugin calls it in
// deviceLostHandlers before every Reset, and at remove).  The pass vertices go through DrawPrimitiveUP: no buffer to manage.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SOFTSHADOWPASSES_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SOFTSHADOWPASSES_H

#include <d3d9.h>

namespace Direct3d9
{
    namespace SoftShadowPasses
    {
        // what the core knows of the device's state: the caller's caches
        class State
        {
        public:
            virtual ~State() {}
            virtual DWORD renderState(D3DRENDERSTATETYPE state) const = 0;
            virtual void setRenderState(D3DRENDERSTATETYPE state, DWORD value) = 0;                       // the caller's cache and the device
            virtual DWORD samplerState(DWORD sampler, D3DSAMPLERSTATETYPE type) const = 0;
            virtual void setSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) = 0;      // the caller's cache and the device
            virtual D3DVIEWPORT9 viewport() const = 0;              // the device's viewport at the quad
            virtual bool viewportKnown() const = 0;                 // false: a render target switch reset the device's viewport since it was set
            virtual bool sceneDepthBound() const = 0;               // the depth-stencil bound at the quad is `Depth::surface`
            // put back on the device what the caller's caches name (the core changed it behind them)
            virtual void restoreTexture(DWORD stage) = 0;
            virtual void restoreShaders() = 0;
            virtual void restoreVertexDeclaration() = 0;
            virtual void restoreStream0() = 0;                      // DrawPrimitiveUP sets stream 0 to NULL
            virtual void restoreScissorRect() = 0;                  // SetRenderTarget resets the scissor rectangle
            virtual void restorePointSize() = 0;                    // the RESZ resolve wrote its code into D3DRS_POINTSIZE (multisampled depth only)
        };

        // the scene's sampleable depth-stencil (the narrow interface the scene target takes over)
        struct Depth
        {
            IDirect3DSurface9 *surface;      // bound as the depth-stencil while the scene draws (level 0 of `texture`)
            IDirect3DTexture9 *texture;      // the same depth, sampleable (INTZ: the depth in every channel)
            UINT width, height;
            D3DMULTISAMPLE_TYPE multiSample; // `surface`'s; above 1 sample `surface` is a plain multisampled depth-stencil and `texture` a separate 1-sample one
            unsigned scalePercent;           // scene pixels per 100 window pixels
            bool resz;                       // multisampled: the adapter offers RESZ, `surface` is resolved into `texture` at each quad (else refused)
        };

        // the game's quad, from its marker
        struct Quad
        {
            unsigned argb;
            int x0, y0, width, height;       // window pixels (the camera viewport)
        };

        enum Reason
        {
            R_taken = 0,
            R_primitive,      // not a fan of 2 triangles
            R_stencil,        // stencil test off, or an operation that is not KEEP
            R_depthTest,      // a depth test, or depth writes
            R_blend,          // not SrcAlpha / InvSrcAlpha / ADD, or a separate alpha blend
            R_alphaTest,
            R_fog,
            R_scissor,
            R_depth,          // the scene's sampleable depth is not bound, or it is multisampled without a depth resolve (RESZ)
            R_viewport,       // the device viewport is not the one the plugin holds
            R_target,         // the quad's target is larger than the depth, or cannot be read
            R_device,         // an object of the passes could not be made
            R_fill,           // FILLMODE is not SOLID (the game's wireframe switch): the passes' full-surface rectangles would leave stale texels
            R_count
        };
        const char *reasonName(Reason reason);

        // the rule (the check above) on the caller's states
        Reason rule(const State &state, D3DPRIMITIVETYPE type, int primitiveCount, const Depth &depth);

        // radius in scene pixels: round(softness x scalePercent / 100), clamped 1 .. 8
        int radiusFor(int softness, unsigned scalePercent);

        // the stencil function of the "outside" draw: 9 - func (NEVER <-> ALWAYS, LESS <-> GREATEREQUAL, EQUAL <-> NOTEQUAL, LESSEQUAL <-> GREATER)
        inline DWORD inverseFunction(DWORD func) { return func >= D3DCMP_NEVER && func <= D3DCMP_ALWAYS ? 9 - func : func; }

        class Passes
        {
        public:
            Passes() {}
            ~Passes();
            // The rule, then the passes.  R_taken: the quad was drawn soft (the caller leaves out its own draw); else nothing was changed and the caller
            // draws the quad as before.  blurZero: the blur left out (soft = cov), the test switch of the zero proof.
            Reason draw(IDirect3DDevice9 *device, State &state, D3DPRIMITIVETYPE type, int primitiveCount, const Quad &quad, const Depth &depth, int radius,
                        bool blurZero);
            // every object (no call when nothing was made)
            void release();
            int objectsAlive() const;
            unsigned objectsMade() const { return m_made; }   // every object objectsAlive() counts, since the Passes were made
            unsigned passesDrawn() const { return m_passes; }
            unsigned depthResolves() const { return m_resolves; }   // RESZ resolves (multisampled depth)
            D3DFORMAT coverageFormat() const { return m_format; }
            // test switch: D3DFMT_A8R8G8B8 forces the fallback format of the coverage targets (the targets are made again); anything else: R16F where it
            // can be a render target
            void setCoverageFormat(D3DFORMAT forced);

        private:
            Passes(const Passes &);
            Passes &operator=(const Passes &);
            void releaseTargets();
            bool ensureTargets(IDirect3DDevice9 *device, UINT width, UINT height, D3DMULTISAMPLE_TYPE multiSample, DWORD quality, bool blur);
            bool ensurePrograms(IDirect3DDevice9 *device, int radius, bool blur);
            void drawRect(IDirect3DDevice9 *device, float x0, float y0, float x1, float y1, const float parameters[4], unsigned argb);

            IDirect3DTexture9 *m_cov = nullptr, *m_tmp = nullptr, *m_soft = nullptr;
            IDirect3DSurface9 *m_covSurface = nullptr, *m_tmpSurface = nullptr, *m_softSurface = nullptr;
            IDirect3DSurface9 *m_maskMs = nullptr;           // multisampled depth: the mask's own target, resolved into m_cov
            UINT m_width = 0, m_height = 0;
            D3DMULTISAMPLE_TYPE m_multiSample = D3DMULTISAMPLE_NONE;
            DWORD m_quality = 0;
            D3DFORMAT m_format = D3DFMT_UNKNOWN;
            bool m_forceA8R8G8B8 = false;
            unsigned m_resolves = 0;
            IDirect3DVertexShader9 *m_vs = nullptr;
            IDirect3DPixelShader9 *m_mask = nullptr, *m_inside = nullptr, *m_outside = nullptr;
            IDirect3DPixelShader9 *m_blur[2][8] = {};
            IDirect3DVertexDeclaration9 *m_declaration = nullptr;
            unsigned m_made = 0, m_passes = 0;
        };
    }
}

#endif
