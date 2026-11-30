// w20_04_water_volume_test.cpp -- GameMusicManager::computeWaterVolume running over the PRODUCTION world (GameMusicBindings: the game
// side of the GameMusicWorld seam) with a real TerrainObject over a stub appearance (the technique of w14_04_music_world_test).  Headless, no client assets.
//   * the volume is the share of water in the 5 x 5 chunk window around the reference object, counted with the water calls of the terrain object, halved sample count
//     (25 / 2 = 12) and the water count limited to it: min(water, 12) / 12;
//   * the expectations are written out by hand: single chunks, a lake that the reference object walks into, a flooded world, no water, no terrain, no reference object.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientObjectExternals.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "GameMusicBindings.h"
#include "GameMusicManager.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MusicExternals.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "TerrainAppearance.h"
#include "TerrainObject.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }

    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider g_provider;

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setReportSink([](int, const char *) {});
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        g_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&g_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        PersistentCrcString::install();
        CrcLowerString::install();
        Random::install(7);
        Object::install(false);
        TerrainObject::install();
        TerrainObject::setUseCache(false);
    }

    // chunks of 8 m; the water is a set of chunks (or everything)
    class FakeTerrain : public TerrainAppearance
    {
    public:
        FakeTerrain() : TerrainAppearance(nullptr), flooded(false) {}
        virtual float getMapWidthInMeters() const { return 16384.0f; }
        virtual int calculateChunkX(float x) const { return static_cast<int>(std::floor(x / 8.0f)); }
        virtual int calculateChunkZ(float z) const { return static_cast<int>(std::floor(z / 8.0f)); }
        virtual bool getWater(int chunkX, int chunkZ) const { return flooded || water.count(std::make_pair(chunkX, chunkZ)) != 0; }
        bool flooded;
        std::set<std::pair<int, int> > water;
    };

    // the expected volume, written out independently: count the water chunks of the window, halve the sample count, limit the water count to it
    float expected(const FakeTerrain &terrain, float x, float z)
    {
        const int cx = static_cast<int>(std::floor(x / 8.0f));
        const int cz = static_cast<int>(std::floor(z / 8.0f));
        int samples = 0, wet = 0;
        for (int dz = -2; dz <= 2; ++dz)
            for (int dx = -2; dx <= 2; ++dx)
            {
                ++samples;
                if (terrain.getWater(cx + dx, cz + dz))
                    ++wet;
            }
        samples /= 2;
        wet = std::min(wet, samples);
        return static_cast<float>(wet) / static_cast<float>(samples);
    }

    void testNoTerrain()
    {
        std::printf("-- no terrain object\n");
        GameMusicBindings::install(nullptr);
        CHECK(!GameMusicBindings::world().hasTerrainObject());
        Object reference;
        GameMusicManager::setReferenceObject(&reference);
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.0f);
        GameMusicManager::setReferenceObject(nullptr);
    }

    void testVolume()
    {
        std::printf("-- computeWaterVolume over the production world\n");
        GameMusicBindings::install(nullptr);
        TerrainObject *const terrain = new TerrainObject();
        FakeTerrain *const appearance = new FakeTerrain();
        terrain->setAppearance(appearance);
        const GameMusicWorld &world = GameMusicBindings::world();
        CHECK(world.hasTerrainObject());

        // the production world forwards to the terrain object
        appearance->water.insert(std::make_pair(3, -4));
        CHECK_EQ(world.calculateChunkX(Vector(30.0f, 0.0f, -25.0f)), 3);
        CHECK_EQ(world.calculateChunkZ(Vector(30.0f, 0.0f, -25.0f)), -4);
        CHECK(world.getWater(3, -4));
        CHECK(!world.getWater(4, -4));
        appearance->water.clear();

        Object reference;
        GameMusicManager::setReferenceObject(&reference);
        reference.setPosition_p(Vector(100.0f, 5.0f, 100.0f));
        Vector referencePosition;
        CHECK(world.getReferenceObjectPosition(&reference, referencePosition));
        CHECK(referencePosition.x == 100.0f && referencePosition.y == 5.0f && referencePosition.z == 100.0f);
        CHECK(!world.getReferenceObjectPosition(nullptr, referencePosition));

        // no water
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.0f);

        // one water chunk anywhere in the window of the reference object (chunk 12, 12): 1 / 12; the same chunk just outside the window: nothing
        appearance->water.insert(std::make_pair(14, 10));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 1.0f / 12.0f);
        appearance->water.clear();
        appearance->water.insert(std::make_pair(15, 12));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.0f);
        appearance->water.clear();

        // 3 of 25 chunks, 6 of 25: a quarter, a half (exact in float)
        for (int i = 0; i < 3; ++i)
            appearance->water.insert(std::make_pair(11 + i, 12));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.25f);
        for (int i = 0; i < 3; ++i)
            appearance->water.insert(std::make_pair(11 + i, 13));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.5f);
        appearance->water.clear();

        // 12 of 25 and anything above: 1.0 (the sample count is 25 / 2 = 12 and the water count is limited to it)
        for (int z = 10; z < 12; ++z)
            for (int x = 10; x < 15; ++x)
                appearance->water.insert(std::make_pair(x, z));
        CHECK_EQ(static_cast<int>(appearance->water.size()), 10);
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 10.0f / 12.0f);
        appearance->water.insert(std::make_pair(10, 12));
        appearance->water.insert(std::make_pair(11, 12));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 1.0f);                         // exactly 12
        appearance->water.insert(std::make_pair(12, 12));
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 1.0f);                         // 13
        appearance->water.clear();
        appearance->flooded = true;
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 1.0f);                         // 25 water chunks
        appearance->flooded = false;

        // a lake of 11 x 11 chunks that the reference object walks into along z = 100 (chunk row 12): outside, the shore, inside
        for (int z = 10; z <= 20; ++z)
            for (int x = 20; x <= 30; ++x)
                appearance->water.insert(std::make_pair(x, z));
        float previous = -1.0f;
        int steps = 0, rising = 0;
        for (float x = 0.0f; x < 330.0f; x += 4.5f)
        {
            reference.setPosition_p(Vector(x, 5.0f, 100.0f));
            const float volume = GameMusicManager::computeWaterVolume();
            CHECK_EQ(volume, expected(*appearance, x, 100.0f));
            CHECK(volume >= 0.0f && volume <= 1.0f);
            if (volume > previous)
                ++rising;
            previous = volume;
            ++steps;
        }
        CHECK(steps > 70);
        CHECK(rising >= 3);                                                             // 0, then the shore steps
        reference.setPosition_p(Vector(200.0f, 5.0f, 100.0f));                          // chunk 25, 12: the window 23 .. 27 x 10 .. 14 is all lake
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 1.0f);
        reference.setPosition_p(Vector(8.0f * 18.0f + 1.0f, 5.0f, 8.0f * 12.0f + 1.0f));   // chunk 18, 12: x 16 .. 20 overlaps the lake in column 20 only -> 5 chunks (z 10 .. 14)
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 5.0f / 12.0f);
        reference.setPosition_p(Vector(8.0f * 19.0f + 1.0f, 5.0f, 8.0f * 12.0f + 1.0f));   // chunk 19: columns 20, 21 -> 10 chunks
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 10.0f / 12.0f);

        // no reference object: 0 (the original would read through a null Watcher)
        GameMusicManager::setReferenceObject(nullptr);
        CHECK_EQ(GameMusicManager::computeWaterVolume(), 0.0f);

        GameMusicBindings::remove();
        delete terrain;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    try
    {
        testNoTerrain();
        testVolume();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL exception: %s\n", e.what());
        ++TestHarness::failures();
    }
    std::printf("%d checks, %d failed\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
