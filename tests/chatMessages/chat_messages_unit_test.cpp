// chat_messages_unit_test.cpp -- behaviour of the chat / persistent-message / chat-room / SUI message classes.
//
// The expected byte strings are assembled here with a tiny INDEPENDENT encoder (Enc), field by field in the wire order that was
// read from the constructors of the original (see ChatMessages.h / SuiMessages.h), never with the classes under test.
// The message-type constants of the 13 messages that Core3 also implements are Core3's own,
// so the CRC of the name is checked against a third-party source.
#include "ChatMessages.h"
#include "SuiMessages.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                                                                   \
    do {                                                                                                              \
        ++g_checks;                                                                                                   \
        if (!(cond)) {                                                                                                \
            ++g_failures;                                                                                             \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                               \
        }                                                                                                             \
    } while (0)

    typedef std::vector<uint8_t> Bytes;

    struct Enc
    {
        Bytes b;
        Enc &u8(unsigned v) { b.push_back(static_cast<uint8_t>(v)); return *this; }
        Enc &u16(unsigned v) { u8(v & 0xff); u8((v >> 8) & 0xff); return *this; }
        Enc &u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); return *this; }
        Enc &i64(int64_t v) { u32(static_cast<uint32_t>(static_cast<uint64_t>(v) & 0xffffffffu)); u32(static_cast<uint32_t>(static_cast<uint64_t>(v) >> 32)); return *this; }
        Enc &f32(float f) { uint32_t v; std::memcpy(&v, &f, 4); return u32(v); }
        Enc &str(const std::string &s)
        {
            if (s.size() < 0xFFFF) u16(static_cast<unsigned>(s.size())); else { u16(0xFFFF); u32(static_cast<uint32_t>(s.size())); }
            b.insert(b.end(), s.begin(), s.end());
            return *this;
        }
        Enc &ustr(const std::u16string &s)
        {
            u32(static_cast<uint32_t>(s.size()));
            for (char16_t c : s) u16(c);
            return *this;
        }
        Enc &avatar(const char *game, const char *galaxy, const char *name) { return str(game).str(galaxy).str(name); }
        // u16 member count (type member included), u32 Crc of the name
        Enc &header(const char *name, unsigned members) { u16(members + 1); return u32(GameNetworkMessage::calculateType(name)); }
    };

    ChatAvatarId av(const char *galaxy, const char *name)
    {
        ChatAvatarId a;
        a.game = "SWG";
        a.galaxy = galaxy;
        a.name = name;
        return a;
    }

    bool same(const Archive::ByteStream &s, const Bytes &e)
    {
        return s.getSize() == e.size() && (e.empty() || std::memcmp(s.getBuffer(), e.data(), e.size()) == 0);
    }

    // pack must equal `expected`; unpack(expected) must consume all bytes and re-pack identically; every strict prefix must
    // throw Archive::ReadException (a truncated stream is never accepted silently)
    template <class T>
    void roundTrip(const T &msg, const Bytes &expected, const char *what)
    {
        ++g_checks;
        if (!same(msg.pack(), expected))
        {
            ++g_failures;
            std::printf("FAIL %s: pack differs from the independently encoded bytes\n", what);
            return;
        }
        // GameNetworkMessage::unpack consumes the whole message including the header
        Archive::ReadIterator it(expected.data(), expected.size());
        T back(it);
        ++g_checks;
        if (it.getSize() != 0 || !same(back.pack(), expected))
        {
            ++g_failures;
            std::printf("FAIL %s: unpack/re-pack differs (left %zu)\n", what, it.getSize());
        }
    }

    template <class T>
    void truncationThrows(const Bytes &expected, const char *what)
    {
        // The ctor unpack reads the u16 count + members; prefixes shorter than the full message must throw
        // (cut at every member boundary is covered implicitly by cutting at every byte for short messages).
        int bad = 0;
        for (size_t cut = 0; cut + 1 < expected.size() && cut < 400; ++cut)
        {
            Archive::ReadIterator it(expected.data(), cut);
            bool threw = false;
            try { T t(it); }
            catch (const Archive::ReadException &) { threw = true; }
            if (!threw) ++bad;
        }
        ++g_checks;
        if (bad)
        {
            ++g_failures;
            std::printf("FAIL %s: %d truncated prefixes were accepted\n", what, bad);
        }
    }

