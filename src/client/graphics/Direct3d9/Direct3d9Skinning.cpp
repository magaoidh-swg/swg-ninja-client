// the plugin side of GpuSkinningApi.h.
// Direct3d9Skinning.cpp
//
#include "Direct3d9Internal.h"
#include "GpuSkinningApi.h"
#include "Direct3d9Timing.h"              // the breakdown timers (measurement only)

namespace Direct3d9
{
    bool skinningActive = false;
    unsigned skinningLayoutKey = 0;

    namespace
    {
        unsigned s_skinnedDraws = 0;
        unsigned s_variantsBuilt = 0;
        unsigned s_variantsRefused = 0;
        bool s_missReported = false;
    }

    void endSkinning()
    {
        if (!skinningActive)
            return;
        skinningActive = false;
        refreshVertexShaderForSkinning();
    }

    void noteSkinnedVariant(bool built)
    {
        if (built)
            ++s_variantsBuilt;
        else
            ++s_variantsRefused;
    }

    void noteSkinningMiss(const char *program)
    {
        if (s_missReported || !svc.reportPrintf)
            return;
        s_missReported = true;
        svc.reportPrintf("GPU skinning: a skinned draw selected a pass without a skinned vertex program (%s, layout %03x); the pass draws with its plain program\n",
                         program ? program : "no vertex program", skinningLayoutKey);
    }
}

namespace
{
    using namespace Direct3d9;

    // vs_2_0 with 256 constants (the palette c96 .. c254) and the vs_2_0 profile in use (shader capability 2.0: every vertex program is compiled for vs_2_0)
    int __cdecl api_getMaximumBones()
    {
        if (!device || shaderCapability < 0x200)
            return 0;
        if ((caps.VertexShaderVersion & 0xffffu) < 0x200u || caps.MaxVertexShaderConst < 256)       // installDevice keeps only the low word of the version
            return 0;
        return skinningPaletteBones;
    }

    bool __cdecl api_isStaticShaderSkinnable(const StaticShader &shader, unsigned layoutKey)
    {
        return api_getMaximumBones() > 0 && staticShaderSupportsSkinning(&shader, layoutKey);
    }

    void __cdecl api_beginSkinnedDraw(unsigned layoutKey, const float *rows, int bones)
    {
        const Timing::Scope timing(RenderTimingApi::P_skinning);   // measurement only
        if (bones > skinningPaletteBones)
            bones = skinningPaletteBones;
        if (bones > 0)
            setVertexShaderConstantF(static_cast<unsigned>(skinningPaletteBase), rows, static_cast<unsigned>(3 * bones));
        skinningLayoutKey = layoutKey;
        ++s_skinnedDraws;
        // not active yet: the skinned programs are selected only between resumeSkinnedDraw and endSkinnedDraw (around each pass's draw calls), so no other
        // draw and no other pass ever runs with one
    }

    bool __cdecl api_resumeSkinnedDraw(unsigned layoutKey)
    {
        const Timing::Scope timing(RenderTimingApi::P_skinning);   // measurement only
        skinningLayoutKey = layoutKey;
        skinningActive = true;
        refreshVertexShaderForSkinning();
        return currentPassHasSkinnedVertexShader();
    }

    void __cdecl api_endSkinnedDraw()
    {
        const Timing::Scope timing(RenderTimingApi::P_skinning);   // measurement only
        endSkinning();
    }

    void __cdecl api_getStatistics(unsigned *skinnedDraws, unsigned *variantsBuilt, unsigned *variantsRefused)
    {
        if (skinnedDraws) *skinnedDraws = s_skinnedDraws;
        if (variantsBuilt) *variantsBuilt = s_variantsBuilt;
        if (variantsRefused) *variantsRefused = s_variantsRefused;
    }

    GpuSkinningApi s_api = { GpuSkinningApi::cms_version, skinningPaletteBase, &api_getMaximumBones, &api_isStaticShaderSkinnable, &api_beginSkinnedDraw,
                             &api_resumeSkinnedDraw, &api_endSkinnedDraw, &api_getStatistics };
}

// the GPU skinning extension (GpuSkinningApi.h); the original plugin has no such export, so the engine's CPU path stays in use with it
extern "C" __declspec(dllexport) const GpuSkinningApi *__cdecl Recon_GetSkinningApi(void)
{
    return &s_api;
}
