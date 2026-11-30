// w17_06_core3_flow_test -- the messages of the travel, entertainer and social flows exactly as the Core3 server writes them, run through the client.
// The encoders below are written from Core3's packet classes and not from the client's own message classes
// (EnterTicketPurchaseModeMessage.h, PlanetTravelPointListResponse.h, PlanetTravelPointListRequestCallback.h, ObjectControllerMessage.h, Emote.h, Flourish.h,
// CreatureObjectDeltaMessage6.h, CreatureObjectMessage6.h).  No client install is needed.
//
//   1. travel     EnterTicketPurchaseModeMessage (the trailing instant-travel byte Core3 adds is ignored), PlanetTravelPointListResponse (names, x / z / y floats, taxes, starport
//                 flags: the way the terminal's list is filled) and the PlanetTravelPointListRequest the window sends (Core3 skips 8 bytes, then reads the planet name)
//   2. dance      a CreatureObjectDeltaMessage6 as Core3 sends it when /startdance, /startmusic and /stopdance run: operand 0x0C performance type -> CreatureObject::performanceTypeChanged
//                 -> the start / stop performance hooks, 0x0B performance counter, 0x0A mood id, 0x04 mood string (the animation mood), 0x03 the performance animation; the Flourish
//                 controller message 0x166
//   3. social     Emote (controller 0x12E: performer, target, emote id, flags) decodes, and the production overlay host turns the creature towards the target of a social
//                 (CuiSocialsManager::processMessage -> CuiOverlayHost::faceTowards -> CreatureController::setTurnTarget)
#include "TestHarness.h"

#include "PerformanceTestSupport.h"

#include "Archive.h"
#include "ByteStream.h"
#include "CreatureBuildingExternals.h"
#include "CuiOverlayHost.h"
#include "GameNetworkBindings.h"
#include "GameNetworkMessage.h"
#include "MiscServerClientMessages.h"
#include "ObjControllerMessages.h"
#include "ControllerPayloads.h"
#include "ScreenHostsInternal.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace PerfTest;