#define EXPECT_TYPE(Class, crc)                                                                                       \
    CHECK(GameNetworkMessage::calculateType(Class::kMessageName) == (crc))

    void testCoreCrcs()
    {
        // Core3 constants
        EXPECT_TYPE(ChatFriendsListUpdate, 0x6CD2FCD8u);
        EXPECT_TYPE(ChatOnAddModeratorToRoom, 0x36A03858u);
        EXPECT_TYPE(ChatOnConnectAvatar, 0xD72FE9BEu);
        EXPECT_TYPE(ChatOnInviteToRoom, 0x493FE74Au);
        EXPECT_TYPE(ChatOnReceiveRoomInvitation, 0xC17EB06Du);
        EXPECT_TYPE(ChatOnRemoveModeratorFromRoom, 0x1342FC47u);
        EXPECT_TYPE(ChatOnSendPersistentMessage, 0x94E7A7AEu);
        EXPECT_TYPE(ChatOnSendRoomMessage, 0xE7B61633u);
        EXPECT_TYPE(ChatOnUninviteFromRoom, 0xBE33C7E8u);
        EXPECT_TYPE(SuiCreatePageMessage, 0xD44B7259u);
        EXPECT_TYPE(SuiForceClosePage, 0x990B5DE0u);
        EXPECT_TYPE(SuiUpdatePageMessage, 0x5F3342F6u);
        EXPECT_TYPE(VerifyPlayerNameResponseMessage, 0xF4C498FDu);
    }

    void testPersistent()
    {
        {
            ChatPersistentMessageToServer m(7, av("Gal", "Bob"), u"Subj", u"Bodyé", u"oob");
            Enc e;
            e.header("ChatPersistentMessageToServer", 5).ustr(u"Bodyé").ustr(u"oob").u32(7).ustr(u"Subj").avatar("SWG", "Gal", "Bob");
            roundTrip(m, e.b, "ChatPersistentMessageToServer");
            truncationThrows<ChatPersistentMessageToServer>(e.b, "ChatPersistentMessageToServer");
            CHECK(m.getSequence() == 7 && m.getSubject() == u"Subj" && m.getMessage() == u"Bodyé" && m.getOutOfBand() == u"oob");
            CHECK(m.getToCharacterName().name == "Bob");
        }
        {
            // the build ctor truncates the body to 4000 characters (substr(0, 4000)); the other texts are untouched
            std::u16string longBody(4001, u'x');
            ChatPersistentMessageToServer m(1, av("G", "N"), std::u16string(5000, u's'), longBody, std::u16string(4500, u'o'));
            CHECK(m.getMessage().size() == 4000);
            CHECK(m.getSubject().size() == 5000 && m.getOutOfBand().size() == 4500);
            ChatPersistentMessageToServer exact(1, av("G", "N"), u"", std::u16string(4000, u'y'), u"");
            CHECK(exact.getMessage().size() == 4000);
        }
        {
            ChatOnSendPersistentMessage m(5, 1);   // (sequence, result): wire is result then sequence
            Enc e;
            e.header("ChatOnSendPersistentMessage", 2).u32(1).u32(5);
            roundTrip(m, e.b, "ChatOnSendPersistentMessage");
            truncationThrows<ChatOnSendPersistentMessage>(e.b, "ChatOnSendPersistentMessage");
            CHECK(m.getResult() == 1 && m.getSequence() == 5);
        }
        {
            ChatDeletePersistentMessage m(0xDEADBEEFu);
            Enc e;
            e.header("ChatDeletePersistentMessage", 1).u32(0xDEADBEEFu);
            roundTrip(m, e.b, "ChatDeletePersistentMessage");
            CHECK(m.getMessageId() == 0xDEADBEEFu);
        }
        {
            ChatDeleteAllPersistentMessages m(0x1122334455667788LL, -2);
            Enc e;
            e.header("ChatDeleteAllPersistentMessages", 2).i64(0x1122334455667788LL).i64(-2);
            roundTrip(m, e.b, "ChatDeleteAllPersistentMessages");
            truncationThrows<ChatDeleteAllPersistentMessages>(e.b, "ChatDeleteAllPersistentMessages");
            CHECK(m.getSourceNetworkId() == 0x1122334455667788LL && m.getTargetNetworkId() == -2);
        }
        {
            ChatOnDeleteAllPersistentMessages m("Target Name", true);
            Enc e;
            e.header("ChatOnDeleteAllPersistentMessages", 2).str("Target Name").u8(1);
            roundTrip(m, e.b, "ChatOnDeleteAllPersistentMessages");
            CHECK(m.getTargetName() == "Target Name" && m.getSuccess());
        }
        {
            ChatRequestPersistentMessage m(3, 9);   // (sequence, messageId): wire is sequence then messageId
            Enc e;
            e.header("ChatRequestPersistentMessage", 2).u32(3).u32(9);
            roundTrip(m, e.b, "ChatRequestPersistentMessage");
            CHECK(m.getSequence() == 3 && m.getMessageId() == 9);
        }
    }

    void testFriends()
    {
        {
            ChatAddFriend m(4, av("Gal", "Friend"));
            Enc e;
            e.header("ChatAddFriend", 2).avatar("SWG", "Gal", "Friend").u32(4);
            roundTrip(m, e.b, "ChatAddFriend");
            truncationThrows<ChatAddFriend>(e.b, "ChatAddFriend");
            CHECK(m.getSequence() == 4 && m.getCharacterName().name == "Friend");
        }
        {
            ChatFriendsListUpdate m(av("Gal", "Pal"), true);
            Enc e;
            e.header("ChatFriendsListUpdate", 2).avatar("SWG", "Gal", "Pal").u8(1);
            roundTrip(m, e.b, "ChatFriendsListUpdate");
            CHECK(m.getIsOnline() && m.getCharacterName().galaxy == "Gal");
        }
    }

    template <class T>
    void roomRequest(const char *name)
    {
        T m(11, av("Gal", "Avatar"), "SWG.Gal.room.x");
        Enc e;
        e.header(name, 3).avatar("SWG", "Gal", "Avatar").str("SWG.Gal.room.x").u32(11);
        roundTrip(m, e.b, name);
        truncationThrows<T>(e.b, name);
        CHECK(m.getSequence() == 11 && m.getRoomName() == "SWG.Gal.room.x" && m.getAvatarId().name == "Avatar");
    }

    template <class T>
    void onRoomResult(const char *name)
    {
        T m(21, 4, "SWG.Gal.room.y", av("Gal", "First"), av("Gal", "Second"));   // (sequence, result, room, first, second)
        Enc e;
        e.header(name, 5).str("SWG.Gal.room.y").avatar("SWG", "Gal", "First").avatar("SWG", "Gal", "Second").u32(4).u32(21);
        roundTrip(m, e.b, name);
        truncationThrows<T>(e.b, name);
        CHECK(m.getSequence() == 21 && m.getResult() == 4 && m.getRoomName() == "SWG.Gal.room.y");
        CHECK(m.getFirstAvatar().name == "First" && m.getSecondAvatar().name == "Second");
    }

    template <class T>
    void onModerator(const char *name)
    {
        T m(6, 8, av("Gal", "Who"), av("Gal", "By"), "SWG.Gal.room.z");   // (resultCode, sequence, avatar, granter, room)
        Enc e;
        e.header(name, 5).avatar("SWG", "Gal", "Who").avatar("SWG", "Gal", "By").u32(6).str("SWG.Gal.room.z").u32(8);
        roundTrip(m, e.b, name);
        truncationThrows<T>(e.b, name);
        CHECK(m.getResultCode() == 6 && m.getSequenceId() == 8 && m.getRoomName() == "SWG.Gal.room.z");
        CHECK(m.getAvatarId().name == "Who" && m.getGranterId().name == "By");
    }

    void testRooms()
    {
        roomRequest<ChatInviteAvatarToRoom>("ChatInviteAvatarToRoom");
        roomRequest<ChatUninviteFromRoom>("ChatUninviteFromRoom");
        roomRequest<ChatBanAvatarFromRoom>("ChatBanAvatarFromRoom");
        roomRequest<ChatUnbanAvatarFromRoom>("ChatUnbanAvatarFromRoom");
        roomRequest<ChatAddModeratorToRoom>("ChatAddModeratorToRoom");
        roomRequest<ChatRemoveModeratorFromRoom>("ChatRemoveModeratorFromRoom");
        onRoomResult<ChatOnBanAvatarFromRoom>("ChatOnBanAvatarFromRoom");
        onRoomResult<ChatOnUnbanAvatarFromRoom>("ChatOnUnbanAvatarFromRoom");
        onRoomResult<ChatOnInviteToRoom>("ChatOnInviteToRoom");
        onRoomResult<ChatOnUninviteFromRoom>("ChatOnUninviteFromRoom");
        onModerator<ChatOnAddModeratorToRoom>("ChatOnAddModeratorToRoom");
        onModerator<ChatOnRemoveModeratorFromRoom>("ChatOnRemoveModeratorFromRoom");
        {
            ChatRemoveAvatarFromRoom m(av("Gal", "Out"), "SWG.Gal.room.q");
            Enc e;
            e.header("ChatRemoveAvatarFromRoom", 2).avatar("SWG", "Gal", "Out").str("SWG.Gal.room.q");
            roundTrip(m, e.b, "ChatRemoveAvatarFromRoom");
            CHECK(m.getAvatarId().name == "Out" && m.getRoomName() == "SWG.Gal.room.q");
        }
        {
            ChatDestroyRoom m(2, 77);   // (sequence, roomId): wire is roomId then sequence
            Enc e;
            e.header("ChatDestroyRoom", 2).u32(77).u32(2);
            roundTrip(m, e.b, "ChatDestroyRoom");
            CHECK(m.getRoomId() == 77 && m.getSequence() == 2);
        }
        {
            ChatOnReceiveRoomInvitation m("SWG.Gal.room.r", av("Gal", "Inviter"));   // (room, invitor): wire is invitor then room
            Enc e;
            e.header("ChatOnReceiveRoomInvitation", 2).avatar("SWG", "Gal", "Inviter").str("SWG.Gal.room.r");
            roundTrip(m, e.b, "ChatOnReceiveRoomInvitation");
            CHECK(m.getRoomName() == "SWG.Gal.room.r" && m.getInvitorAvatar().name == "Inviter");
        }
        {
            ChatOnSendRoomMessage m(12, 0);   // (sequence, result): wire is result then sequence
            Enc e;
            e.header("ChatOnSendRoomMessage", 2).u32(0).u32(12);
            roundTrip(m, e.b, "ChatOnSendRoomMessage");
            CHECK(m.getSequence() == 12 && m.getResult() == 0);
        }
        {
            ChatOnConnectAvatar m;
            Enc e;
            e.header("ChatOnConnectAvatar", 0);
            CHECK(e.b.size() == 6);
            roundTrip(m, e.b, "ChatOnConnectAvatar");
        }
    }

    void testSui()
    {
        {
            VerifyPlayerNameResponseMessage m(true, u"Nameü");
            Enc e;
            e.header("VerifyPlayerNameResponseMessage", 2).u8(1).ustr(u"Nameü");
            roundTrip(m, e.b, "VerifyPlayerNameResponseMessage");
            truncationThrows<VerifyPlayerNameResponseMessage>(e.b, "VerifyPlayerNameResponseMessage");
            CHECK(m.isValid() && m.getPlayerName() == u"Nameü");
        }
        SuiWire::PageData page;
        page.pageId = 42;
        page.pageName = "Script.pageName";
        SuiWire::Command c1;
        c1.type = 3;
        c1.wide.push_back(u"wide1");
        c1.wide.push_back(u"");
        c1.narrow.push_back("narrow");
        SuiWire::Command c2;
        c2.type = 0x1FF;   // only the low byte travels
        page.commands.push_back(c1);
        page.commands.push_back(c2);
        page.associatedObjectId = 0x0102030405060708LL;
        page.maxRangeFromObject = 12.5f;
        Enc body;
        body.u32(42).str("Script.pageName").u32(2);
        body.u8(3).u32(2).ustr(u"wide1").ustr(u"").u32(1).str("narrow");
        body.u8(0xFF).u32(0).u32(0);
        body.i64(0x0102030405060708LL).f32(12.5f).i64(0);   // trailing NetworkId::cms_invalid
        {
            SuiCreatePageMessage m(page);
            Enc e;
            e.header("SuiCreatePageMessage", 1);
            e.b.insert(e.b.end(), body.b.begin(), body.b.end());
            roundTrip(m, e.b, "SuiCreatePageMessage");
            truncationThrows<SuiCreatePageMessage>(e.b, "SuiCreatePageMessage");
            CHECK(m.getPageData().pageId == 42 && m.getPageData().commands.size() == 2);
            // reading: the type byte keeps 0xFF; the trailing NetworkId is read and dropped
            Archive::ReadIterator it(e.b.data(), e.b.size());
            SuiCreatePageMessage back(it);
            CHECK(back.getPageData().commands[1].type == 0xFF);
            CHECK(back.getPageData().associatedObjectId == 0x0102030405060708LL && back.getPageData().maxRangeFromObject == 12.5f);
            CHECK(back.getPageData().commands[0].wide.size() == 2 && back.getPageData().commands[0].narrow[0] == "narrow");
        }
        {
            SuiUpdatePageMessage m(page);
            Enc e;
            e.header("SuiUpdatePageMessage", 1);
            e.b.insert(e.b.end(), body.b.begin(), body.b.end());
            // c2.type 0x1FF packs as 0xFF, so the unpacked page differs from `page`; compare bytes of the first pack only
            ++g_checks;
            if (!same(m.pack(), e.b)) { ++g_failures; std::printf("FAIL SuiUpdatePageMessage pack\n"); }
        }
        {
            SuiEventNotification m(5, 2, 3);
            m.addSubscribedProperty(u"a");
            m.addSubscribedProperty(u"bc");
            Enc e;
            // AutoDeltaVector::pack = u32 count, u32 baselineCommandCount (one INSERT per push_back = 2), elements
            e.header("SuiEventNotification", 3).u32(5).u32(2).u32(2).u32(2).ustr(u"a").ustr(u"bc");
            ++g_checks;
            if (!same(m.pack(), e.b)) { ++g_failures; std::printf("FAIL SuiEventNotification pack\n"); }
            Archive::ReadIterator it(e.b.data(), e.b.size());
            SuiEventNotification back(it);
            CHECK(back.getPageId() == 5 && back.getSubscribedEventIndex() == 2 && back.getPropertyCount() == 2 && back.getProperty(1) == u"bc");
            ++g_checks;
            if (it.getSize() != 0 || !same(back.pack(), e.b)) { ++g_failures; std::printf("FAIL SuiEventNotification re-pack\n"); }
            truncationThrows<SuiEventNotification>(e.b, "SuiEventNotification");
            SuiEventNotification empty(1, 1, 0);
            Enc e2;
            e2.header("SuiEventNotification", 3).u32(1).u32(1).u32(0).u32(0);
            ++g_checks;
            if (!same(empty.pack(), e2.b)) { ++g_failures; std::printf("FAIL SuiEventNotification empty pack\n"); }
        }
        {
            // SUIMessage family: i32 pageId (default -1) follows the type
            SuiForceClosePage m;
            Enc e;
            e.header("SuiForceClosePage", 1).u32(0xFFFFFFFFu);
            roundTrip(m, e.b, "SuiForceClosePage");
            CHECK(m.getPageId() == -1);
            SuiCreatePage cp;
            Enc e1;
            e1.header("SuiCreatePage", 5).u32(0xFFFFFFFFu).str("").u32(0).i64(0).f32(32.0f);   // default maxRange 32.0 (0x42000000)
            roundTrip(cp, e1.b, "SuiCreatePage default");
            cp.setPageId(9);
            cp.setPageName("pg");
            SuiCreatePageCommand cmd;
            cmd.type = 2;
            cmd.parameters.push_back(u"p0");
            cp.setCommands({cmd, SuiCreatePageCommand()});
            cp.setAssociatedObjectId(77);
            cp.setMaxRangeFromObject(3.0f);
            Enc e3;
            e3.header("SuiCreatePage", 5).u32(9).str("pg").u32(2).u32(2).u32(1).ustr(u"p0").u32(0).u32(0).i64(77).f32(3.0f);
            roundTrip(cp, e3.b, "SuiCreatePage");
            truncationThrows<SuiCreatePage>(e3.b, "SuiCreatePage");
            {
                // the original's element loops compare the count signed: a parameter count with the top bit set
                // reads zero parameters and the stream continues with the next element / member
                Enc neg;
                neg.header("SuiCreatePage", 5).u32(9).str("pg").u32(2).u32(2).u32(0x80000001u).u32(4).u32(1).ustr(u"q").i64(77).f32(3.0f);
                Archive::ReadIterator it(neg.b.data(), neg.b.size());
                bool threw = false;
                try
                {
                    SuiCreatePage back(it);
                    CHECK(it.getSize() == 0 && back.getCommands().size() == 2);
                    CHECK(back.getCommands().size() == 2 && back.getCommands()[0].type == 2 && back.getCommands()[0].parameters.empty());
                    CHECK(back.getCommands().size() == 2 && back.getCommands()[1].type == 4 && back.getCommands()[1].parameters.size() == 1);
                    CHECK(back.getAssociatedObjectId() == 77 && back.getMaxRangeFromObject() == 3.0f);
                }
                catch (const Archive::ReadException &)
                {
                    threw = true;
                }
                CHECK(!threw);
            }
            SuiClosedOk ok;
            ok.setPageId(5);
            ok.setText(u"txt");
            SuiClosedOkProperty p;
            p.widget = "w";
            p.property = "pr";
            p.value = u"val";
            ok.setProperties({p});
            Enc e4;
            e4.header("SuiClosedOk", 3).u32(5).ustr(u"txt").u32(1).str("w").str("pr").ustr(u"val");   // Unicode text BEFORE the array
            roundTrip(ok, e4.b, "SuiClosedOk");
            truncationThrows<SuiClosedOk>(e4.b, "SuiClosedOk");
            SuiSetProperty sp;
            sp.setPageId(1);
            sp.setWidget("a.b");
            sp.setProperty("Text");
            sp.setValue(u"v");
            Enc e5;
            e5.header("SuiSetProperty", 4).u32(1).str("a.b").str("Text").ustr(u"v");
            roundTrip(sp, e5.b, "SuiSetProperty");
            truncationThrows<SuiSetProperty>(e5.b, "SuiSetProperty");
        }
    }

    void testHeaderPeek()
    {
        ChatOnSendRoomMessage m(1, 2);
        const Archive::ByteStream bs = m.pack();
        uint16_t count = 0;
        uint32_t type = 0;
        CHECK(GameNetworkMessage::peekHeader(bs.getBuffer(), bs.getSize(), count, type));
        CHECK(count == 3 && type == 0xE7B61633u);
    }
}

int main()
{
    testCoreCrcs();
    testPersistent();
    testFriends();
    testRooms();
    testSui();
    testHeaderPeek();
    std::printf("chat_messages_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
