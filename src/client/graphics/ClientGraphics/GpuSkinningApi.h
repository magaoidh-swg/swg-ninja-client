// the plugin extension the engine uses to skin skeletal meshes in the vertex shader.
// GpuSkinningApi.h
//
// The 104 slots of Gl_api are the original ABI and stay untouched: the reconstructed plugin (recon_s207_r.dll) exports one more function,
// Recon_GetSkinningApi, which the original s207_r.dll does not have (no export -> the engine keeps skinning on the CPU, the v1.0 path).
//
// A draw with GPU skinning (SoftwareBlendSkeletalShaderPrimitive::prepareToDraw / draw with [ClientImprovements] gpuSkinning on):
//   prepareToDraw: Graphics::setVertexBuffer(<static buffer: bind pose + weight / palette offset sets>)   -- every setVertexBuffer ends a skinned draw in the plugin
//                  Graphics::setIndexBuffer(...)
//                  api->beginSkinnedDraw(layoutKey, palette rows, bones)   -- the palette to c[paletteBase ..]
//   for every pass, the sorter: setStaticShader(pass), then draw():
//                  api->resumeSkinnedDraw(layoutKey)                       -- the skinned variant of the selected pass (false: the pass has none)
//                  the draw calls
//                  api->endSkinnedDraw()                                   -- the plain programs again (so nothing else is ever drawn with a skinned program)
// isStaticShaderSkinnable must have said yes for the static shader first: every pass has a vertex program that the plugin could rewrite (SkinningShaderRewriter).
// The layout key is gpuSkinningLayoutKey below (= SkinningShaderRewriter::encodeLayoutKey).
#ifndef SWG_CLIENT_GRAPHICS_GPUSKINNINGAPI_H
#define SWG_CLIENT_GRAPHICS_GPUSKINNINGAPI_H

class StaticShader;

struct GpuSkinningApi
{
    enum { cms_version = 1 };
    int version;                         // cms_version
    int paletteBase;                     // first vertex shader constant register of the palette
    // the bones one draw may use (3 constant registers each); 0 = the device can not skin in the vertex shader (no vs_2_0, fewer than 256 constants)
    int (__cdecl *getMaximumBones)();
    bool (__cdecl *isStaticShaderSkinnable)(const StaticShader &shader, unsigned layoutKey);
    // rows: 3 float4 per bone (row r of bone b = transform b's matrix row r: x, y, z, translation)
    void (__cdecl *beginSkinnedDraw)(unsigned layoutKey, const float *rows, int bones);
    // before the draw calls of a pass (the palette stays in the constants): true when the selected pass has a skinned vertex program
    bool (__cdecl *resumeSkinnedDraw)(unsigned layoutKey);
    // after the draw calls of a pass (the next setVertexBuffer / setVertexBufferVector / beginScene end a skinned draw too)
    void (__cdecl *endSkinnedDraw)();
    // statistics since the plugin was loaded: skinned draws begun, variants built, variants refused
    void (__cdecl *getStatistics)(unsigned *skinnedDraws, unsigned *variantsBuilt, unsigned *variantsRefused);
};

typedef const GpuSkinningApi *(__cdecl *GetGpuSkinningApiFunction)();
#define SWG_GPU_SKINNING_API_EXPORT "Recon_GetSkinningApi"

// the layout key (the same formula as SkinningShaderRewriter::encodeLayoutKey): the TEXCOORD usage indices of the weight set, the
// palette offset set and the dot3 set (4 bits each, 15 = none), bit 12 = hard skinning, bit 13 = eight influences (a second weight set at indexSet + 1 and a second
// palette offset set at indexSet + 2)
inline unsigned gpuSkinningLayoutKey(int weightSet, int indexSet, int dot3Set, bool hard, bool eight = false)
{
    const unsigned w = weightSet >= 0 ? static_cast<unsigned>(weightSet) & 15u : 15u;
    const unsigned x = indexSet >= 0 ? static_cast<unsigned>(indexSet) & 15u : 15u;
    const unsigned d = dot3Set >= 0 ? static_cast<unsigned>(dot3Set) & 15u : 15u;
    return w | (x << 4) | (d << 8) | (hard ? 0x1000u : 0u) | (eight ? 0x2000u : 0u);
}

#endif
