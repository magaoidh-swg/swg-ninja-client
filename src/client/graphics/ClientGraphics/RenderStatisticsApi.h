// the device call counters of the graphics plugin, for the measurement of
// [ClientImprovements] fastRendering (RenderCpuStatistics.h in the engine, Direct3d9StateCache.h in recon_s207_r.dll).
// RenderStatisticsApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin exports one more diagnostic function, Recon_GetRenderStatistics,
// which the original s207_r.dll does not have (the engine then reports no device counters).
#ifndef SWG_CLIENT_GRAPHICS_RENDERSTATISTICSAPI_H
#define SWG_CLIENT_GRAPHICS_RENDERSTATISTICSAPI_H

namespace RenderStatisticsApi
{
    // the plugin's Direct3D calls since it was loaded, by kind: made (they reached the device) and skipped (fastRendering left them out: the device held the value)
    enum Counter
    {
        C_draws, C_primitives,
        C_renderState, C_textureStageState, C_samplerState, C_texture,
        C_vertexShader, C_pixelShader, C_vertexDeclaration, C_streamSource, C_indices,
        C_vertexConstantCalls, C_vertexConstantRegisters, C_pixelConstantCalls, C_pixelConstantRegisters,
        C_viewport, C_scissor,
        C_skippedVertexConstantCalls, C_skippedVertexConstantRegisters, C_skippedPixelConstantCalls, C_skippedPixelConstantRegisters,
        C_skippedVertexDeclaration,
        // the visual upgrades' own work, outside the game's calls above: composites of the scene target, draws of the plugin's own passes
        // (the composite's copy / filter passes, the soft shadows' passes, a post pass), and the copies they make (StretchRect resolves and copies, ColorFill).
        // A plugin older than these counters answers fewer counters: the engine reads what it gets.
        C_upgradeComposites, C_upgradePassDraws, C_upgradePassCopies,
        C_count
    };

    inline const char *counterName(int counter)
    {
        static const char *const s_names[C_count] = {
            "draws", "primitives",
            "renderState", "textureStageState", "samplerState", "texture",
            "vertexShader", "pixelShader", "vertexDeclaration", "streamSource", "indices",
            "vsConstantCalls", "vsConstantRegisters", "psConstantCalls", "psConstantRegisters",
            "viewport", "scissor",
            "vsConstantCalls", "vsConstantRegisters", "psConstantCalls", "psConstantRegisters",
            "vertexDeclaration",
            "composites", "passDraws", "passCopies" };
        return counter >= 0 && counter < C_count ? s_names[counter] : "?";
    }
    // the counters from C_skippedVertexConstantCalls to C_skippedVertexDeclaration are the calls fastRendering left out
    inline bool isSkippedCounter(int counter) { return counter >= C_skippedVertexConstantCalls && counter <= C_skippedVertexDeclaration; }
    // the counters from C_upgradeComposites on are the visual upgrades' own work: printed in a line of their own, only when not 0
    inline bool isUpgradeCounter(int counter) { return counter >= C_upgradeComposites && counter < C_count; }
    // how many counters the statistics line prints in its device / skipped parts (the ones before the upgrades' counters)
    inline int gameCounters() { return C_upgradeComposites; }

    // copies min(count, C_count) counters into values and returns C_count (-1 for a null array); *fastRendering = 1 when the improvement is active.
    // The engine accepts any answer above 0 and reads min(answer, its C_count) counters (a plugin of another build may know fewer or more).
    typedef int (__cdecl *GetRenderStatisticsFunction)(unsigned *values, int count, int *fastRendering);
    // measurement only (SWG_W33_01_ALTERNATE): switches the plugin's part of fastRendering for the next frames
    typedef void (__cdecl *SetFastRenderingForMeasurementFunction)(int on);
}

#define SWG_RENDER_STATISTICS_EXPORT "Recon_GetRenderStatistics"
#define SWG_SET_FAST_RENDERING_FOR_MEASUREMENT_EXPORT "Recon_SetFastRenderingForMeasurement"

#endif
