// w35_01_object_work_test.cpp -- [ClientImprovements] fastObjectWork: the fast paths of the objects' alter work against the v1.0
// paths, in process.
//
//   1. RenderWorld::transformToDpvsMatrix: 40,000 transforms and scales of random and special floats (every NaN class, infinities, denormals, signed zeros, huge and
//      tiny values), the switch off, on and on with the verification: the output matrix bits and the sequence of Fatal texts (the hook records them; Fatal then returns,
//      so the v1.0 checks report every NaN in their order) are identical; the verification compares every inline check with the v1.0 check.
//   2. TerrainObject::getHeightReusing (with ClientProceduralTerrainAppearance::reuseHeight) against TerrainObject::getHeight on the install's naboo terrain.  200
//      frames: the camera walks (a level of detail pass every 4th frame: chunks created and removed, neighbour masks changed), 48 creatures (standing, walking, on chunk
//      borders, one outside the map) ask every frame (some twice in a row), other callers query in between, the terrain object's single entry cache is on and off in
//      phases of 25 frames, the x87 precision changes half way.  Every creature query goes through getHeightReusing first and is then checked against v1.0 from the
//      same state of the same world: when the terrain object's cache held the position (v1.0 answers from it and leaves it alone) the answer and the state must be the
//      cache's; otherwise getHeight is asked right after with the cache switched off for that one call (so it computes and writes the cache) and both the answer (found,
//      height and normal bits) and the cache state it leaves must equal the fast call's.  The records must have been reused (most standing creatures' queries) and
//      recomputed (first queries, walkers, geometry and precision changes); the verification finds no disagreement.  (Two separately built worlds cannot be compared:
//      the terrain generator keeps state between calls, so the second world's chunks differ from the first's in the last bits -- the v1.0 code does that, both ways.)
//   3. The reuser answers only for the newest appearance: an older appearance is asked through its virtual (the v1.0 call, no record written), and after the newest
//      appearance is destroyed nobody is answered from a record.
// Needs the client install for 2 / 3 (terrain/naboo.trn); without it they are skipped (part 1 still runs; exit 0).
#include "TestHarness.h"
#include "../common/SwgTestPrecision.h"   // swgTestControlfp (_controlfp_s on x86; the x64 software control word -- _controlfp_s asserts on _MCW_PC in the x64 Debug runtime)

#include "ClientInstall.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ClientTerrainAppearanceTemplate.h"
#include "ClientTerrainClientChunk.h"
#include "ClientTerrainLevelOfDetail.h"
#include "ConfigClientTerrain.h"
#include "ConfigFile.h"
#include "ConfigSharedTerrain.h"
#include "DPVS.h"
#include "FastAlters.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "PerThreadData.h"
#include "RenderWorld.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "Vector2d.h"
#include "Volume.h"

#include <float.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <random>
#include <string>
#include <vector>

typedef ClientProceduralTerrainAppearance CPTA;

namespace
{
    int g_frame = 1000;
    ClientInstall g_install;

    // ---- the Fatal texts of transformToDpvsMatrix (the hook makes Fatal return) -----------------------------------------------------------------------------------
    std::vector<std::string> g_fatals;
    void recordFatal(const char *text) { g_fatals.push_back(text ? text : ""); }

