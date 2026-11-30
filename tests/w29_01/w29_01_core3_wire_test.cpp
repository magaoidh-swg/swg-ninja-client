// w29_01_core3_wire_test -- the bytes of the live path into space against Core3's message writers / parsers.
//
// The Core3 side is written here byte for byte from Core3's sources (MMOCoreORB/src/server/zone/packets: BaseMessage's insert* are little endian,
// insertAscii = u16 length + bytes) and decoded with the client's own message classes (the classes the production receivers use); the client -> server
// direction is packed with the client's classes and parsed the way Core3's callback parses it.  Asset free.
//   * the message type CRCs Core3 hard codes equal the client's Crc of the message names (SceneCreateObjectByCrc 0xFE89DDEA, SceneDestroyObject 0x4D45D504,
//     ShipUpdateTransformMessage 0x76026FB9, ShipUpdateTransformCollisionMessage 0x763648D0, DestroyShipMessage 0x5C680884, HyperspaceMessage 0xCBF88482,
//     ObjControllerMessage 0x80CE5E46)
//   * SceneObjectCreateMessage with and without the hyperspace byte (the byte GroundScene's create branch tests), SceneObjectDestroyMessage(oid, hyperspace)
//   * ShipUpdateTransformMessage (PackedPosition x / z / y, the direction bytes, PackedVelocity, the three rates, the sync stamp) -> the client's packed fields and values
//   * ShipUpdateTransformCollisionMessage, DestroyShipMessage as Core3 writes them (what the client decodes from them)
//   * the controller message 0x41C (SpaceTerminalRequest) the ship terminal sends -> JtlShipListRequestCallback::parse (shiftOffset(4), parseLong)
//   * the controller message 0x41D (JtlShipListResponse) -> the client's NetworkIdStringListData (the terminal and its travel point first, then every ship)
//   * the controller messages 0x3FE (BeginHyperspaceMessage) and 0x42D (OrientForHyperspaceMessage) -> the client's StringAndVectorData, and 0x42E / 0x42F (no payload)
#include "TestHarness.h"

