// w9_07_chat_room_unit_test -- CuiChatRoomManager / CuiChatRoomDataNode / CuiChatAvatarId with expectations derived by hand.
// The host is recording, the text of every string id is "<name>" and the prose
// processor yields "name|source|target", so each branch of every result switch is observable.
#include "ChatRoomTestSupport.h"
#include "TestHarness.h"

#include <algorithm>
#include <cstring>

using namespace ChatRoomTest;

namespace
{
    typedef CuiChatRoomManager M;
    typedef M::Messages Msg;

    ChatAvatarId av(const char *game, const char *galaxy, const char *name)
    {
        ChatAvatarId a;
        a.game = game;
        a.galaxy = galaxy;
        a.name = name;
        return a;
    }

    ChatRoomData room(uint32_t id, const char *path)
    {
        ChatRoomData d;
        d.roomId = id;
        d.path = path;
        d.owner = av("SWG", "Bria", "Owner");
        d.creator = av("SWG", "Bria", "Owner");
        return d;
    }

    struct Probes
    {
        Probe<Msg::OtherEntered> otherEntered;
        Probe<Msg::OtherLeft> otherLeft;
        Probe<Msg::SelfEntered> selfEntered;
        Probe<Msg::JoinFailed> joinFailed;
        Probe<Msg::DestroyFailed> destroyFailed;
        Probe<Msg::SelfLeft> selfLeft;
        Probe<Msg::Destroyed> destroyed;
        Probe<Msg::Created> created;
        Probe<Msg::CreateFailed> createFailed;
        Probe<Msg::Modified> modified;
        Probe<Msg::MessageReceived> messageReceived;
        Probe<Msg::StatusMessage> status;
        Probe<Msg::ModeratorAdded> moderatorAdded;
        Probe<Msg::ModeratorRemoved> moderatorRemoved;
        Probe<Msg::PlanetRoomIdChanged> planet;
        Probe<Msg::GroupRoomIdChanged> group;
        Probe<Msg::GuildRoomIdChanged> guild;
        Probe<Msg::NamedRoomIdChanged> named;
        Probe<Msg::InviteeAdded> inviteeAdded;
        Probe<Msg::InviteeRemoved> inviteeRemoved;
        Probe<Msg::Banned> banned;
        Probe<Msg::Unbanned> unbanned;

        void clear()
        {
            otherEntered.log.clear(); otherLeft.log.clear(); selfEntered.log.clear(); joinFailed.log.clear(); destroyFailed.log.clear(); selfLeft.log.clear();
            destroyed.log.clear(); created.log.clear(); createFailed.log.clear(); modified.log.clear(); messageReceived.log.clear(); status.log.clear();
            moderatorAdded.log.clear(); moderatorRemoved.log.clear(); planet.log.clear(); group.log.clear(); guild.log.clear(); named.log.clear();
            inviteeAdded.log.clear(); inviteeRemoved.log.clear(); banned.log.clear(); unbanned.log.clear();
        }
    };

    std::string join(const std::vector<std::string> &v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i)
            s += (i ? ";" : "") + v[i];
        return s;
    }

    std::vector<std::string> names(const CuiChatRoomDataNode &n)
    {
        std::vector<std::string> r;
        for (size_t i = 0; i < n.getChildren().size(); ++i)
            r.push_back(n.getChildren()[i]->name);
        return r;
    }

    std::vector<std::string> avatarNames(const CuiChatRoomDataNode::AvatarVector &v)
    {
        std::vector<std::string> r;
        for (size_t i = 0; i < v.size(); ++i)
            r.push_back(v[i].chatId.name);
        return r;
    }

    void fillStandardRooms()
    {
        M::RoomDataVector rooms;
        rooms.push_back(room(1, "SWG.Bria.system"));
        rooms.push_back(room(2, "SWG.Bria.tatooine.Planet"));
        rooms.push_back(room(3, "SWG.Bria.named.Zeta"));
        rooms.push_back(room(4, "SWG.Bria.Chat.lobby"));
        M::receiveRoomList(rooms);
    }
}

