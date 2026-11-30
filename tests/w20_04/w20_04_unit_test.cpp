// w20_04_unit_test.cpp -- hand worked scenarios for the water / terrain remainders.  The expectations are the behaviour of the original client,
// written out here and not read back from the implementation.
//
//   * WaterEnvironmentMap::paint (GroundEnvironment::updateWaterEnvironmentMap) on a 64 x 64 gradient whose pixels encode their own row and column: the pixel column that the
//     time of day selects, the 32 sampled rows, the quarter darkening, which cube face gets which colour, and the clear colour branch;
//   * TerrainShaderManager::expireBlendShaders / releaseCachedShader: a blend shader that nothing uses is dropped once it has been idle for MORE than five
//     seconds (exactly five stays), shaders in use never expire, the entries after an erased one are looked at next, a NaN time keeps everything.
#include "TestHarness.h"

#include "Colors.h"
#include "ConfigClientTerrain.h"
#include "TerrainShaderManager.h"
#include "WaterEnvironmentMap.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace
{
    // a texture double with the lock interface of Texture; every write lock hands out a fresh buffer of `pitch * height` bytes filled with 0xcd
    struct TexDouble
    {
        int width, height, pitchExtra;
        std::vector<uint8_t> source;
        struct Lock { int face, level, w, h; bool discard, readOnly; };
        std::vector<Lock> locks;
        std::vector<uint8_t> faces[6];
        int unlocks;

        TexDouble() : width(0), height(0), pitchExtra(0), unlocks(0) {}
        void handle(TextureGraphicsData::LockData &ld, bool readOnly)
        {
            Lock l;
            l.face = static_cast<int>(ld.getCubeFace());
            l.level = ld.getLevel();
            l.w = ld.getWidth();
            l.h = ld.getHeight();
            l.discard = ld.shouldDiscardContents();
            l.readOnly = readOnly;
            locks.push_back(l);
            if (readOnly)
            {
                ld.setPitch(width * 4 + pitchExtra);
                ld.setPixelData(source.data());
            }
            else
            {
                const int pitch = ld.getWidth() * 4 + pitchExtra;
                std::vector<uint8_t> &face = faces[static_cast<int>(ld.getCubeFace())];
                face.assign(static_cast<size_t>(pitch) * static_cast<size_t>(ld.getHeight()), 0xcd);
                ld.setPitch(pitch);
                ld.setPixelData(face.data());
            }
        }
        int getWidth() const { return width; }
        int getHeight() const { return height; }
        void lockReadOnly(TextureGraphicsData::LockData &ld) const { const_cast<TexDouble *>(this)->handle(ld, true); }
        void lock(TextureGraphicsData::LockData &ld) { handle(ld, false); }
        void unlock(TextureGraphicsData::LockData &) const { ++const_cast<TexDouble *>(this)->unlocks; }
    };

    std::vector<std::pair<uint32_t, const TexDouble *> > g_published;
    void publish(uint32_t tag, const TexDouble &texture) { g_published.push_back(std::make_pair(tag, &texture)); }

    // the colour of sampled row `i` before the darkening: the gradient pixel at (column 31, row 2 * i) is B = row, G = column, R = 255 - row, A = 255
    PackedRgb gradientColor(int i) { return PackedRgb(static_cast<uint8_t>(255 - 2 * i), 31, static_cast<uint8_t>(2 * i)); }
    // c + ftol(-c * 0.25f): the quarter is taken off, truncated toward zero
    uint8_t darker(int c) { return static_cast<uint8_t>(c - c / 4); }

    void testPaintWithGradient()
    {
        std::printf("-- updateWaterEnvironmentMap: gradient sky texture\n");
        TexDouble gradient, sky, clear;
        gradient.width = 64;
        gradient.height = 64;
        gradient.pitchExtra = 8;
        gradient.source.assign(static_cast<size_t>(64 * 4 + 8) * 64, 0xee);
        for (int row = 0; row < 64; ++row)
            for (int column = 0; column < 64; ++column)
            {
                uint8_t *p = &gradient.source[static_cast<size_t>(row) * (64 * 4 + 8) + static_cast<size_t>(column) * 4];
                p[0] = static_cast<uint8_t>(row);
                p[1] = static_cast<uint8_t>(column);
                p[2] = static_cast<uint8_t>(255 - row);
                p[3] = 255;
            }
        sky.pitchExtra = 16;
        clear.pitchExtra = 4;
        g_published.clear();
        // time ratio 0.5: ftol(63 * 0.5) = 31, the height of 64 gives a row stride of 2 rows
        WaterEnvironmentMap::paint<TexDouble>(&gradient, 0.5f, PackedRgb(1, 2, 3), &sky, &clear, &publish);

        // the gradient is locked once, read only, with its own size, format 0 and no cube face
        CHECK_EQ(static_cast<int>(gradient.locks.size()), 1);
        CHECK(gradient.locks[0].readOnly);
        CHECK_EQ(gradient.locks[0].face, 6);                                      // CF_none
        CHECK_EQ(gradient.locks[0].w, 64);
        CHECK_EQ(gradient.locks[0].h, 64);
        CHECK(!gradient.locks[0].discard);
        CHECK_EQ(gradient.unlocks, 1);
        CHECK(clear.locks.empty());                                               // the clear colour map is not touched

        // the sky cube map: faces 2 and 3 first, then 0, 1, 4, 5; every lock is a 32 x 32 discard lock of level 0
        CHECK_EQ(static_cast<int>(sky.locks.size()), 6);
        const int faceOrder[6] = { 2, 3, 0, 1, 4, 5 };
        for (int i = 0; i < 6; ++i)
        {
            CHECK_EQ(sky.locks[static_cast<size_t>(i)].face, faceOrder[i]);
            CHECK_EQ(sky.locks[static_cast<size_t>(i)].level, 0);
            CHECK_EQ(sky.locks[static_cast<size_t>(i)].w, 32);
            CHECK_EQ(sky.locks[static_cast<size_t>(i)].h, 32);
            CHECK(sky.locks[static_cast<size_t>(i)].discard);
            CHECK(!sky.locks[static_cast<size_t>(i)].readOnly);
        }
        CHECK_EQ(sky.unlocks, 6);

        PackedRgb colors[32];
        for (int i = 0; i < 32; ++i)
        {
            const PackedRgb c = gradientColor(i);
            colors[i] = PackedRgb(darker(c.r), darker(c.g), darker(c.b));
        }
        const int pitch = 32 * 4 + 16;
        for (int face = 0; face < 6; ++face)
        {
            CHECK_EQ(static_cast<int>(sky.faces[face].size()), pitch * 32);
            for (int row = 0; row < 32; ++row)
            {
                int expectedIndex;
                if (face == 2)
                    expectedIndex = 0;                                              // +Y: the zenith colour
                else if (face == 3)
                    expectedIndex = 31;                                             // -Y: the horizon colour
                else
                    expectedIndex = row < 16 ? (row * row) / 8 : 31;                // the sides bend from the zenith to the horizon colour in the upper half
                const PackedRgb &e = colors[expectedIndex];
                for (int column = 0; column < 32; ++column)
                {
                    const uint8_t *p = &sky.faces[face][static_cast<size_t>(row * pitch + column * 4)];
                    if (p[0] != e.b || p[1] != e.g || p[2] != e.r || p[3] != 0xff)
                    {
                        CHECK(false);                                               // one failure line per face is enough
                        row = 32;
                        break;
                    }
                }
                // the row padding is not touched
                const uint8_t *pad = &sky.faces[face][static_cast<size_t>(row < 32 ? row * pitch + 128 : 0)];
                if (row < 32)
                    CHECK(pad[0] == 0xcd && pad[15] == 0xcd);
            }
        }
        // spot values worked by hand: zenith (R 255, G 31, B 0) -> (255 - 63, 31 - 7, 0) = (192, 24, 0); row 15 of a side = colour 28 = (R 199, G 31, B 56) -> (150, 24, 42)
        CHECK(colors[0].r == 192 && colors[0].g == 24 && colors[0].b == 0);
        CHECK(colors[28].r == 150 && colors[28].g == 24 && colors[28].b == 42);
        CHECK_EQ(static_cast<int>(sky.faces[0][static_cast<size_t>(15 * pitch + 0)]), 42);        // blue of row 15 (colour 28)
        CHECK_EQ(static_cast<int>(sky.faces[0][static_cast<size_t>(16 * pitch + 2)]), colors[31].r);

        // the painted map is published as '_SKY'
        CHECK_EQ(static_cast<int>(g_published.size()), 1);
        CHECK(g_published.size() == 1 && g_published[0].first == 0x5f534b59u && g_published[0].second == &sky);

        // the time ratio selects the column: 0 -> column 0 (G = 0), 1 -> column 63 (G = 63)
        for (int variant = 0; variant < 2; ++variant)
        {
            TexDouble sky2, clear2;
            g_published.clear();
            WaterEnvironmentMap::paint<TexDouble>(&gradient, variant ? 1.0f : 0.0f, PackedRgb(), &sky2, &clear2, &publish);
            const int column = variant ? 63 : 0;
            CHECK_EQ(static_cast<int>(sky2.faces[2][1]), static_cast<int>(darker(column)));        // zenith G
        }
        // a missing sky cube map ends the call without a lock
        {
            TexDouble none;
            gradient.locks.clear();
            WaterEnvironmentMap::paint<TexDouble>(&gradient, 0.5f, PackedRgb(), static_cast<TexDouble *>(nullptr), &none, &publish);
            CHECK(gradient.locks.empty());
        }
    }

    void testPaintWithoutGradient()
    {
        std::printf("-- updateWaterEnvironmentMap: clear colour\n");
        TexDouble sky, clear;
        clear.pitchExtra = 4;
        g_published.clear();
        WaterEnvironmentMap::paint<TexDouble>(nullptr, 0.25f, PackedRgb(10, 20, 30), &sky, &clear, &publish);
        CHECK(sky.locks.empty());
        CHECK_EQ(static_cast<int>(clear.locks.size()), 6);                           // one 1 x 1 lock per face, 0 .. 5
        for (int face = 0; face < 6; ++face)
        {
            CHECK_EQ(clear.locks[static_cast<size_t>(face)].face, face);
            CHECK_EQ(clear.locks[static_cast<size_t>(face)].w, 1);
            CHECK_EQ(clear.locks[static_cast<size_t>(face)].h, 1);
            CHECK(clear.locks[static_cast<size_t>(face)].discard);
            const std::vector<uint8_t> &f = clear.faces[face];
            CHECK_EQ(static_cast<int>(f.size()), 8);
            CHECK(f.size() == 8 && f[0] == 30 && f[1] == 20 && f[2] == 10 && f[3] == 0xff && f[4] == 0xcd);        // B, G, R, 0xff
        }
        CHECK_EQ(clear.unlocks, 6);
        CHECK(g_published.size() == 1 && g_published[0].first == 0x5f534b59u && g_published[0].second == &clear);
        // no clear colour cube map: nothing happens
        g_published.clear();
        WaterEnvironmentMap::paint<TexDouble>(nullptr, 0.25f, PackedRgb(), &sky, static_cast<TexDouble *>(nullptr), &publish);
        CHECK(g_published.empty());
    }

    // ---- the blend shader cache ----------------------------------------------------------------------------------------------------------------------
    std::vector<uint32_t> g_released;
    void release(Shader *shader) { g_released.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(shader))); }

    TerrainShaderManager::CacheEntry entry(uint32_t id, int uses, float idle)
    {
        TerrainShaderManager::CacheEntry e;
        std::memset(&e, 0, sizeof(e));
        e.shader = reinterpret_cast<Shader *>(static_cast<uintptr_t>(id));
        e.uses = uses;
        e.idleTime = idle;
        return e;
    }
    uint32_t idOf(const TerrainShaderManager::CacheEntry &e) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(e.shader)); }

    void testShaderCache()
    {
        std::printf("-- TerrainShaderManager blend shader cache expiry\n");
        typedef TerrainShaderManager M;
        std::vector<M::CacheEntry> cache;
        cache.push_back(entry(1, 0, 4.5f));          // unused: reaches exactly 5.0 with the first call (stays: the test is "greater than")
        cache.push_back(entry(2, 1, 100.0f));        // in use: never collects time
        cache.push_back(entry(3, 0, 0.0f));          // unused, fresh
        g_released.clear();
        M::expireBlendShaders(cache, 0.5f, &release);
        CHECK(g_released.empty());
        CHECK_EQ(static_cast<int>(cache.size()), 3);
        CHECK(cache[0].idleTime == 5.0f);
        CHECK(cache[1].idleTime == 100.0f);
        CHECK(cache[2].idleTime == 0.5f);

        M::expireBlendShaders(cache, 0.25f, &release);
        CHECK_EQ(static_cast<int>(g_released.size()), 1);
        CHECK(g_released.size() == 1 && g_released[0] == 1u);
        CHECK_EQ(static_cast<int>(cache.size()), 2);
        CHECK(idOf(cache[0]) == 2u && idOf(cache[1]) == 3u);                          // the later entries moved down
        CHECK(cache[1].idleTime == 0.75f);

        // the shader 2 is let go: the next call finds it unused and long idle -> released, erased in the same call
        M::releaseCachedShader(cache, reinterpret_cast<const void *>(static_cast<uintptr_t>(2)));
        CHECK_EQ(cache[0].uses, 0);
        g_released.clear();
        M::expireBlendShaders(cache, 0.25f, &release);
        CHECK(g_released.size() == 1 && g_released[0] == 2u);
        CHECK_EQ(static_cast<int>(cache.size()), 1);
        CHECK(idOf(cache[0]) == 3u && cache[0].idleTime == 1.0f);

        // a shader that is not in the cache: nothing changes
        M::releaseCachedShader(cache, reinterpret_cast<const void *>(static_cast<uintptr_t>(99)));
        CHECK_EQ(cache[0].uses, 0);
        // the use count is not clamped: 0 -> -1 is "in use" again
        M::releaseCachedShader(cache, reinterpret_cast<const void *>(static_cast<uintptr_t>(3)));
        CHECK_EQ(cache[0].uses, -1);
        g_released.clear();
        M::expireBlendShaders(cache, 100.0f, &release);
        CHECK(g_released.empty());
        CHECK(cache[0].idleTime == 1.0f);

        // two neighbours expire in one call (the second moves into the first's place and is looked at next), the third survives
        cache.clear();
        cache.push_back(entry(10, 0, 6.0f));
        cache.push_back(entry(11, 0, 6.5f));
        cache.push_back(entry(12, 0, 0.0f));
        cache.push_back(entry(13, 0, 5.5f));
        g_released.clear();
        M::expireBlendShaders(cache, 0.5f, &release);
        CHECK(g_released.size() == 3 && g_released[0] == 10u && g_released[1] == 11u && g_released[2] == 13u);
        CHECK_EQ(static_cast<int>(cache.size()), 1);
        CHECK(idOf(cache[0]) == 12u && cache[0].idleTime == 0.5f);

        // the same shader id twice: the first entry loses the use
        cache.clear();
        cache.push_back(entry(20, 2, 0.0f));
        cache.push_back(entry(20, 5, 0.0f));
        M::releaseCachedShader(cache, reinterpret_cast<const void *>(static_cast<uintptr_t>(20)));
        CHECK_EQ(cache[0].uses, 1);
        CHECK_EQ(cache[1].uses, 5);

        // a time that is not a number: the comparison is unordered and the entry stays (test ah, 0x41), the idle time becomes NaN
        cache.clear();
        cache.push_back(entry(30, 0, 1.0f));
        g_released.clear();
        M::expireBlendShaders(cache, std::numeric_limits<float>::quiet_NaN(), &release);
        CHECK(g_released.empty());
        CHECK_EQ(static_cast<int>(cache.size()), 1);
        CHECK(cache[0].idleTime != cache[0].idleTime);

        // an empty cache
        cache.clear();
        M::expireBlendShaders(cache, 1.0f, &release);
        CHECK(cache.empty());

        // the manager's interface: ClientTerrainBlend::Resolver has the two entry points with do-nothing defaults for resolvers that keep no cache
        struct Plain : ClientTerrainBlend::Resolver
        {
            virtual void getTextures(const swg::terrain::ShaderInfo &, const void *&t0, const void *&t1) { t0 = t1 = nullptr; }
            virtual const void *getOneQuarterShader() { return nullptr; }
            virtual const void *getOneHalfShader() { return nullptr; }
            virtual const void *getThreeQuarterShader() { return nullptr; }
            virtual bool getMainTexture(const void *, const void *&) { return false; }
            virtual const void *getShader(const ClientTerrainBlend::Result &) { return nullptr; }
        } plain;
        plain.alter(1.0f);
        plain.releaseShader(nullptr);
        CHECK(true);
    }
}

