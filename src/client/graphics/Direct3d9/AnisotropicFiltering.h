// no original counterpart: which texture stages of recon_s207_r.dll's static shaders sample with anisotropic
//         minification ([ClientImprovements] anisotropicFiltering).
// AnisotropicFiltering.h
//
//
// A stage qualifies when all of these hold (the first that fails is the verdict):
//   * its texture is not a global texture (the engine's '_'-tags and ENVM: environment and sky cube maps, set by Graphics::setGlobalTexture);
//   * its tag is not LKUP (the lighting lookup tables specular_lookup_NN / aniso_lookup_*: 256 x 256 mipmapped textures indexed by computed coordinates);
//   * it has a texture, which is a 2D texture (no cube map), not a render target, and has mip levels (the engine Texture's level count is not 1; 0 makes the
//     device build the whole chain);
//   * its pass tests depth (ShaderImplementation::Pass::m_zEnable): the UI's canvases (uicanvas_*, ui_shader_*), the texture renderer's passes, the 2D
//     post effects, the sky, the suns and the moons draw without the depth test and keep the original sampler states;
//   * the data's mip filter is POINT or LINEAR (a mipmapped minification) and its minification filter LINEAR or ANISOTROPIC;
//   * the data does not ask for anisotropy itself (maxAnisotropy 0 or 1: the shadow blob's ANISOTROPIC / 255 is the data's own choice and stays as it is).
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_ANISOTROPICFILTERING_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_ANISOTROPICFILTERING_H

#include <cstdint>

namespace AnisotropicFiltering
{
    // D3DTEXTUREFILTERTYPE values (d3d9types.h)
    const unsigned cms_filterNone = 0;
    const unsigned cms_filterPoint = 1;
    const unsigned cms_filterLinear = 2;
    const unsigned cms_filterAnisotropic = 3;
    // D3DSAMPLERSTATETYPE values the improvement writes
    const unsigned cms_samplerMinFilter = 6;            // D3DSAMP_MINFILTER
    const unsigned cms_samplerMaxAnisotropy = 10;       // D3DSAMP_MAXANISOTROPY
    // D3DPTFILTERCAPS_MINFANISOTROPIC (D3DCAPS9::TextureFilterCaps)
    const unsigned long cms_capsMinifyAnisotropic = 0x00000400ul;

    const int cms_defaultLevel = 16;                    // [ClientImprovements] anisotropicFiltering default
    const uint32_t cms_lookupTag = 0x4c4b5550u;         // 'LKUP'

    // The level the plugin uses for the stages that qualify: 0 = off (every stage keeps the v1.0 sampler states).  Off when the improvements are disabled, when
    // the requested level is 1 or less (0 and 1 are the v1.0 path; a negative or non-numeric value reads as 0 through ConfigFile::getKeyInt), and when the
    // device cannot minify anisotropically or allows no more than 1; otherwise min(requested, deviceMaxAnisotropy).
    unsigned levelFor(bool improvementsEnabled, int requested, unsigned deviceMaxAnisotropy, bool deviceMinifiesAnisotropic);

    enum Verdict
    {
        V_anisotropic,          // the stage gets anisotropic minification
        V_globalTexture,
        V_lookupTexture,
        V_noTexture,
        V_cubeMap,
        V_renderTarget,
        V_notMipmapped,
        V_noDepthTest,
        V_noMipFilter,
        V_notLinear,
        V_dataAnisotropy,
        V_count
    };

    // What the stage builder knows about a stage when its values are final.
    struct Stage
    {
        uint32_t tag = 0;                    // the texture tag of the pixel shader's sampler
        bool globalTexture = false;          // the tag names a global texture slot
        bool hasTexture = false;             // the shader's texture entry has a texture (an engine Texture)
        bool cubeMap = false;                // Texture+0x15
        bool renderTarget = false;           // Texture+0x14
        int mipmapLevels = 0;                // Texture+0x20 (0: CreateTexture builds the whole chain)
        bool depthTest = false;              // the engine pass' m_zEnable (+0x19)
        unsigned mipFilter = 0;              // D3DTEXF_* the stage's D3DSAMP_MIPFILTER resolved to (texture data, else the pixel shader's sampler)
        unsigned minFilter = 0;              // D3DTEXF_* of D3DSAMP_MINFILTER
        unsigned dataMaxAnisotropy = 1;      // the texture data's maxAnisotropy as read (before the device clamp)
    };

    Verdict classify(const Stage &stage);
    const char *verdictName(Verdict verdict);
}

#endif