int main()
{
    TestHost host;
    M::resetForTest();
    M::setHost(&host);

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // CuiChatAvatarId: equality ignores case, the order is case sensitive on (game, cluster, name)
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        CHECK(CuiChatAvatarId(av("SWG", "Bria", "Tester")) == CuiChatAvatarId(av("swg", "BRIA", "tester")));
        CHECK(!(CuiChatAvatarId(av("SWG", "Bria", "Tester")) == CuiChatAvatarId(av("SWG", "Bria", "Other"))));
        CHECK(CuiChatAvatarId(av("SWG", "Bria", "Zed")) < CuiChatAvatarId(av("SWG", "Bria", "alpha")));       // 'Z' (0x5A) < 'a' (0x61)
        CHECK(CuiChatAvatarId(av("SWG", "Bria", "b")) < CuiChatAvatarId(av("SWG", "Brib", "a")));            // the cluster is compared before the name
        CHECK(CuiChatAvatarId(av("SWG", "Bria", "a")) < CuiChatAvatarId(av("SWG", "Bria", "ab")));            // a prefix is smaller
        CHECK(!(CuiChatAvatarId(av("SWG", "Bria", "a")) < CuiChatAvatarId(av("SWG", "Bria", "a"))));
        CHECK_STR(CuiChatRoomAvatar::getFullName(av("SWG", "Bria", "Tester")).c_str(), "SWG.Bria.Tester");
        const ChatAvatarId e = CuiChatRoomAvatar::empty();
        CHECK(e.game.empty() && e.galaxy.empty() && e.name.empty());
        const CuiChatAvatarId d;
        CHECK(d.chatId.game.empty() && !d.networkId.isValid());
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // the tree, the search paths and the short paths
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        CHECK_STR(join(p.modified.log).c_str(), "0");
        CHECK_STR(join(p.status.log).c_str(), "0/0:<list_received>");

        const CuiChatRoomDataNode &tree = M::getTree();
        CHECK_STR(join(names(tree)).c_str(), "SWG");
        const CuiChatRoomDataNode *swg = tree.getChildren()[0];
        CHECK_STR(join(names(*swg)).c_str(), "Bria");
        const CuiChatRoomDataNode *bria = swg->getChildren()[0];
        // every new intermediate node is sorted in while it is still unnamed (so it goes first), the vector is sorted by lower case name each time
        CHECK_STR(join(names(*bria)).c_str(), "Chat;named;system;tatooine");
        CHECK_EQ(bria->data.roomId, 0u);                       // a category has no room id

        CHECK(M::findRoomNode(1u) != nullptr);
        CHECK_STR(M::findRoomNode(1u)->data.path.c_str(), "SWG.Bria.system");
        CHECK(M::findRoomNode(0u) == nullptr);
        CHECK(M::findRoomNode(99u) == nullptr);

        // the candidates of a typed name: lower path, planet, planet.chat, cluster, cluster.chat, game, game.chat
        CHECK_EQ(M::findRoomNode(std::string("system"))->data.roomId, 1u);              // swg.bria.system
        CHECK_EQ(M::findRoomNode(std::string("SYSTEM"))->data.roomId, 1u);
        CHECK_EQ(M::findRoomNode(std::string("Planet"))->data.roomId, 2u);              // swg.bria.tatooine.planet
        CHECK_EQ(M::findRoomNode(std::string("lobby"))->data.roomId, 4u);               // swg.bria.chat.lobby
        CHECK_EQ(M::findRoomNode(std::string("named.zeta"))->data.roomId, 3u);          // swg.bria.named.zeta
        CHECK_EQ(M::findRoomNode(std::string("SWG.Bria.Chat.lobby"))->data.roomId, 4u);  // the lower path itself
        CHECK(M::findRoomNode(std::string("nosuchroom")) == nullptr);
        CHECK_EQ(M::findRoomNode(std::string("tatooine"))->data.roomId, 0u);            // a category is found, it has no id
        host.scene = "naboo";
        CHECK(M::findRoomNode(std::string("Planet")) == nullptr);                       // swg.bria.naboo.planet does not exist
        host.scene = "tatooine";

        // short paths: the game, cluster, planet and "Chat." prefixes go; group and guild rooms (and id 0 while their id is 0) show the leaf name
        std::string sp;
        M::getRoomShortPath(*M::findRoomNode(4u), sp);   CHECK_STR(sp.c_str(), "lobby");
        M::getRoomShortPath(*M::findRoomNode(1u), sp);   CHECK_STR(sp.c_str(), "system");
        M::getRoomShortPath(*M::findRoomNode(2u), sp);   CHECK_STR(sp.c_str(), "Planet");
        M::getRoomShortPath(*M::findRoomNode(3u), sp);   CHECK_STR(sp.c_str(), "named.Zeta");
        M::getRoomShortPath(*bria, sp);                  CHECK_STR(sp.c_str(), "Bria");   // roomId 0 == group room id 0: the leaf name (binary behaviour)

        // a new named room is sorted by lower case name, the others keep their place
        ChatRoomData alpha = room(5, "SWG.Bria.alpha");
        M::receiveRoomList(M::RoomDataVector(1, alpha));
        CHECK_STR(join(names(*bria)).c_str(), "alpha;Chat;named;system;tatooine");
        // the same path again updates the node (no second child)
        ChatRoomData alpha2 = room(55, "SWG.Bria.alpha");
        M::receiveRoomList(M::RoomDataVector(1, alpha2));
        CHECK_EQ(static_cast<int>(bria->getChildren().size()), 5);
        CHECK_EQ(M::findRoomNode(std::string("alpha"))->data.roomId, 55u);
        CHECK(M::findRoomNode(5u) == nullptr);
        // a single room list has no "list received" line
        CHECK_EQ(static_cast<int>(p.status.log.size()), 1);
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // entering rooms: the requests, the answers and the room ids
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        host.sent.clear();
        fillStandardRooms();
        p.clear();

        // the planet room announces itself by being entered
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 2, 0));
        CHECK_EQ(M::getPlanetRoomId(), 2u);
        CHECK_STR(join(p.planet.log).c_str(), "2");
        CHECK(!M::isRoomEntered(2));
        CHECK_STR(join(p.modified.log).c_str(), "");

        // the system room needs nothing; the named room is remembered
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 1, 0));
        CHECK_EQ(M::getGroupRoomId(), 0u);
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 3, 0));
        CHECK(M::hasNamedRoom(3));
        CHECK_STR(join(p.named.log).c_str(), "3");
        // an unknown room only warns
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 99, 0));

        // another avatar enters the lobby
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(av("SWG", "Bria", "Other"), 0, 4, 0));
        CHECK_STR(join(p.otherEntered.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Other");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getMembers())).c_str(), "Other");
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);

        // the player enters it by name: one request, remembered until the answer
        Unicode::String result;
        CHECK(M::enterRoom(std::string("lobby"), result));
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatEnterRoomById");
        CHECK_EQ(host.last()->roomId, 4u);
        CHECK_EQ(host.last()->sequence, 1u);
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 1);

        p.clear();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 1));
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);
        CHECK(M::isRoomEntered(4));
        CHECK_STR(join(p.selfEntered.log).c_str(), "SWG.Bria.Chat.lobby");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_EQ(static_cast<int>(host.sent.size()), 2);                    // the entered room is queried
        CHECK_STR(host.last()->type.c_str(), "ChatQueryRoom");
        CHECK_STR(host.last()->text.c_str(), "SWG.Bria.Chat.lobby");
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getMembers())).c_str(), "Other;Tester");
        M::ChatRoomsEnteredVector entered;
        M::getEnteredRooms(entered);
        CHECK_EQ(static_cast<int>(entered.size()), 1);
        CHECK_EQ(entered[0], 4u);
        CHECK(M::findEnteredRoomNode(std::string("lobby")) == M::findRoomNode(4u));
        CHECK(M::findEnteredRoomNode(std::string("Chat.LOBBY")) == M::findRoomNode(4u));
        CHECK(M::findEnteredRoomNode(std::string("system")) == nullptr);   // known, not entered

        // entering again warns and changes nothing
        const size_t before = host.sent.size();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        CHECK_EQ(host.sent.size(), before);
        M::getEnteredRooms(entered);
        CHECK_EQ(static_cast<int>(entered.size()), 1);

        // numbers are room ids, unknown ids and unknown names
        result.clear();
        CHECK(!M::enterRoom(std::string("77"), result));
        CHECK_STR(narrow(result).c_str(), "<not_found>");
        CHECK(M::enterRoom(std::string("3"), result));
        CHECK_EQ(host.last()->roomId, 3u);
        CHECK(!M::enterRoom(std::string(), result));

        host.sent.clear();
        CHECK(!M::enterRoom(std::string("newroom"), result));
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatCreateRoom");
        CHECK_STR(host.last()->text.c_str(), "newroom");
        CHECK(host.last()->flagA);          // public
        CHECK(!host.last()->flagB);         // not moderated
        CHECK_EQ(host.last()->sequence, 1u);
        CHECK_EQ(static_cast<int>(M::getPendingNameCount()), 1);

        // the room list brings it: the pending name is entered, the entered answer removes the name
        host.sent.clear();
        M::RoomDataVector rooms;
        rooms.push_back(room(8, "SWG.Bria.Chat.newroom"));
        M::receiveRoomList(rooms);
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatEnterRoomById");
        CHECK_EQ(host.last()->roomId, 8u);
        CHECK_EQ(static_cast<int>(M::getPendingNameCount()), 1);
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 8, host.last()->sequence));
        CHECK_EQ(static_cast<int>(M::getPendingNameCount()), 0);

        // the join failures
        host.sent.clear();
        p.clear();
        M::enterRoom(4u, nullptr, result);                       // sequence 3 (1: lobby, 2: id 3, 3: newroom by id)
        const uint32_t seq = host.last()->sequence;
        M::receiveFailedEnterRoom(seq, 0xc);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_banned_prose|SWG.Bria.Chat.lobby|");
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 0xd);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_not_invited_prose|SWG.Bria.Chat.lobby|");
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 0x10);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_not_invited_prose|SWG.Bria.Chat.lobby|");
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 5);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_invalid_room_id_prose|SWG.Bria.Chat.lobby|");
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 6);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_invalid_room_name_prose|SWG.Bria.Chat.lobby|");
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 0x24);
        CHECK_STR(join(p.joinFailed.log).c_str(), "");                       // already in the room: no line
        M::enterRoom(4u, nullptr, result);   p.clear();   M::receiveFailedEnterRoom(host.last()->sequence, 77);
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_unknown_prose|SWG.Bria.Chat.lobby|");
        p.clear();   M::receiveFailedEnterRoom(0, 5);                          // no sequence: ignored
        CHECK_STR(join(p.joinFailed.log).c_str(), "");
        p.clear();   M::receiveFailedEnterRoom(4000, 5);                       // an unknown sequence: empty room name
        CHECK_STR(join(p.joinFailed.log).c_str(), "join_fail_invalid_room_id_prose||");
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // leaving, kicking
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        host.sent.clear();
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(av("SWG", "Bria", "Other"), 0, 4, 0));
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        host.sent.clear();
        p.clear();
        Unicode::String result;

        CHECK(!M::leaveRoom(0u, result));                CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        result.clear();   CHECK(!M::leaveRoom(5u, result));   CHECK_STR(narrow(result).c_str(), "<err_entered_room_not_found>");
        result.clear();   CHECK(!M::leaveRoom(std::string("zzz"), result));   CHECK_STR(narrow(result).c_str(), "<err_entered_room_not_found>");
        result.clear();
        CHECK(M::leaveRoom(std::string("lobby"), result));
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatRemoveAvatarFromRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.Tester");
        CHECK_STR(host.last()->text.c_str(), "SWG.Bria.Chat.lobby");

        // kick: the avatar must be a member; the typed name may be short
        host.sent.clear();
        CHECK(M::kick(4u, std::string("other"), result));
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.Other");
        result.clear();
        CHECK(!M::kick(4u, std::string("nobody"), result));   CHECK_STR(narrow(result).c_str(), "<err_no_such_member>");
        result.clear();
        CHECK(!M::kick(std::string("nosuchroom"), std::string("other"), result));   CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();
        CHECK(M::kick(std::string("lobby"), std::string("Bria.Other"), result));      // "cluster.name"
        CHECK(!M::kick(0u, std::string("x"), result));

        // the others leave, then the player
        p.clear();
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(av("SWG", "Bria", "Other"), 0, 4, 0));
        CHECK_STR(join(p.otherLeft.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Other");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getMembers())).c_str(), "Tester");
        p.clear();
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 4, 0));
        CHECK_STR(join(p.selfLeft.log).c_str(), "SWG.Bria.Chat.lobby");
        CHECK(!M::isRoomEntered(4));
        CHECK(M::findEnteredRoomNode(std::string("lobby")) == nullptr);
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getMembers().size()), 0);
        // leaving a room that was not entered warns, nothing is emitted but the modification
        p.clear();
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 4, 0));
        CHECK_STR(join(p.selfLeft.log).c_str(), "");
        CHECK_STR(join(p.modified.log).c_str(), "4");

        // the special rooms: their ids are reset by the player's own leave only
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 2, 0));
        CHECK_EQ(M::getPlanetRoomId(), 2u);
        p.clear();
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(av("SWG", "Bria", "Other"), 0, 2, 0));
        CHECK_EQ(M::getPlanetRoomId(), 2u);
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 2, 0));
        CHECK_EQ(M::getPlanetRoomId(), 0u);
        CHECK_STR(join(p.planet.log).c_str(), "0");
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 3, 0));
        CHECK(M::hasNamedRoom(3));
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(av("SWG", "Bria", "Other"), 0, 3, 0));
        CHECK(M::hasNamedRoom(3));                          // somebody else
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 3, 0));
        CHECK(!M::hasNamedRoom(3));
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 99, 0));        // unknown room: warning only
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // group and guild rooms (entered, invited, left)
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        M::RoomDataVector rooms;
        rooms.push_back(room(21, "SWG.Bria.Chat.Group7.GroupChat"));
        rooms.push_back(room(22, "SWG.Bria.Chat.Guild9.GuildChat"));
        M::receiveRoomList(rooms);
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 21, 0));
        CHECK_EQ(M::getGroupRoomId(), 21u);
        CHECK_STR(join(p.group.log).c_str(), "21");
        std::string sp;
        M::getRoomShortPath(*M::findRoomNode(21u), sp);    CHECK_STR(sp.c_str(), "GroupChat");
        M::receiveChatOnReceiveRoomInvitation(ChatOnReceiveRoomInvitation("SWG.Bria.Chat.Guild9.GuildChat", av("SWG", "Bria", "Leader")));
        CHECK_EQ(M::getGuildRoomId(), 22u);
        CHECK_STR(join(p.guild.log).c_str(), "22");
        CHECK_EQ(static_cast<int>(host.systemMessages.size()), 0);            // no invitation line for the group / guild rooms
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 21, 0));
        CHECK_EQ(M::getGroupRoomId(), 0u);
        M::receiveOnLeaveRoom(ChatOnLeaveRoom(host.self, 0, 22, 0));
        CHECK_EQ(M::getGuildRoomId(), 0u);
        // messages of a group room pass while its id is known
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 21, 0));
        p.clear();
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 21, wide("hello"), wide("")));
        CHECK_STR(join(p.messageReceived.log).c_str(), "21:SWG.Bria.Other:hello:");
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // sending text: parse, sendToRoom and the answers
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        host.sent.clear();
        p.clear();
        Unicode::String result;

        CHECK_EQ(M::parse(wide("lobby hello world"), result), 1);
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatSendToRoom");
        CHECK_EQ(host.last()->roomId, 4u);
        CHECK_STR(narrow(host.last()->message).c_str(), "hello world");
        CHECK(host.last()->outOfBand.empty());
        CHECK_EQ(host.last()->sequence, 1u);
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 1);

        CHECK_EQ(M::parse(wide("lobby"), result), 2);                       // the room alone has nothing to send
        CHECK_STR(narrow(result).c_str(), "<send_err_no_message>");
        result.clear();
        CHECK_EQ(M::parse(wide("lobby "), result), 2);                      // the separator alone leaves an empty message
        result.clear();
        CHECK_EQ(M::parse(wide("zzz hi"), result), 0);                      // not a room
        CHECK_EQ(M::parse(wide("   "), result), 0);                         // no token
        CHECK_EQ(M::parse(wide("system hi"), result), 0);                   // known but not entered
        const size_t n = host.sent.size();
        CHECK_EQ(M::parse(wide("system hi"), result, true), 1);              // any room
        CHECK_EQ(host.sent.size(), n + 1);
        CHECK_EQ(host.last()->roomId, 1u);

        // sendToRoom of an unknown room only warns
        M::sendToRoom(99, wide("x"), wide(""));
        CHECK_EQ(host.sent.size(), n + 1);

        // the answers: success is silent and forgets the request, failures name the room that was written to
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 2);
        M::receiveChatOnSendRoomMessage(0, 1);
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 1);
        CHECK_STR(join(p.status.log).c_str(), "");
        M::receiveChatOnSendRoomMessage(0x10, 2);                           // the "system hi" request
        CHECK_STR(join(p.status.log).c_str(), "0/0:send_err_insufficient_privs_prose|SWG.Bria.system|");
        p.clear();
        M::receiveChatOnSendRoomMessage(9, 77);
        CHECK_STR(join(p.status.log).c_str(), "0/0:send_err_not_a_moderator_prose||");
        p.clear();
        M::receiveChatOnSendRoomMessage(1, 78);
        CHECK_STR(join(p.status.log).c_str(), "0/0:send_err_unknown_prose||");

        // room messages: only for rooms we are in
        p.clear();
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 4, wide("hi"), wide("oob")));
        CHECK_STR(join(p.messageReceived.log).c_str(), "4:SWG.Bria.Other:hi:oob");
        p.clear();
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 1, wide("hi"), wide("")));       // known, not entered
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 99, wide("hi"), wide("")));
        CHECK_STR(join(p.messageReceived.log).c_str(), "");
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 2, 0));              // the planet room: delivered without being "entered"
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 2, wide("planet"), wide("")));
        CHECK_STR(join(p.messageReceived.log).c_str(), "2:SWG.Bria.Other:planet:");
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 3, 0));              // a named room
        p.clear();
        M::receiveChatRoomMessage(ChatRoomMessage(av("SWG", "Bria", "Other"), 3, wide("named"), wide("")));
        CHECK_STR(join(p.messageReceived.log).c_str(), "3:SWG.Bria.Other:named:");
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // creating and destroying rooms
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        host.sent.clear();
        p.clear();

        M::createRoom("mine", true, false, wide("My title"));
        CHECK_STR(host.last()->type.c_str(), "ChatCreateRoom");
        CHECK_STR(host.last()->text.c_str(), "mine");
        CHECK(!host.last()->flagA);         // isPublic false
        CHECK(host.last()->flagB);          // isModerated true
        CHECK_STR(narrow(host.last()->message).c_str(), "My title");
        const uint32_t createSeq = host.last()->sequence;

        // the answer for an unknown sequence only warns
        M::receiveOnCreateRoom(999, 0, room(30, "SWG.Bria.Chat.mine"));
        CHECK(M::findRoomNode(30u) == nullptr);
        // a failure: 6 = bad name, 0x18 = exists (silent), anything else = unknown
        M::receiveOnCreateRoom(createSeq, 6, ChatRoomData());
        CHECK_STR(join(p.createFailed.log).c_str(), "create_create_fail_invalid_name_prose|mine|");
        M::createRoom("mine2", false, true, Unicode::String());   p.clear();
        M::receiveOnCreateRoom(host.last()->sequence, 0x18, ChatRoomData());
        CHECK_STR(join(p.createFailed.log).c_str(), "");
        M::createRoom("mine3", false, true, Unicode::String());
        M::receiveOnCreateRoom(host.last()->sequence, 3, ChatRoomData());
        CHECK_STR(join(p.createFailed.log).c_str(), "create_create_fail_unknown_prose|mine3|");
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);

        // success: no auto join -> created + modified; with auto join the room is entered
        p.clear();
        M::createRoom("mine4", false, true, Unicode::String());
        host.sent.clear();
        M::receiveOnCreateRoom(4, 0, room(31, "SWG.Bria.Chat.mine4"));
        CHECK_STR(join(p.created.log).c_str(), "SWG.Bria.Chat.mine4");
        CHECK_STR(join(p.modified.log).c_str(), "0");
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);
        host.autoJoin = true;
        M::createRoom("mine5", false, true, Unicode::String());
        host.sent.clear();
        M::receiveOnCreateRoom(5, 0, room(32, "SWG.Bria.Chat.mine5"));
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);
        CHECK_STR(host.last()->type.c_str(), "ChatEnterRoomById");
        CHECK_EQ(host.last()->roomId, 32u);
        host.autoJoin = false;
        // an existing id and invalid data warn
        M::createRoom("mine6", false, true, Unicode::String());
        p.clear();
        M::receiveOnCreateRoom(6, 0, room(31, "SWG.Bria.Chat.other"));         // the id exists
        CHECK_STR(join(p.created.log).c_str(), "");
        M::createRoom("mine7", false, true, Unicode::String());
        M::receiveOnCreateRoom(7, 0, room(0, "SWG.Bria.Chat.other"));          // no id
        CHECK_STR(join(p.created.log).c_str(), "");

        // destroy
        Unicode::String result;
        host.sent.clear();
        CHECK(!M::destroyRoom(0u, result));                CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        result.clear();   CHECK(!M::destroyRoom(77u, result));   CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::destroyRoom(std::string("nosuchroom"), result));   CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::destroyRoom(std::string("tatooine"), result));      CHECK_STR(narrow(result).c_str(), "<not_a_room>");     // a category
        result.clear();
        CHECK(M::destroyRoom(std::string("mine4"), result));
        CHECK_STR(host.last()->type.c_str(), "ChatDestroyRoom");
        CHECK_EQ(host.last()->roomId, 31u);
        const uint32_t destroySeq = host.last()->sequence;
        CHECK(M::destroyRoom(32u, result));
        const uint32_t destroySeq2 = host.last()->sequence;

        // the answer to our request (sequence != 0) with a success changes nothing: the server repeats it with sequence 0
        p.clear();
        M::receiveOnDestroyRoom(host.self, 0, 31, destroySeq);
        CHECK(M::findRoomNode(31u) != nullptr);
        CHECK_STR(join(p.destroyed.log).c_str(), "");
        M::receiveOnDestroyRoom(host.self, 0, 31, 0);
        CHECK(M::findRoomNode(31u) == nullptr);
        CHECK_STR(join(p.destroyed.log).c_str(), "SWG.Bria.Chat.mine4+SWG.Bria.Tester");
        CHECK_STR(join(p.modified.log).c_str(), "0");
        // a failure names the room that was asked for; with sequence 0 it is only a warning
        p.clear();
        M::receiveOnDestroyRoom(host.self, 0x10, 32, destroySeq2);
        CHECK_STR(join(p.destroyFailed.log).c_str(), "SWG.Bria.Chat.mine5+destroy_fail_prose|SWG.Bria.Chat.mine5|");
        M::receiveOnDestroyRoom(host.self, 0x10, 32, 0);
        CHECK_STR(join(p.destroyFailed.log).c_str(), "SWG.Bria.Chat.mine5+destroy_fail_prose|SWG.Bria.Chat.mine5|");    // unchanged
        // an unknown room: silent without a sequence, a warning and a status line with one
        p.clear();
        M::receiveOnDestroyRoom(host.self, 5, 99, 0);
        CHECK_STR(join(p.status.log).c_str(), "");
        M::receiveOnDestroyRoom(av("SWG", "Bria", "Other"), 5, 99, 3);
        CHECK_STR(join(p.status.log).c_str(), "0/0:OnDestroyRoom for non-existant room [99], destroyer [SWG.Bria.Other], result [5], sequence [3]");

        // destroying a leaf removes the categories that are left empty; a room with children stays as a category
        M::resetForTest();
        M::RoomDataVector rooms;
        rooms.push_back(room(40, "SWG.Bria.Chat.p"));
        rooms.push_back(room(41, "SWG.Bria.Chat.p.child"));
        rooms.push_back(room(42, "SWG.Bria.deep.er.leaf"));
        M::receiveRoomList(rooms);
        M::receiveOnDestroyRoom(host.self, 0, 40, 0);
        const CuiChatRoomDataNode *pnode = M::getTree().getChild("SWG.Bria.Chat.p");
        CHECK(pnode != nullptr);
        CHECK_EQ(pnode->data.roomId, 0u);                               // invalidated, still there because of its child
        CHECK_STR(pnode->data.path.c_str(), "SWG.Bria.Chat.p");
        CHECK(M::findRoomNode(41u) != nullptr);
        CHECK(M::findRoomNode(40u) == nullptr);
        M::receiveOnDestroyRoom(host.self, 0, 42, 0);
        CHECK(M::getTree().getChild("SWG.Bria.deep.er.leaf") == nullptr);
        CHECK(M::getTree().getChild("SWG.Bria.deep.er") == nullptr);    // its empty categories go with it
        CHECK(M::getTree().getChild("SWG.Bria.deep") == nullptr);
        CHECK(M::getTree().getChild("SWG.Bria") != nullptr);            // Bria still has Chat
        M::receiveOnDestroyRoom(host.self, 0, 41, 0);
        CHECK(M::getTree().getChild("SWG.Bria.Chat.p") == nullptr);     // now the invalidated parent is empty and goes too
        CHECK(M::getTree().getChild("SWG.Bria.Chat") != nullptr || M::getTree().getChild("SWG.Bria") == nullptr);
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // invitations
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        host.sent.clear();
        p.clear();
        Unicode::String result;

        CHECK(!M::setInvited(0u, std::string("Friend"), true, result));           CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        result.clear();   CHECK(!M::setInvited(99u, std::string("Friend"), true, result));      CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::setInvited(4u, std::string(""), true, result));             CHECK_STR(narrow(result).c_str(), "<err_bad_avatar_name>");
        result.clear();   CHECK(!M::setInvited(std::string("nosuchroom"), std::string("Friend"), true, result));   CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::setInvited(std::string("tatooine"), std::string("Friend"), true, result));     CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        result.clear();
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);

        CHECK(M::setInvited(std::string("lobby"), std::string("Friend"), true, result));
        CHECK_STR(host.last()->type.c_str(), "ChatInviteAvatarToRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.Friend");      // game and cluster filled in
        CHECK_STR(host.last()->text.c_str(), "SWG.Bria.Chat.lobby");
        const uint32_t inviteSeq = host.last()->sequence;

        M::receiveOnInviteToRoom(0, inviteSeq);
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getInvitees())).c_str(), "Friend");
        CHECK_STR(join(p.inviteeAdded.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Friend+SWG.Bria.Tester");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_STR(join(p.status.log).c_str(), "0/0:invite_success_prose|SWG.Bria.Chat.lobby|Friend");
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);

        // the failures
        const struct { uint32_t code; const char *id; } failures[] = {
            {3, "invite_fail_avatar_not_found_prose"}, {4, "invite_fail_avatar_not_found_prose"}, {5, "invite_fail_room_not_exist_prose"},
            {6, "invite_fail_room_not_exist_prose"}, {7, "invite_fail_room_not_exist_prose"}, {9, "invite_fail_room_not_private_prose"},
            {0x10, "invite_fail_not_moderator_prose"}, {0xd, "invite_fail_unknown_prose"}, {42, "invite_fail_unknown_prose"}};
        for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); ++i)
        {
            M::setInvited(4u, std::string("Joe"), true, result);
            p.clear();
            M::receiveOnInviteToRoom(failures[i].code, host.last()->sequence);
            CHECK_STR(join(p.status.log).c_str(), (std::string("0/0:") + failures[i].id + "|SWG.Bria.Chat.lobby|Joe").c_str());
            CHECK_STR(join(p.inviteeAdded.log).c_str(), "");
        }
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getInvitees().size()), 1);

        // an answer to nothing we asked for: room "UNKNOWN", no avatar, no change
        p.clear();
        M::receiveOnInviteToRoom(5, 3999);
        CHECK_STR(join(p.status.log).c_str(), "0/0:invite_fail_room_not_exist_prose|UNKNOWN|");

        // uninvite: in an entered room the invitee must be in the list; the stored id replaces the typed one
        host.sent.clear();
        result.clear();
        CHECK(!M::setInvited(4u, std::string("Nobody"), false, result));    CHECK_STR(narrow(result).c_str(), "<err_no_such_invitee>");
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);
        result.clear();
        CHECK(M::setInvited(4u, std::string("friend"), false, result));
        CHECK_STR(host.last()->type.c_str(), "ChatUninviteFromRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.Friend");
        const uint32_t uninviteSeq = host.last()->sequence;
        p.clear();
        M::receiveOnUninviteFromRoom(0, uninviteSeq);
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getInvitees().size()), 0);
        CHECK_STR(join(p.inviteeRemoved.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.friend+SWG.Bria.Tester");
        CHECK_STR(join(p.status.log).c_str(), "0/0:uninvite_success_prose|SWG.Bria.Chat.lobby|friend");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        // uninvite failures; 0xd is "not invited" here
        M::setInvited(2u, std::string("Joe"), false, result);   // room 2 is known but not entered: no list check
        p.clear();
        M::receiveOnUninviteFromRoom(0xd, host.last()->sequence);
        CHECK_STR(join(p.status.log).c_str(), "0/0:uninvite_fail_avatar_not_invited_prose|SWG.Bria.tatooine.Planet|Joe");
        M::setInvited(2u, std::string("Joe"), false, result);   p.clear();
        M::receiveOnUninviteFromRoom(0x10, host.last()->sequence);
        CHECK_STR(join(p.status.log).c_str(), "0/0:uninvite_fail_not_moderator_prose|SWG.Bria.tatooine.Planet|Joe");

        // being invited
        p.clear();
        M::receiveChatOnReceiveRoomInvitation(ChatOnReceiveRoomInvitation("SWG.Bria.Chat.lobby", av("SWG", "Bria", "Other")));
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getInvitees())).c_str(), "Tester");
        CHECK_STR(join(p.inviteeAdded.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Tester+SWG.Bria.Other");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_EQ(static_cast<int>(host.systemMessages.size()), 1);
        CHECK_STR(host.systemMessages[0].c_str(), "invited_prose||Other|lobby");
        // for a room that is not known: a warning only
        M::receiveChatOnReceiveRoomInvitation(ChatOnReceiveRoomInvitation("SWG.Bria.Chat.unknown", av("SWG", "Bria", "Other")));
        CHECK_EQ(static_cast<int>(host.systemMessages.size()), 1);
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // bans
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        host.sent.clear();
        Unicode::String result;

        CHECK(M::setBanned(4u, std::string("Bad"), true, result));
        CHECK_STR(host.last()->type.c_str(), "ChatBanAvatarFromRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.Bad");
        CHECK_EQ(host.last()->sequence, 1u);
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);                // no history for bans
        // unban in an entered room sends the typed id as parsed
        CHECK(M::setBanned(std::string("lobby"), std::string("bad"), false, result));
        CHECK_STR(host.last()->type.c_str(), "ChatUnbanAvatarFromRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "..bad");
        CHECK(M::setBanned(2u, std::string("bad"), false, result));                // not entered: the constructed id
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.bad");
        result.clear();
        CHECK(!M::setBanned(0u, std::string("bad"), true, result));       CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        result.clear();   CHECK(!M::setBanned(std::string("zzz"), std::string("bad"), true, result));   CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::setBanned(std::string("tatooine"), std::string("bad"), true, result));   CHECK_STR(narrow(result).c_str(), "<not_a_room>");

        // the answers (banner = first avatar, bannee = second)
        p.clear();
        M::receiveOnBanAvatarFromRoom(ChatOnBanAvatarFromRoom(1, 0, "SWG.Bria.Chat.lobby", host.self, av("SWG", "Bria", "Bad")));
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getBanned())).c_str(), "Bad");
        CHECK_STR(join(p.banned.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Bad+SWG.Bria.Tester");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_STR(join(p.status.log).c_str(), "0/0:ban_success_prose|lobby|Bad");
        // the other codes only print
        const struct { uint32_t code; const char *id; } banFailures[] = {
            {0xc, "ban_fail_banned_prose"}, {0x10, "ban_fail_no_privs_prose"}, {3, "ban_fail_avatar_not_found_prose"}, {4, "ban_fail_avatar_not_found_prose"},
            {5, "ban_fail_room_not_exist_prose"}, {6, "ban_fail_room_not_exist_prose"}, {7, "ban_fail_room_not_exist_prose"}, {9, "ban_fail_unknown_prose"}};
        for (size_t i = 0; i < sizeof(banFailures) / sizeof(banFailures[0]); ++i)
        {
            p.clear();
            M::receiveOnBanAvatarFromRoom(ChatOnBanAvatarFromRoom(1, banFailures[i].code, "SWG.Bria.Chat.lobby", host.self, av("SWG", "Bria", "Worse")));
            CHECK_STR(join(p.status.log).c_str(), (std::string("0/0:") + banFailures[i].id + "|lobby|Worse").c_str());
            CHECK_STR(join(p.banned.log).c_str(), "");
        }
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getBanned().size()), 1);
        // an unknown room only warns
        p.clear();
        M::receiveOnBanAvatarFromRoom(ChatOnBanAvatarFromRoom(1, 0, "SWG.Bria.Chat.nothere", host.self, av("SWG", "Bria", "Bad")));
        CHECK_STR(join(p.status.log).c_str(), "");

        // unban
        p.clear();
        M::receiveOnUnbanAvatarFromRoom(ChatOnUnbanAvatarFromRoom(1, 0, "SWG.Bria.Chat.lobby", host.self, av("SWG", "Bria", "Bad")));
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getBanned().size()), 0);
        CHECK_STR(join(p.unbanned.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Bad+SWG.Bria.Tester");
        CHECK_STR(join(p.status.log).c_str(), "0/0:unban_success_prose|lobby|Bad");
        p.clear();
        M::receiveOnUnbanAvatarFromRoom(ChatOnUnbanAvatarFromRoom(1, 0x10, "SWG.Bria.Chat.lobby", host.self, av("SWG", "Bria", "Bad")));
        CHECK_STR(join(p.status.log).c_str(), "0/0:unban_fail_no_privs_prose|lobby|Bad");
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // moderators, including the quirks of the 2005 build
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        host.sent.clear();
        Unicode::String result;

        CHECK(!M::setModerator(0u, std::string("Mod"), true, result));      CHECK_STR(narrow(result).c_str(), "<not_a_room>");
        CHECK(!M::setModerator(std::string("zzz"), std::string("Mod"), true, result));      // no text for an unknown room name
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);
        CHECK(M::setModerator(std::string("lobby"), std::string("Mod"), true, result));
        CHECK_STR(host.last()->type.c_str(), "ChatAddModeratorToRoom");
        const uint32_t addSeq = host.last()->sequence;

        p.clear();
        M::receiveOnAddModeratorToRoom(ChatOnAddModeratorToRoom(0, addSeq, av("SWG", "Bria", "Mod"), host.self, "SWG.Bria.Chat.lobby"));
        CHECK_STR(join(avatarNames(M::findRoomNode(4u)->getModerators())).c_str(), "Mod");
        CHECK_STR(join(p.moderatorAdded.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Mod");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_STR(join(p.status.log).c_str(), "");
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);

        // add failures use the request that was recorded
        const struct { uint32_t code; const char *id; } addFailures[] = {
            {3, "mod_add_fail_avatar_not_found_prose"}, {5, "mod_add_fail_room_not_exist_prose"}, {9, "mod_add_fail_room_not_moderated_prose"},
            {0x10, "mod_add_fail_not_moderator_prose"}, {42, "mod_add_fail_unknown_prose"}};
        for (size_t i = 0; i < sizeof(addFailures) / sizeof(addFailures[0]); ++i)
        {
            M::setModerator(4u, std::string("Joe"), true, result);
            p.clear();
            M::receiveOnAddModeratorToRoom(ChatOnAddModeratorToRoom(addFailures[i].code, host.last()->sequence, av("SWG", "Bria", "Joe"), host.self, "SWG.Bria.Chat.lobby"));
            CHECK_STR(join(p.status.log).c_str(), (std::string("0/0:") + addFailures[i].id + "|SWG.Bria.Chat.lobby|Joe").c_str());
            CHECK_STR(join(p.moderatorAdded.log).c_str(), "");
        }

        // removal in an entered room requires a moderator of the list
        host.sent.clear();
        result.clear();
        CHECK(!M::setModerator(4u, std::string("Nobody"), false, result));  CHECK_STR(narrow(result).c_str(), "<err_no_such_moderator>");
        CHECK_EQ(static_cast<int>(host.sent.size()), 0);
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 0);          // refused before the history entry
        result.clear();
        CHECK(M::setModerator(4u, std::string("mod"), false, result));
        CHECK_STR(host.last()->type.c_str(), "ChatRemoveModeratorFromRoom");
        CHECK_STR(CuiChatRoomAvatar::getFullName(host.last()->avatar).c_str(), "SWG.Bria.mod");     // the constructed id, not the list's
        const uint32_t removeSeq = host.last()->sequence;
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 1);

        // the answer takes its request from the INVITE history: the remove history is never consumed
        p.clear();
        M::receiveOnRemoveModeratorFromRoom(ChatOnRemoveModeratorFromRoom(0, removeSeq, av("SWG", "Bria", "Mod"), host.self, "SWG.Bria.Chat.lobby"));
        CHECK_EQ(static_cast<int>(M::findRoomNode(4u)->getModerators().size()), 0);
        // ... and announces the removal on the "added" transceiver; the "removed" one stays silent
        CHECK_STR(join(p.moderatorAdded.log).c_str(), "SWG.Bria.Chat.lobby+SWG.Bria.Mod");
        CHECK_STR(join(p.moderatorRemoved.log).c_str(), "");
        CHECK_STR(join(p.modified.log).c_str(), "4");
        CHECK_EQ(static_cast<int>(M::getPendingRequestCount()), 1);          // the remove history entry is still there

        // a failed removal reads the invite history entry with the same sequence number
        M::resetForTest();
        fillStandardRooms();
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        M::setInvited(4u, std::string("Invitee"), true, result);                 // invite sequence 1 -> {4, "Invitee"}
        M::setModerator(4u, std::string("Mod2"), true, result);                  // add moderator, sequence 1
        M::receiveOnAddModeratorToRoom(ChatOnAddModeratorToRoom(0, 1, av("SWG", "Bria", "Mod2"), host.self, "SWG.Bria.Chat.lobby"));
        M::setModerator(4u, std::string("Mod2"), false, result);                 // remove moderator, sequence 1 -> {4, "Mod2"} in the remove history
        p.clear();
        M::receiveOnRemoveModeratorFromRoom(ChatOnRemoveModeratorFromRoom(0x10, 1, av("SWG", "Bria", "Mod2"), host.self, "SWG.Bria.Chat.lobby"));
        CHECK_STR(join(p.status.log).c_str(), "0/0:mod_remove_fail_not_moderator_prose|SWG.Bria.Chat.lobby|Invitee");
        // with nothing recorded under the sequence the room is UNKNOWN
        p.clear();
        M::receiveOnRemoveModeratorFromRoom(ChatOnRemoveModeratorFromRoom(5, 9, av("SWG", "Bria", "Mod2"), host.self, "SWG.Bria.Chat.lobby"));
        CHECK_STR(join(p.status.log).c_str(), "0/0:mod_remove_fail_room_not_exist_prose|UNKNOWN|");
        // a success for an unknown room warns
        p.clear();
        M::receiveOnAddModeratorToRoom(ChatOnAddModeratorToRoom(0, 1, av("SWG", "Bria", "Mod2"), host.self, "SWG.Bria.Chat.nothere"));
        CHECK_STR(join(p.moderatorAdded.log).c_str(), "");
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // query results, queries, refresh, friends, install
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        host.sent.clear();
        M::requestRoomsRefresh();
        M::requestRoomsRefresh();
        CHECK_EQ(static_cast<int>(host.sent.size()), 1);                       // once until the list arrives
        CHECK_STR(host.last()->type.c_str(), "ChatRequestRoomList");
        fillStandardRooms();
        M::requestRoomsRefresh();
        CHECK_EQ(static_cast<int>(host.sent.size()), 2);

        host.sent.clear();
        Unicode::String result;
        CHECK(M::queryRoom(4u, result));
        CHECK_STR(host.last()->type.c_str(), "ChatQueryRoom");
        CHECK_STR(host.last()->text.c_str(), "SWG.Bria.Chat.lobby");
        CHECK(M::queryRoom(std::string("lobby"), result));
        CHECK_EQ(host.last()->sequence, 2u);
        CHECK(!M::queryRoom(99u, result));                    CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::queryRoom(std::string("zzz"), result));       CHECK_STR(narrow(result).c_str(), "<not_found>");
        result.clear();   CHECK(!M::queryRoom(std::string("tatooine"), result));  CHECK_STR(narrow(result).c_str(), "<not_a_room>");

        // query results: the lists are replaced and sorted; the first time the room is unknown the whole tree is "modified"
        std::vector<ChatAvatarId> participants, invitees, moderators, banned;
        participants.push_back(av("SWG", "Bria", "zed"));
        participants.push_back(av("SWG", "Bria", "Alpha"));
        invitees.push_back(av("SWG", "Bria", "Inv"));
        moderators.push_back(av("SWG", "Bria", "Mod"));
        banned.push_back(av("SWG", "Bria", "Ban"));
        p.clear();
        M::receiveRoomQueryResults(ChatQueryRoomResults(participants, invitees, moderators, banned, 7, room(4, "SWG.Bria.Chat.lobby")));
        const CuiChatRoomDataNode *lobby = M::findRoomNode(4u);
        CHECK_STR(join(avatarNames(lobby->getMembers())).c_str(), "Alpha;zed");      // sorted, case sensitive: 'A' < 'z'
        CHECK_STR(join(avatarNames(lobby->getInvitees())).c_str(), "Inv");
        CHECK_STR(join(avatarNames(lobby->getModerators())).c_str(), "Mod");
        CHECK_STR(join(avatarNames(lobby->getBanned())).c_str(), "Ban");
        CHECK_STR(join(p.modified.log).c_str(), "4");                                  // the room was in the tree
        CHECK_STR(join(p.status.log).c_str(), "0/0:<query_received>");
        p.clear();
        M::receiveRoomQueryResults(ChatQueryRoomResults(participants, invitees, moderators, banned, 0, room(60, "SWG.Bria.Chat.newcomer")));
        CHECK_STR(join(p.modified.log).c_str(), "0");                                  // not in the tree before
        CHECK_STR(join(p.status.log).c_str(), "0/0:<query_received>");                 // also for sequence 0 in this build
        CHECK(M::findRoomNode(60u) != nullptr);

        // friends
        host.sent.clear();
        M::addFriend(av("SWG", "Bria", "Pal"));
        M::addFriend(av("SWG", "Bria", "Pal2"));
        CHECK_STR(host.sent[0].type.c_str(), "ChatAddFriend");
        CHECK_EQ(host.sent[0].sequence, 1u);
        CHECK_EQ(host.sent[1].sequence, 2u);
        CHECK_STR(host.sent[1].avatar.name.c_str(), "Pal2");

        // install / remove run the listener hooks
        CHECK(!M::isInstalled());
        M::install();
        CHECK(M::isInstalled());
        CHECK_EQ(host.listenerInstalls, 1);
        M::remove();
        CHECK(!M::isInstalled());
        CHECK_EQ(host.listenerRemoves, 1);

        // reset forgets the entered rooms and the tree
        M::receiveOnEnteredRoom(ChatOnEnteredRoom(host.self, 0, 4, 0));
        CHECK(M::isRoomEntered(4));
        M::reset();
        CHECK(!M::isRoomEntered(4));
        CHECK(M::getTree().getChildren().empty());
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // the server messages through handleServerMessage (packed and decoded)
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        Probes p;
        host.sent.clear();
        auto feed = [&](const char *name, const GameNetworkMessage &m) {
            Archive::ByteStream bytes = m.pack();
            Archive::ReadIterator it(bytes.getBuffer(), bytes.getSize());
            return M::handleServerMessage(name, it);
        };

        M::RoomDataVector rooms;
        rooms.push_back(room(1, "SWG.Bria.system"));
        rooms.push_back(room(4, "SWG.Bria.Chat.lobby"));
        CHECK(feed("ChatRoomList", ChatRoomList(rooms)));
        CHECK(M::findRoomNode(4u) != nullptr);
        CHECK_STR(join(p.status.log).c_str(), "0/0:<list_received>");

        CHECK(feed("ChatOnEnteredRoom", ChatOnEnteredRoom(host.self, 0, 4, 0)));
        CHECK(M::isRoomEntered(4));
        CHECK(feed("ChatOnEnteredRoom", ChatOnEnteredRoom(host.self, 5, 4, 0)));            // a result: the failure path (sequence 0: nothing)
        CHECK(feed("ChatRoomMessage", ChatRoomMessage(av("SWG", "Bria", "Other"), 4, wide("packed"), wide(""))));
        CHECK_STR(join(p.messageReceived.log).c_str(), "4:SWG.Bria.Other:packed:");
        CHECK(feed("ChatOnLeaveRoom", ChatOnLeaveRoom(host.self, 0, 4, 0)));
        CHECK(!M::isRoomEntered(4));
        CHECK(feed("ChatOnCreateRoom", ChatOnCreateRoom(0, room(9, "SWG.Bria.Chat.x"), 123)));       // unknown sequence: warning only
        CHECK(feed("ChatOnDestroyRoom", ChatOnDestroyRoom(host.self, 0, 4, 0)));
        CHECK(M::findRoomNode(4u) == nullptr);
        CHECK(feed("ChatOnSendRoomMessage", ChatOnSendRoomMessage(5, 1)));
        CHECK(feed("ChatOnInviteToRoom", ChatOnInviteToRoom(5, 1, "x", host.self, host.self)));
        CHECK(feed("ChatOnUninviteFromRoom", ChatOnUninviteFromRoom(5, 1, "x", host.self, host.self)));
        CHECK(feed("ChatOnReceiveRoomInvitation", ChatOnReceiveRoomInvitation("SWG.Bria.Chat.gone", host.self)));
        CHECK(feed("ChatOnAddModeratorToRoom", ChatOnAddModeratorToRoom(5, 1, host.self, host.self, "x")));
        CHECK(feed("ChatOnRemoveModeratorFromRoom", ChatOnRemoveModeratorFromRoom(5, 1, host.self, host.self, "x")));
        CHECK(feed("ChatOnBanAvatarFromRoom", ChatOnBanAvatarFromRoom(1, 0, "x", host.self, host.self)));
        CHECK(feed("ChatOnUnbanAvatarFromRoom", ChatOnUnbanAvatarFromRoom(1, 0, "x", host.self, host.self)));
        CHECK(feed("ChatQueryRoomResults", ChatQueryRoomResults(std::vector<ChatAvatarId>(), std::vector<ChatAvatarId>(), std::vector<ChatAvatarId>(),
                                                                std::vector<ChatAvatarId>(), 0, room(70, "SWG.Bria.Chat.q"))));
        CHECK(M::findRoomNode(70u) != nullptr);
        CHECK(!feed("ChatRoomListX", ChatRequestRoomList()));
        CHECK_EQ(static_cast<int>(M::getServerMessageNames().size()), 15);
        M::resetForTest();
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------
    // CuiChatRoomDataNode on its own
    // ---------------------------------------------------------------------------------------------------------------------------------------------
    {
        CHECK_EQ(std::string("a.b.c").rfind('.'), 3u);
        std::string s;
        CuiChatRoomDataNode::getParentString("SWG.Bria.x", s);   CHECK_STR(s.c_str(), "SWG.Bria");
        CuiChatRoomDataNode::getParentString("SWG", s);          CHECK_STR(s.c_str(), "");
        CuiChatRoomDataNode::getParentString(".x", s);           CHECK_STR(s.c_str(), "");              // a dot at index 0 is not a separator here
        CuiChatRoomDataNode::getBaseName("SWG.Bria.x", s);       CHECK_STR(s.c_str(), "x");
        CuiChatRoomDataNode::getBaseName("SWG", s);              CHECK_STR(s.c_str(), "SWG");
        std::string r, sub;
        CuiChatRoomDataNode::getRootName("SWG.Bria.x", r, sub); CHECK_STR(r.c_str(), "SWG");   CHECK_STR(sub.c_str(), "Bria.x");
        CuiChatRoomDataNode::getRootName("SWG", r, sub);        CHECK_STR(r.c_str(), "SWG");   CHECK_STR(sub.c_str(), "");

        CuiChatRoomDataNode root;
        CuiChatRoomDataNode *a = root.insertData(room(1, "A.B.c"));
        CHECK(a != nullptr);
        CHECK_EQ(root.getChild("a.b.C"), a);
        CHECK_EQ(root.getChild(""), &root);
        CHECK(root.getChild("a.x") == nullptr);
        CHECK(a->parent != nullptr);
        CHECK_STR(a->parent->name.c_str(), "B");
        CHECK_STR(a->getFullPath().c_str(), "A.B.c");

        // member lists: add is idempotent (case insensitive), remove of a stranger is false, the list stays sorted
        CHECK(a->setMember(CuiChatAvatarId(av("SWG", "Bria", "b")), true));
        CHECK(a->setMember(CuiChatAvatarId(av("SWG", "Bria", "a")), true));
        CHECK(!a->setMember(CuiChatAvatarId(av("swg", "bria", "A")), true));
        CHECK_STR(join(avatarNames(a->getMembers())).c_str(), "a;b");
        CHECK(a->setMember(CuiChatAvatarId(av("SWG", "BRIA", "B")), false));
        CHECK(!a->setMember(CuiChatAvatarId(av("SWG", "Bria", "zzz")), false));
        CHECK_STR(join(avatarNames(a->getMembers())).c_str(), "a");

        // findAvatarInRoom: the full id, a short name (no game) and "cluster.name"
        CuiChatAvatarId found;
        CHECK(a->findAvatarInRoom("SWG.Bria.a", found, CuiChatRoomDataNode::ALT_members));
        CHECK(a->findAvatarInRoom("A", found, CuiChatRoomDataNode::ALT_members));
        CHECK_STR(found.chatId.name.c_str(), "a");
        CHECK(a->findAvatarInRoom("bria.a", found, CuiChatRoomDataNode::ALT_members));
        CHECK(!a->findAvatarInRoom("other.a", found, CuiChatRoomDataNode::ALT_members));    // another cluster
        CHECK(!a->findAvatarInRoom("SWG.Other.a", found, CuiChatRoomDataNode::ALT_members));
        CHECK(!a->findAvatarInRoom("a", found, CuiChatRoomDataNode::ALT_invitees));          // another list

        // invalidate keeps the path and drops the rest
        a->invalidateRoom();
        CHECK_EQ(a->data.roomId, 0u);
        CHECK_STR(a->data.path.c_str(), "A.B.c");
        CHECK(a->getMembers().empty());
        CHECK(a->data.title.empty());

        // removeNode
        CuiChatRoomDataNode *b = a->parent;
        CHECK(b->removeNode(*a));
        CHECK(b->getChildren().empty());
        CHECK(a->parent == nullptr);
        CHECK(!b->removeNode(*a));            // not a child any more: warning, false
        delete a;
    }

    M::setHost(nullptr);
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
