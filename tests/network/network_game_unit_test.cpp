// network_game_unit_test.cpp -- unit tests of the game-layer (in-world) message classes, baseline/delta package parsers,
// controller payloads and the GroundSceneMessages object store. Uses synthetic values only, so it always runs.
#include "BaselineMessages.h"
#include "GroundSceneMessages.h"
#include "GameMessages.h"
#include "ObjControllerMessages.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        ++g_checks;                                                          \
        if (!(cond))                                                         \
        {                                                                    \
            ++g_failures;                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                    \
    } while (0)

    typedef std::vector<uint8_t> Bytes;
    Bytes bytesOf(const Archive::ByteStream &b) { return Bytes(b.getBuffer(), b.getBuffer() + b.getSize()); }

    // pack, unpack into a new T from the bytes, pack again: must be identical and consume everything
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

    template <typename T> void P(Archive::ByteStream &s, const T &v) { Archive::put(s, v); }


    // ---- known answers --------------------------------------------------------------------------------------------------
    void testSceneMessages()
    {
        // SceneEndBaselines: u16 count 2, type 0x2C436037, NetworkId (Core3 constant 0x2C436037)
        SceneEndBaselines end(0x0001000001e05b64LL);
        Bytes b;
        CHECK(roundTrip(end, &b));
        const Bytes expect = {0x02, 0x00, 0x37, 0x60, 0x43, 0x2c, 0x64, 0x5b, 0xe0, 0x01, 0x00, 0x00, 0x01, 0x00};
        CHECK(b == expect);

        NetTransform t;
        t.rotation = {0, 0.5f, 0, 0.75f};
        t.position = {3500.5f, 5.0f, -4800.25f};
        SceneCreateObjectByCrc create(0x123456789ALL, t, 0xDEADBEEF, true);
        CHECK(roundTrip(create, &b));
        CHECK(b.size() == 47); // 2 + 4 + 8 + 28 + 4 + 1 (the original client sends 47 bytes)
        CHECK(create.getType() == 0xFE89DDEA);
        {
            Archive::ByteStream a = create.pack();
            Archive::ReadIterator it(a);
            SceneCreateObjectByCrc c2(it);
            CHECK(c2.getObjectId() == 0x123456789ALL && c2.getTemplateCrc() == 0xDEADBEEF && c2.getHyperspace());
            CHECK(c2.getTransform().rotation.w == 0.75f && c2.getTransform().position.z == -4800.25f);
        }
        SceneCreateObjectByName byName(77, t, "object/creature/player/shared_human_male.iff", false);
        CHECK(roundTrip(byName));
        SceneDestroyObject destroy(5, false);
        CHECK(roundTrip(destroy, &b) && b.size() == 15);

        UpdateContainmentMessage cont(10, 20, -1);
        CHECK(roundTrip(cont, &b) && b.size() == 26);
        UpdateTransformMessage ut(99, 13829, 20, -19561, 3, 0, 0x42);
        CHECK(roundTrip(ut, &b) && b.size() == 26);
        CHECK(std::fabs(ut.getPositionX() - 3457.25f) < 1e-3f && std::fabs(ut.getPositionZ() + 4890.25f) < 1e-3f);
        UpdateTransformWithParentMessage utp(1, 2, -90, -7, 3, 3, 0, 0x33);
        CHECK(roundTrip(utp, &b) && b.size() == 34);
        UpdatePvpStatusMessage pvp(0x10, 0, 3);
        CHECK(roundTrip(pvp, &b) && b.size() == 22);
        UpdateCellPermissionMessage cell(true, 0x1085fb);
        CHECK(roundTrip(cell, &b) && b.size() == 15);
        AttributeListMessage attr(5, {{"res_quality", u"1000"}, {"res_decay_resist", u"500"}});
        CHECK(roundTrip(attr));
        ServerWeatherMessage weather(1, {-0.2f, 0, 0.57f});
        CHECK(roundTrip(weather, &b) && b.size() == 22);
    }

    void testChatAndMisc()
    {
        CHECK(roundTrip(ChatSystemMessage(2, u"hello", u"")));
        ChatAvatarId a;
        a.galaxy = "Galaxy";
        a.name = "someone";
        CHECK(roundTrip(ChatInstantMessageToCharacter(a, u"hi", u"", 7)));
        CHECK(roundTrip(ChatInstantMessageToClient(a, u"hi", u"")));
        CHECK(roundTrip(ChatOnSendInstantMessage(0, 7)));
        CHECK(roundTrip(ChatSendToRoom(u"msg", u"", 0xac19ff64, 2)));
        CHECK(roundTrip(ChatRoomMessage(a, 4, u"msg", u"")));
        Bytes b;
        ChatCreateRoom create(true, false, "SWG.Galaxy.Auction", "", 1);
        CHECK(roundTrip(create, &b));
        CHECK(b.size() == 2 + 4 + 1 + 1 + 2 + (2 + 18) + 2 + 4); // bool, bool, empty string, path, empty title, seq
        CHECK(roundTrip(ChatEnterRoomById(1, 0xac19ff64), &b) && b.size() == 14);
        CHECK(roundTrip(ChatQueryRoom(1, "SWG.Galaxy.Auction")));
        CHECK(roundTrip(ChatRequestRoomList(), &b) && b.size() == 6);
        ChatRoomData room;
        room.roomId = 0xac19ff64;
        room.path = "SWG.Galaxy.Auction";
        room.owner = a;
        room.creator = a;
        room.moderators.push_back(a);
        CHECK(roundTrip(ChatOnCreateRoom(0, room, 3)));
        CHECK(roundTrip(ChatOnEnteredRoom(a, 0, 1, 2)));
        CHECK(roundTrip(ChatOnDestroyRoom(a, 0, 1, 2)));
        CHECK(roundTrip(ChatOnLeaveRoom(a, 0, 1, 2)));
        CHECK(roundTrip(ChatRoomList({room, room})));
        CHECK(roundTrip(ChatQueryRoomResults({a}, {}, {}, {}, 1, room)));
        CHECK(roundTrip(ChatOnGetFriendsList(5, {})) && roundTrip(ChatOnGetIgnoreList(5, {a})));
        PersistentMailData mail;
        mail.senderName = "@city/city:new_city_from";
        mail.galaxy = "Galaxy";
        mail.mailId = 0xdee85c51;
        mail.headerOnly = 1;
        mail.subject = u"@city/city:subject";
        mail.timestamp = 0x6ad24 & 0xffff;
        CHECK(roundTrip(ChatPersistentMessageToClient(mail)));
        CHECK(roundTrip(ConnectPlayerMessage(0)) && roundTrip(ConnectPlayerResponseMessage(0)) && roundTrip(NewTicketActivityMessage(0)));
        CHECK(roundTrip(RequestCategoriesMessage("en")) && roundTrip(NewbieTutorialResponse("clientReady")));
        RawTail empty;
        empty.bytes = {0, 0, 0, 0};
        CHECK(roundTrip(RequestCategoriesResponseMessage(0, empty)) && roundTrip(CommoditiesItemTypeListResponse("Core3.0", empty)));
        CHECK(roundTrip(NewTicketActivityResponseMessage(false, 0)));
        CHECK(roundTrip(FactionResponseMessage("", 0, 0, 0, {"a"}, {1.0f})));
        CHECK(roundTrip(PlayerMoneyResponse(2618, 99999576)) && roundTrip(GuildRequestMessage(3)) && roundTrip(GuildResponseMessage(3, "", "")));
        CHECK(roundTrip(CharacterSheetResponseMessage()));
        CHECK(roundTrip(BadgesResponseMessage(4, {1, 2, 3})));
        ObjectMenuSelectMessage sel(0x01e05c37LL, 7);
        CHECK(roundTrip(sel, &b) && b.size() == 15 && sel.getType() == 0x7CA18726);
    }

    // ---- controller -----------------------------------------------------------------------------------------------------
    void testController()
    {
        CHECK(commandHash("SpatialChatInternal") == 0x7C8D63D4);
        CHECK(commandHash("getattributesbatch") == 0x164550EF);
        NetTransform t;
        t.rotation = {0, 0, 0, 1};
        t.position = {1, 2, 3};
        auto m = makeDataTransformMessage(0x0134c4fcLL | (1LL << 48), 123456, 7, t, 0.f);
        Bytes b = bytesOf(m->pack());
        CHECK(b.size() == 62); // the original client sends 62 bytes for a DataTransform
        CHECK(m->getFlags() == 0x21 && m->getMessageId() == 0x71 && m->getValueBits() == 123456);
        {
            Archive::ReadIterator it(b.data(), b.size());
            ObjControllerMessage back(it);
            CHECK(it.getSize() == 0);
            const DataTransformData *d = back.dataAs<DataTransformData>();
            CHECK(d && d->counter == 7 && d->transform.position.y == 2 && d->transform.rotation.w == 1);
        }
        auto chat = makeSpatialChatMessage(5, 0, u"hello there");
        const CommandQueueEnqueueData *c = chat->dataAs<CommandQueueEnqueueData>();
        CHECK(c && c->commandHash == 0x7C8D63D4 && c->params == u"0 0 0 0 1 hello there" && chat->getFlags() == 0x23);
        RadialMenuEntry e;
        e.id = 1; e.radialType = 7; e.flags = 1;
        auto menu = makeObjectMenuRequestMessage(5, 6, {e}, 1);
        CHECK(menu->getMessageId() == 0x146 && menu->dataAs<ObjectMenuData>()->entries.size() == 1);
        {
            Bytes mb = bytesOf(menu->pack());
            CHECK(mb.size() == 55); // 55 bytes on the wire (one entry, empty label)
        }
        // every implemented payload round trips through the factory; an unknown id keeps its bytes
        Bytes raw = {1, 2, 3, 4, 5};
        Archive::ReadIterator it(raw.data(), raw.size());
        auto unk = unpackControllerData(0x7777, it);
        CHECK(!unk->isKnown() && static_cast<UnknownControllerData *>(unk.get())->bytes == raw && it.getSize() == 0);
        PostureData post;
        post.posture = 8;
        ObjControllerMessage pm(0x1B, 77, std::make_shared<PostureData>(post), 0);
        CHECK(roundTrip(pm));
    }

    // ---- baselines ----------------------------------------------------------------------------------------------------------
    void putAscii(Archive::ByteStream &s, const std::string &v) { Archive::put(s, v); }
    void putTangible3(Archive::ByteStream &s)
    {
        P(s, 100.0f);
        putAscii(s, "obj_n");
        P(s, uint32_t(0));
        putAscii(s, "weapon_name");
        P(s, std::u16string(u"Name"));
        P(s, int32_t(1));
        putAscii(s, "");
        P(s, uint32_t(0)); // components size
        P(s, uint32_t(0)); // counter
        P(s, uint32_t(0x21)); // options
        P(s, int32_t(0));
        P(s, int32_t(0));
        P(s, int32_t(1000));
        P(s, uint8_t(1));
    }

    void testBaselines()
    {
        // TANO3
        Archive::ByteStream s;
        P(s, uint16_t(11));
        putTangible3(s);
        ParsedBaseline pb;
        parseBaselinePackage(ObjectTag::TANO, 3, s.getBuffer(), s.getSize(), pb);
        CHECK(pb.known && pb.ok && pb.leftover == 0 && pb.operandCount == 11);
        const TangibleShared3 *t = std::get_if<TangibleShared3>(&pb.data);
        CHECK(t && t->complexity == 100.0f && t->objectName.key == "weapon_name" && t->customName == u"Name" && t->maxCondition == 1000 && t->visible);

        // CREO3 = TANO3 + 7 operands
        Archive::ByteStream c3;
        P(c3, uint16_t(18));
        putTangible3(c3);
        P(c3, uint8_t(8));   // posture
        P(c3, uint8_t(0));   // faction rank
        P(c3, int64_t(0));   // link
        P(c3, 1.0f);         // height
        P(c3, int32_t(0));   // shock
        P(c3, int64_t(0x100)); // states
        P(c3, uint32_t(2));  // wounds size
        P(c3, uint32_t(5));  // counter
        P(c3, int32_t(1)); P(c3, int32_t(2));
        parseBaselinePackage(ObjectTag::CREO, 3, c3.getBuffer(), c3.getSize(), pb);
        const Creature3 *cr = std::get_if<Creature3>(&pb.data);
        CHECK(pb.ok && pb.leftover == 0 && cr && cr->posture == 8 && cr->stateBitmask == 0x100 && cr->wounds.size() == 2 && cr->woundsCounter == 5);

        // truncated package -> error, not a crash
        parseBaselinePackage(ObjectTag::CREO, 3, c3.getBuffer(), c3.getSize() - 3, pb);
        CHECK(pb.known && !pb.ok);
        // unknown package -> known = false and everything counted as leftover
        parseBaselinePackage(ObjectTag::CREO, 7, c3.getBuffer(), c3.getSize(), pb);
        CHECK(!pb.known && pb.leftover == c3.getSize());

        // GILD3 / PLAY6 small ones
        Archive::ByteStream p6;
        P(p6, uint16_t(3));
        P(p6, uint32_t(0));
        P(p6, uint8_t(0));
        parseBaselinePackage(ObjectTag::PLAY, 6, p6.getBuffer(), p6.getSize(), pb);
        CHECK(pb.ok && pb.leftover == 0 && std::get_if<Player6>(&pb.data));

        // envelope round trip
        BaselinesMessage env(0x1234, ObjectTag::CREO, 3, c3);
        CHECK(roundTrip(env));
        DeltasMessage denv(0x1234, ObjectTag::CREO, 3, c3);
        CHECK(roundTrip(denv));
        CHECK(env.getType() == 0x68A75F0C && denv.getType() == 0x12862153);
        CHECK(ObjectTag::toString(ObjectTag::CREO) == "CREO" && ObjectTag::CREO == 0x4352454F);
    }

    void testDeltas()
    {
        // CREO3 posture delta (as a server sends it): 01 00 | 0b 00 | 07
        const uint8_t d1[] = {0x01, 0x00, 0x0b, 0x00, 0x07};
        ParsedDeltas pd;
        parseDeltaPackage(ObjectTag::CREO, 3, d1, sizeof(d1), pd);
        CHECK(pd.known && pd.ok && pd.leftover == 0 && pd.fields.size() == 1 && pd.fields[0].index == 11 && pd.fields[0].u == 7);
        // CREO6 HAM change: 01 00 | 0d 00 | 01 00 00 00 | 53 00 00 00 | 02 | 06 00 | e8 03 00 00
        const uint8_t d2[] = {0x01, 0x00, 0x0d, 0x00, 0x01, 0x00, 0x00, 0x00, 0x53, 0x00, 0x00, 0x00, 0x02, 0x06, 0x00, 0xe8, 0x03, 0x00, 0x00};
        parseDeltaPackage(ObjectTag::CREO, 6, d2, sizeof(d2), pd);
        CHECK(pd.ok && pd.leftover == 0 && pd.fields.size() == 1 && pd.fields[0].listUpdates == 1 && pd.fields[0].listCounter == 0x53);
        // CREO4 floats
        const uint8_t d3[] = {0x02, 0x00, 0x08, 0x00, 0x96, 0x56, 0xe8, 0x3e, 0x09, 0x00, 0xcd, 0xcc, 0x4c, 0x3f};
        parseDeltaPackage(ObjectTag::CREO, 4, d3, sizeof(d3), pd);
        CHECK(pd.ok && pd.leftover == 0 && pd.fields.size() == 2 && std::fabs(pd.fields[1].f - 0.8f) < 1e-6f);
        // unsupported operand is reported, not guessed
        const uint8_t d4[] = {0x01, 0x00, 0x7f, 0x00, 0x00};
        parseDeltaPackage(ObjectTag::CREO, 3, d4, sizeof(d4), pd);
        CHECK(pd.known && !pd.ok && pd.leftover > 0);
    }

    // ---- object store -------------------------------------------------------------------------------------------------------
    void feed(GroundSceneMessages &w, const GameNetworkMessage &m)
    {
        Archive::ByteStream b = m.pack();
        w.handleMessage(b.getBuffer(), b.getSize());
    }

    void testWorld()
    {
        GroundSceneMessages w;
        CmdStartScene start(false, 1000, "terrain/test.trn", NetworkVector{10, 5, 20}, "object/creature/player/shared_x.iff", 0);
        feed(w, start);
        CHECK(w.hasStartScene() && w.playerId() == 1000 && w.player() == nullptr);

        NetTransform t;
        t.position = {10, 5, 20};
        feed(w, SceneCreateObjectByCrc(1000, t, 0x1234, false));
        Archive::ByteStream c3;
        P(c3, uint16_t(18));
        putTangible3(c3);
        P(c3, uint8_t(0)); P(c3, uint8_t(0)); P(c3, int64_t(0)); P(c3, 1.0f); P(c3, int32_t(0)); P(c3, int64_t(0));
        P(c3, uint32_t(0)); P(c3, uint32_t(0));
        feed(w, BaselinesMessage(1000, ObjectTag::CREO, 3, c3));
        CHECK(w.player() && !w.player()->baselinesComplete && w.player()->tag == ObjectTag::CREO);
        feed(w, SceneEndBaselines(1000));
        CHECK(w.player()->baselinesComplete && w.endBaselinesCount() == 1);
        CHECK(w.stats().at("BaselinesMessage").parseErrors == 0);

        // posture delta
        Archive::ByteStream d;
        P(d, uint16_t(1)); P(d, uint16_t(11)); P(d, uint8_t(8));
        feed(w, DeltasMessage(1000, ObjectTag::CREO, 3, d));
        CHECK(w.player()->posture == 8);

        feed(w, UpdateTransformMessage(1000, 400, 20, -800, 1, 0, 0));
        CHECK(std::fabs(w.player()->transform.position.x - 100.f) < 1e-4f && std::fabs(w.player()->transform.position.z + 200.f) < 1e-4f);
        feed(w, UpdateContainmentMessage(1000, 55, 4));
        CHECK(w.player()->parentId == 55 && w.player()->containmentSlot == 4);

        // unknown object: counted, no crash
        feed(w, UpdateTransformMessage(424242, 1, 1, 1, 1, 0, 0));
        CHECK(w.transformsForUnknownObject() == 1);

        // controller posture + local movement
        feed(w, ObjControllerMessage(0x1B, 1000, std::make_shared<PostureData>(), 0));
        CHECK(w.player()->posture == 0);
        NetTransform moved;
        moved.position = {11, 5, 21};
        w.noteLocalMovement(moved, 3);
        CHECK(w.player()->transform.position.x == 11.f && w.player()->transformSequence == 3);

        feed(w, SceneDestroyObject(1000, false));
        CHECK(w.player() == nullptr && w.destroyedCount() == 1);

        // an unknown message type is reported as unimplemented
        GameNetworkMessage unknown("SomethingTheClientNeverHad");
        Archive::ByteStream ub = unknown.pack();
        CHECK(w.handleMessage(ub.getBuffer(), ub.getSize()) == GroundSceneMessages::Result::Unimplemented && w.unimplementedTypes().size() == 1);
        // truncated message -> parse error, no crash
        Archive::ByteStream tb = SceneCreateObjectByCrc(1, t, 1, false).pack();
        CHECK(w.handleMessage(tb.getBuffer(), tb.getSize() - 5) == GroundSceneMessages::Result::ParseError);
    }
}

int main()
{
    testSceneMessages();
    testChatAndMisc();
    testController();
    testBaselines();
    testDeltas();
    testWorld();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    std::printf("RESULT %s\n", g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
