// w33_07_anisotropic_unit_test.cpp -- the rule of the anisotropic filtering (src/client/graphics/Direct3d9/AnisotropicFiltering.h).
//
// Checks AnisotropicFiltering::levelFor (the key, the master switch and the device's caps) and AnisotropicFiltering::classify on stages that differ from a
// qualifying one in one fact each -- every exclusion the rule names (global / lookup / cube / render target / single level textures, passes without the
// depth test, point or no minification, no mip filter, the data's own anisotropy), the precedence of the verdicts, and the stages that qualify (LINEAR and
// ANISOTROPIC minification with maxAnisotropy 0 or 1, POINT or LINEAR mip filter, a texture whose level count is 0 = the whole chain).
#include "AnisotropicFiltering.h"

#include <cstdio>
#include <string>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    // a stage that qualifies: MAIN of a depth tested pass, a mipmapped 2D texture, linear filters, no anisotropy in the data
    AnisotropicFiltering::Stage world()
    {
        AnisotropicFiltering::Stage s;
        s.tag = 0x4d41494eu;     // 'MAIN'
        s.globalTexture = false;
        s.hasTexture = true;
        s.cubeMap = false;
        s.renderTarget = false;
        s.mipmapLevels = 9;
        s.depthTest = true;
        s.mipFilter = AnisotropicFiltering::cms_filterLinear;
        s.minFilter = AnisotropicFiltering::cms_filterLinear;
        s.dataMaxAnisotropy = 1;
        return s;
    }

    void expect(const AnisotropicFiltering::Stage &stage, AnisotropicFiltering::Verdict verdict, const char *what)
    {
        const AnisotropicFiltering::Verdict got = AnisotropicFiltering::classify(stage);
        check(got == verdict, std::string(what) + ": got '" + AnisotropicFiltering::verdictName(got) + "', expected '" + AnisotropicFiltering::verdictName(verdict) + "'");
    }
}

