// the counters of [ClientImprovements] shadowSoftness in the Direct3D 9 plugin (Direct3d9SoftShadows.h), for the tests and the client's measures.
// SoftShadowStatisticsApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin exports diagnostic functions the original s207_r.dll does not
// have.  Recon_GetSoftShadowStatistics fills the struct below (the counters since the plugin was loaded, the state of the current device).
// Recon_TestSoftShadows sets the test switches (never called by the game).
#ifndef SWG_CLIENT_GRAPHICS_SOFTSHADOWSTATISTICSAPI_H
#define SWG_CLIENT_GRAPHICS_SOFTSHADOWSTATISTICSAPI_H

namespace SoftShadowStatisticsApi
{
    enum State
    {
        S_off = 0,       // shadowSoftness 0, enabled=0, or no device yet
        S_on = 1,        // the soft passes run at the marked quad
        S_refused = 2    // the key is on but this device cannot run them (refusal below); the frame is drawn as with softness 0
    };
    enum Refusal
    {
        F_none = 0,
        F_msaa = 1,          // msaa above 1 and the adapter offers no depth resolve (RESZ) by itself (no vendor override)
        F_depthFormat = 2,   // no sampleable depth-stencil (INTZ) on this adapter
        F_stencil = 3,       // the device's depth-stencil has no stencil: no stencil shadows to soften
        F_shaderModel = 4,   // no vs_3_0 / ps_3_0
        F_depthMade = 5      // the INTZ depth could not be made
    };
    enum { kReasons = 16 };   // >= SoftShadowPasses::R_count

    struct Statistics
    {
        unsigned size;                   // set by the caller: sizeof(Statistics)
        int state;                       // State
        int refusal;                     // Refusal
        int softness;                    // window pixels (the key)
        int radius;                      // scene pixels of the blur
        unsigned markers;                // markers received (Recon_ShadowAlpha calls)
        unsigned armed;                  // markers that armed a draw
        unsigned quads;                  // quads drawn by the soft passes
        unsigned plain;                  // armed draws drawn as before (a reason of `reasons`)
        unsigned reasons[kReasons];      // by SoftShadowPasses::Reason (index 0 = taken)
        unsigned stencilFans;            // stencil-tested fans of two triangles the marker did not arm (stays 0)
        unsigned passes;                 // DrawPrimitiveUP calls of the passes
        unsigned objectsAlive;           // objects of the passes alive now
        unsigned objectsMade;            // objects of the passes made since the plugin was loaded
        unsigned releases;               // release() calls that released something (device lost / remove)
        unsigned depthMade;              // INTZ depths made (install and every Reset)
        unsigned depthAlive;             // 1 while this device's INTZ depth exists
        unsigned cacheChecks;            // test switch checkCaches: quads whose caches were compared before / after
        unsigned cacheMismatches;        //   the comparisons that found a difference
        int coverageFormat;              // D3DFORMAT of the coverage targets (R16F = 111, A8R8G8B8 = 21; 0 = none made)
        void *sceneDepthSurface;         // test only: the bound INTZ level (identifies it in a mock trace); multisampled: the scene's depth-stencil
        void *sceneDepthTexture;         //   the INTZ texture (multisampled: the resolve's destination, not the bound depth's)
        // a multisampled scene
        int samples;                     // the scene depth's sample count on this device (1: the INTZ texture is the depth itself)
        int resolve;                     // R_none, or R_resz: the multisampled depth resolved into the INTZ texture at every quad (AMD's RESZ, sample 0)
        unsigned depthResolves;          // RESZ resolves since the plugin was loaded
        int coverageForced;              // the test switch: D3DFMT_A8R8G8B8 (21) forced for the coverage targets, else 0
    };
    enum Resolve
    {
        R_none = 0,
        R_resz = 1
    };

    typedef int (__cdecl *GetStatisticsFunction)(Statistics *statistics);   // 1: filled; 0: the size does not match
    typedef void (__cdecl *TestFunction)(int blurZero, int checkCaches);     // blurZero: the blur left out (soft = cov); checkCaches: compare the caches
    // the coverage targets' format: 21 (D3DFMT_A8R8G8B8) forces the fallback of a device that cannot render R16F; 0 the plugin's own choice
    typedef void (__cdecl *TestCoverageFunction)(int format);
}

#define SWG_SOFT_SHADOW_STATISTICS_EXPORT "Recon_GetSoftShadowStatistics"
#define SWG_SOFT_SHADOW_TEST_EXPORT "Recon_TestSoftShadows"
#define SWG_SOFT_SHADOW_TEST_COVERAGE_EXPORT "Recon_TestSoftShadowCoverage"

#endif
