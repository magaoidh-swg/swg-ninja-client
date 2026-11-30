// w18_04_wiring_test.cpp -- the world remainders, through the same functions the application calls (SetupClientGame::bindWiringSeams, SwgCuiCoreBindings::install,
// the GroundSceneReceiver fed with Core3's byte layouts).  Expectations are derived by hand and from Core3's packets.
//   1. LayerProperty / ClientObject::setLayer: the property and the notification are added once, a new layer deletes the old one, the object deletes the last
//   2. GroundSceneReceiver (CmdSceneReady, CreateClientPathMessage, DestroyClientPathMessage) with Core3's bytes
//   3. SetupClientGame::bindWiringSeams -> WorldRemaindersBindings: the banner / flag controllers and the wind they read, the flora clearing notification
//   4. ClearNonCollidableFloraNotification on a terrain object whose appearance records its calls
//   5. the CuiManager update steps are bound by SwgCuiCoreBindings::install
//   6. the load stage flags are CuiLoadingManager's, CuiLoadingStages names them
//   7. the statics GroundScene keeps for the end of loading (hooks, the hyperspace flag)
#include "TestHarness.h"
#include "CrashTrace.h"

#include "Archive.h"
#include "ByteStream.h"
#include "ClearNonCollidableFloraNotification.h"
#include "ClientDataFileExternals.h"
#include "ClientEffectMessages.h"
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

    // ---- 2. the receiver ----------------------------------------------------------------------------------------------------------------------------------
    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    void testReceiver()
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
    }

    // ---- 3. the bindings -----------------------------------------------------------------------------------------------------------------------------------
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

    // ---- 4. ClearNonCollidableFloraNotification ------------------------------------------------------------------------------------------------------------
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

    // ---- 5. the CuiManager update steps ----------------------------------------------------------------------------------------------------------------------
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

    // ---- 6. the load stage flags ---------------------------------------------------------------------------------------------------------------------------------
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

    // ---- 7. GroundScene's statics ---------------------------------------------------------------------------------------------------------------------------------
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
    try
    {
        testLayerProperty();
        testReceiver();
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