    uint32_t bitsOf(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }
    float floatOf(uint32_t bits)
    {
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    // a float of one of the classes the checks must tell apart
    float specialFloat(std::mt19937 &random)
    {
        static const uint32_t patterns[] = {
            0x7fc00000u, 0xffc00000u, 0x7f800001u, 0xff800001u, 0x7fbfffffu, 0x7fffffffu, 0xffffffffu, 0x7fa00000u,   // quiet / signalling NaNs, both signs, payloads
            0x7f800000u, 0xff800000u,                                                                                     // infinities
            0x00000001u, 0x80000001u, 0x007fffffu, 0x807fffffu,                                                           // denormals
            0x00000000u, 0x80000000u,                                                                                     // zeros
            0x7f7fffffu, 0xff7fffffu, 0x00800000u, 0x80800000u, 0x3f800000u, 0xbf800000u };                              // largest, smallest normal, +-1
        const uint32_t pick = random() % 3;
        if (pick == 0)
            return floatOf(patterns[random() % (sizeof(patterns) / sizeof(patterns[0]))]);
        if (pick == 1)
            return floatOf(static_cast<uint32_t>(random()));                                       // any bit pattern
        std::uniform_real_distribution<float> range(-2000.0f, 2000.0f);
        return range(random);
    }

    struct DpvsResult
    {
        uint32_t bits[16];
        std::vector<std::string> fatals;
    };

    DpvsResult convert(const Transform &transform, const Vector &scale, const Object &object)
    {
        DpvsResult result;
        g_fatals.clear();
        DPVS::Matrix4x4 matrix;
        std::memset(&matrix, 0xcd, sizeof(matrix));
        RenderWorld::transformToDpvsMatrix(transform, scale, matrix, object);
        for (int i = 0; i < 16; ++i)
            result.bits[i] = bitsOf((&matrix.m[0][0])[i]);
        result.fatals = g_fatals;
        return result;
    }

    void testDpvsMatrix()
    {
        std::printf("-- RenderWorld::transformToDpvsMatrix: off / on / on + verification\n");
        std::mt19937 random(35011);
        Object object;
        int cases = 0, withNan = 0, fatalTexts = 0;
        FastAlters::resetVerifyCounts();
        for (int n = 0; n < 40000; ++n)
        {
            Transform transform;
            float *const m = &transform.matrix[0][0];
            const int mode = n % 4;   // 0: every element special-or-random, 1: one special element, 2: plain values, 3: a special scale
            std::uniform_real_distribution<float> plain(-1.0f, 1.0f);
            for (int i = 0; i < 12; ++i)
                m[i] = mode == 0 ? specialFloat(random) : plain(random);
            if (mode == 1)
                m[random() % 12] = specialFloat(random);
            Vector scale(1.0f + plain(random), 1.0f + plain(random), 1.0f + plain(random));
            if (mode == 0 || mode == 3)
            {
                scale.x = specialFloat(random);
                if (random() % 2)
                    scale.z = specialFloat(random);
            }
            bool anyNan = std::isnan(static_cast<double>(scale.x)) || std::isnan(static_cast<double>(scale.y)) || std::isnan(static_cast<double>(scale.z));
            for (int i = 0; i < 12; ++i)
                anyNan = anyNan || std::isnan(static_cast<double>(m[i]));
            withNan += anyNan ? 1 : 0;

            FastAlters::setObjectWorkOn(false);
            FastAlters::setObjectWorkVerifying(false);
            const DpvsResult off = convert(transform, scale, object);
            FastAlters::setObjectWorkOn(true);
            const DpvsResult on = convert(transform, scale, object);
            FastAlters::setObjectWorkVerifying(true);
            const DpvsResult verified = convert(transform, scale, object);
            FastAlters::setObjectWorkVerifying(false);
            FastAlters::setObjectWorkOn(false);

            const bool same = std::memcmp(off.bits, on.bits, sizeof(off.bits)) == 0 && off.fatals == on.fatals &&
                              std::memcmp(off.bits, verified.bits, sizeof(off.bits)) == 0 && off.fatals == verified.fatals;
            CHECK(same);
            if (!same && TestHarness::failures() < 10)
                std::printf("  case %d differs (fatal texts off %u, on %u)\n", n, static_cast<unsigned>(off.fatals.size()), static_cast<unsigned>(on.fatals.size()));
            CHECK_EQ(off.fatals.empty(), !anyNan);
            fatalTexts += static_cast<int>(off.fatals.size());
            ++cases;
        }
        CHECK(FastAlters::getVerifyChecks() == 40000u);
        CHECK(FastAlters::getVerifyMismatches() == 0u);
        CHECK(withNan > 5000 && withNan < cases);
        std::printf("  %d cases (%d with a NaN, %d Fatal texts): identical matrices and Fatal texts; verification %llu checks, %llu mismatches\n", cases, withNan,
                    fatalTexts, static_cast<unsigned long long>(FastAlters::getVerifyChecks()), static_cast<unsigned long long>(FastAlters::getVerifyMismatches()));
        FastAlters::resetVerifyCounts();
    }

    // ---- the terrain ---------------------------------------------------------------------------------------------------------------------------------------------
    class TestCollaborators : public CPTA::Collaborators
    {
    public:
        virtual int getFrameNumber() const { return g_frame; }
        virtual DPVS::Object *createDpvsObject(void *) { return nullptr; }   // no dpvs.dll in a unit test
        virtual void destroyDpvsObject(DPVS::Object *) {}
        virtual bool createsFloraObjects() const { return false; }
        virtual void addChunkToWorld(CPTA::ClientChunk &) {}
        virtual void removeChunkFromWorld(CPTA::ClientChunk &) {}
    };
    TestCollaborators g_collaborators;

    struct World
    {
        TerrainObject *terrain = nullptr;
        CPTA *appearance = nullptr;
    };

    World makeWorld(ClientProceduralTerrainAppearanceTemplate *tpl)
    {
        World world;
        CPTA::Options options;   // no worker: the requests are built on this thread (setMultiThreadedCopy(false))
        world.terrain = new TerrainObject;
        world.appearance = new CPTA(tpl, &g_collaborators, options);
        world.terrain->setAppearance(world.appearance);
        return world;
    }

    // a level of detail pass around the camera; returns the number of chunks in the tree afterwards
    int levelOfDetail(World &world, Object &camera)
    {
        Volume frustum(0);   // no planes: everything is in view
        CPTA::LevelOfDetail::resetOptions();
        world.appearance->addReferenceObject(&camera);
        world.appearance->updateLevelOfDetail(nullptr, &camera, &frustum);
        world.appearance->removeReferenceObject(&camera);
        return world.appearance->getNumberOfChunks();
    }

    bool sameState(const TerrainObject::CacheState &a, const TerrainObject::CacheState &b)
    {
        return bitsOf(a.heightX) == bitsOf(b.heightX) && bitsOf(a.heightZ) == bitsOf(b.heightZ) && bitsOf(a.height) == bitsOf(b.height) &&
               bitsOf(a.normalX) == bitsOf(b.normalX) && bitsOf(a.normalZ) == bitsOf(b.normalZ) && bitsOf(a.normalHeight) == bitsOf(b.normalHeight) &&
               bitsOf(a.normal.x) == bitsOf(b.normal.x) && bitsOf(a.normal.y) == bitsOf(b.normal.y) && bitsOf(a.normal.z) == bitsOf(b.normal.z) &&
               bitsOf(a.waterX) == bitsOf(b.waterX) && bitsOf(a.waterZ) == bitsOf(b.waterZ) && bitsOf(a.waterHeight) == bitsOf(b.waterHeight);
    }

    struct Answer
    {
        bool found = false;
        uint32_t height = 0;
        uint32_t normal[3] = {};
    };

    Answer answer(bool found, float height, const Vector &normal)
    {
        Answer a;
        a.found = found;
        a.height = bitsOf(height);
        a.normal[0] = bitsOf(normal.x);
        a.normal[1] = bitsOf(normal.y);
        a.normal[2] = bitsOf(normal.z);
        return a;
    }

    bool sameAnswer(const Answer &a, const Answer &b)
    {
        return a.found == b.found && a.height == b.height && a.normal[0] == b.normal[0] && a.normal[1] == b.normal[1] && a.normal[2] == b.normal[2];
    }

    struct Creature
    {
        float x;
        float z;
        float speed;    // metres a frame along x (0: standing)
        FastAlters::TerrainHeightReuse reuse;
    };

    void setPrecision24(bool on)
    {
        unsigned int word = 0;
        swgTestControlfp(&word, on ? _PC_24 : _PC_53, _MCW_PC);
    }

    // one query of a creature through getHeightReusing, checked against the v1.0 getHeight from the same state of the same world (see the head of the file)
    struct QueryResult
    {
        bool same = true;
        bool sameState = true;
        bool cacheHit = false;
    };

    QueryResult checkedQuery(World &world, const Vector &position, FastAlters::TerrainHeightReuse &reuse, bool useCache)
    {
        QueryResult result;
        TerrainObject::setUseCache(useCache);
        const TerrainObject::CacheState before = world.terrain->getCacheState();
        float heightFast = -1.0f;
        Vector normalFast = Vector::unitY;
        FastAlters::setObjectWorkOn(true);
        const bool foundFast = world.terrain->getHeightReusing(position, heightFast, normalFast, reuse);
        FastAlters::setObjectWorkOn(false);
        const TerrainObject::CacheState afterFast = world.terrain->getCacheState();
        if (useCache && position.x == before.normalX && position.z == before.normalZ)
        {
            result.cacheHit = true;
            result.same = sameAnswer(answer(foundFast, heightFast, normalFast), answer(true, before.normalHeight, before.normal));
            result.sameState = sameState(before, afterFast);
            TerrainObject::setUseCache(true);
            return result;
        }
        TerrainObject::setUseCache(false);
        float heightV1 = -1.0f;
        Vector normalV1 = Vector::unitY;
        const bool foundV1 = world.terrain->getHeight(position, heightV1, normalV1);
        TerrainObject::setUseCache(true);
        const TerrainObject::CacheState afterV1 = world.terrain->getCacheState();
        result.same = sameAnswer(answer(foundFast, heightFast, normalFast), answer(foundV1, heightV1, normalV1));
        result.sameState = sameState(afterFast, afterV1);
        return result;
    }

    void testTerrainReuse(ClientProceduralTerrainAppearanceTemplate *tpl)
    {
        std::printf("-- TerrainObject::getHeightReusing against getHeight on terrain/naboo.trn\n");
        World world = makeWorld(tpl);
        CHECK(TerrainObject::getHeightReuser() == &CPTA::reuseHeight);

        Object camera;
        const float startX = -4857.4f, startZ = 4160.9f;   // Theed
        std::mt19937 random(35012);
        std::vector<Creature> creatures;
        for (int i = 0; i < 48; ++i)
        {
            Creature c;
            c.x = startX + static_cast<float>(static_cast<int>(random() % 160)) - 80.0f + static_cast<float>(random() % 1000) / 1000.0f;
            c.z = startZ + static_cast<float>(static_cast<int>(random() % 160)) - 80.0f + static_cast<float>(random() % 1000) / 1000.0f;
            c.speed = (i % 4 == 0) ? 0.07f : 0.0f;                         // a quarter walk
            if (i % 12 == 5)
                c.x = std::floor(c.x / 8.0f) * 8.0f;                       // on a chunk border (8 m chunks; every border of the larger sizes too)
            if (i == 47)
                c.x = 8193.0f;                                             // outside the map: no chunk
            creatures.push_back(c);
        }

        int queries = 0, mismatches = 0, stateMismatches = 0, chunkChanges = 0, otherQueries = 0, cacheHits = 0;
        const uint64_t reusedBefore = FastAlters::getWorkCount(FastAlters::WC_groundReused), computedBefore = FastAlters::getWorkCount(FastAlters::WC_groundComputed);
        FastAlters::setCounting(true);
        FastAlters::resetVerifyCounts();
        int lastChunks = -1;
        for (int frame = 0; frame < 200; ++frame)
        {
            ++g_frame;
            if (frame == 100)
                setPrecision24(true);                                      // the retail precision: every record must be computed again
            FastAlters::setObjectWorkVerifying(frame % 3 == 0);
            const bool useCache = (frame / 25) % 2 == 0;                   // phases with the terrain object's single entry cache on and off
            // the camera walks a circle of 60 m in 200 frames, every 4th frame a level of detail pass
            if (frame % 4 == 0)
            {
                const double angle = 6.283185307179586 * frame / 200.0;
                Vector ground(startX + static_cast<float>(60.0 * std::cos(angle)), 0.0f, startZ + static_cast<float>(60.0 * std::sin(angle)));
                ground.y = world.appearance->generateHeight_expensive(Vector2d(ground.x, ground.z)) + 1.6f;
                camera.setPosition_p(ground);
                const int chunks = levelOfDetail(world, camera);
                if (chunks != lastChunks)
                    ++chunkChanges;
                lastChunks = chunks;
            }
            for (size_t i = 0; i < creatures.size(); ++i)
            {
                Creature &c = creatures[i];
                c.x += c.speed;
                const Vector position(c.x, 25.0f, c.z);
                // now and then the creature asks twice in a row (the terrain object's cache then holds its x / z)
                for (int repeat = 0; repeat < ((i % 5 == 1) ? 2 : 1); ++repeat)
                {
                    const QueryResult r = checkedQuery(world, position, c.reuse, useCache);
                    ++queries;
                    cacheHits += r.cacheHit ? 1 : 0;
                    if (!r.same && ++mismatches < 6)
                        std::printf("  frame %d creature %u: the answers differ (cache %d, hit %d)\n", frame, static_cast<unsigned>(i), useCache ? 1 : 0, r.cacheHit ? 1 : 0);
                    if (!r.sameState && ++stateMismatches < 6)
                        std::printf("  frame %d creature %u: the cache states differ\n", frame, static_cast<unsigned>(i));
                }
                // another caller in between (the player's controller, a particle, a footprint): a position of its own, or the creature's
                if (i % 7 == 3)
                {
                    const Vector other = (frame % 2) ? position : Vector(c.x + 3.25f, 0.0f, c.z - 1.5f);
                    float h = 0.0f;
                    Vector n = Vector::unitY;
                    TerrainObject::setUseCache(useCache);
                    world.terrain->getHeight(other, h, n);
                    TerrainObject::setUseCache(true);
                    ++otherQueries;
                }
            }
        }
        setPrecision24(false);
        TerrainObject::setUseCache(true);
        FastAlters::setObjectWorkVerifying(false);
        FastAlters::setCounting(false);
        const uint64_t reused = FastAlters::getWorkCount(FastAlters::WC_groundReused) - reusedBefore;
        const uint64_t computed = FastAlters::getWorkCount(FastAlters::WC_groundComputed) - computedBefore;
        std::printf("  %d creature queries (%d answered by the terrain object's cache), %d other queries, %d chunk count changes: %d answer mismatches, %d cache state "
                    "mismatches; the chunk answer reused %llu times, computed %llu times; verification %llu checks, %llu mismatches\n", queries, cacheHits, otherQueries,
                    chunkChanges, mismatches, stateMismatches, static_cast<unsigned long long>(reused), static_cast<unsigned long long>(computed),
                    static_cast<unsigned long long>(FastAlters::getVerifyChecks()), static_cast<unsigned long long>(FastAlters::getVerifyMismatches()));
        CHECK_EQ(mismatches, 0);
        CHECK_EQ(stateMismatches, 0);
        CHECK(cacheHits > 100);                                           // the single entry cache's path was taken
        CHECK(chunkChanges >= 2);                                         // the level of detail really changed the tree
        CHECK(reused > static_cast<uint64_t>(queries) / 3);               // most standing creatures' answers came from their records
        CHECK(computed > 48u * 3u);                                       // ... and the records were computed again after changes (first queries, walkers, precision)
        CHECK(FastAlters::getVerifyChecks() > 1000u);
        CHECK(FastAlters::getVerifyMismatches() == 0u);
        FastAlters::resetVerifyCounts();

        // 3. the reuser answers for the newest appearance only
        World newer = makeWorld(tpl);
        {
            float h1 = 0.0f, h2 = 0.0f, h3 = 0.0f;
            Vector n1 = Vector::unitY, n2 = Vector::unitY, n3 = Vector::unitY;
            FastAlters::TerrainHeightReuse record;
            const Vector p(startX + 0.37f, 0.0f, startZ - 0.61f);
            const uint64_t before = FastAlters::getWorkCount(FastAlters::WC_groundComputed) + FastAlters::getWorkCount(FastAlters::WC_groundReused);
            FastAlters::setCounting(true);
            // the older appearance: its own virtual (no record written, nothing counted)
            const bool a = CPTA::reuseHeight(*world.appearance, p, h1, n1, record);
            CHECK(a);
            CHECK(record.chunk == nullptr && record.stamp == 0u);
            // the newest has no chunks yet: no answer, no record
            CHECK(!CPTA::reuseHeight(*newer.appearance, p, h3, n3, record));
            CHECK(record.chunk == nullptr);
            delete newer.terrain;                                          // the newest goes: nobody answers from a record
            const bool b = CPTA::reuseHeight(*world.appearance, p, h2, n2, record);
            CHECK(record.chunk == nullptr && record.stamp == 0u);
            CHECK(FastAlters::getWorkCount(FastAlters::WC_groundComputed) + FastAlters::getWorkCount(FastAlters::WC_groundReused) == before);
            FastAlters::setCounting(false);
            CHECK(a == b && sameAnswer(answer(a, h1, n1), answer(b, h2, n2)));
        }
        delete world.terrain;
        std::printf("  the reuser answers through the newest appearance only; a destroyed appearance is forgotten\n");
    }

    void fatalToStdout(const char *text)
    {
        std::printf("FATAL: %s\n", text);
        std::fflush(stdout);
        std::exit(2);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    try
    {
        FoundationDebug::setFatalHook(&recordFatal);
        testDpvsMatrix();
        FoundationDebug::setFatalHook(&fatalToStdout);

        ConfigSharedTerrain::resetToDefaults();
        ConfigFile config;
        config.loadString("[ClientTerrain]\n", "", "w35_01_object_work_test");
        ConfigClientTerrain::install(config);
        CPTA::setMultiThreadedCopy(false);                                 // the requests are built in the level of detail pass (no worker)
        std::vector<uint8_t> bytes;
        if (!g_install.load(ClientInstall::defaultDir()) || !g_install.vfs.open("terrain/naboo.trn", bytes))
            std::printf("-- the terrain parts are skipped: no client install / terrain/naboo.trn at %s\n", ClientInstall::defaultDir().c_str());
        else
        {
            ClientProceduralTerrainAppearanceTemplate *tpl = new ClientProceduralTerrainAppearanceTemplate("terrain/naboo.trn", bytes);
            tpl->incrementReference();
            CHECK(tpl->isTerrainLoaded());
            testTerrainReuse(tpl);
        }
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("w35_01_object_work_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
