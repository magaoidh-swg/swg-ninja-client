// environment_unit_test.cpp -- behaviour of the environment classes on synthetic input.  The engine singletons read the slot definitions of a
// game installation (--client <dir>, SWG_CLIENT_DIR); without one the test is skipped (exit code 77).  The numeric expectations are written independently (double arithmetic / explicit tables).
#include "EnvironmentTestSupport.h"
#include "TestHarness.h"

#include "AlterResult.h"
#include "EnvironmentBlock.h"
#include "EnvironmentBlockManager.h"
#include "EnvironmentExternals.h"
#include "EnvironmentRampImage.h"
#include "GroundEnvironmentData.h"
#include "Object.h"
#include "PlanetAppearanceTemplate.h"
#include "RandomGenerator.h"
#include "StarField.h"
#include "Vector.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>

using namespace entest;

namespace
{
    // ---- synthetic Targa files ---------------------------------------------------------------------------------------------------------------
    // 18 byte header, type 2 (uncompressed true colour), 32 bit, descriptor 8 (bottom-up, 8 alpha bits) / 0x28 (top-down)
    std::vector<uint8_t> makeTga(int w, int h, int bits, uint8_t descriptor, const std::vector<uint8_t> &pixelsInFileOrder, uint8_t type = 2)
    {
        std::vector<uint8_t> f(18, 0);
        f[2] = type;
        f[12] = static_cast<uint8_t>(w & 0xff);
        f[13] = static_cast<uint8_t>(w >> 8);
        f[14] = static_cast<uint8_t>(h & 0xff);
        f[15] = static_cast<uint8_t>(h >> 8);
        f[16] = static_cast<uint8_t>(bits);
        f[17] = descriptor;
        f.insert(f.end(), pixelsInFileOrder.begin(), pixelsInFileOrder.end());
        return f;
    }

    // pixel (x, y) of the synthetic ramp: bytes b, g, r, a
    void rampPixel(int x, int y, uint8_t out[4])
    {
        out[0] = static_cast<uint8_t>((x * 3 + y * 17 + 1) & 255);      // b
        out[1] = static_cast<uint8_t>((x * 5 + y * 29 + 2) & 255);      // g
        out[2] = static_cast<uint8_t>((x * 7 + y * 41 + 3) & 255);      // r
        out[3] = static_cast<uint8_t>((x * 11 + y * 53 + 4) & 255);     // a
    }

    // file row f holds image row 7 - f of a bottom-up file (the top row of the image is stored last)
    std::vector<uint8_t> makeRampFile(uint8_t descriptor = 8)
    {
        std::vector<uint8_t> px;
        for (int fileRow = 0; fileRow < 8; ++fileRow)
        {
            const int y = descriptor & 0x20 ? fileRow : 7 - fileRow;
            for (int x = 0; x < 256; ++x)
            {
                uint8_t p[4];
                rampPixel(x, y, p);
                px.insert(px.end(), p, p + 4);
            }
        }
        return makeTga(256, 8, 32, descriptor, px);
    }

    std::map<std::string, std::vector<uint8_t> > g_files;
    bool memoryReadFile(const char *name, std::vector<uint8_t> &out)
    {
        std::map<std::string, std::vector<uint8_t> >::const_iterator i = g_files.find(name);
        if (i == g_files.end())
            return false;
        out = i->second;
        return true;
    }

    // ---- tests ---------------------------------------------------------------------------------------------------------------------------------
    void testRampImagePixels()
    {
        const uint8_t bytes[4] = {0x11, 0x22, 0x33, 0x44};
        const struct { EnvironmentRampImage::PixelFormat format; uint32_t expected; } cases[] = {
            {EnvironmentRampImage::PF_bgra_8888, 0x44332211u},       // little endian load
            {EnvironmentRampImage::PF_abgr_8888, 0x11223344u},       // identical to argb in the binary
            {EnvironmentRampImage::PF_argb_8888, 0x11223344u},
            {EnvironmentRampImage::PF_rgba_8888, 0x44112233u},
            {EnvironmentRampImage::PF_bgr_888, 0xff000000u},         // any other format -> solidBlack
            {EnvironmentRampImage::PF_w_8, 0xff000000u},
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            EnvironmentRampImage image(1, 1, 4, cases[i].format);
            std::memcpy(image.data(), bytes, 4);
            CHECK_EQ(image.getPixel(0, 0).getArgb(), cases[i].expected);
        }

        EnvironmentRampImage good(256, 8, 4, EnvironmentRampImage::PF_bgra_8888);
        CHECK(good.isValidColorRamp());
        CHECK(good.isValidStarRamp());
        CHECK(!EnvironmentRampImage(256, 7, 4, EnvironmentRampImage::PF_bgra_8888).isValidColorRamp());
        CHECK(!EnvironmentRampImage(255, 8, 4, EnvironmentRampImage::PF_bgra_8888).isValidColorRamp());
        CHECK(!EnvironmentRampImage(256, 8, 3, EnvironmentRampImage::PF_bgr_888).isValidColorRamp());
        CHECK(EnvironmentRampImage(300, 1, 4, EnvironmentRampImage::PF_rgba_8888).isValidStarRamp());
        CHECK(!EnvironmentRampImage(300, 1, 3, EnvironmentRampImage::PF_rgb_888).isValidStarRamp());
        CHECK(!EnvironmentRampImage(0, 1, 4, EnvironmentRampImage::PF_bgra_8888).isValidStarRamp());
    }