namespace
{
    // ---- Core3 / engine3 BaseMessage: little endian, ascii = u16 length + bytes ---------------------------------------------------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertFloat(float f) { uint32_t v; std::memcpy(&v, &f, 4); insertInt(v); }
        void insertAscii(const std::string &s) { insertShort(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    };

    Archive::ByteStream stream(const std::vector<uint8_t> &bytes) { return Archive::ByteStream(bytes.data(), bytes.size()); }

    // ObjectControllerMessage(objid, header1, header2): short 5, the crc, two headers, the actor, an int 0 (the value)
    Core3Packet controller(uint64_t objid, uint32_t header1, uint32_t header2)
    {
        Core3Packet p;
        p.insertShort(0x05);
        p.insertInt(0x80CE5E46);
        p.insertInt(header1);
        p.insertInt(header2);
        p.insertLong(objid);
        p.insertInt(0x00);
        return p;
    }

    // ---- 1. travel ---------------------------------------------------------------------------------------------------------------------------------------------------
    void testTravelWire()
    {
        std::printf("-- travel: EnterTicketPurchaseModeMessage / PlanetTravelPointListResponse / PlanetTravelPointListRequest on Core3's bytes\n");
        // the message names are the crcs Core3 writes
        CHECK_EQ(GameNetworkMessage::calculateType("EnterTicketPurchaseModeMessage"), 0x904DAE1Au);
        CHECK_EQ(GameNetworkMessage::calculateType("PlanetTravelPointListResponse"), 0x4D32541Fu);

        // EnterTicketPurchaseModeMessage(ptp): short 4, crc, zone, point name, byte 0
        {
            Core3Packet p;
            p.insertShort(0x04);
            p.insertInt(0x904DAE1A);
            p.insertAscii("naboo");
            p.insertAscii("Theed Spaceport");
            p.insertByte(0);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const EnterTicketPurchaseModeMessage message(ri);
            CHECK_STR(message.getPlanetName().c_str(), "naboo");
            CHECK_STR(message.getTravelPointName().c_str(), "Theed Spaceport");
        }

        // PlanetTravelPointListResponse: short 6, crc, the zone, then four arrays (names, x / z / y floats, taxes, starport bytes), each with its own count
        {
            struct Point { const char *name; float x, z, y; uint32_t tax; uint8_t starport; };
            const Point points[] = { { "Theed Spaceport", -4858.0f, 6.0f, 4161.0f, 100, 1 }, { "Moenia Starport", 4807.0f, 3.5f, -4693.0f, 100, 1 }, { "Keren Starport", 1360.0f, 25.0f, 2750.0f, 50, 0 } };
            Core3Packet p;
            p.insertShort(0x06);
            p.insertInt(0x4D32541F);
            p.insertAscii("naboo");
            p.insertInt(3);
            for (const Point &pt : points) p.insertAscii(pt.name);
            p.insertInt(3);
            for (const Point &pt : points) { p.insertFloat(pt.x); p.insertFloat(pt.z); p.insertFloat(pt.y); }
            p.insertInt(3);
            for (const Point &pt : points) p.insertInt(pt.tax);
            p.insertInt(3);
            for (const Point &pt : points) p.insertByte(pt.starport);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const PlanetTravelPointListResponse message(ri);
            CHECK_STR(message.getPlanetName().c_str(), "naboo");
            CHECK_EQ(static_cast<int>(message.getTravelPointNameList().size()), 3);
            CHECK_EQ(static_cast<int>(message.getTravelPointPointList().size()), 3);
            CHECK_EQ(static_cast<int>(message.getTravelPointCostList().size()), 3);
            CHECK_EQ(static_cast<int>(message.getTravelPointInterplanetaryList().size()), 3);
            if (message.getTravelPointNameList().size() == 3 && message.getTravelPointPointList().size() == 3 && message.getTravelPointCostList().size() == 3 &&
                message.getTravelPointInterplanetaryList().size() == 3)
            {
                CHECK_STR(message.getTravelPointNameList()[1].c_str(), "Moenia Starport");
                // Core3 writes the position as x, (its) z, (its) y = the usual x, height, z order
                CHECK(std::fabs(message.getTravelPointPointList()[1].x - 4807.0f) < 1e-3f);
                CHECK(std::fabs(message.getTravelPointPointList()[1].y - 3.5f) < 1e-3f);
                CHECK(std::fabs(message.getTravelPointPointList()[1].z - (-4693.0f)) < 1e-3f);
                CHECK_EQ(message.getTravelPointCostList()[2], 50);
                CHECK(message.getTravelPointInterplanetaryList()[0]);
                CHECK(!message.getTravelPointInterplanetaryList()[2]);
            }
        }

        // the request the window sends: Core3's PlanetTravelPointListRequestCallback::parse skips the 8 byte player id and reads the zone name
        {
            const PlanetTravelPointListRequest request(INT64_C(0x0000000100000042), "tatooine");
            const Archive::ByteStream packed = request.pack();
            const uint8_t *const data = packed.getBuffer();
            const size_t size = packed.getSize();
            CHECK(size >= 6 + 8 + 2);
            if (size >= 6 + 8 + 2)
            {
                size_t offset = 6;                       // short count + int crc: consumed by the dispatcher before parse()
                offset += 8;                             // message->shiftOffset(8)
                const unsigned length = data[offset] | (data[offset + 1] << 8);   // parseAscii
                CHECK_EQ(static_cast<int>(length), 8);
                CHECK(size == offset + 2 + length);
                CHECK(std::string(reinterpret_cast<const char *>(data + offset + 2), length) == "tatooine");
            }
        }
    }

    // ---- 2. dance / music --------------------------------------------------------------------------------------------------------------------------------------------
    int g_startPerformance = 0;
    int g_stopPerformance = 0;
    int g_flourish = 0;
    int g_lastFlourish = -1;
    void startPerformanceHook(CreatureObject &) { ++g_startPerformance; }
    void stopPerformanceHook(CreatureObject &) { ++g_stopPerformance; }
    void queueFlourishHook(Object &, int flourish) { ++g_flourish; g_lastFlourish = flourish; }

    // CreatureObjectDeltaMessage6: the package delta is the u16 update count and (u16 operand, value) pairs
    struct Core3Delta
    {
        Core3Packet p;
        unsigned count = 0;
        void startUpdate(unsigned type) { ++count; p.insertShort(type); }
        void updatePerformanceAnimation(const std::string &animation) { startUpdate(0x03); p.insertAscii(animation); }
        void updateMoodString(const std::string &mood) { startUpdate(0x04); p.insertAscii(mood); }
        void updateMoodId(unsigned mood) { startUpdate(0x0A); p.insertByte(mood); }
        void updatePerformanceStartTime(uint32_t time) { startUpdate(0x0B); p.insertInt(time); }
        void updatePerformanceType(int value) { startUpdate(0x0C); p.insertInt(static_cast<uint32_t>(value)); }
        std::vector<uint8_t> bytes() const
        {
            Core3Packet out;
            out.insertShort(count);
            out.b.insert(out.b.end(), p.b.begin(), p.b.end());
            return out.b;
        }
    };

    void testDanceDeltas()
    {
        std::printf("-- dance / music: CreatureObjectDeltaMessage6 (Core3) -> performance type, counter, mood; the Flourish controller message\n");
        PerfTest::setUpEnvironment();
        CreatureBuildingExternals::hooks().startPerformance = &startPerformanceHook;
        CreatureBuildingExternals::hooks().stopPerformance = &stopPerformanceHook;
        CreatureBuildingExternals::hooks().queueFlourish = &queueFlourishHook;
        g_startPerformance = g_stopPerformance = 0;

        Creature dancer = makeCreature(7001);
        CreatureObject &creature = *dancer.creature;
        CHECK_EQ(creature.getPerformanceType(), 0);

        // /startdance: the server posts the dance animation, the start time and the performance type (the type is a row of performance.iff)
        {
            Core3Delta delta;
            delta.updatePerformanceAnimation("dance_1");
            delta.updatePerformanceStartTime(123456);
            delta.updatePerformanceType(5);
            const std::vector<uint8_t> bytes = delta.bytes();
            creature.applyDeltas(ClientObject::PI_sharedNp, stream(bytes));
        }
        CHECK_EQ(creature.getPerformanceType(), 5);
        CHECK_EQ(creature.getPerformanceCounter(), 123456);
        CHECK_STR(creature.getAnimatingSkillData().c_str(), "dance_1");      // operand 0x03: the "skill" of the animation environment (CreatureObject::animatingSkillDataChanged)
        CHECK_EQ(g_startPerformance, 1);
        CHECK_EQ(g_stopPerformance, 0);

        // a mood change (/mood happy: the id and the animation string)
        {
            Core3Delta delta;
            delta.updateMoodId(15);
            delta.updateMoodString("happy");
            const std::vector<uint8_t> bytes = delta.bytes();
            creature.applyDeltas(ClientObject::PI_sharedNp, stream(bytes));
        }
        CHECK_EQ(static_cast<int>(creature.getMood()), 15);
        CHECK_STR(creature.getAnimationMood().c_str(), "happy");

        // /stopdance: the type goes back to 0
        {
            Core3Delta delta;
            delta.updatePerformanceType(0);
            const std::vector<uint8_t> bytes = delta.bytes();
            creature.applyDeltas(ClientObject::PI_sharedNp, stream(bytes));
        }
        CHECK_EQ(creature.getPerformanceType(), 0);
        CHECK_EQ(g_stopPerformance, 1);
        CHECK_EQ(g_startPerformance, 1);

        // /listen <musician>: CreatureObjectDeltaMessage4::updateListenToID, operand 0x06 of the client / server np package (the audience's listen target)
        {
            Core3Delta delta;
            delta.startUpdate(0x06);
            delta.p.insertLong(7002);
            const std::vector<uint8_t> bytes = delta.bytes();
            creature.applyDeltas(ClientObject::PI_clientServerNp, stream(bytes));
        }
        CHECK(creature.getPerformanceListenTarget().getValue() == 7002);

        // Flourish(creo, id): ObjectControllerMessage(objid, 0x1B, 0x166) + int
        {
            Core3Packet p = controller(7001, 0x1B, 0x166);
            p.insertInt(3);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const ObjControllerMessage message(ri);
            CHECK_EQ(message.getMessageId(), 0x166);
            CHECK(message.getActorId() == 7001);
            const GenericIntData *const flourish = message.dataAs<GenericIntData>();
            CHECK(flourish != nullptr);
            if (flourish)
                CHECK_EQ(flourish->value, 3);
        }
        destroy(dancer);
    }

    // ---- 2b. /sit on a chair: the stand animation -------------------------------------------------------------------------------------------------------------------
    int g_stand = 0;
    Object *g_standObject = nullptr;
    int g_sit = 0;
    void standFromChairHook(Object &creature) { ++g_stand; g_standObject = &creature; }
    void sitOnChairHook(Object &, Object &) { ++g_sit; }

    void testChair()
    {
        std::printf("-- /sit on a chair: CreatureObject::setVisualPosture plays GamePlaybackScript::standFromChair when the chair animation flag is set\n");
        PerfTest::setUpEnvironment();
        CreatureBuildingExternals::hooks().standFromChair = &standFromChairHook;
        CreatureBuildingExternals::hooks().sitCreatureOnChair = &sitOnChairHook;
        g_stand = g_sit = 0;
        g_standObject = nullptr;
        Creature creature = makeCreature(7201);
        creature->setVisualPosture(8);                         // sitting on the ground: no chair animation, nothing to stop
        creature->setVisualPosture(0);
        CHECK_EQ(g_stand, 0);
        creature->setSittingOnChairAnimation(true);            // CreatureController::handleMessage 0x13b found a chair (+0x8d9 := 1)
        creature->setVisualPosture(8);
        CHECK_EQ(g_stand, 0);
        creature->setVisualPosture(0);                         // the creature stands up
        CHECK_EQ(g_stand, 1);
        CHECK(g_standObject == creature.creature);
        CHECK(!creature->isSittingOnChairAnimation());
        creature->setVisualPosture(8);
        creature->setVisualPosture(0);
        CHECK_EQ(g_stand, 1);                                  // the flag was cleared: no second stand animation
        destroy(creature);
    }

    // ---- 3. socials --------------------------------------------------------------------------------------------------------------------------------------------------
    void testSocialWire()
    {
        std::printf("-- social: Emote (controller 0x12E) on Core3's bytes, and the turn towards the target of a social\n");
        // Emote(senderID, targetID, emoteTargetID, emoteID, doAnim, doText): ObjectControllerMessage(targetID, 0x0B, 0x12E) + performer, target of the emote, id, flags
        {
            Core3Packet p = controller(/*the observer*/ 9001, 0x0B, 0x12E);
            p.insertLong(7001);       // senderID: the performer
            p.insertLong(7002);       // emoteTargetID
            p.insertInt(42);          // emoteID
            p.insertByte(0x01 | 0x02);
            Archive::ByteStream bs = stream(p.b);
            Archive::ReadIterator ri = bs.begin();
            const ObjControllerMessage message(ri);
            CHECK_EQ(message.getMessageId(), 0x12E);
            CHECK(message.getActorId() == 9001);
            const EmoteData *const emote = message.dataAs<EmoteData>();
            CHECK(emote != nullptr);
            if (emote)
            {
                CHECK(emote->sender == 7001);
                CHECK(emote->emoteTarget == 7002);
                CHECK_EQ(static_cast<int>(emote->emoteId), 42);
                CHECK_EQ(static_cast<int>(emote->flags), 3);
            }
        }

        // the production overlay host: a social aimed at somebody turns the source towards it (CreatureController::face)
        PerfTest::setUpEnvironment();
        ScreenHostsInternal::installOverlayHost();
        Creature source = makeCreature(7101);
        CreatureController *const controllerPtr = dynamic_cast<CreatureController *>(source.creature->getController());
        CHECK(controllerPtr != nullptr);
        if (controllerPtr)
        {
            CHECK(!controllerPtr->hasTurnTarget());
            CuiOverlay::CuiOverlayHost::get().faceTowards(source.creature, Vector(10.0f, 0.0f, 20.0f));
            CHECK(controllerPtr->hasTurnTarget());
        }
        // an object without a controller is ignored
        {
            Object plain;
            CuiOverlay::CuiOverlayHost::get().faceTowards(&plain, Vector(1.0f, 0.0f, 1.0f));
            CHECK(plain.getController() == nullptr);
        }
        destroy(source);
        ScreenHostsInternal::removeOverlayHost();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    try
    {
        testTravelWire();
        testDanceDeltas();
        testChair();
        testSocialWire();
        CHECK(!GameNetworkBindings::leaveGroundScene());       // no ground scene: nothing to leave (GameNetwork::startScene then only creates)
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w17_06_core3_flow_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
