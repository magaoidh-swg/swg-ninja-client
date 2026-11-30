// w18_04_wiring_test.cpp -- the remaining world pieces, through the same functions the application calls (SetupClientGame::bindWiringSeams, SwgCuiCoreBindings::install,
// the GroundSceneReceiver fed with Core3's byte layouts).  Expectations come from the behaviour of the original client and from Core3's packets.
//   1. LayerProperty / ClientObject::setLayer: the property and the notification are added once, a new layer deletes the old one, the object deletes the last
//   2. the terrain modification notification end to end (with the production helper hooks): a layer on an object is added to the terrain, moved to the
//      object, turned to its heading and levelled with the height the terrain gives, the generator is prepared and the old / new extent is invalidated
//   3. GroundSceneReceiver (CmdSceneReady, CreateClientPathMessage, DestroyClientPathMessage, IsFlattenedTheaterMessage) with Core3's bytes
//   4. SetupClientGame::bindWiringSeams -> WorldRemaindersBindings: the banner / flag controllers and the wind they read, the flora clearing notification
//   5. ClearNonCollidableFloraNotification on a terrain object whose appearance records its calls
//   6. the CuiManager update steps are bound by SwgCuiCoreBindings::install
//   7. the load stage flags are CuiLoadingManager's, CuiLoadingStages names them
//   8. the statics GroundScene keeps for the end of loading (hooks, the hyperspace flag)
#include "TestHarness.h"
#include "CrashTrace.h"

