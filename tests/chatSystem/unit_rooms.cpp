// unit_rooms.cpp -- CuiChatRoomManagerListener and the generated string tables (CuiStringIdsInstantMessage, CuiSounds).
#include "ChatTestSupport.h"

#include "ChatMessages.h"
#include "CuiChatRoomManagerListener.h"
#include "CuiSounds.h"
#include "CuiStringIdsInstantMessage.h"
#include "Emitter.h"
#include "GameMessages.h"
#include "Message.h"
#include "Receiver.h"
#include "SuiMessages.h"
#include "Transceiver.h"

#include <cstring>

namespace ct
{
    namespace
    {
        // records every RoomManager call as one text line
        struct Recorder : CuiChatRoomManagerListener::RoomManager
        {
            std::vector<std::string> log;
            static std::string id(const ChatAvatarId &a) { return a.game + "." + a.galaxy + "." + a.name; }
            void requestRoomsRefresh() override { log.push_back("refresh"); }
            void receiveRoomList(const std::vector<ChatRoomData> &rooms) override
            {
                std::string s = "roomList";
                for (size_t i = 0; i < rooms.size(); ++i)
                    s += " " + std::to_string(rooms[i].roomId) + ":" + rooms[i].path;
                log.push_back(s);
            }
            void receiveRoomQueryResults(const ChatQueryRoomResults &m) override
            {
                log.push_back("query seq=" + std::to_string(m.getSequence()) + " room=" + std::to_string(m.getRoom().roomId) + " participants=" + std::to_string(m.getParticipants().size()) +
                              " invitees=" + std::to_string(m.getInvitees().size()) + " moderators=" + std::to_string(m.getModerators().size()) + " banned=" + std::to_string(m.getBanned().size()));
            }
            void receiveOnEnteredRoom(const ChatOnEnteredRoom &m) override { log.push_back("entered room=" + std::to_string(m.getRoomId()) + " seq=" + std::to_string(m.getSequence()) + " who=" + id(m.getAvatar())); }
            void receiveFailedEnterRoom(uint32_t sequence, uint32_t result) override { log.push_back("enterFailed seq=" + std::to_string(sequence) + " result=" + std::to_string(result)); }
            void receiveOnLeaveRoom(const ChatOnLeaveRoom &m) override { log.push_back("left room=" + std::to_string(m.getRoomId()) + " who=" + id(m.getAvatar())); }
            void receiveChatRoomMessage(const ChatRoomMessage &m) override { log.push_back("roomMessage room=" + std::to_string(m.getRoomId()) + " from=" + id(m.getFrom()) + " text=" + N(m.getMessage())); }
            void receiveOnCreateRoom(uint32_t sequence, uint32_t result, const ChatRoomData &room) override
            {
                log.push_back("created seq=" + std::to_string(sequence) + " result=" + std::to_string(result) + " room=" + std::to_string(room.roomId) + ":" + room.path);
            }
            void receiveOnDestroyRoom(const ChatAvatarId &destroyer, uint32_t result, uint32_t roomId, uint32_t sequence) override
            {
                log.push_back("destroyed by=" + id(destroyer) + " result=" + std::to_string(result) + " room=" + std::to_string(roomId) + " seq=" + std::to_string(sequence));
            }
            void receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &m) override { log.push_back("addModerator room=" + m.getRoomName() + " who=" + id(m.getAvatarId())); }
            void receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &m) override { log.push_back("removeModerator room=" + m.getRoomName() + " who=" + id(m.getAvatarId())); }
            void receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &m) override { log.push_back("invitation room=" + m.getRoomName() + " by=" + id(m.getInvitorAvatar())); }
            void receiveChatOnSendRoomMessage(uint32_t result, uint32_t sequence) override { log.push_back("sendRoomMessage result=" + std::to_string(result) + " seq=" + std::to_string(sequence)); }
            void receiveOnInviteToRoom(uint32_t result, uint32_t sequence) override { log.push_back("invite result=" + std::to_string(result) + " seq=" + std::to_string(sequence)); }
            void receiveOnUninviteFromRoom(uint32_t result, uint32_t sequence) override { log.push_back("uninvite result=" + std::to_string(result) + " seq=" + std::to_string(sequence)); }
            void receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &m) override { log.push_back("ban room=" + m.getRoomName() + " banner=" + id(m.getBanner()) + " bannee=" + id(m.getBannee())); }
            void receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &m) override { log.push_back("unban room=" + m.getRoomName() + " first=" + id(m.getFirstAvatar())); }
        };

        ChatAvatarId avatar(const std::string &name)
        {
            ChatAvatarId a;
            a.game = "SWG";
            a.galaxy = "gal";
            a.name = name;
            return a;
        }

        void deliver(MessageDispatch::Receiver *receiver, const GameNetworkMessage &message)
        {
            const GameMessageEnvelope envelope(message);
            MessageDispatch::Emitter emitter;
            receiver->receiveMessage(emitter, envelope);
        }

        struct VerifySink
        {
            MessageDispatch::Callback callback;
            std::vector<std::pair<bool, UStr> > got;
            VerifySink() { callback.connect(*this, &VerifySink::on, static_cast<CommunityManager::Messages::RequestVerifyPlayerNameResponse *>(nullptr)); }
            void on(const std::pair<bool, UStr> &r) { got.push_back(r); }
        };
    }

    void testRoomListener()
    {
        std::printf("-- CuiChatRoomManagerListener\n");
        CommunityManager::resetForTest();
        Recorder rec;
        CuiChatRoomManagerListener::setRoomManager(&rec);
        CT_CHECK(!CuiChatRoomManagerListener::isInstalled(), "not installed");
        CuiChatRoomManagerListener::install();
        CT_CHECK(CuiChatRoomManagerListener::isInstalled() && CuiChatRoomManagerListener::getReceiver() != nullptr, "installed");
        MessageDispatch::Receiver *const r = CuiChatRoomManagerListener::getReceiver();

        // CmdStartScene (no body)
        {
            MessageDispatch::MessageBase startScene("CmdStartScene");
            MessageDispatch::Emitter emitter;
            r->receiveMessage(emitter, startScene);
            CT_CHECK(rec.log.size() == 1 && rec.log[0] == "refresh", "CmdStartScene refreshes the rooms");
        }
        rec.log.clear();

        // ChatOnConnectAvatar -> CommunityManager
        CT_CHECK(!CommunityManager::isChatSystemConnectedForTest(), "chat system not connected yet");
        deliver(r, ChatOnConnectAvatar());
        CT_CHECK(CommunityManager::isChatSystemConnectedForTest(), "ChatOnConnectAvatar connects the chat system");
        CT_CHECK(rec.log.empty(), "and nothing else");

        // ChatFriendsListUpdate -> CommunityManager::setFriendOnlineStatus(name, online) (the plain name, lower cased as the key)
        deliver(r, ChatFriendsListUpdate(avatar("Hanna"), true));
        const CommunityManager::FriendList &queued = CommunityManager::getQueuedFriendOnlineStatusForTest();
        CommunityManager::FriendList::const_iterator q = queued.find(W("hanna"));
        CT_CHECK(q != queued.end() && q->second.isOnline() && q->second.getName() == W("Hanna"), "friend online status is queued under the plain name");
        deliver(r, ChatFriendsListUpdate(avatar("Hanna"), false));
        q = CommunityManager::getQueuedFriendOnlineStatusForTest().find(W("hanna"));
        CT_CHECK(q != CommunityManager::getQueuedFriendOnlineStatusForTest().end() && !q->second.isOnline(), "and updated");

        // VerifyPlayerNameResponseMessage -> the CommunityManager transceiver
        {
            VerifySink sink;
            deliver(r, VerifyPlayerNameResponseMessage(true, W("Han")));
            CT_CHECK(sink.got.size() == 1 && sink.got[0].first && sink.got[0].second == W("Han"), "verify player name response");
        }

        // rooms
        std::vector<ChatRoomData> rooms(2);
        rooms[0].roomId = 11;
        rooms[0].path = "SWG.gal.Chat.A";
        rooms[1].roomId = 12;
        rooms[1].path = "SWG.gal.Chat.B";
        deliver(r, ChatRoomList(rooms));
        CT_CHECK(rec.log.size() == 1 && rec.log[0] == "roomList 11:SWG.gal.Chat.A 12:SWG.gal.Chat.B", "ChatRoomList [%s]", rec.log.empty() ? "" : rec.log[0].c_str());
        rec.log.clear();

        ChatRoomData room;
        room.roomId = 77;
        room.path = "SWG.gal.Chat.C";
        std::vector<ChatAvatarId> p, i, m, b;
        p.push_back(avatar("a"));
        p.push_back(avatar("b"));
        b.push_back(avatar("c"));
        deliver(r, ChatQueryRoomResults(p, i, m, b, 5, room));
        CT_CHECK(rec.log.size() == 1 && rec.log[0] == "query seq=5 room=77 participants=2 invitees=0 moderators=0 banned=1", "ChatQueryRoomResults [%s]", rec.log.empty() ? "" : rec.log[0].c_str());
        rec.log.clear();

        deliver(r, ChatOnEnteredRoom(avatar("me"), 0, 77, 6));
        deliver(r, ChatOnEnteredRoom(avatar("me"), 3, 78, 7));
        CT_CHECK(rec.log.size() == 2 && rec.log[0] == "entered room=77 seq=6 who=SWG.gal.me" && rec.log[1] == "enterFailed seq=7 result=3", "ChatOnEnteredRoom: result 0 enters, otherwise fails [%s | %s]",
                 rec.log.size() > 0 ? rec.log[0].c_str() : "", rec.log.size() > 1 ? rec.log[1].c_str() : "");
        rec.log.clear();

        deliver(r, ChatOnLeaveRoom(avatar("me"), 0, 77, 8));
        deliver(r, ChatRoomMessage(avatar("bob"), 77, W("hello room"), UStr()));
        deliver(r, ChatOnCreateRoom(0, room, 9));
        deliver(r, ChatOnDestroyRoom(avatar("boss"), 1, 77, 10));
        CT_CHECK(rec.log.size() == 4, "four room events");
        if (rec.log.size() == 4)
        {
            CT_CHECK(rec.log[0] == "left room=77 who=SWG.gal.me", "leave [%s]", rec.log[0].c_str());
            CT_CHECK(rec.log[1] == "roomMessage room=77 from=SWG.gal.bob text=hello room", "room message [%s]", rec.log[1].c_str());
            CT_CHECK(rec.log[2] == "created seq=9 result=0 room=77:SWG.gal.Chat.C", "create (sequence, result, room) [%s]", rec.log[2].c_str());
            CT_CHECK(rec.log[3] == "destroyed by=SWG.gal.boss result=1 room=77 seq=10", "destroy [%s]", rec.log[3].c_str());
        }
        rec.log.clear();

        deliver(r, ChatOnAddModeratorToRoom(2, 11, avatar("mod"), avatar("owner"), "room1"));
        deliver(r, ChatOnRemoveModeratorFromRoom(0, 12, avatar("mod"), avatar("owner"), "room2"));
        deliver(r, ChatOnReceiveRoomInvitation("room3", avatar("inviter")));
        deliver(r, ChatOnSendRoomMessage(13, 4));
        deliver(r, ChatOnInviteToRoom(14, 5, "room4", avatar("x"), avatar("y")));
        deliver(r, ChatOnUninviteFromRoom(15, 6, "room5", avatar("x"), avatar("y")));
        deliver(r, ChatOnBanAvatarFromRoom(16, 0, "room6", avatar("banner"), avatar("bannee")));
        deliver(r, ChatOnUnbanAvatarFromRoom(17, 0, "room7", avatar("unbanner"), avatar("unbannee")));
        const char *const expected[] = {
            "addModerator room=room1 who=SWG.gal.mod",
            "removeModerator room=room2 who=SWG.gal.mod",
            "invitation room=room3 by=SWG.gal.inviter",
            "sendRoomMessage result=4 seq=13",
            "invite result=5 seq=14",
            "uninvite result=6 seq=15",
            "ban room=room6 banner=SWG.gal.banner bannee=SWG.gal.bannee",
            "unban room=room7 first=SWG.gal.unbanner",
        };
        CT_CHECK(rec.log.size() == sizeof(expected) / sizeof(expected[0]), "eight more events (%u)", static_cast<unsigned>(rec.log.size()));
        for (size_t k = 0; k < rec.log.size() && k < sizeof(expected) / sizeof(expected[0]); ++k)
            CT_CHECK(rec.log[k] == expected[k], "event %u [%s] expected [%s]", static_cast<unsigned>(k), rec.log[k].c_str(), expected[k]);
        rec.log.clear();

        deliver(r, ChatOnConnectAvatar());
        rec.log.clear();
        {
            MessageDispatch::MessageBase unknown("ChatSpamLimited");
            MessageDispatch::Emitter emitter;
            r->receiveMessage(emitter, unknown);
            CT_CHECK(rec.log.empty(), "an unknown message type is ignored");
        }

        CuiChatRoomManagerListener::remove();
        CT_CHECK(!CuiChatRoomManagerListener::isInstalled() && CuiChatRoomManagerListener::getReceiver() == nullptr, "removed");
        CuiChatRoomManagerListener::setRoomManager(nullptr);
    }

    // ---- the generated tables ---------------------------------------------------------------------------------------------------------------------------------------
    struct StringIdEntry
    {
        const char *table, *text;
        const StringId &(*accessor)();
    };
    struct SoundEntry
    {
        const char *text;
        const std::string &(*accessor)();
    };
    static const StringIdEntry g_stringIds[] = {
#include "StringIdManifest.inc"
    };
    static const SoundEntry g_sounds[] = {
#include "SoundManifest.inc"
    };

    void testTables()
    {
        std::printf("-- StringIds and sound names\n");
        CT_CHECK(sizeof(g_stringIds) / sizeof(g_stringIds[0]) == 28, "28 ids");
        CT_CHECK(sizeof(g_sounds) / sizeof(g_sounds[0]) == 26, "26 sounds");
        for (size_t i = 0; i < sizeof(g_stringIds) / sizeof(g_stringIds[0]); ++i)
        {
            const StringId &id = g_stringIds[i].accessor();
            CT_CHECK(id.getTable() == g_stringIds[i].table && id.getText() == g_stringIds[i].text, "StringId %s:%s", g_stringIds[i].table, g_stringIds[i].text);
        }
        for (size_t i = 0; i < sizeof(g_sounds) / sizeof(g_sounds[0]); ++i)
            CT_CHECK(g_sounds[i].accessor() == g_sounds[i].text, "sound %s", g_sounds[i].text);
        // the sounds the code plays and the sound the mail manager asks for are in the table
        CT_CHECK(CuiSounds::incoming_im() == "incoming_im" && CuiSounds::incoming_mail() == "incoming_mail", "named sounds");
    }
}