#include "Archive.h"
#include "ByteStream.h"
#include "ControllerPayloads.h"
#include "GameMessages.h"
#include "GameNetworkMessage.h"
#include "ObjControllerMessages.h"
#include "Quaternion.h"
#include "ShipMessages.h"
#include "Transform.h"
#include "Vector.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    // ---- Core3's BaseMessage writer (engine3 Packet: little endian) ---------------------------------------------------------------------------------------------
    struct Core3Writer
    {
        std::vector<uint8_t> bytes;
        void raw(const void *p, size_t n) { const uint8_t *b = static_cast<const uint8_t *>(p); bytes.insert(bytes.end(), b, b + n); }
        void insertByte(uint8_t v) { raw(&v, 1); }
        void insertSignedByte(int8_t v) { raw(&v, 1); }
        void insertShort(uint16_t v) { raw(&v, 2); }
        void insertSignedShort(int16_t v) { raw(&v, 2); }
        void insertInt(uint32_t v) { raw(&v, 4); }
        void insertLong(uint64_t v) { raw(&v, 8); }
        void insertFloat(float v) { raw(&v, 4); }
        void insertAscii(const std::string &s) { insertShort(static_cast<uint16_t>(s.size())); raw(s.data(), s.size()); }
        // ObjectControllerMessage(objid, header1, header2): short 5, the CRC, header1 (0x1B), header2 (the message), the object, int 0
        void objectControllerHeader(uint64_t objectId, uint32_t header1, uint32_t header2)
        {
            insertShort(0x05);
            insertInt(0x80CE5E46);
            insertInt(header1);
            insertInt(header2);
            insertLong(objectId);
            insertInt(0x00);
        }
    };

    // Core3's reader (Message::parse*), for the client -> server direction
    struct Core3Reader
    {
        const std::vector<uint8_t> &bytes;
        size_t offset;
        explicit Core3Reader(const std::vector<uint8_t> &b) : bytes(b), offset(0) {}
        bool has(size_t n) const { return offset + n <= bytes.size(); }
        template <typename T> T parse() { T v{}; if (has(sizeof(T))) std::memcpy(&v, &bytes[offset], sizeof(T)); offset += sizeof(T); return v; }
        void shiftOffset(size_t n) { offset += n; }
    };

    std::vector<uint8_t> packed(const GameNetworkMessage &message)
    {
        Archive::ByteStream bs;
        message.pack(bs);
        return std::vector<uint8_t>(bs.getBuffer(), bs.getBuffer() + bs.getSize());
    }

    Archive::ByteStream streamOf(const std::vector<uint8_t> &bytes) { return Archive::ByteStream(bytes.data(), bytes.size()); }

    bool approxEq(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

    // ---- Core3's packers (PackedPosition / PackedVelocity / PackedUnitVector / PackedRotationRate) ---------------------------------------------------------------
    int16_t core3PackPosition(float v) { const float c = v < -8000.f ? -8000.f : (v > 8000.f ? 8000.f : v); return static_cast<int16_t>(c * (32767.f / 8000.f)); }
    uint16_t core3PackUnitVector(float x, float y, float z)
    {
        uint16_t value = 0;
        if (x < 0.f) { x = -x; value |= 0x8000u; }
        if (y < 0.f) { y = -y; value |= 0x4000u; }
        if (z < 0.f) { z = -z; value |= 0x2000u; }
        const float w = static_cast<float>(0x3f - 1) / (x + y + z);
        value |= static_cast<uint16_t>(static_cast<uint16_t>(x * w) << 6);
        value |= static_cast<uint16_t>(y * w);
        return value;
    }
    int8_t core3PackRate(float value)
    {
        const float halfPi = 3.14159265358979323846f / 2.f;
        const float c = value < -halfPi ? -halfPi : (value > halfPi ? halfPi : value);
        return static_cast<int8_t>(c * (127.f / halfPi));
    }

    // -------------------------------------------------------------------------------------------------------------------------------------------------------------
    void testTypeCrcs()
    {
        std::printf("-- the message types Core3 hard codes\n");
        CHECK_EQ(GameNetworkMessage::calculateType("SceneCreateObjectByCrc"), 0xFE89DDEAu);
        CHECK_EQ(GameNetworkMessage::calculateType("SceneDestroyObject"), 0x4D45D504u);
        CHECK_EQ(GameNetworkMessage::calculateType("ShipUpdateTransformMessage"), 0x76026FB9u);
        CHECK_EQ(GameNetworkMessage::calculateType("ShipUpdateTransformCollisionMessage"), 0x763648D0u);
        CHECK_EQ(GameNetworkMessage::calculateType("DestroyShipMessage"), 0x5C680884u);
        CHECK_EQ(GameNetworkMessage::calculateType("HyperspaceMessage"), 0xCBF88482u);
        CHECK_EQ(GameNetworkMessage::calculateType("ObjControllerMessage"), 0x80CE5E46u);
    }

    // SceneObjectCreateMessage(scno): the id, the direction x / y / z / w, the position x / z (the height) / y, the client crc, the hyperspace byte
    std::vector<uint8_t> core3SceneCreate(uint64_t id, float qx, float qy, float qz, float qw, float x, float height, float north, uint32_t crc, bool hyperspace)
    {
        Core3Writer w;
        w.insertShort(0x05);
        w.insertInt(0xFE89DDEA);
        w.insertLong(id);
        w.insertFloat(qx);
        w.insertFloat(qy);
        w.insertFloat(qz);
        w.insertFloat(qw);
        w.insertFloat(x);
        w.insertFloat(height);
        w.insertFloat(north);
        w.insertInt(crc);
        w.insertByte(hyperspace ? 0x01 : 0x00);
        return w.bytes;
    }

    void testSceneCreateAndDestroy()
    {
        std::printf("-- SceneObjectCreateMessage / SceneObjectDestroyMessage (the hyperspace byte)\n");
        for (int hyperspace = 0; hyperspace < 2; ++hyperspace)
        {
            const std::vector<uint8_t> bytes = core3SceneCreate(0x123456789aULL, 0.0f, 0.70710677f, 0.0f, 0.70710677f, 1234.5f, -250.25f, 6000.75f, 0xDEADBEEF, hyperspace != 0);
            CHECK_EQ(bytes.size(), static_cast<size_t>(2 + 4 + 8 + 16 + 12 + 4 + 1));
            Archive::ByteStream bs = streamOf(bytes);
            Archive::ReadIterator ri(bs);
            const SceneCreateObjectByCrc m(ri);
            CHECK_EQ(m.getObjectId(), static_cast<int64_t>(0x123456789aLL));
            CHECK(m.getTransform().rotation.x == 0.0f && m.getTransform().rotation.y == 0.70710677f && m.getTransform().rotation.z == 0.0f && m.getTransform().rotation.w == 0.70710677f);
            CHECK(m.getTransform().position.x == 1234.5f && m.getTransform().position.y == -250.25f && m.getTransform().position.z == 6000.75f);
            CHECK_EQ(m.getTemplateCrc(), 0xDEADBEEFu);
            CHECK_EQ(m.getHyperspace(), hyperspace != 0);
            CHECK_EQ(ri.getSize(), 0u);   // nothing left behind
        }
        for (int hyperspace = 0; hyperspace < 2; ++hyperspace)
        {
            Core3Writer w;
            w.insertShort(0x03);
            w.insertInt(0x4D45D504);
            w.insertLong(0x1122334455ULL);
            w.insertByte(static_cast<uint8_t>(hyperspace));
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const SceneDestroyObject m(ri);
            CHECK_EQ(m.getObjectId(), static_cast<int64_t>(0x1122334455LL));
            CHECK_EQ(m.getHyperspace(), hyperspace != 0);
        }
    }

    void testShipUpdateTransform()
    {
        std::printf("-- ShipUpdateTransformMessage (Core3 ShipObjectTransform / ShipUpdateTransformCallback)\n");
        // a ship flying at (x 1500.5, height -320.25, north 4096.125), heading by a quaternion, velocity (3, 1, 40), rates yaw 0.3 pitch -0.2 roll 1.0
        const float qw = 0.9238795f, qx = 0.0f, qy = 0.3826834f, qz = 0.0f;
        const float px = 1500.5f, height = -320.25f, north = 4096.125f;
        const float vx = 3.0f, vheight = 1.0f, vnorth = 40.0f;
        Core3Writer w;
        w.insertShort(0x08);
        w.insertInt(0x76026fb9);
        w.insertShort(0x0123);                                               // ship->getUniqueID()
        w.insertSignedByte(static_cast<int8_t>(qw * 127.f));                 // writePackedDirection: w, x, y, z
        w.insertSignedByte(static_cast<int8_t>(qx * 127.f));
        w.insertSignedByte(static_cast<int8_t>(qy * 127.f));
        w.insertSignedByte(static_cast<int8_t>(qz * 127.f));
        // PackedPosition: Core3's Vector3(x, y = north, z = height); write() puts x, z, y
        const int16_t ppx = core3PackPosition(px), ppy = core3PackPosition(north), ppz = core3PackPosition(height);
        w.insertSignedShort(ppx);
        w.insertSignedShort(ppz);
        w.insertSignedShort(ppy);
        // PackedVelocity: the speed and the unit vector of Core3's Vector3(x, north, height)... set() packs v.getX / getY / getZ
        const float mag = std::sqrt(vx * vx + vnorth * vnorth + vheight * vheight);
        const int16_t speed = static_cast<int16_t>((mag > 512.f ? 512.f : mag) * (32767.f / 512.f));
        const uint16_t direction = core3PackUnitVector(vx / mag, vheight / mag, vnorth / mag);   // the client's axis order (x, up, north): what Core3's velocity holds on the wire
        w.insertShort(static_cast<uint16_t>(speed));
        w.insertShort(direction);
        w.insertSignedByte(core3PackRate(0.3f));
        w.insertSignedByte(core3PackRate(-0.2f));
        w.insertSignedByte(core3PackRate(1.0f));
        w.insertInt(0x01020304);
        CHECK_EQ(w.bytes.size(), static_cast<size_t>(2 + 4 + 2 + 4 + 6 + 4 + 3 + 4));

        Archive::ByteStream bs = streamOf(w.bytes);
        Archive::ReadIterator ri(bs);
        const ShipUpdateTransformMessage m(ri);
        CHECK_EQ(ri.getSize(), 0u);
        CHECK_EQ(m.getShipId(), 0x0123);
        const PackedTransform &t = m.getPackedTransform();
        CHECK(t.q.w == static_cast<int8_t>(qw * 127.f) && t.q.x == 0 && t.q.y == static_cast<int8_t>(qy * 127.f) && t.q.z == 0);
        CHECK(t.p.x == ppx && t.p.y == ppz && t.p.z == ppy);                 // the client's y is the height, z the north
        CHECK(m.getPackedVelocity().speed == speed && m.getPackedVelocity().direction == direction);
        CHECK(m.getPackedYawRate() == core3PackRate(0.3f) && m.getPackedPitchRate() == core3PackRate(-0.2f) && m.getPackedRollRate() == core3PackRate(1.0f));
        CHECK_EQ(m.getSyncStampLong(), 0x01020304u);
        // the values: Core3's PackedPosition::get (8000 / 32767), PackedRotationRate::get
        const Transform transform = m.getTransform();
        const Vector position = transform.getPosition_p();
        CHECK(approxEq(position.x, ppx * (8000.0 / 32767.0), 1e-3) && approxEq(position.y, ppz * (8000.0 / 32767.0), 1e-3) && approxEq(position.z, ppy * (8000.0 / 32767.0), 1e-3));
        CHECK(approxEq(position.x, px, 0.25) && approxEq(position.y, height, 0.25) && approxEq(position.z, north, 0.25));
        CHECK(approxEq(m.getYawRate(), core3PackRate(0.3f) * ((3.14159265358979323846 / 2.0) / 127.0), 1e-5));
        CHECK(approxEq(m.getRollRate(), core3PackRate(1.0f) * ((3.14159265358979323846 / 2.0) / 127.0), 1e-5));   // 1.0 packs to 80
        const Vector velocity = m.getVelocity();
        CHECK(approxEq(velocity.magnitude(), speed * (512.0 / 32767.0), 0.01));
        CHECK(approxEq(velocity.x / velocity.magnitude(), vx / mag, 0.03) && approxEq(velocity.y / velocity.magnitude(), vheight / mag, 0.03) && approxEq(velocity.z / velocity.magnitude(), vnorth / mag, 0.03));
        // the heading: the quaternion (normalised by the client) turns the ship's z axis by 45 degrees around y
        const Vector forward = transform.rotate_l2p(Vector::unitZ);
        CHECK(approxEq(forward.x, std::sin(3.14159265358979323846 / 4.0), 0.02) && approxEq(forward.z, std::cos(3.14159265358979323846 / 4.0), 0.02) && approxEq(forward.y, 0.0, 0.02));
    }

    void testCollisionAndDestroyShip()
    {
        std::printf("-- ShipUpdateTransformCollisionMessage / DestroyShipMessage as Core3 writes them\n");
        {
            // Core3 writes the direction as x, z, y, w and the position times 4.0958748 as x, y, z, the velocity as three zero floats, then the movement counter;
            // the client reads a NetTransform (rotation x, y, z, w, position x, y, z), a vector and the sync stamp: these are the values the original receives
            Core3Writer w;
            w.insertShort(0x08);
            w.insertInt(0x763648d0);
            w.insertLong(0xABCDEF01ULL);
            w.insertFloat(0.1f);     // getDirectionX
            w.insertFloat(0.2f);     // getDirectionZ
            w.insertFloat(0.3f);     // getDirectionY
            w.insertFloat(0.9f);     // getDirectionW
            w.insertFloat(10.0f * 4.0958748f);
            w.insertFloat(20.0f * 4.0958748f);
            w.insertFloat(30.0f * 4.0958748f);
            w.insertFloat(0.0f);
            w.insertFloat(0.0f);
            w.insertFloat(0.0f);
            w.insertInt(77);
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const ShipUpdateTransformCollisionMessage m(ri);
            CHECK_EQ(ri.getSize(), 0u);
            CHECK_EQ(m.getNetworkId(), static_cast<int64_t>(0xABCDEF01LL));
            const Vector position = m.getTransform().getPosition_p();
            CHECK(position.x == 10.0f * 4.0958748f && position.y == 20.0f * 4.0958748f && position.z == 30.0f * 4.0958748f);
            CHECK(m.getVelocity().x == 0.0f && m.getVelocity().y == 0.0f && m.getVelocity().z == 0.0f);
            CHECK_EQ(m.getSyncStampLong(), 77u);
        }
        {
            Core3Writer w;
            w.insertShort(0x12);                                             // Core3's operand count (the client reads the members after the type)
            w.insertInt(0x5C680884);
            w.insertLong(0x55667788ULL);
            w.insertFloat(0.75f);
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const DestroyShipMessage m(ri);
            CHECK_EQ(ri.getSize(), 0u);
            CHECK_EQ(m.getShipId(), static_cast<int64_t>(0x55667788LL));
            CHECK(m.getSeverity() == 0.75f);
        }
        {
            // Core3's HyperspaceMessage(shpid, operand) (declared in packets/object/Hyperspace.h; no sender in this Core3)
            Core3Writer w;
            w.insertShort(0x02);
            w.insertInt(0xCBF88482);
            w.insertLong(0x99887766ULL);
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const HyperspaceMessage m(ri);
            CHECK_EQ(m.getOwnerId(), static_cast<int64_t>(0x99887766LL));
        }
    }

    // the client's 0x41C as appendMessage hands it to the ObjControllerMessage of the player (the payload of SpaceLaunchBindings::appendSpaceTerminalRequest)
    void testSpaceTerminalRequest()
    {
        std::printf("-- 0x41C SpaceTerminalRequest -> Core3 JtlShipListRequestCallback\n");
        const int64_t playerId = 0x0000000102030405LL;
        const int64_t terminalId = 0x0000004455667788LL;
        std::shared_ptr<NetworkIdData> data(new NetworkIdData(0x41c));
        data->networkId = terminalId;
        const ObjControllerMessage message(0x23, playerId, data);
        const std::vector<uint8_t> bytes = packed(message);
        // Core3: ZonePacketHandler reads the opcount and the CRC, ObjectControllerMessageCallback the priority / type / object; the 0x41C callback then shifts 4 and parses
        Core3Reader r(bytes);
        r.parse<uint16_t>();
        CHECK_EQ(r.parse<uint32_t>(), 0x80CE5E46u);
        r.parse<uint32_t>();                                                 // header1 (the flags)
        CHECK_EQ(r.parse<uint32_t>(), 0x41Cu);                               // registerObject<JtlShipListRequestCallback>(0x41C)
        CHECK_EQ(r.parse<uint64_t>(), static_cast<uint64_t>(playerId));
        r.shiftOffset(4);                                                    // JtlShipListRequestCallback::parse
        CHECK_EQ(r.parse<uint64_t>(), static_cast<uint64_t>(terminalId));   // terminalObjectID
        CHECK_EQ(r.offset, bytes.size());
        // and the client unpacks its own message back to the same payload (the payload table's 0x41C entry, pack)
        Archive::ByteStream bs = streamOf(bytes);
        Archive::ReadIterator ri(bs);
        const ObjControllerMessage back(ri);
        CHECK_EQ(back.getMessageId(), 0x41c);
        const NetworkIdData *const backData = back.dataAs<NetworkIdData>();
        CHECK(backData && backData->networkId == terminalId);
    }

    // JtlShipListResponse(player, terminal): the count (ships + 1), the terminal, the travel point; then (ship, parking location) per ship
    void testSpaceTerminalResponse()
    {
        std::printf("-- 0x41D JtlShipListResponse -> the client's NetworkIdStringListData\n");
        const uint64_t playerId = 0x0102030405ULL, terminalId = 0x4455667788ULL;
        Core3Writer w;
        w.objectControllerHeader(playerId, 0x1B, 0x41D);
        w.insertInt(3);
        w.insertLong(terminalId);
        w.insertAscii("Mos Eisley Starport");
        w.insertLong(0x1000000001ULL);
        w.insertAscii("Mos Eisley Starport");
        w.insertLong(0x1000000002ULL);
        w.insertAscii("Theed Spaceport");
        Archive::ByteStream bs = streamOf(w.bytes);
        Archive::ReadIterator ri(bs);
        const ObjControllerMessage m(ri);
        CHECK_EQ(m.getMessageId(), 0x41d);
        CHECK_EQ(m.getFlags(), 0x1Bu);
        CHECK_EQ(m.getActorId(), static_cast<int64_t>(playerId));
        const NetworkIdStringListData *const list = m.dataAs<NetworkIdStringListData>();
        CHECK(list != nullptr);
        if (!list)
            return;
        CHECK_EQ(list->items.size(), 3u);
        if (list->items.size() == 3)
        {
            CHECK(list->items[0].first == static_cast<int64_t>(terminalId) && list->items[0].second == "Mos Eisley Starport");
            CHECK(list->items[1].first == 0x1000000001LL && list->items[1].second == "Mos Eisley Starport");
            CHECK(list->items[2].first == 0x1000000002LL && list->items[2].second == "Theed Spaceport");
        }
        CHECK_EQ(ri.getSize(), 0u);
    }

    void testHyperspaceControllerMessages()
    {
        std::printf("-- 0x3FE BeginHyperspaceMessage / 0x42D OrientForHyperspaceMessage / 0x42E / 0x42F\n");
        const uint64_t playerId = 0x0102030405ULL;
        {
            // BeginHyperspaceMessage(objid, zoneName, location.getX(), location.getZ(), location.getY()): insertAscii, insertFloat(x), insertFloat(z), insertFloat(y)
            // = the zone, then getX, getY, getZ of Core3's location
            Core3Writer w;
            w.objectControllerHeader(playerId, 0x1B, 0x3FE);
            w.insertAscii("space_naboo");
            w.insertFloat(-1250.5f);
            w.insertFloat(3300.25f);
            w.insertFloat(-42.0f);
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const ObjControllerMessage m(ri);
            CHECK_EQ(m.getMessageId(), 0x3fe);
            const StringAndVectorData *const point = m.dataAs<StringAndVectorData>();
            CHECK(point && point->text == "space_naboo" && point->x == -1250.5f && point->y == 3300.25f && point->z == -42.0f);
            CHECK_EQ(ri.getSize(), 0u);
        }
        {
            // OrientForHyperspaceMessage inserts a short (9) and an int (0xCA2A548B) in front of the zone: the client reads its pair<std::string, Vector> from there --
            // the string is the 9 bytes after the short (the int and the first bytes of Core3's zone string), the floats are the bytes after them.  This is what the
            // original client receives from this server; the client does not change it (no deviation from the original).
            Core3Writer w;
            w.objectControllerHeader(playerId, 0x1B, 0x42D);
            w.insertShort(0x09);
            w.insertInt(0xCA2A548B);
            w.insertAscii("space_naboo");
            w.insertFloat(-1250.5f);
            w.insertFloat(3300.25f);
            w.insertFloat(-42.0f);
            const std::vector<uint8_t> &bytes = w.bytes;
            const size_t payload = 2 + 4 + 4 + 4 + 8 + 4;                    // after the controller header
            Archive::ByteStream bs = streamOf(bytes);
            Archive::ReadIterator ri(bs);
            const ObjControllerMessage m(ri);
            CHECK_EQ(m.getMessageId(), 0x42d);
            const StringAndVectorData *const point = m.dataAs<StringAndVectorData>();
            CHECK(point != nullptr);
            if (point)
            {
                const std::string expected(reinterpret_cast<const char *>(&bytes[payload + 2]), 9);
                CHECK_EQ(point->text.size(), 9u);
                CHECK(point->text == expected);
                float x = 0, y = 0, z = 0;
                std::memcpy(&x, &bytes[payload + 2 + 9], 4);
                std::memcpy(&y, &bytes[payload + 2 + 9 + 4], 4);
                std::memcpy(&z, &bytes[payload + 2 + 9 + 8], 4);
                CHECK(std::memcmp(&point->x, &x, 4) == 0 && std::memcmp(&point->y, &y, 4) == 0 && std::memcmp(&point->z, &z, 4) == 0);
            }
        }
        for (uint32_t id = 0x42E; id <= 0x42F; ++id)
        {
            Core3Writer w;
            w.objectControllerHeader(playerId, 0x1B, id);
            Archive::ByteStream bs = streamOf(w.bytes);
            Archive::ReadIterator ri(bs);
            const ObjControllerMessage m(ri);
            CHECK_EQ(m.getMessageId(), static_cast<int32_t>(id));
            CHECK(m.getData() != nullptr && m.getData()->isKnown());
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const struct { const char *name; void (*run)(); } steps[] = {
        { "type crcs", &testTypeCrcs },
        { "scene create / destroy", &testSceneCreateAndDestroy },
        { "ship transform", &testShipUpdateTransform },
        { "collision / destroy ship / hyperspace", &testCollisionAndDestroyShip },
        { "0x41C", &testSpaceTerminalRequest },
        { "0x41D", &testSpaceTerminalResponse },
        { "hyperspace controller messages", &testHyperspaceControllerMessages },
    };
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i)
    {
        try
        {
            steps[i].run();
        }
        catch (const std::exception &e)
        {
            std::printf("EXCEPTION in %s: %s\n", steps[i].name, e.what());
            CHECK(false);
        }
    }
    std::printf("w29_01_core3_wire_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