namespace
{
    // the water detail level option and the water detail reference
    void testWaterDetailOption()
    {
        std::printf("-- water detail option\n");
        CHECK_EQ(ConfigClientTerrain::getDefaultWaterDetailLevel(), 0.0f);                       // fld 0.0f
        ConfigClientTerrain::setWaterDetailLevel(0.75f);
        CHECK_EQ(ConfigClientTerrain::getWaterDetailLevel(), 0.75f);
        CHECK_EQ(ConfigClientTerrain::getWaterDetailLevelStorage(), 0.75f);                      // the local machine option writes the same static (registers)
        ConfigClientTerrain::getWaterDetailLevelStorage() = 0.25f;
        CHECK_EQ(ConfigClientTerrain::getWaterDetailLevel(), 0.25f);
        int reference = 0;
        CHECK(ConfigClientTerrain::getWaterDetailReference() == nullptr);                        // before anything is set
        ConfigClientTerrain::setWaterDetailReference(&reference);
        CHECK(ConfigClientTerrain::getWaterDetailReference() == &reference);
        ConfigClientTerrain::setWaterDetailReference(nullptr);
        ConfigClientTerrain::setWaterDetailLevel(0.0f);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testPaintWithGradient();
    testPaintWithoutGradient();
    testShaderCache();
    testWaterDetailOption();
    std::printf("%d checks, %d failed\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