int main()
{
    using namespace AnisotropicFiltering;

    // ---- levelFor ----
    check(levelFor(true, 16, 16, true) == 16u, "16 on a 16x device");
    check(levelFor(true, 16, 8, true) == 8u, "16 on an 8x device: the device's maximum");
    check(levelFor(true, 4, 16, true) == 4u, "4 on a 16x device");
    check(levelFor(true, 2, 16, true) == 2u, "2 on a 16x device");
    check(levelFor(true, 64, 16, true) == 16u, "64 on a 16x device: 16");
    check(levelFor(true, 1, 16, true) == 0u, "1: off (the v1.0 path)");
    check(levelFor(true, 0, 16, true) == 0u, "0: off");
    check(levelFor(true, -8, 16, true) == 0u, "negative: off");
    check(levelFor(false, 16, 16, true) == 0u, "enabled=0: off");
    check(levelFor(true, 16, 16, false) == 0u, "no D3DPTFILTERCAPS_MINFANISOTROPIC: off");
    check(levelFor(true, 16, 1, true) == 0u, "a device that allows 1: off");
    check(levelFor(true, 16, 0, true) == 0u, "a device that reports 0 (the d3d9 mock): off");
    check(cms_defaultLevel == 16, "the default level is 16");
    check(cms_samplerMinFilter == 6u && cms_samplerMaxAnisotropy == 10u && cms_filterAnisotropic == 3u && cms_capsMinifyAnisotropic == 0x400ul,
          "the Direct3D 9 values (D3DSAMP_MINFILTER 6, D3DSAMP_MAXANISOTROPY 10, D3DTEXF_ANISOTROPIC 3, D3DPTFILTERCAPS_MINFANISOTROPIC 0x400)");

    // ---- classify: the stages that qualify ----
    expect(world(), V_anisotropic, "a mipmapped 2D texture of a depth tested pass with linear filters");
    {
        Stage s = world(); s.mipFilter = cms_filterPoint;
        expect(s, V_anisotropic, "POINT mip filter (bilinear between the levels' texels, nearest level)");
    }
    {
        Stage s = world(); s.minFilter = cms_filterAnisotropic;
        expect(s, V_anisotropic, "ANISOTROPIC minification with maxAnisotropy 1 (the data's anisotropy is none)");
    }
    {
        Stage s = world(); s.dataMaxAnisotropy = 0;
        expect(s, V_anisotropic, "maxAnisotropy 0 (the plugin makes it 1)");
    }
    {
        Stage s = world(); s.mipmapLevels = 0;
        expect(s, V_anisotropic, "level count 0 (CreateTexture builds the whole chain)");
    }
    {
        Stage s = world(); s.mipmapLevels = 2;
        expect(s, V_anisotropic, "two levels");
    }
    {
        Stage s = world(); s.tag = 0x4e524d4cu;     // 'NRML'
        expect(s, V_anisotropic, "a normal map");
    }
    {
        Stage s = world(); s.tag = 0x5350454du;     // 'SPEM' -- any tag but LKUP
        expect(s, V_anisotropic, "another tag");
    }

    // ---- classify: one fact each that keeps the original filters ----
    {
        Stage s = world(); s.globalTexture = true;
        expect(s, V_globalTexture, "a global texture slot (ENVM, _SKY ...)");
    }
    {
        Stage s = world(); s.tag = cms_lookupTag;
        expect(s, V_lookupTexture, "LKUP (specular / aniso lookup tables)");
    }
    {
        Stage s = world(); s.hasTexture = false;
        expect(s, V_noTexture, "no texture");
    }
    {
        Stage s = world(); s.cubeMap = true;
        expect(s, V_cubeMap, "a cube map");
    }
    {
        Stage s = world(); s.renderTarget = true;
        expect(s, V_renderTarget, "a render target");
    }
    {
        Stage s = world(); s.mipmapLevels = 1;
        expect(s, V_notMipmapped, "a single level texture");
    }
    {
        Stage s = world(); s.depthTest = false;
        expect(s, V_noDepthTest, "a pass without the depth test (UI canvases, 2D passes, sky)");
    }
    {
        Stage s = world(); s.mipFilter = cms_filterNone;
        expect(s, V_noMipFilter, "mip filter NONE");
    }
    {
        Stage s = world(); s.minFilter = cms_filterPoint;
        expect(s, V_notLinear, "POINT minification (on purpose)");
    }
    {
        Stage s = world(); s.minFilter = cms_filterNone;
        expect(s, V_notLinear, "NONE minification");
    }
    {
        Stage s = world(); s.dataMaxAnisotropy = 255;
        expect(s, V_dataAnisotropy, "maxAnisotropy 255 (shader/shadowblob.sht: ANISOTROPIC / 255)");
    }
    {
        Stage s = world(); s.minFilter = cms_filterAnisotropic; s.dataMaxAnisotropy = 7;
        expect(s, V_dataAnisotropy, "ANISOTROPIC with maxAnisotropy 7 (the data's own level)");
    }

    // ---- precedence: the first reason in the documented order ----
    {
        Stage s = world(); s.globalTexture = true; s.tag = cms_lookupTag; s.hasTexture = false; s.depthTest = false;
        expect(s, V_globalTexture, "global before everything");
    }
    {
        Stage s = world(); s.tag = cms_lookupTag; s.cubeMap = true; s.depthTest = false;
        expect(s, V_lookupTexture, "lookup before the texture's facts");
    }
    {
        Stage s = world(); s.hasTexture = false; s.cubeMap = true;
        expect(s, V_noTexture, "no texture before cube map");
    }
    {
        Stage s = world(); s.cubeMap = true; s.renderTarget = true; s.mipmapLevels = 1;
        expect(s, V_cubeMap, "cube map before render target and level count");
    }
    {
        Stage s = world(); s.mipmapLevels = 1; s.depthTest = false; s.minFilter = cms_filterPoint;
        expect(s, V_notMipmapped, "the texture's facts before the pass'");
    }
    {
        Stage s = world(); s.depthTest = false; s.mipFilter = cms_filterNone; s.dataMaxAnisotropy = 255;
        expect(s, V_noDepthTest, "the depth test before the filters");
    }
    {
        Stage s = world(); s.mipFilter = cms_filterNone; s.minFilter = cms_filterPoint;
        expect(s, V_noMipFilter, "the mip filter before the minification filter");
    }
    {
        Stage s = world(); s.minFilter = cms_filterPoint; s.dataMaxAnisotropy = 255;
        expect(s, V_notLinear, "the minification filter before the data's anisotropy");
    }

    // ---- names (the plugin's summary line) ----
    for (int v = 0; v < V_count; ++v)
        check(std::string(verdictName(static_cast<Verdict>(v))) != "?", "verdict " + std::to_string(v) + " has a name");
    check(std::string(verdictName(V_count)) == "?", "V_count has no name");

    std::printf("w33_07_anisotropic_unit_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