#include "Archive.h"
#include "ByteStream.h"
#include "ClearNonCollidableFloraNotification.h"
#include "ClientDataFileExternals.h"
#include "ClientEffectMessages.h"
#include "ClientInstall.h"
#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "CreatureBuildingExternals.h"
#include "CuiLoadingManager.h"
#include "CuiManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetworkMessage.h"
#include "GroundScene.h"
#include "GroundSceneReceiver.h"
#include "IntangibleObject.h"
#include "LayerProperty.h"
#include "LoginMessages.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "ConfigSharedTerrain.h"
#include "Vector2d.h"
#include "SetupClientGame.h"
#include "SwgCuiCoreBindings.h"
#include "SwgCuiLoadingGround.h"
#include "TerrainAppearance.h"
#include "TerrainModificationLayer.h"
#include "TerrainObject.h"
#include "Transform.h"
#include "WeatherManager.h"
#include "WindControllers.h"
#include "WorldRemaindersBindings.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    std::vector<std::string> g_log;
    std::string joined()
    {
        std::string s;
        for (size_t i = 0; i < g_log.size(); ++i)
        {
            if (i) s += " ";
            s += g_log[i];
        }
        return s;
    }

    // ---- Core3's byte layout (BaseMessage::insertShort / insertInt / insertLong / insertFloat: little endian) -----------------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertFloat(float f) { uint32_t v; std::memcpy(&v, &f, 4); insertInt(v); }
        Archive::ByteStream stream() const { return Archive::ByteStream(b.data(), b.size()); }
    };

    // ---- 1. LayerProperty --------------------------------------------------------------------------------------------------------------------------------
    int g_deletedLayers = 0;
    class CountingLayer : public TerrainLayerBase
    {
    public:
        virtual ~CountingLayer() { ++g_deletedLayers; }
    };

    class CountingNotification : public ObjectNotification
    {
    public:
        CountingNotification() : adds(0), removes(0) {}
        virtual void addToWorld(Object &) const { ++adds; }
        virtual void removeFromWorld(Object &) const { ++removes; }
        mutable int adds, removes;
    };
    CountingNotification g_countingNotification;

    void testLayerProperty()
    {
        std::printf("-- LayerProperty / ClientObject::setLayer\n");
        CHECK_EQ(static_cast<unsigned>(LayerProperty::getClassPropertyId()), 0x78e8a2d2u);
        ClientObjectExternals::hooks().getTerrainModificationNotification = []() -> const ObjectNotification * { return &g_countingNotification; };
        ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/test/shared_unit.iff");
        ClientObject *object = new ClientObject(objectTemplate);
        CHECK(object->getLayer() == nullptr);
        CHECK(object->getProperty(LayerProperty::getClassPropertyId()) == nullptr);
        g_deletedLayers = 0;
        CountingLayer *first = new CountingLayer;
        object->setLayer(first);
        CHECK(object->getLayer() == first);
        CHECK(object->getProperty(LayerProperty::getClassPropertyId()) != nullptr);
        // the notification came with the property: entering the world reaches it
        object->addToWorld();
        CHECK_EQ(g_countingNotification.adds, 1);
        // a second layer: the old one is deleted, the property and the notification stay (not added twice)
        CountingLayer *second = new CountingLayer;
        object->setLayer(second);
        CHECK(object->getLayer() == second);
        CHECK_EQ(g_deletedLayers, 1);
        object->removeFromWorld();
        CHECK_EQ(g_countingNotification.removes, 1);
        object->addToWorld();
        CHECK_EQ(g_countingNotification.adds, 2);                 // one notification, not two
        object->removeFromWorld();
        delete object;
        CHECK_EQ(g_deletedLayers, 2);                             // the property's destructor deletes the last layer
        delete objectTemplate;
        ClientObjectExternals::resetHooks();
    }

    // ---- 2. the notification pipeline ----------------------------------------------------------------------------------------------------------------------
    int g_fakeTerrain = 0;
    float g_heightAnswer = 0.0f;
    float g_heightAtX = 0.0f, g_heightAtZ = 0.0f;
    std::vector<Rectangle2d> g_invalidated;
    void tAdd(void *terrain, void *layer) { g_log.push_back(std::string("addLayer") + (terrain == &g_fakeTerrain ? "" : "?") + (layer ? "L" : "0")); }
    void tRemove(void *terrain, void *layer) { g_log.push_back(std::string("removeLayer") + (terrain == &g_fakeTerrain ? "" : "?") + (layer ? "L" : "0")); }
    float tHeight(void *, const Vector2d &position) { g_heightAtX = position.x; g_heightAtZ = position.y; g_log.push_back("generateHeight"); return g_heightAnswer; }
    void tPrepare(void *) { g_log.push_back("prepare"); }
    void tInvalidate(void *, const Rectangle2d &extent) { g_log.push_back("invalidate"); g_invalidated.push_back(extent); }

    void testNotificationPipeline(ClientInstall &install)
    {
        std::printf("-- ClientObjectTerrainModificationNotification with the production helper hooks\n");
        WorldRemaindersBindings::install();
        ClientObjectTerrainModificationNotification::TerrainHooks &h = ClientObjectTerrainModificationNotification::terrainHooks();
        h.addLayer = &tAdd;                     // the appearance level is recorded; the layer level (extent, helper) stays the production code
        h.removeLayer = &tRemove;
        h.generateHeightExpensive = &tHeight;
        h.prepareGenerator = &tPrepare;
        h.invalidateRegion = &tInvalidate;
        ClientObjectTerrainModificationNotification::setTerrainAppearance(&g_fakeTerrain);

        std::vector<uint8_t> bytes;
        CHECK(install.vfs.open("terrain/mun_tato_hotel_s01.lay", bytes));
        std::string error;
        TerrainModificationLayer *layer = TerrainModificationLayer::import(bytes, &error);
        CHECK(layer != nullptr);
        if (!layer)
            return;

        ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/test/shared_unit.iff");
        ClientObject *object = new ClientObject(objectTemplate);
        object->setLayer(layer);                                                  // property + the production notification (bound by WorldRemaindersBindings::install)
        object->setPosition_p(Vector(1234.5f, 6.0f, -987.25f));
        object->yaw_o(0.5f);
        g_heightAnswer = 11.75f;
        g_log.clear();
        g_invalidated.clear();
        const int before = ClientObjectTerrainModificationNotification::getNumberOfInstances();
        object->addToWorld();                                                     // addLayer, updateTerrain(false, true)
        CHECK_EQ(ClientObjectTerrainModificationNotification::getNumberOfInstances(), before + 1);
        CHECK(joined() == "addLayerL generateHeight prepare invalidate");
        CHECK(g_heightAtX == 1234.5f && g_heightAtZ == -987.25f);                 // the object's world x and z
        swg::terrain::Layer &data = layer->getLayer();
        CHECK(!data.boundaries.empty() && !data.affectors.empty());
        if (data.boundaries.empty() || data.affectors.empty())
            return;
        const swg::terrain::Boundary &outer = data.boundaries[0];
        CHECK(outer.kind == swg::terrain::Boundary::Rectangle);
        CHECK(outer.rotated);
        CHECK(outer.xform.tx == 1234.5f && outer.xform.ty == -987.25f);
        CHECK(std::fabs(std::fabs(outer.xform.m00) - std::cos(0.5f)) < 1e-6f);    // the heading of the object, 0.5 radians
        CHECK(std::fabs(std::fabs(outer.xform.m01) - std::sin(0.5f)) < 1e-6f);
        CHECK(data.affectors[0].kind == swg::terrain::Affector::HeightConstant);
        CHECK(data.affectors[0].height == 11.75f);                                // setHeight(layer, generateHeight_expensive(position))
        CHECK(data.modificationHeight == 11.75f);
        CHECK(data.useExtent);
        CHECK_EQ(static_cast<int>(g_invalidated.size()), 1);                      // addToWorld: only the NEW extent
        if (g_invalidated.size() == 1)
        {
            const float r = std::sqrt(40.0f * 40.0f + 40.0f * 40.0f);             // the circle through the corners of the 80 x 80 rectangle
            CHECK(std::fabs(g_invalidated[0].x0 - (1234.5f - r)) < 1e-2f && std::fabs(g_invalidated[0].x1 - (1234.5f + r)) < 1e-2f);
            CHECK(std::fabs(g_invalidated[0].y0 - (-987.25f - r)) < 1e-2f && std::fabs(g_invalidated[0].y1 - (-987.25f + r)) < 1e-2f);
        }

        // a move: updateTerrain(true, true) -- the old extent and the new one
        g_log.clear();
        g_invalidated.clear();
        g_heightAnswer = 3.5f;
        object->setPosition_p(Vector(1300.0f, 6.0f, -900.0f));
        CHECK(joined() == "generateHeight prepare invalidate invalidate");
        CHECK(data.boundaries[0].xform.tx == 1300.0f && data.affectors[0].height == 3.5f);
        CHECK_EQ(static_cast<int>(g_invalidated.size()), 2);

        // leaving the world: removeLayer, updateTerrain(true, false) -- the old extent only
        g_log.clear();
        g_invalidated.clear();
        object->removeFromWorld();
        CHECK(joined() == "removeLayerL generateHeight prepare invalidate");
        CHECK_EQ(ClientObjectTerrainModificationNotification::getNumberOfInstances(), before);
        CHECK_EQ(static_cast<int>(g_invalidated.size()), 1);

        // the terrain is gone (scene teardown): nothing is reached, nothing crashes
        ClientObjectTerrainModificationNotification::setTerrainAppearance(nullptr);
        g_log.clear();
        object->addToWorld();
        object->removeFromWorld();
        CHECK(g_log.empty());
        ClientObjectTerrainModificationNotification::resetTerrainHooks();
        ClientObjectExternals::resetHooks();
        delete object;
        delete objectTemplate;
    }

    // ---- 2b. the whole production chain on a real ProceduralTerrainAppearance (naboo) --------------------------------------------------------------------------
    // a concrete appearance without chunks: the generator behind generateHeight_expensive is the template's, which is what the layers change
    class BareTerrain : public ProceduralTerrainAppearance
    {
    public:
        explicit BareTerrain(const ProceduralTerrainAppearanceTemplate *t) : ProceduralTerrainAppearance(t) {}
        virtual ~BareTerrain() {}
        virtual float alter(float time) { return alterBase(time); }
        virtual int getNumberOfChunks() const { return 0; }
        virtual const Chunk *findChunk(int, int, int) const { return nullptr; }
        virtual const Chunk *findFirstRenderableChunk(int, int) const { return nullptr; }
        virtual void addChunk(Chunk *, int) {}
        virtual void createChunk(int, int, int, unsigned) {}
        virtual void removeUnnecessaryChunk() {}
    };

    void testRealTerrainChain(ClientInstall &install)
    {
        std::printf("-- the production chain: an object with poi_small.lay enters a naboo ProceduralTerrainAppearance (through to the TerrainGenerator)\n");
        std::vector<uint8_t> trn;
        CHECK(install.vfs.open("terrain/naboo.trn", trn));
        std::string error;
        std::unique_ptr<ProceduralTerrainAppearanceTemplate> tpl(ProceduralTerrainAppearanceTemplate::create("terrain/naboo.trn", trn, &error));
        CHECK(static_cast<bool>(tpl));
        if (!tpl)
            return;
        tpl->incrementReference();         // an appearance releases the template it was built from; keep the test's own reference
        {
            BareTerrain terrain(tpl.get());
            WorldRemaindersBindings::setFiles(&install.vfs);
            WorldRemaindersBindings::install();                                  // every hook is the production one now
            ClientObjectTerrainModificationNotification::setTerrainAppearance(&terrain);

            // a place on a slope: the ring of 10 m around it differs by more than a metre
            auto natural = [&](float x, float z) { return terrain.generateHeight_expensive(Vector2d(x, z)); };
            float px = 0.0f, pz = 0.0f;
            bool found = false;
            for (int i = 0; i < 400 && !found; ++i)
            {
                const float x = -3000.0f + 37.0f * static_cast<float>(i % 80), z = 2000.0f + 53.0f * static_cast<float>(i / 80);
                float lo = natural(x, z), hi = lo;
                for (int k = 0; k < 8; ++k)
                {
                    const float a = 0.785398163f * static_cast<float>(k);
                    const float h = natural(x + 10.0f * std::cos(a), z + 10.0f * std::sin(a));
                    lo = std::min(lo, h);
                    hi = std::max(hi, h);
                }
                if (hi - lo > 1.0f)
                {
                    px = x;
                    pz = z;
                    found = true;
                }
            }
            CHECK(found);
            if (found)
            {
                const float ring[4][2] = {{0.0f, 0.0f}, {10.0f, 0.0f}, {0.0f, -10.0f}, {-7.0f, 7.0f}};      // inside the flat inner radius (12.6)
                const float away[2][2] = {{20.0f, 0.0f}, {0.0f, 30.0f}};                                   // outside the radius of 16
                float before[4], beforeAway[2];
                for (int i = 0; i < 4; ++i) before[i] = natural(px + ring[i][0], pz + ring[i][1]);
                for (int i = 0; i < 2; ++i) beforeAway[i] = natural(px + away[i][0], pz + away[i][1]);
                // the ground at the place the object will be moved to
                float beforeNew[4];
                for (int i = 0; i < 4; ++i) beforeNew[i] = natural(px + 60.0f + ring[i][0], pz + ring[i][1]);

                ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/test/shared_unit.iff");
                ClientObject *object = new ClientObject(objectTemplate);
                std::vector<uint8_t> lay;
                CHECK(install.vfs.open("terrain/poi_small.lay", lay));
                object->setLayer(TerrainModificationLayer::import(lay, &error));
                object->setPosition_p(Vector(px, 0.0f, pz));
                object->addToWorld();
                // the layer was levelled with the ground height at its position (taken before it took part: right after addLayer, Layer not prepared yet)
                for (int i = 0; i < 4; ++i)
                    CHECK(natural(px + ring[i][0], pz + ring[i][1]) == before[0]);
                for (int i = 0; i < 2; ++i)
                    CHECK(natural(px + away[i][0], pz + away[i][1]) == beforeAway[i]);
                CHECK(before[1] != before[0] || before[2] != before[0]);           // the ground was not flat before

                // the object moves 60 m (updateTerrain(true, true)): the layer follows, the old place gets its ground back.  The layer's extent is calculated before the
                // boundaries move, so the ground height asked for at the new place is the natural one: the layer's cached extent no longer
                // covers the new place; the layer is levelled with the ground it finds there
                const float nx = px + 60.0f, nz = pz;
                object->setPosition_p(Vector(nx, 0.0f, nz));
                for (int i = 0; i < 4; ++i)
                    CHECK(natural(px + ring[i][0], pz + ring[i][1]) == before[i]);
                for (int i = 0; i < 4; ++i)
                    CHECK(natural(nx + ring[i][0], nz + ring[i][1]) == beforeNew[0]);

                object->removeFromWorld();
                for (int i = 0; i < 4; ++i)
                    CHECK(natural(nx + ring[i][0], nz + ring[i][1]) == beforeNew[i]);       // the ground at the new place has its relief again
                delete object;
                delete objectTemplate;
            }
            ClientObjectTerrainModificationNotification::setTerrainAppearance(nullptr);
        }
        CHECK_EQ(tpl->getGenerator().getNumberOfRuntimeLayers(), 0u);                   // removeFromWorld took the layer out

        // the teardown order (~GroundScene: the terrain pointer is cleared and the terrain destroyed, THEN ClientWorld::remove takes the objects out of the world):
        // the object's removeFromWorld no longer reaches the terrain, so the appearance takes the layers it added out of the template's generator when it dies -- the template is
        // shared (and kept by the timed template cache), the layer dies with its object
        {
            ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/test/shared_unit.iff");
            ClientObject *object = new ClientObject(objectTemplate);
            std::unique_ptr<BareTerrain> terrain(new BareTerrain(tpl.get()));
            ClientObjectTerrainModificationNotification::setTerrainAppearance(terrain.get());
            std::vector<uint8_t> lay;
            CHECK(install.vfs.open("terrain/poi_small.lay", lay));
            object->setLayer(TerrainModificationLayer::import(lay, &error));
            object->setPosition_p(Vector(100.0f, 0.0f, 100.0f));
            object->addToWorld();
            CHECK_EQ(tpl->getGenerator().getNumberOfRuntimeLayers(), 1u);
            ClientObjectTerrainModificationNotification::setTerrainAppearance(nullptr);   // ~GroundScene, before TerrainWiring::destroyTerrainObject
            terrain.reset();
            CHECK_EQ(tpl->getGenerator().getNumberOfRuntimeLayers(), 0u);
            object->removeFromWorld();                                                     // ClientWorld::remove: the notification has no terrain to reach
            delete object;                                                                 // the layer dies with the LayerProperty
            delete objectTemplate;
            CHECK_EQ(tpl->getGenerator().getNumberOfRuntimeLayers(), 0u);
        }
    }

    // ---- 3. the receiver ----------------------------------------------------------------------------------------------------------------------------------
    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    void testReceiver(ClientInstall &install)
    {
        std::printf("-- GroundSceneReceiver: CmdSceneReady, the client path, IsFlattenedTheaterMessage (Core3's bytes)\n");
        // the names are the crcs Core3 writes
        CHECK_EQ(GameNetworkMessage::calculateType("CmdSceneReady"), 0x43FD1C22u);
        CHECK_EQ(GameNetworkMessage::calculateType("CreateClientPathMessage"), 0x71957628u);
        CHECK_EQ(GameNetworkMessage::calculateType("DestroyClientPathMessage"), 0xA75E85EBu);
        CHECK_EQ(GameNetworkMessage::calculateType("IsFlattenedTheaterMessage"), 0x4EB0B06Au);

        int sceneReady = 0, destroyed = 0;
        std::vector<std::vector<Vector> > created;
        GroundSceneReceiver::SceneBranches branches;
        branches.serverSceneReady = [&]() { ++sceneReady; };
        branches.createClientPath = [&](const std::vector<Vector> &points) { created.push_back(points); };
        branches.destroyClientPath = [&]() { ++destroyed; };
        GroundSceneReceiver receiver(std::function<void(int)>(), std::function<void(const std::string &)>(), branches);

        {   // Core3 CmdSceneReady: short 2, int 0x43FD1C22
            Core3Packet p;
            p.insertShort(0x02);
            p.insertInt(0x43FD1C22u);
            Archive::ByteStream bs = p.stream();
            Archive::ReadIterator ri = bs.begin();
            emitGame(CmdSceneReady(ri));
            CHECK_EQ(sceneReady, 1);
        }
        {   // Core3 CreateClientPathMessage: short 5, int 0x71957628, int count, then x, z (height), y floats per coordinate
            Core3Packet p;
            p.insertShort(0x05);
            p.insertInt(0x71957628u);
            p.insertInt(3);
            const float pts[3][3] = {{1.0f, 2.0f, 3.0f}, {4.5f, 5.5f, 6.5f}, {-7.0f, 8.0f, -9.25f}};
            for (const auto &pt : pts) { p.insertFloat(pt[0]); p.insertFloat(pt[1]); p.insertFloat(pt[2]); }
            Archive::ByteStream bs = p.stream();
            Archive::ReadIterator ri = bs.begin();
            emitGame(CreateClientPathMessage(ri));
            CHECK_EQ(static_cast<int>(created.size()), 1);
            if (created.size() == 1 && created[0].size() == 3)
            {
                CHECK(created[0][0].x == 1.0f && created[0][0].y == 2.0f && created[0][0].z == 3.0f);
                CHECK(created[0][1].x == 4.5f && created[0][1].y == 5.5f && created[0][1].z == 6.5f);
                CHECK(created[0][2].x == -7.0f && created[0][2].y == 8.0f && created[0][2].z == -9.25f);
            }
            else
                CHECK(false);
        }
        {   // Core3 DestroyClientPathMessage: short 1, int 0xA75E85EB
            Core3Packet p;
            p.insertShort(0x01);
            p.insertInt(0xA75E85EBu);
            Archive::ByteStream bs = p.stream();
            Archive::ReadIterator ri = bs.begin();
            emitGame(DestroyClientPathMessage(ri));
            CHECK_EQ(destroyed, 1);
        }
        {   // Core3 IsFlattenedTheaterMessage: short 3, int 0x4EB0B06A, long id, byte flag.  The target is an IntangibleObject; its layer comes from findTerrainLayer
            WorldRemaindersBindings::setFiles(&install.vfs);
            WorldRemaindersBindings::install();
            ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/intangible/test/shared_theater.iff");
            IntangibleObject *theater = new IntangibleObject(objectTemplate);
            const NetworkId id(0x1122334455667788LL);
            theater->setNetworkId(id);
            NetworkIdManager::addObject(*theater);
            CHECK(NetworkIdManager::getObjectById(id) == theater);

            auto flattened = [&](uint64_t objectId, bool flag) {
                Core3Packet p;
                p.insertShort(0x03);
                p.insertInt(0x4EB0B06Au);
                p.insertLong(objectId);
                p.insertByte(flag ? 1 : 0);
                Archive::ByteStream bs = p.stream();
                Archive::ReadIterator ri = bs.begin();
                emitGame(GenericValueTypeMessage<std::pair<NetworkId, bool> >("IsFlattenedTheaterMessage", ri));
            };
            flattened(0x1122334455667788ull, false);                                          // flag false: nothing happens
            CHECK(theater->getLayer() == nullptr);
            flattened(0x0badf00d0badf00dull, true);                                           // unknown id: nothing, no crash
            CHECK(theater->getLayer() == nullptr);
            flattened(0x1122334455667788ull, true);                                           // flag true: terrain/poi_small.lay
            TerrainModificationLayer *layer = dynamic_cast<TerrainModificationLayer *>(theater->getLayer());
            CHECK(layer != nullptr);
            if (layer)
            {
                CHECK_EQ(static_cast<int>(layer->getLayer().boundaries.size()), 1);
                if (!layer->getLayer().boundaries.empty())
                    CHECK(layer->getLayer().boundaries[0].radius == 16.0f);                   // poi_small.lay: a circle of 16 m
            }
            NetworkIdManager::removeObject(*theater);
            delete theater;
            delete objectTemplate;
            ClientObjectExternals::resetHooks();
        }
    }

    // ---- 4. the bindings -----------------------------------------------------------------------------------------------------------------------------------
    void testBindings()
    {
        std::printf("-- SetupClientGame::bindWiringSeams -> WorldRemaindersBindings: banners, flags, wind, flora clearing\n");
        ClientDataFileExternals::Hooks &d = ClientDataFileExternals::hooks();
        d.createFlagController = nullptr;
        d.createBannerController = nullptr;
        d.getClearNonCollidableFloraNotification = nullptr;
        SetupClientGame::bindWiringSeams();
        CHECK(WorldRemaindersBindings::isInstalled());
        Object *owner = new Object;
        Controller *flag = d.createFlagController(*owner, 1.5f, 2.5f);
        FlagController *f = dynamic_cast<FlagController *>(flag);
        CHECK(f != nullptr && f->getWindScale() == 1.5f && f->getSpeedLimit() == 2.5f && flag->getOwner() == owner);
        Controller *banner = d.createBannerController(*owner, 1.0f, 0.5f, 4.0f);
        BannerController *b = dynamic_cast<BannerController *>(banner);
        CHECK(b != nullptr && b->getWindScale() == 1.0f && b->getAngleScale() == 0.5f && b->getSpeedLimit() == 4.0f);
        CHECK(d.getClearNonCollidableFloraNotification() == &ClearNonCollidableFloraNotification::getInstance());
        delete flag;
        delete banner;
        delete owner;

        // the wind: direction * scale
        WeatherManager::reset();
        WeatherManager::setWindScale(2.0f);
        WeatherManager::setNormalizedWindVelocity_w(Vector(0.6f, 0.0f, 0.8f));
        const Vector wind = ClientWind::getVelocity();
        CHECK(wind.x == 0.6f * 2.0f && wind.y == 0.0f && wind.z == 0.8f * 2.0f);
        WeatherManager::reset();
    }

    // ---- 5. ClearNonCollidableFloraNotification ------------------------------------------------------------------------------------------------------------
    class RecordingTerrain : public TerrainAppearance
    {
    public:
        RecordingTerrain() : TerrainAppearance(nullptr) {}
        virtual void addClearNonCollidableFloraObject(const Object *, const ClearFloraEntryList &list) { g_log.push_back("add" + std::to_string(list.size())); }
        virtual void removeClearNonCollidableFloraObject(const Object *) { g_log.push_back("remove"); }
    };

    void testClearFlora()
    {
        std::printf("-- ClearNonCollidableFloraNotification\n");
        ClearNonCollidableFloraNotification &n = ClearNonCollidableFloraNotification::getInstance();
        ClientObjectTemplate *objectTemplate = new ClientObjectTemplate("object/test/shared_unit.iff");
        ClientObject *object = new ClientObject(objectTemplate);
        // without a terrain object nothing happens
        g_log.clear();
        n.addToWorld(*object);
        n.removeFromWorld(*object);
        CHECK(n.positionChanged(*object, false, Vector::zero));
        CHECK(g_log.empty());
        TerrainObject *terrain = new TerrainObject;
        terrain->setAppearance(new RecordingTerrain);
        g_log.clear();
        n.addToWorld(*object);                                  // a template without client data: no entries, nothing is added
        CHECK(g_log.empty());
        n.removeFromWorld(*object);
        CHECK(joined() == "remove");
        g_log.clear();
        CHECK(n.positionChanged(*object, false, Vector::zero));                  // removeFromWorld, then addToWorld, true
        CHECK(joined() == "remove");
        g_log.clear();
        CHECK(n.positionAndRotationChanged(*object, false, Vector::zero));
        CHECK(joined() == "remove");
        delete terrain;
        delete object;
        delete objectTemplate;
    }

    // ---- 6. the CuiManager update steps ----------------------------------------------------------------------------------------------------------------------
    void testUpdateSteps()
    {
        std::printf("-- CuiManager update steps (SwgCuiCoreBindings::install)\n");
        CuiManager::clearUpdateSteps();
        CHECK(CuiManager::getUpdateStep(0x89a4c0) == nullptr);
        CHECK(CuiManager::getUpdateStep(0x916290) == nullptr);
        CHECK(CuiManager::getUpdateStep(0x4ad440) == nullptr);
        SwgCuiCoreBindings::install();
        CHECK(CuiManager::getUpdateStep(0x89a4c0) != nullptr);                 // CuiLoginManager::update
        CHECK(CuiManager::getUpdateStep(0x916290) != nullptr);                 // CuiConsoleHelper::update
        CHECK(CuiManager::getUpdateStep(0x4ad440) != nullptr);                 // ClientRegionManager::update
        CHECK(!CuiManager::setUpdateStep(0x123456, nullptr));                  // an address the original has no step at
        CuiManager::clearUpdateSteps();
    }

    // ---- 7. the load stage flags ---------------------------------------------------------------------------------------------------------------------------------
    void testLoadStages()
    {
        std::printf("-- the load stage flags\n");
        for (int i = 0; i < CuiLoadingManager::LS_count; ++i)
            CuiLoadingManager::setLoadStage(static_cast<CuiLoadingManager::LoadStage>(i), false);
        CuiLoadingManager::setLoadStage(CuiLoadingManager::LS_terrainGenerated, true);
        CHECK(CuiLoadingStages::get(CuiLoadingStages::TerrainGenerated));
        CHECK(!CuiLoadingStages::get(CuiLoadingStages::ServerObjects));
        CuiLoadingStages::set(CuiLoadingStages::PlayerReady, true);
        CHECK(CuiLoadingManager::getLoadStage(CuiLoadingManager::LS_playerReady));
        CuiLoadingStages::set(CuiLoadingStages::FileCaching, true);
        CuiLoadingStages::set(CuiLoadingStages::WorldLoaded, true);
        CuiLoadingStages::set(CuiLoadingStages::ServerObjects, true);
        for (int i = 0; i < CuiLoadingManager::LS_count; ++i)
            CHECK(CuiLoadingManager::getLoadStage(static_cast<CuiLoadingManager::LoadStage>(i)));
        for (int i = 0; i < CuiLoadingManager::LS_count; ++i)
            CuiLoadingManager::setLoadStage(static_cast<CuiLoadingManager::LoadStage>(i), false);
    }

    // ---- 8. GroundScene's statics ---------------------------------------------------------------------------------------------------------------------------------
    void testSceneStatics()
    {
        std::printf("-- GroundScene hooks and the hyperspace arrival flag\n");
        CHECK(!GroundScene::getHyperspaceArrivalPending());
        GroundScene::setHyperspaceArrivalPending(true);
        CHECK(GroundScene::getHyperspaceArrivalPending());
        GroundScene::setHyperspaceArrivalPending(false);
        CHECK(!GroundScene::getHyperspaceArrivalPending());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(&CrashTrace::filter);
    FoundationDebug::setThrowOnFatal(true);
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ConfigSharedTerrain::resetToDefaults();
    ObjectExternals::resetHooks();
    Object::install(false);
    ClientInstall install;
    const bool haveInstall = install.load(ClientInstall::defaultDir());
    try
    {
        testLayerProperty();
        if (haveInstall)
        {
            testNotificationPipeline(install);
            testRealTerrainChain(install);
            testReceiver(install);
        }
        else
            std::printf("SKIPPED the groups that read the client install\n");
        testBindings();
        testClearFlora();
        testUpdateSteps();
        testLoadStages();
        testSceneStatics();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w18_04_wiring_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
