// world_messages_unit_test.cpp -- behavioural tests of the world / space / misc message classes (src/shared/network/messages/world).
//
// Independent oracles (nothing here compares the implementation with itself):
//   * hand-assembled wire bytes written from the layouts recovered from the original constructors / pack functions
//   * pack -> unpack -> pack round trips with random members (must reproduce every byte and consume the whole buffer)
//   * the Packed* ship values against closed-form expectations
#include "CharacterMessages.h"
#include "ClientEffectMessages.h"
#include "MiscServerClientMessages.h"
#include "ShipMessages.h"
#include "WorldControllerMessages.h"
using namespace WorldControllerPayload; // the payloads live in a namespace of their own (their names would otherwise clash with another message library's)

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
#define CHECK(c)                                                                  \
    do                                                                            \
    {                                                                             \
        ++g_checks;                                                               \
        if (!(c))                                                                 \
        {                                                                         \
            ++g_failures;                                                         \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);               \
        }                                                                         \
    } while (0)

    typedef std::vector<uint8_t> Bytes;
    Bytes bytesOf(const Archive::ByteStream &b) { return Bytes(b.getBuffer(), b.getBuffer() + b.getSize()); }

    std::mt19937 rng(0x5eed1234u);
    uint32_t rnd() { return rng(); }
    int64_t rnd64() { return (static_cast<int64_t>(rng()) << 32) | rng(); }
    float rndf(float lo, float hi) { return lo + (hi - lo) * (static_cast<float>(rng() & 0xFFFFFF) / 16777215.0f); }
    std::string rndStr(size_t maxLen)
    {
        std::string s;
        const size_t n = rnd() % (maxLen + 1);
        for (size_t i = 0; i < n; ++i)
            s.push_back(static_cast<char>('a' + rnd() % 26));
        return s;
    }
    std::u16string rndU(size_t maxLen)
    {
        std::u16string s;
        const size_t n = rnd() % (maxLen + 1);
        for (size_t i = 0; i < n; ++i)
            s.push_back(static_cast<char16_t>(0x20 + rnd() % 0x3000));
        return s;
    }
    NetworkVector rndVec() { NetworkVector v; v.x = rndf(-9000, 9000); v.y = rndf(-9000, 9000); v.z = rndf(-9000, 9000); return v; }
    NetTransform rndNetTransform()
    {
        NetTransform t;
        float x = rndf(-1, 1), y = rndf(-1, 1), z = rndf(-1, 1), w = rndf(-1, 1);
        const float n = std::sqrt(x * x + y * y + z * z + w * w) + 1e-6f;
        t.rotation.x = x / n; t.rotation.y = y / n; t.rotation.z = z / n; t.rotation.w = w / n;
        t.position = rndVec();
        return t;
    }

    // pack, unpack into a new T, pack again: identical bytes, whole buffer consumed
    template <typename T>
    bool roundTrip(const T &msg, Bytes *packed = nullptr)
    {
        Archive::ByteStream a = msg.pack();
        Archive::ReadIterator it(a);
        T copy(it);
        if (it.getSize() != 0)
            return false;
        Archive::ByteStream b = copy.pack();
        if (packed)
            *packed = bytesOf(a);
        return a.getSize() == b.getSize() && !std::memcmp(a.getBuffer(), b.getBuffer(), a.getSize());
    }

    // For messages that carry a Transform: the original keeps the matrix and converts to the wire quaternion when packing, so
    // pack -> unpack -> pack reproduces the quaternion only to float rounding. The 7 transform floats at `offset` compare with a tolerance.
    template <typename T>
    bool roundTripLoose(const T &msg, size_t offset)
    {
        Archive::ByteStream a = msg.pack();
        Archive::ReadIterator it(a);
        T copy(it);
        if (it.getSize() != 0)
            return false;
        Archive::ByteStream b = copy.pack();
        if (a.getSize() != b.getSize() || offset + 28 > a.getSize())
            return false;
        for (size_t i = 0; i < a.getSize(); ++i)
        {
            if (i >= offset && i < offset + 28)
                continue;
            if (a.getBuffer()[i] != b.getBuffer()[i])
                return false;
        }
        for (size_t k = 0; k < 7; ++k)
        {
            float x, y;
            std::memcpy(&x, a.getBuffer() + offset + 4 * k, 4);
            std::memcpy(&y, b.getBuffer() + offset + 4 * k, 4);
            if (!(std::fabs(x - y) <= 2e-3f * (1.0f + std::fabs(x))))
                return false;
        }
        return true;
    }

    template <typename T> void P(Bytes &out, const T &v)
    {
        Archive::ByteStream s;
        Archive::put(s, v);
        out.insert(out.end(), s.getBuffer(), s.getBuffer() + s.getSize());
    }
    Bytes header(uint16_t count, uint32_t type)
    {
        Bytes b;
        P(b, count);
        P(b, type);
        return b;
    }

    // ---- message type = Crc(name) == the Core3 opcode constants --------------------------------------------------------------
    void testMessageTypesAgainstCore3()
    {
        struct { uint32_t type; uint32_t core3; const char *what; } t[] = {
            {DestroyShipMessage(1, 0).getType(), 0x5C680884u, "DestroyShipMessage"},
            {HyperspaceMessage(1).getType(), 0xCBF88482u, "HyperspaceMessage"},
            {CreateMissileMessage(1, 2, 3, NetworkVector(), NetworkVector(), 0, 0, 0, 0).getType(), 0x721CF08Bu, "CreateMissileMessage"},
            {CreateProjectileMessage(1, 2, 3, 4, Transform(), 5).getType(), 0xB88AF9A5u, "CreateProjectileMessage"},
            {ShipUpdateTransformMessage(1, Transform(), Vector(), 0, 0, 0, 0).getType(), 0x76026FB9u, "ShipUpdateTransformMessage"},
            {ShipUpdateTransformCollisionMessage(1, Transform(), NetworkVector(), 0).getType(), 0x763648D0u, "ShipUpdateTransformCollisionMessage"},
            {CreateClientPathMessage(std::vector<NetworkVector>()).getType(), 0x71957628u, "CreateClientPathMessage"},
            {DestroyClientPathMessage().getType(), 0xA75E85EBu, "DestroyClientPathMessage"},
            {NewbieTutorialRequest("x").getType(), 0x90DD61AFu, "NewbieTutorialRequest"},
            {DebugTransformMessage(Transform(), 0).getType(), 0xD0CDAA62u, "DebugTransformMessage"},
            {PlayClientEffectObjectMessage(1, "a", "b").getType(), 0x8855434Au, "PlayClientEffectObjectMessage"},
            {PlayClientEffectLocMessage("a", "b", NetworkVector(), 0, 0).getType(), 0x02949E74u, "PlayClientEffectLocMessage"},
            {PlayClientEventObjectMessage(1, "a", "b").getType(), 0xAF83C3F2u, "PlayClientEventObjectMessage"},
            {ClientCreateCharacterSuccess(1).getType(), 0x1DB575CCu, "ClientCreateCharacterSuccess"},
            {ClientCreateCharacterFailed(std::u16string(), StringIdWire()).getType(), 0xDF333C6Eu, "ClientCreateCharacterFailed"},
            {ClientRandomNameResponse("", std::u16string(), StringIdWire()).getType(), 0xE85FB868u, "ClientRandomNameResponse"},
            {ClientMfdStatusUpdateMessage("", 0, NetworkVector()).getType(), 0x2D2D6EE1u, "ClientMfdStatusUpdateMessage"},
            {GalaxyLoopTimesResponse(0, 0).getType(), 0x4E428088u, "GalaxyLoopTimesResponse"},
            {PlanetTravelPointListResponse("", std::vector<std::string>(), std::vector<NetworkVector>(), std::vector<int32_t>(), std::vector<bool>()).getType(), 0x4D32541Fu, "PlanetTravelPointListResponse"},
            {StatMigrationTargetsMessage(std::vector<int32_t>(), 0).getType(), 0xEFAC38C4u, "StatMigrationTargetsMessage"},
            {CloseHolocronMessage().getType(), 0xC0938A9Du, "CloseHolocronMessage"},
            {OpenHolocronToPageMessage("x").getType(), 0x7CB65021u, "OpenHolocronToPageMessage"},
            {EnterTicketPurchaseModeMessage("a", "b").getType(), 0x904DAE1Au, "EnterTicketPurchaseModeMessage"},
            {EnterStructurePlacementModeMessage(1, "a").getType(), 0xE8A54DC1u, "EnterStructurePlacementModeMessage"},
            {ResourceHarvesterActivatePageMessage(1).getType(), 0xBD18C679u, "ResourceHarvesterActivatePageMessage::MESSAGE_TYPE"},
            {ConGenericMessage("a", 1).getType(), 0x08C5FC76u, "ConGenericMessage"},
            {ExecuteConsoleCommand("x").getType(), 0xB1CFCE1Cu, "ExecuteConsoleCommand"},
        };
        for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); ++i)
        {
            ++g_checks;
            if (t[i].type != t[i].core3)
            {
                ++g_failures;
                std::printf("FAIL type of %s: %08X, Core3 %08X\n", t[i].what, t[i].type, t[i].core3);
            }
        }
    }

    // ---- hand-assembled wire bytes ------------------------------------------------------------------------------------------
    void testKnownAnswers()
    {
        {   // DestroyShipMessage: count 3, type, NetworkId, float
            Bytes e = header(3, 0x5C680884u);
            P(e, int64_t(0x0001000000000123LL));
            P(e, 0.5f);
            CHECK(bytesOf(DestroyShipMessage(0x0001000000000123LL, 0.5f).pack()) == e);
        }
        {   // PlayClientEffectObjectMessage: file, aux, object id (Core3 builder order)
            Bytes e = header(4, 0x8855434Au);
            P(e, std::string("clienteffect/x.cef"));
            P(e, std::string("hold_r"));
            P(e, int64_t(77));
            CHECK(bytesOf(PlayClientEffectObjectMessage(77, "clienteffect/x.cef", "hold_r").pack()) == e);
        }
        {   // ClientRandomNameResponse: race, name, StringId{ui, 0, name_approved}
            StringIdWire sid;
            sid.table = "ui";
            sid.text = "name_approved";
            Bytes e = header(4, 0xE85FB868u);
            P(e, std::string("object/creature/player/human_male.iff"));
            P(e, std::u16string(u"Bib"));
            P(e, std::string("ui"));
            P(e, uint32_t(0));
            P(e, std::string("name_approved"));
            CHECK(bytesOf(ClientRandomNameResponse("object/creature/player/human_male.iff", u"Bib", sid).pack()) == e);
        }
        {   // ClientCreateCharacterFailed (Core3: empty Unicode, "ui", 0, error)
            StringIdWire sid;
            sid.table = "ui";
            sid.text = "name_declined_in_use";
            Bytes e = header(3, 0xDF333C6Eu);
            P(e, uint32_t(0));
            P(e, std::string("ui"));
            P(e, uint32_t(0));
            P(e, std::string("name_declined_in_use"));
            CHECK(bytesOf(ClientCreateCharacterFailed(std::u16string(), sid).pack()) == e);
        }
        {   // GalaxyLoopTimesResponse(last, current): the wire order is current, last (the exe's constructor stores its 2nd argument first)
            Bytes e = header(3, 0x4E428088u);
            P(e, uint32_t(34));
            P(e, uint32_t(12));
            CHECK(bytesOf(GalaxyLoopTimesResponse(12, 34).pack()) == e);
        }
        {   // StatMigrationTargetsMessage: nine targets then pointsLeft (Core3 order)
            std::vector<int32_t> v;
            Bytes e = header(11, 0xEFAC38C4u);
            for (int i = 0; i < 9; ++i)
            {
                v.push_back(100 + i);
                P(e, int32_t(100 + i));
            }
            P(e, int32_t(7));
            CHECK(bytesOf(StatMigrationTargetsMessage(v, 7).pack()) == e);
        }
        {   // PlanetTravelPointListResponse in the 2005 layout (no sequence id)
            std::vector<std::string> names;
            names.push_back("a");
            names.push_back("bc");
            std::vector<NetworkVector> pts(2);
            pts[0].x = 1.0f; pts[1].z = 2.0f;
            std::vector<int32_t> costs;
            costs.push_back(10);
            costs.push_back(20);
            std::vector<bool> inter;
            inter.push_back(true);
            inter.push_back(false);
            Bytes e = header(6, 0x4D32541Fu);
            P(e, std::string("naboo"));
            P(e, uint32_t(2)); P(e, std::string("a")); P(e, std::string("bc"));
            P(e, uint32_t(2)); P(e, 1.0f); P(e, 0.0f); P(e, 0.0f); P(e, 0.0f); P(e, 0.0f); P(e, 2.0f);
            P(e, uint32_t(2)); P(e, int32_t(10)); P(e, int32_t(20));
            P(e, uint32_t(2)); P(e, uint8_t(1)); P(e, uint8_t(0));
            CHECK(bytesOf(PlanetTravelPointListResponse("naboo", names, pts, costs, inter).pack()) == e);
        }
        {   // zero-member messages are just count 1 + type
            CHECK(bytesOf(DestroyClientPathMessage().pack()) == header(1, 0xA75E85EBu));
            CHECK(bytesOf(CloseHolocronMessage().pack()) == header(1, 0xC0938A9Du));
        }
    }

    // ---- packed ship values -------------------------------------------------------------------------------------------------
    void testPackedValues()
    {
        // identity transform at the origin: w = 127, x = y = z = 0, position 0
        PackedTransform id{Transform()};
        CHECK(id.q.w == 127 && id.q.x == 0 && id.q.y == 0 && id.q.z == 0 && id.p.x == 0 && id.p.y == 0 && id.p.z == 0);
        // position scaling: 100 m -> 409 units (4.0958748 per metre, truncated), clamped at +-8000 m
        PackedPosition p(Vector(100.0f, -100.0f, 0.0f));
        CHECK(p.x == 409 && p.y == -409 && p.z == 0);
        PackedPosition far(Vector(1.0e9f, -1.0e9f, 8000.0f));
        CHECK(far.x == far.z && far.y == -far.x && far.x > 32000);
        // velocity: 3 m/s along +z, then -y
        PackedVelocity v(Vector(0.0f, 0.0f, 3.0f));
        CHECK(v.speed == 191); // 3 * 63.998 = 191.99 -> truncated
        CHECK((v.direction & 0xE000) == 0 && ((v.direction >> 6) & 0x3F) == 0 && (v.direction & 0x3F) == 0); // pure +z: x = y = 0
        PackedVelocity vn(Vector(0.0f, -2.0f, 0.0f));
        CHECK((vn.direction & 0x4000) != 0 && (vn.direction & 0x3F) == 62);
        PackedVelocity zero{Vector()};
        CHECK(zero.speed == 0 && zero.direction == 0); // unit-Z fallback: x = y = 0
        // decode of the encode is close to the input
        Vector back = PackedVelocity(Vector(10.0f, 20.0f, -30.0f)).get();
        CHECK(std::fabs(back.x - 10.0f) < 1.5f && std::fabs(back.y - 20.0f) < 1.5f && std::fabs(back.z + 30.0f) < 1.5f);
        // rotation rate: +-pi/2 maps to +-127 and saturates
        PackedRotationRate r;
        r.set(1.5707964f); CHECK(r.value == 127);
        r.set(-1.5707964f); CHECK(r.value == -127);
        r.set(100.0f); CHECK(r.value == 127);
        r.set(0.0f); CHECK(r.value == 0);
        CHECK(std::fabs(r.get()) == 0.0f);
        // transform round trip through the compact form
        Transform t;
        t.setPosition_p(1234.0f, -55.0f, 4321.0f);
        const Transform back2 = PackedTransform(t).get();
        CHECK(std::fabs(back2.matrix[0][3] - 1234.0f) < 0.3f && std::fabs(back2.matrix[2][3] - 4321.0f) < 0.3f);
        // wire transform <-> math transform
        NetTransform n = toNetTransform(t);
        CHECK(n.rotation.w == 1.0f && n.rotation.x == 0.0f && n.position.x == 1234.0f && n.position.y == -55.0f && n.position.z == 4321.0f);
        NetTransform nan = n;
        nan.rotation.x = std::nanf("");
        const Transform fromNan = fromNetTransform(nan);
        CHECK(fromNan.matrix[0][0] == 1.0f && fromNan.matrix[1][1] == 1.0f && fromNan.matrix[0][3] == 1234.0f); // NaN -> identity rotation, position kept
    }

    // ---- round trips with random members ------------------------------------------------------------------------------------------
    void testRoundTrips()
    {
        for (int iter = 0; iter < 200; ++iter)
        {
            Transform tr;
            {
                // a rotation about a random axis
                NetTransform nt = rndNetTransform();
                tr = fromNetTransform(nt);
            }
            CHECK(roundTrip(DestroyShipMessage(rnd64(), rndf(-5, 5))));
            CHECK(roundTrip(DestroyShipComponentMessage(rnd64(), static_cast<int32_t>(rnd()), rndf(-5, 5))));
            NebulaLightningData nl;
            nl.lightningId = static_cast<uint16_t>(rnd()); nl.nebulaId = static_cast<int32_t>(rnd()); nl.syncStampStart = rnd(); nl.syncStampEnd = rnd();
            nl.endpoint0 = rndVec(); nl.endpoint1 = rndVec();
            CHECK(roundTrip(CreateNebulaLightningMessage(nl)));
            CHECK(roundTrip(HyperspaceMessage(rnd64())));
            CHECK(roundTripLoose(ShipUpdateTransformCollisionMessage(rnd64(), fromNetTransform(rndNetTransform()), rndVec(), rnd()), 14));
            const NetworkVector nv = rndVec();
            CHECK(roundTrip(ShipUpdateTransformMessage(static_cast<uint16_t>(rnd()), tr, Vector(nv.x / 100, nv.y / 100, nv.z / 100), rndf(-3, 3), rndf(-3, 3), rndf(-3, 3), rnd())));
            CHECK(roundTrip(UpdateMissileMessage(static_cast<int32_t>(rnd()), rnd64(), static_cast<int32_t>(rnd()), static_cast<int32_t>(rnd() % 4))));
            CHECK(roundTrip(CreateMissileMessage(static_cast<int32_t>(rnd()), rnd64(), rnd64(), rndVec(), rndVec(), static_cast<int32_t>(rnd()), static_cast<int32_t>(rnd()),
                                                 static_cast<int32_t>(rnd()), static_cast<int32_t>(rnd()))));
            CHECK(roundTrip(CreateProjectileMessage(static_cast<uint16_t>(rnd()), static_cast<int32_t>(rnd() % 8), static_cast<int32_t>(rnd() % 8), static_cast<int32_t>(rnd() % 30), tr, rnd())));
            std::vector<NetworkVector> pts;
            for (unsigned i = 0; i < rnd() % 6; ++i)
                pts.push_back(rndVec());
            CHECK(roundTrip(CreateClientPathMessage(pts)));
            {   // the exe's iterator constructor of the zero-member messages never unpacks: the stream stays untouched
                Archive::ByteStream z = DestroyClientPathMessage().pack();
                Archive::ReadIterator zi(z);
                DestroyClientPathMessage back(zi);
                CHECK(zi.getSize() == z.getSize() && back.pack().getSize() == z.getSize());
            }
            CHECK(roundTrip(NewbieTutorialRequest(rndStr(30))));
            CHECK(roundTrip(RequestWatchObjectPath(rnd64(), rnd64(), (rnd() & 1) != 0)));
            CHECK(roundTrip(RequestWatchPathMap(rnd64(), (rnd() & 1) != 0)));
            CHECK(roundTrip(RequestUnstick(rnd64())));
            CHECK(roundTripLoose(DebugTransformMessage(fromNetTransform(rndNetTransform()), rnd64()), 6));
            CHECK(roundTrip(PlayClientEffectObjectMessage(rnd64(), rndStr(40), rndStr(10))));
            { const std::string f = rndStr(40); CHECK(roundTripLoose(PlayClientEffectObjectTransformMessage(rnd64(), f, fromNetTransform(rndNetTransform())), 6 + 2 + f.size())); }
            CHECK(roundTrip(PlayClientEffectLocMessage(rndStr(40), rndStr(10), rndVec(), rnd64(), rndf(-5, 5))));
            CHECK(roundTrip(PlayClientEventObjectMessage(rnd64(), rndStr(40), rndStr(10))));
            { const std::string f = rndStr(40); CHECK(roundTripLoose(PlayClientEventObjectTransformMessage(rnd64(), f, fromNetTransform(rndNetTransform())), 6 + 2 + f.size())); }
            CHECK(roundTrip(PlayClientEventLocMessage(rndStr(40), rndStr(10), rndStr(10), rndVec(), rnd64(), rndf(-5, 5))));
            StringIdWire sid;
            sid.table = rndStr(8); sid.text = rndStr(20); sid.textIndex = 0; // the unpack discards the wire value
            CHECK(roundTrip(ClientCreateCharacter(rndStr(60), rndU(20), rndStr(40), rndStr(12), rndStr(30), rndStr(20), rndStr(20), (rnd() & 1) != 0, rndf(0.7f, 1.5f), rndU(80), (rnd() & 1) != 0)));
            CHECK(roundTrip(ClientCreateCharacterSuccess(rnd64())));
            CHECK(roundTrip(ClientCreateCharacterFailed(rndU(12), sid)));
            CHECK(roundTrip(ClientRandomNameRequest(rndStr(40))));
            CHECK(roundTrip(ClientRandomNameResponse(rndStr(40), rndU(12), sid)));
            {
                Archive::ByteStream z = RefreshCharacterList().pack();
                Archive::ReadIterator zi(z);
                RefreshCharacterList back(zi);
                CHECK(zi.getSize() == z.getSize() && back.pack().getSize() == z.getSize());
            }
            CHECK(roundTrip(DeleteCharacterMessage(rnd(), rnd64())));
            CHECK(roundTrip(DeleteCharacterReplyMessage(static_cast<int32_t>(rnd() % 5))));
            CHECK(roundTrip(ClientMfdStatusUpdateMessage(rndStr(20), rnd64(), rndVec())));
            CHECK(roundTrip(RequestGalaxyLoopTimes()));
            CHECK(roundTrip(GalaxyLoopTimesResponse(rnd(), rnd())));
            CHECK(roundTrip(PlanetTravelPointListRequest(rnd64(), rndStr(12))));
            {
                std::vector<std::string> names; std::vector<NetworkVector> points; std::vector<int32_t> costs; std::vector<bool> inter;
                for (unsigned i = 0, n = rnd() % 5; i < n; ++i)
                {
                    names.push_back(rndStr(15)); points.push_back(rndVec()); costs.push_back(static_cast<int32_t>(rnd() % 1000)); inter.push_back((rnd() & 1) != 0);
                }
                CHECK(roundTrip(PlanetTravelPointListResponse(rndStr(10), names, points, costs, inter)));
            }
            {
                std::vector<int32_t> t9;
                for (int i = 0; i < 9; ++i)
                    t9.push_back(static_cast<int32_t>(rnd()));
                CHECK(roundTrip(StatMigrationTargetsMessage(t9, static_cast<int32_t>(rnd()))));
            }
            CHECK(roundTrip(NewbieTutorialEnableHudElement(rndStr(20), (rnd() & 1) != 0, rndf(0, 10))));
            CHECK(roundTrip(EditStatsMessage(rnd64())));
            CHECK(roundTrip(EditAppearanceMessage(rnd64())));
            CHECK(roundTrip(CloseHolocronMessage()));
            CHECK(roundTrip(OpenHolocronToPageMessage(rndStr(20))));
            CHECK(roundTrip(EnterTicketPurchaseModeMessage(rndStr(10), rndStr(20))));
            CHECK(roundTrip(EnterStructurePlacementModeMessage(rnd64(), rndStr(60))));
            CHECK(roundTrip(ResourceHarvesterActivatePageMessage(rnd64())));
            CHECK(roundTrip(ConGenericMessage(rndStr(120), rnd())));
            CHECK(roundTrip(ExecuteConsoleCommand(rndStr(60))));
            CHECK(roundTrip(GetArticleMessage(rndStr(10), rndStr(5))));
            CHECK(roundTrip(SearchKnowledgeBaseMessage(rndU(30), rndStr(5))));
            CHECK(roundTrip(LogMessage(static_cast<uint64_t>(rnd64()), rndStr(10), rndStr(10), rndStr(100), rndU(40))));
        }
    }

    void testStringIdUnpackDiscardsIndex()
    {
        StringIdWire sid;
        sid.table = "ui";
        sid.textIndex = 0x12345678;
        sid.text = "name_approved";
        ClientRandomNameResponse m("r", u"n", sid);
        Archive::ByteStream b = m.pack();
        Archive::ReadIterator it(b);
        ClientRandomNameResponse back(it);
        CHECK(it.getSize() == 0 && back.getApproval().textIndex == 0 && back.getApproval().table == "ui" && back.getApproval().text == "name_approved");
    }

    // ---- accessors return what the constructor stored --------------------------------------------------------------------------------
    void testAccessors()
    {
        ClientCreateCharacter c("app", u"Name", "race", "tatooine", "hair", "hairdata", "combat_brawler", true, 1.25f, u"bio", true);
        Archive::ByteStream b = c.pack();
        Archive::ReadIterator it(b);
        ClientCreateCharacter d(it);
        CHECK(d.getAppearanceData() == "app" && d.getCharacterName() == u"Name" && d.getRaceTemplate() == "race" && d.getStartingLocation() == "tatooine");
        CHECK(d.getHairTemplate() == "hair" && d.getHairData() == "hairdata" && d.getProfession() == "combat_brawler" && d.getJedi() && d.getHeight() == 1.25f);
        CHECK(d.getBiography() == u"bio" && d.getUseNewbieTutorial());
        CHECK(b.getSize() == 2 + 4 + (2 + 3) + (4 + 8) + (2 + 4) + (2 + 8) + (2 + 4) + (2 + 8) + (2 + 14) + 1 + 4 + (4 + 6) + 1);

        std::vector<int32_t> t9(9);
        for (int i = 0; i < 9; ++i) t9[static_cast<size_t>(i)] = i * i;
        StatMigrationTargetsMessage s(t9, 3);
        CHECK(s.getTarget(0) == 0 && s.getTarget(8) == 64 && s.getPointsLeft() == 3);
        StatMigrationTargetsMessage shortList(std::vector<int32_t>(), 1); // missing entries are zero here (undefined in the original)
        CHECK(shortList.getTarget(4) == 0);

        PlanetTravelPointListResponse r("tatooine", std::vector<std::string>(1, "Mos Eisley"), std::vector<NetworkVector>(1), std::vector<int32_t>(1, 100), std::vector<bool>(1, true));
        CHECK(r.getPlanetName() == "tatooine" && r.getTravelPointNameList().size() == 1 && r.getTravelPointCostList()[0] == 100 && r.getTravelPointInterplanetaryList()[0]);
    }

    // ---- ObjController payloads -------------------------------------------------------------------------------------------------------
    void testControllerPayloads()
    {
        ImageDesignChangeData c(WorldControllerMessageId::ImageDesignChange);
        c.designerId = 11; c.recipientId = 22; c.terminalId = 33; c.newHairSet = true; c.newHairAsset = "hair_human_male_s01.iff"; c.hairCustomizationData = "\x01\x02";
        c.designType = ImageDesignChangeData::DT_PHYSICAL; c.startingTime = 1234567; c.designerRequiredCredits = 100; c.recipientPaidCredits = 50; c.accepted = true;
        c.origin = ImageDesignChangeData::O_RECIPIENT; c.unknownFlag = true; c.bodySkillMod = 1; c.faceSkillMod = 2; c.markingsSkillMod = 3; c.hairSkillMod = 4;
        c.morphParameterChanges["zeta"] = 0.5f;
        c.morphParameterChanges["alpha"] = 1.5f;
        c.indexParameterChanges["idx_b"] = 7;
        c.indexParameterChanges["idx_a"] = 9;
        c.holoEmote = "holo_wave";
        Archive::ByteStream s;
        c.pack(s);
        // hand-assembled expectation: std::map order is ascending by key
        Bytes e;
        P(e, int64_t(11)); P(e, int64_t(22)); P(e, int64_t(33)); P(e, true); P(e, std::string("hair_human_male_s01.iff")); P(e, std::string("\x01\x02"));
        P(e, int32_t(1)); P(e, int32_t(1234567)); P(e, int32_t(100)); P(e, int32_t(50)); P(e, true); P(e, int32_t(1)); P(e, true);
        P(e, int32_t(1)); P(e, int32_t(2)); P(e, int32_t(3)); P(e, int32_t(4));
        P(e, int32_t(2)); P(e, std::string("alpha")); P(e, 1.5f); P(e, std::string("zeta")); P(e, 0.5f);
        P(e, int32_t(2)); P(e, std::string("idx_a")); P(e, int32_t(9)); P(e, std::string("idx_b")); P(e, int32_t(7));
        P(e, std::string("holo_wave"));
        CHECK(bytesOf(s) == e);
        Archive::ReadIterator it(s);
        std::unique_ptr<ControllerMessageData> back = unpackWorldControllerData(WorldControllerMessageId::ImageDesignReject, it);
        CHECK(back && it.getSize() == 0 && back->getMessageId() == WorldControllerMessageId::ImageDesignReject);
        const ImageDesignChangeData *bc = dynamic_cast<const ImageDesignChangeData *>(back.get());
        CHECK(bc && bc->morphParameterChanges.size() == 2 && bc->morphParameterChanges.at("alpha") == 1.5f && bc->indexParameterChanges.at("idx_b") == 7 && bc->holoEmote == "holo_wave");

        // duplicate keys on the wire: the last value wins (map[key] = value)
        Bytes dup;
        P(dup, int64_t(1)); P(dup, int64_t(2)); P(dup, int64_t(3)); P(dup, false); P(dup, std::string()); P(dup, std::string());
        P(dup, int32_t(0)); P(dup, int32_t(0)); P(dup, int32_t(-5)); P(dup, int32_t(-6)); P(dup, false); P(dup, int32_t(0)); P(dup, false);
        P(dup, int32_t(0)); P(dup, int32_t(0)); P(dup, int32_t(0)); P(dup, int32_t(0));
        P(dup, int32_t(2)); P(dup, std::string("k")); P(dup, 1.0f); P(dup, std::string("k")); P(dup, 2.0f);
        P(dup, int32_t(0)); P(dup, std::string());
        Archive::ReadIterator it2(dup.data(), dup.size());
        ImageDesignChangeData dd;
        dd.unpack(it2);
        CHECK(it2.getSize() == 0 && dd.morphParameterChanges.size() == 1 && dd.morphParameterChanges["k"] == 2.0f);
        CHECK(dd.designerRequiredCredits == -5 && dd.recipientPaidCredits == -6); // stored as read (the original's clamp is dead code)

        ImageDesignStartData st(1, 2, 3, "holo");
        Archive::ByteStream ss;
        st.pack(ss);
        Archive::ReadIterator it3(ss);
        std::unique_ptr<ControllerMessageData> sb = unpackWorldControllerData(WorldControllerMessageId::ImageDesignStart, it3);
        CHECK(sb && it3.getSize() == 0 && static_cast<ImageDesignStartData *>(sb.get())->currentHoloEmote == "holo" && ss.getSize() == 24 + 2 + 4);

        QuestTaskTimerData qt("quest/x", 5, u"Source", 600);
        QuestTaskCounterData qc("quest/y", 6, u"Src", 3, 10);
        DroidCommandProgrammingData dp;
        dp.commands.push_back("cmd1"); dp.commands.push_back("cmd2");
        dp.chipsToAdd.push_back(100); dp.chipsToRemove.push_back(200); dp.chipsToRemove.push_back(300); dp.droidControlDevice = 400;
        ControllerMessageData *list[] = {&qt, &qc, &dp};
        for (size_t i = 0; i < 3; ++i)
        {
            Archive::ByteStream x;
            list[i]->pack(x);
            Archive::ReadIterator xi(x);
            std::unique_ptr<ControllerMessageData> y = unpackWorldControllerData(list[i]->getMessageId(), xi);
            Archive::ByteStream z;
            if (y)
                y->pack(z);
            CHECK(y && xi.getSize() == 0 && bytesOf(x) == bytesOf(z));
        }
        CHECK(!unpackWorldControllerData(0x71, it3)); // not ours
        // truncated input throws
        Archive::ByteStream cut;
        qt.pack(cut);
        Archive::ReadIterator ci(cut.getBuffer(), cut.getSize() - 1);
        bool threw = false;
        try { unpackWorldControllerData(WorldControllerMessageId::QuestTaskTimer, ci); } catch (const Archive::ReadException &) { threw = true; }
        CHECK(threw);
    }
}

int main()
{
    testMessageTypesAgainstCore3();
    testKnownAnswers();
    testPackedValues();
    testRoundTrips();
    testAccessors();
    testStringIdUnpackDiscardsIndex();
    testControllerPayloads();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