    void testTarga()
    {
        // bottom-up 32 bit: image row 0 is the LAST stored scanline
        std::unique_ptr<EnvironmentRampImage> a = EnvironmentRampImage::loadTarga(makeRampFile(8));
        CHECK(a && a->isValidColorRamp());
        // top-down file with the same logical content
        std::unique_ptr<EnvironmentRampImage> b = EnvironmentRampImage::loadTarga(makeRampFile(0x28));
        CHECK(b && b->isValidColorRamp());
        if (a && b)
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 256; x += 5)
                {
                    uint8_t p[4];
                    rampPixel(x, y, p);
                    const uint32_t expected = (static_cast<uint32_t>(p[3]) << 24) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[1]) << 8) | p[0];
                    CHECK_EQ(a->getPixel(x, y).getArgb(), expected);
                    CHECK_EQ(b->getPixel(x, y).getArgb(), expected);
                }

        // RLE (type 10): a raw packet of 3 pixels then a run of 5, two rows, bottom-up
        std::vector<uint8_t> rle;
        for (int row = 0; row < 2; ++row)
        {
            rle.push_back(2);                                                        // raw packet, 3 pixels
            for (int i = 0; i < 3; ++i)
            {
                rle.push_back(static_cast<uint8_t>(10 * row + i));                   // b
                rle.push_back(static_cast<uint8_t>(20 * row + i));                   // g
                rle.push_back(static_cast<uint8_t>(30 * row + i));                   // r
                rle.push_back(static_cast<uint8_t>(200 + row));                      // a
            }
            rle.push_back(0x80 | 4);                                                 // run packet, 5 pixels
            rle.push_back(static_cast<uint8_t>(1 + row));
            rle.push_back(static_cast<uint8_t>(2 + row));
            rle.push_back(static_cast<uint8_t>(3 + row));
            rle.push_back(static_cast<uint8_t>(4 + row));
        }
        std::unique_ptr<EnvironmentRampImage> c = EnvironmentRampImage::loadTarga(makeTga(8, 2, 32, 8, rle, 10));
        CHECK(c != nullptr);
        if (c)
        {
            CHECK_EQ(c->getWidth(), 8);
            CHECK_EQ(c->getHeight(), 2);
            // file row 0 (row == 0 pixels) is the BOTTOM row = image row 1
            CHECK_EQ(c->getPixel(2, 1).getArgb(), 0xc8000000u | (2u << 16) | (2u << 8) | 2u);
            CHECK_EQ(c->getPixel(7, 1).getArgb(), (4u << 24) | (3u << 16) | (2u << 8) | 1u);
            CHECK_EQ(c->getPixel(1, 0).getArgb(), 0xc9000000u | (31u << 16) | (21u << 8) | 11u);
            CHECK_EQ(c->getPixel(5, 0).getArgb(), (5u << 24) | (4u << 16) | (3u << 8) | 2u);
        }

        // 24 bit decodes but is not a valid ramp; unsupported types / short files fail
        std::unique_ptr<EnvironmentRampImage> d = EnvironmentRampImage::loadTarga(makeTga(256, 8, 24, 0, std::vector<uint8_t>(256 * 8 * 3, 7)));
        CHECK(d && !d->isValidColorRamp() && d->getPixelFormat() == EnvironmentRampImage::PF_bgr_888);
        CHECK(!EnvironmentRampImage::loadTarga(makeTga(2, 2, 32, 0, std::vector<uint8_t>(16, 0), 3)));
        CHECK(!EnvironmentRampImage::loadTarga(makeTga(256, 8, 32, 0, std::vector<uint8_t>(100, 0))));     // truncated
        CHECK(!EnvironmentRampImage::loadTarga(std::vector<uint8_t>(5, 0)));
        CHECK(!EnvironmentRampImage::loadTarga(makeTga(2, 2, 32, 0x0f, std::vector<uint8_t>(16, 0))));     // attribute bits 15
    }

    const double eps = 1e-6;

    void testBlockRamps()
    {
        EnvironmentExternals::hooks().readFile = &memoryReadFile;
        g_files["terrain/colorramp/test.tga"] = makeRampFile(8);

        EnvironmentBlock block;
        EnvironmentBlockData data;
        data.m_name = "global";
        data.m_colorRampFileName = "terrain/colorramp/test.tga";
        block.setData(data);

        for (int x = 0; x < 256; x += 3)
        {
            uint8_t p[8][4];
            for (int y = 0; y < 8; ++y)
                rampPixel(x, y, p[y]);
            const PackedRgb *rgb[7] = {block.getAmbientColorRamp(), block.getMainDiffuseColorRamp(), block.getMainSpecularColorRamp(),
                                       block.getFillColorRamp(), block.getBounceColorRamp(), block.getClearColorRamp(), block.getFogColorRamp()};
            for (int y = 0; y < 7; ++y)
            {
                CHECK_EQ(rgb[y][x].r, p[y][2]);
                CHECK_EQ(rgb[y][x].g, p[y][1]);
                CHECK_EQ(rgb[y][x].b, p[y][0]);
            }
            CHECK(std::fabs(block.getCelestialAlphaRamp()[x] - p[0][3] / 255.0) < eps);
            const float *scales[4] = {block.getMainDiffuseColorScale(), block.getMainSpecularColorScale(), block.getFillColorScale(), block.getBounceColorScale()};
            for (int y = 1; y <= 4; ++y)
                CHECK(std::fabs(scales[y - 1][x] - (p[y][3] - 128.0) / 32.0) < eps);       // (a - 128) / 128 * 4
            CHECK(std::fabs(block.getSunMoonAlphaRamp()[x] - p[5][3] / 255.0) < eps);
            CHECK(std::fabs(block.getStarAlphaRamp()[x] - p[6][3] / 255.0) < eps);
            const VectorArgb &s = block.getShadowRamp()[x];
            CHECK(std::fabs(s.a - p[7][3] / 255.0) < eps);
            CHECK(std::fabs(s.r - p[7][2] / 255.0) < eps);
            CHECK(std::fabs(s.g - p[7][1] / 255.0) < eps);
            CHECK(std::fabs(s.b - p[7][0] / 255.0) < eps);
        }

        // missing and invalid ramps install the default ramps (note the magenta clear colour)
        const char *bad[] = {"terrain/colorramp/missing.tga", "terrain/colorramp/short.tga", nullptr};
        g_files["terrain/colorramp/short.tga"] = makeTga(128, 8, 32, 8, std::vector<uint8_t>(128 * 8 * 4, 9));
        for (int k = 0; k < 3; ++k)
        {
            EnvironmentBlock defaults;
            EnvironmentBlockData d;
            d.m_name = "x";
            d.m_colorRampFileName = bad[k];
            defaults.setData(d);
            for (int x = 0; x < 256; x += 17)
            {
                CHECK(defaults.getAmbientColorRamp()[x] == PackedRgb::solidGray);
                CHECK(defaults.getMainDiffuseColorRamp()[x] == PackedRgb::solidWhite);
                CHECK(defaults.getMainSpecularColorRamp()[x] == PackedRgb::solidWhite);
                CHECK(defaults.getFillColorRamp()[x] == PackedRgb::solidBlack);
                CHECK(defaults.getBounceColorRamp()[x] == PackedRgb::solidBlack);
                CHECK(defaults.getClearColorRamp()[x] == PackedRgb(0xff, 0x00, 0xff));
                CHECK(defaults.getFogColorRamp()[x] == PackedRgb::solidGray);
                CHECK_EQ(defaults.getCelestialAlphaRamp()[x], 1.0f);
                CHECK_EQ(defaults.getMainDiffuseColorScale()[x], 1.0f);
                CHECK_EQ(defaults.getMainSpecularColorScale()[x], 1.0f);
                CHECK_EQ(defaults.getFillColorScale()[x], 1.0f);
                CHECK_EQ(defaults.getBounceColorScale()[x], 1.0f);
                CHECK_EQ(defaults.getSunMoonAlphaRamp()[x], 1.0f);
                CHECK_EQ(defaults.getStarAlphaRamp()[x], 1.0f);
                CHECK_EQ(defaults.getShadowRamp()[x].a, 1.0f);
                CHECK_EQ(defaults.getShadowRamp()[x].r, 0.5f);
                CHECK_EQ(defaults.getShadowRamp()[x].g, 0.5f);
                CHECK_EQ(defaults.getShadowRamp()[x].b, 0.5f);
            }
        }
        EnvironmentExternals::hooks().readFile = nullptr;
        EnvironmentExternals::resetHooks();
        installFakeHooks();
    }

    void testBlockData()
    {
        Fakes &f = fakes();
        const int fetches0 = f.textureFetches, releases0 = f.textureReleases, env0 = f.defaultEnvFetches;
        {
            EnvironmentBlock block;
            // fresh block: everything empty, shadow ramp {1,0,0,0}, sound names empty
            CHECK(block.getName() == nullptr);
            CHECK(block.getGradientSkyTexture() == nullptr);
            CHECK(block.getCameraAttachedObject() == nullptr);
            CHECK(block.getDay1AmbientSoundTemplateName()->isEmpty());
            CHECK_EQ(block.getShadowRamp()[255].a, 1.0f);
            CHECK_EQ(block.getShadowRamp()[255].r, 0.0f);
            CHECK_EQ(block.getAmbientColorRamp()[10].r, 0);

            EnvironmentBlockData d;
            d.m_name = "dunes";
            d.m_familyId = 7;
            d.m_weatherIndex = 2;
            d.m_gradientSkyTextureName = "texture/grad_sky_tato.dds";
            d.m_cloudLayerBottomShaderTemplateName = "shader/cloudtile_sml_patch.sht";
            d.m_cloudLayerBottomShaderSize = 3.5f;
            d.m_cloudLayerBottomSpeed = 0.25f;
            d.m_cloudLayerTopShaderTemplateName = "";
            d.m_cloudLayerTopShaderSize = 9.0f;
            d.m_cloudLayerTopSpeed = 0.5f;
            d.m_shadowsEnabled = true;
            d.m_fogEnabled = true;
            d.m_minimumFogDensity = 0.125f;
            d.m_maximumFogDensity = 0.75f;
            d.m_dayEnvironmentTextureName = "texture/env_tato_dunes_day.dds";
            d.m_nightEnvironmentTextureName = "";
            d.m_day1AmbientSoundTemplateName = "Sound\\AMB_Desert_Outside.snd";
            d.m_night2AmbientSoundTemplateName = "sound/amb_desert_night.snd";
            d.m_firstMusicSoundTemplateName = "sound/music_theme_tatooine.snd";
            d.m_windSpeedScale = 1.5f;
            block.setData(d);

            CHECK_STR(block.getName(), "dunes");
            CHECK_EQ(block.getFamilyId(), 7);
            CHECK_EQ(block.getWeatherIndex(), 2);
            CHECK_STR(block.getGradientSkyTextureName(), "texture/grad_sky_tato.dds");
            CHECK(block.getGradientSkyTexture() != nullptr);
            CHECK_STR(block.getCloudLayerBottomShaderTemplateName(), "shader/cloudtile_sml_patch.sht");
            CHECK_EQ(block.getCloudLayerBottomShaderSize(), 3.5f);
            CHECK_EQ(block.getCloudLayerBottomSpeed(), 0.25f);
            CHECK(block.getCloudLayerTopShaderTemplateName() == nullptr);        // empty name -> not copied
            CHECK_EQ(block.getCloudLayerTopShaderSize(), 9.0f);
            CHECK_EQ(block.getCloudLayerTopSpeed(), 0.5f);
            CHECK(block.getShadowsEnabled() && block.getFogEnabled());
            CHECK_EQ(block.getMinimumFogDensity(), 0.125f);
            CHECK_EQ(block.getMaximumFogDensity(), 0.75f);
            CHECK(block.getDayEnvironmentTexture() != nullptr);
            CHECK(block.getNightEnvironmentTexture() != nullptr);                // empty name -> default environment texture
            CHECK_EQ(f.defaultEnvFetches, env0 + 1);
            CHECK_STR(block.getDay1AmbientSoundTemplateName()->getString(), "sound/amb_desert_outside.snd");     // normalised
            CHECK(block.getDay2AmbientSoundTemplateName()->isEmpty());
            CHECK_STR(block.getNight2AmbientSoundTemplateName()->getString(), "sound/amb_desert_night.snd");
            CHECK_STR(block.getFirstMusicSoundTemplateName()->getString(), "sound/music_theme_tatooine.snd");
            CHECK(block.getSunriseMusicSoundTemplateName()->isEmpty());
            CHECK_EQ(block.getWindSpeedScale(), 1.5f);
            CHECK_EQ(block.getNumberOfRampColors(), 256);

            // setData again clears first: the previous textures are released, names replaced
            EnvironmentBlockData e;
            e.m_name = "other";
            block.setData(e);
            CHECK_STR(block.getName(), "other");
            CHECK(block.getGradientSkyTextureName() == nullptr);
            CHECK(block.getGradientSkyTexture() == nullptr);
            CHECK(block.getCloudLayerBottomShaderTemplateName() == nullptr);
            CHECK(block.getDay1AmbientSoundTemplateName()->isEmpty());
            CHECK(block.getFirstMusicSoundTemplateName()->isEmpty());
            CHECK_EQ(f.textureReleases - releases0, 3);                          // gradient sky + day + night
        }
        // fetches == releases once the block is gone (day, night, gradient, then the default night / day of the second setData)
        CHECK_EQ(f.textureFetches - fetches0 + (f.defaultEnvFetches - env0), f.textureReleases - releases0);
    }

    void testCameraAttached()
    {
        Fakes &f = fakes();
        const int notifications0 = f.notifications;
        EnvironmentBlock block;
        EnvironmentBlockData d;
        d.m_name = "sky";
        d.m_cameraAppearanceTemplateName = "appearance/camera_sky.apt";
        block.setData(d);
        Object *sky = block.getCameraAttachedObject();
        CHECK(sky != nullptr);
        CHECK_EQ(f.notifications, notifications0 + 1);
        if (sky)
        {
            CHECK(sky->getAppearance() != nullptr);
            // attach to a rotated parent (the camera): the controller makes the sky object undo the rotation of the parent so it keeps the world frame
            Object parent;
            parent.yaw_o(0.5f);
            parent.pitch_o(0.25f);
            sky->attachToObject_p(&parent, true);
            Controller *controller = nullptr;
            (void)controller;
            const float result = sky->alter(0.1f);
            CHECK(result >= 0.0f);
            // k and j of the world axes expressed in the parent frame
            const Vector k = parent.rotate_w2o(Vector::unitZ);
            const Vector j = parent.rotate_w2o(Vector::unitY);
            const Vector gotK = sky->getTransform_o2p().getLocalFrameK_p();
            const Vector gotJ = sky->getTransform_o2p().getLocalFrameJ_p();
            CHECK(std::fabs(gotK.x - k.x) < 1e-5 && std::fabs(gotK.y - k.y) < 1e-5 && std::fabs(gotK.z - k.z) < 1e-5);
            CHECK(std::fabs(gotJ.x - j.x) < 1e-5 && std::fabs(gotJ.y - j.y) < 1e-5 && std::fabs(gotJ.z - j.z) < 1e-5);
            sky->detachFromObject(Object::DF_none);
        }
        // the object dies with the block and the watcher reads null afterwards
        block.setData(EnvironmentBlockData());
        CHECK(block.getCameraAttachedObject() == nullptr);
    }

    // family lookup of the manager tests
    class FakeFamilies : public EnvironmentFamilyLookup
    {
    public:
        std::map<std::string, int> ids;
        virtual bool hasFamily(const char *name) const { return ids.count(name) != 0; }
        virtual int getFamilyId(const char *name) const { return ids.find(name)->second; }
    };

    void testManagerLookup()
    {
        FakeFamilies families;
        families.ids["global"] = 3;
        families.ids["dunes"] = 9;
        MemoryFiles files;
        IffBuilder b;     // minimal DTII with the 25 columns would need the DataTable writer; use a missing file here (empty manager) and the real tables in the asset test
        EnvironmentBlockManager empty(&families, "datatables/environment/does_not_exist.iff");
        CHECK_EQ(empty.getNumberOfBlocks(), 0);
        const EnvironmentBlock *def = empty.getDefaultEnvironmentBlock();
        CHECK(def != nullptr);
        CHECK_STR(def->getName(), "_default");
        CHECK(empty.getEnvironmentBlock(3, 0) == def);
        CHECK(empty.getEnvironmentBlock(3, 5) == def);       // unknown weather -> weather 0 -> default
        CHECK(empty.getEnvironmentBlock(-1, 0) == def);
        // the default block uses the default ramps
        CHECK(def->getClearColorRamp()[0] == PackedRgb(0xff, 0, 0xff));
    }

    void testPlanetAppearanceTemplate()
    {
        Fakes &f = fakes();
        const int fetches0 = f.shaderFetches, releases0 = f.shaderReleases;
        IffBuilder b;
        b.beginForm("PLNT");
        b.beginForm("0000");
        b.beginChunk("INIT"); b.i32(1); b.i32(3); b.endChunk();
        b.beginChunk("XXXX"); b.i32(77); b.endChunk();
        b.beginChunk("SURF"); b.f32(90.0f); b.str("shader/planet_surf.sht"); b.f32(1200.0f); b.f32(2.0f); b.f32(3.0f); b.f32(4.0f); b.f32(5.0f); b.endChunk();
        b.beginChunk("CLOD"); b.f32(45.0f); b.str("shader/planet_cloud.sht"); b.f32(1250.0f); b.f32(6.0f); b.f32(7.0f); b.endChunk();
        b.beginChunk("HALO"); b.str("shader/planet_halo.sht"); b.f32(1.75f); b.endChunk();
        b.endForm();
        b.endForm();
        Iff iff(b.data());
        {
            PlanetAppearanceTemplate t("appearance/planet_test.pln", &iff);
            CHECK_EQ(t.getNumberOfLatitudeLines(), 2);        // < 2 -> 2
            CHECK_EQ(t.getNumberOfLongitudeLines(), 4);       // odd -> rounded up
            CHECK(std::fabs(t.getSurfaceRotationRate() - 1.5707963) < 1e-6);
            CHECK(std::fabs(t.getCloudRotationRate() - 0.7853982) < 1e-6);
            CHECK_EQ(t.getSurfaceRadius(), 1200.0f);
            CHECK_EQ(t.getCloudRadius(), 1250.0f);
            CHECK_EQ(t.getSurfaceUScaleMAIN(), 2.0f);
            CHECK_EQ(t.getSurfaceVScaleMAIN(), 3.0f);
            CHECK_EQ(t.getSurfaceUScaleDETA(), 4.0f);
            CHECK_EQ(t.getSurfaceVScaleDETA(), 5.0f);
            CHECK_EQ(t.getCloudUScaleMAIN(), 6.0f);
            CHECK_EQ(t.getCloudVScaleMAIN(), 7.0f);
            CHECK_EQ(t.getHaloScale(), 1.75f);
            const Sphere s = t.getSphere();
            CHECK_EQ(s.getRadius(), 1250.0f);                 // max(surface, cloud)
            CHECK_EQ(s.getCenter().x, 0.0f);
            const Shader *surface = t.fetchSurfaceShader();
            CHECK(surface != nullptr);
            CHECK(f.shaderNames.count("shader/planet_surf.sht") == 1);
            CHECK(f.shaderNames.count("shader/planet_halo.sht") == 1);
            CHECK(t.fetchCloudShader() != nullptr);
            CHECK(t.fetchHaloShader() != nullptr);
        }
        CHECK_EQ(f.shaderFetches - fetches0, 3);               // the three shaders of load (the fetch*Shader getters call Shader::fetch, not the hook)
        CHECK_EQ(f.shaderReleases - releases0, 3);

        // unsupported version -> Fatal
        IffBuilder bad;
        bad.beginForm("PLNT"); bad.beginForm("0001"); bad.endForm(); bad.endForm();
        Iff badIff(bad.data());
        bool threw = false;
        try { PlanetAppearanceTemplate t("appearance/bad.pln", &badIff); }
        catch (const FatalException &) { threw = true; }
        CHECK(threw);

        // no CLOD / HALO chunk: no shaders, getters return null, defaults
        IffBuilder mini;
        mini.beginForm("PLNT"); mini.beginForm("0000");
        mini.beginChunk("INIT"); mini.i32(8); mini.i32(10); mini.endChunk();
        mini.beginChunk("SURF"); mini.f32(0.0f); mini.str("shader/s.sht"); mini.f32(50.0f); mini.f32(1); mini.f32(1); mini.f32(1); mini.f32(1); mini.endChunk();
        mini.endForm(); mini.endForm();
        Iff miniIff(mini.data());
        PlanetAppearanceTemplate m("appearance/mini.pln", &miniIff);
        CHECK_EQ(m.getNumberOfLatitudeLines(), 8);
        CHECK_EQ(m.getNumberOfLongitudeLines(), 10);
        CHECK(m.fetchCloudShader() == nullptr);
        CHECK(m.fetchHaloShader() == nullptr);
        CHECK_EQ(m.getCloudUScaleMAIN(), 1.0f);               // defaults
        CHECK_EQ(m.getCloudRadius(), 0.0f);
        CHECK_EQ(m.getSphere().getRadius(), 50.0f);
    }

    void testGroundEnvironmentData()
    {
        MemoryFiles files;
        IffBuilder b;
        b.beginForm("ENVM");
        b.beginForm("0000");
        b.beginChunk("NSKY"); b.str("shader/night_sky.sht"); b.endChunk();
        b.beginChunk("STAR"); b.str("terrain/colorramp/stars_x.tga"); b.i32(1234); b.endChunk();
        b.beginChunk("SUN "); b.str("shader/sun.sht"); b.f32(0.55f); b.str("shader/sun_glow.sht"); b.f32(0.75f); b.endChunk();
        b.beginChunk("SSUN"); b.str("shader/ssun.sht"); b.f32(0.65f); b.str("shader/ssun_glow.sht"); b.f32(0.85f); b.f32(-18.0f); b.f32(10.0f); b.endChunk();
        b.beginChunk("MOON"); b.str("shader/moon.sht"); b.f32(0.3f); b.str(""); b.f32(0.0f); b.endChunk();
        b.beginChunk("SMOO"); b.str("shader/smoon.sht"); b.f32(0.15f); b.str(""); b.f32(0.0f); b.f32(45.0f); b.f32(0.0f); b.endChunk();
        b.beginChunk("CELS"); b.str("shader/cel1.sht"); b.f32(0.1f); b.str("shader/cel1_glow.sht"); b.f32(0.2f); b.f32(180.0f); b.f32(60.0f); b.f32(1.0f); b.f32(15.0f); b.endChunk();
        b.beginChunk("CELS"); b.str("shader/cel2.sht"); b.f32(0.3f); b.str(""); b.f32(0.0f); b.f32(0.0f); b.f32(0.0f); b.f32(0.0f); b.f32(0.0f); b.endChunk();
        b.beginChunk("TLOK"); b.i32(1); b.endChunk();
        b.endForm();
        b.endForm();
        files.files["terrain/environment/test.iff"] = b.data();
        IffBuilder wrong;
        wrong.beginForm("XXXX"); wrong.endForm();
        files.files["terrain/environment/wrong.iff"] = wrong.data();
        IffBuilder v1;
        v1.beginForm("ENVM"); v1.beginForm("0001"); v1.endForm(); v1.endForm();
        files.files["terrain/environment/v1.iff"] = v1.data();
        IffSource::setProvider(&files);

        GroundEnvironmentData data;
        CHECK(data.load("terrain/environment/test.iff"));
        CHECK_STR(data.m_nightShaderTemplateName.c_str(), "shader/night_sky.sht");
        CHECK_STR(data.m_starColorRampFileName.c_str(), "terrain/colorramp/stars_x.tga");
        CHECK_EQ(data.m_numberOfStars, 1234);
        CHECK_STR(data.m_sunShaderTemplateName.c_str(), "shader/sun.sht");
        CHECK_EQ(data.m_sunSize, 0.55f);
        CHECK_STR(data.m_sunGlowShaderTemplateName.c_str(), "shader/sun_glow.sht");
        CHECK_EQ(data.m_sunGlowSize, 0.75f);
        CHECK_STR(data.m_supplementalSunShaderTemplateName.c_str(), "shader/ssun.sht");
        CHECK(std::fabs(data.m_supplementalSunYaw - (-18.0 * 3.14159265358979 / 180.0)) < 1e-6);
        CHECK(std::fabs(data.m_supplementalSunPitch - (10.0 * 3.14159265358979 / 180.0)) < 1e-6);
        CHECK_STR(data.m_moonShaderTemplateName.c_str(), "shader/moon.sht");
        CHECK_EQ(data.m_moonSize, 0.3f);
        CHECK_STR(data.m_supplementalMoonShaderTemplateName.c_str(), "shader/smoon.sht");
        CHECK(std::fabs(data.m_supplementalMoonYaw - (45.0 * 3.14159265358979 / 180.0)) < 1e-6);
        CHECK_EQ(static_cast<int>(data.m_celestialDataList.size()), 2);
        if (data.m_celestialDataList.size() == 2)
        {
            const GroundEnvironmentData::CelestialData &c = data.m_celestialDataList[0];
            CHECK_STR(c.m_shaderTemplateName.c_str(), "shader/cel1.sht");
            CHECK_EQ(c.m_size, 0.1f);
            CHECK_STR(c.m_glowShaderTemplateName.c_str(), "shader/cel1_glow.sht");
            CHECK_EQ(c.m_glowSize, 0.2f);
            CHECK(std::fabs(c.m_yaw - 3.14159265358979) < 1e-6);
            CHECK(std::fabs(c.m_pitch - (60.0 * 3.14159265358979 / 180.0)) < 1e-6);
            CHECK_EQ(c.m_pitchDirection, 1.0f);              // raw, not converted
            CHECK_EQ(c.m_cycleTime, 15.0f);
            CHECK_EQ(c.m_currentTime, 0.0f);
            CHECK_STR(data.m_celestialDataList[1].m_shaderTemplateName.c_str(), "shader/cel2.sht");
        }
        GroundEnvironmentData absent;
        CHECK(!absent.load("terrain/environment/none.iff"));
        CHECK(!absent.load("terrain/environment/wrong.iff"));
        CHECK(!absent.load("terrain/environment/v1.iff"));
        CHECK_EQ(absent.m_numberOfStars, 0);
        IffSource::setProvider(nullptr);
        IffSource::setTreeFile(&env().install.vfs);
    }

    void testStarField()
    {
        // unit vectors
        RandomGenerator gen(42);
        for (int i = 0; i < 2000; ++i)
        {
            float v[3];
            StarField::getRandomUnitVector(v, gen);
            CHECK(std::fabs(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - 1.0) < 1e-5);
            CHECK(v[2] >= -1.0f && v[2] <= 1.0f);
        }
        // bins: thresholds -5, 0, 5 per axis; z fastest
        CHECK_EQ(StarField::getBinIndex(-6, -6, -6), 0);
        CHECK_EQ(StarField::getBinIndex(-5, -5, -5), 1 * 16 + 1 * 4 + 1);
        CHECK_EQ(StarField::getBinIndex(0, 0, 0), 2 * 16 + 2 * 4 + 2);
        CHECK_EQ(StarField::getBinIndex(5, 5, 5), 63);
        CHECK_EQ(StarField::getBinIndex(-0.5f, 7, -7), 1 * 16 + 3 * 4 + 0);
        CHECK_EQ(StarField::getBinIndex(100, -100, 0.1f), 3 * 16 + 0 * 4 + 2);

        // generation: deterministic, every star lands in the bin of its position, colours cycle through the ramp
        std::vector<PackedArgb> colors;
        colors.push_back(PackedArgb(255, 255, 0, 0));
        colors.push_back(PackedArgb(255, 0, 255, 0));
        colors.push_back(PackedArgb(255, 0, 0, 255));
        StarField a(colors, 3000), b(colors, 3000);
        int total = 0;
        bool binsOk = true, same = true, radiusOk = true;
        for (int i = 0; i < StarField::cms_numberOfBins; ++i)
        {
            total += static_cast<int>(a.getBin(i).size());
            same = same && a.getBin(i).size() == b.getBin(i).size();
            for (size_t k = 0; k < a.getBin(i).size(); ++k)
            {
                const StarVertex &v = a.getBin(i)[k];
                binsOk = binsOk && StarField::getBinIndex(v.x, v.y, v.z) == i;
                binsOk = binsOk && std::fabs(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) - 10.0) < 1e-3;
                same = same && std::memcmp(&v, &b.getBin(i)[k], sizeof(v)) == 0;
                if (!a.getBin(i).empty())
                {
                    const Sphere s = a.getBinSphere(i);
                    const double dx = v.x - s.getCenter().x, dy = v.y - s.getCenter().y, dz = v.z - s.getCenter().z;
                    radiusOk = radiusOk && std::sqrt(dx * dx + dy * dy + dz * dz) <= s.getRadius() * 1.0001 + 1e-4;
                }
            }
        }
        CHECK_EQ(total, 3000);
        CHECK(binsOk);
        CHECK(same);
        CHECK(radiusOk);
        // a different star count gives a different field (the seed is the star count)
        StarField c(colors, 3001);
        int diff = 0;
        for (int i = 0; i < StarField::cms_numberOfBins; ++i)
            diff += a.getBin(i).size() != c.getBin(i).size();
        CHECK(diff > 0);

        // fallback colour: one gray entry
        const std::vector<PackedArgb> fallback = StarField::loadStarColors(nullptr);
        CHECK_EQ(static_cast<int>(fallback.size()), 1);
        CHECK(fallback[0] == PackedArgb::solidGray);
    }
}

static int realMain(int argc, char **argv)
{
    if (!entest::init(argc, argv))
        return 77;
    EnvironmentExternals::hooks().readFile = nullptr;
    std::fputs("testRampImagePixels", stderr); std::fputc(10, stderr);
    testRampImagePixels();
    std::fputs("testTarga", stderr); std::fputc(10, stderr);
    testTarga();
    std::fputs("testBlockRamps", stderr); std::fputc(10, stderr);
    testBlockRamps();
    std::fputs("testBlockData", stderr); std::fputc(10, stderr);
    testBlockData();
    std::fputs("testCameraAttached", stderr); std::fputc(10, stderr);
    testCameraAttached();
    std::fputs("testManagerLookup", stderr); std::fputc(10, stderr);
    testManagerLookup();
    std::fputs("testPlanetAppearanceTemplate", stderr); std::fputc(10, stderr);
    testPlanetAppearanceTemplate();
    std::fputs("testGroundEnvironmentData", stderr); std::fputc(10, stderr);
    testGroundEnvironmentData();
    std::fputs("testStarField", stderr); std::fputc(10, stderr);
    testStarField();
    std::printf("environment_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}

int main(int argc, char **argv)
{
    try
    {
        return realMain(argc, argv);
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
}
