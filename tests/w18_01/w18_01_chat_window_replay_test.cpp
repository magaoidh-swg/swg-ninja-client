// w18_01_chat_window_replay_test -- the chat traffic of a Core3 server through the REAL receivers into the chat window's tabs.
//
// The bytes are written by W1801::Core3 (the insertXxx sequences of the Core3 packets, independent of the client's message classes) and enter the client where
// the network dispatch hands them over: the instant message manager's listener (CuiInstantMessageManager), the chat room manager (CuiChatRoomManager, its
// dispatch) and the persistent message manager's listener.  The window's callbacks are the production binding (SwgCuiChatWindowBindings, the
// callback list at +0xc8).  Checked per receiver (the expected text is built from the string tables of the test and the colour functions of ClientTextManager):
//   tells -> the instant message tabs (prose form "%TU tells you, '%TO'" with the tell colour), an ignored sender reaches no tab, a torn-off window's tell tab
//   the planet / group room ids (the group tab appears in the root window), room messages ("[path] name\>032: <coloured>\>000") into
//   the planet / group / chat room channels, self join (a tab for the room, "[path] self_join" everywhere), other entered / left of a
//   private room, self left (announced, the channel leaves every tab, later messages reach no tab), created, destroyed (by another
//   avatar: silent; by the player: announced)
//   a new mail header ('N') -> "new_message_received" on every tab; a read header ('R') -> nothing
//   match making strings -> the match making channel; the who results (empty / one / many / truncated) into the current tab
//   the friend list (groups, sorted names, hidden friends, the summary line), the ignore list, a friend's online status
//   the tab editor's ChangeCompleted copies the edited tab into the window
#include "TestHarness.h"
#include "ChatTestSupport.h"
#include "W1801Support.h"

#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "ConfigClientGame.h"
#include "ConfigFile.h"
#include "CuiCommandTableParser.h"
#include "CuiChatManager.h"
#include "CuiChatRoomManager.h"
#include "CuiInstantMessageManager.h"
#include "CuiMediator.h"
#include "CuiPersistentMessageManager.h"
#include "DataTableManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "MatchMakingCharacterResult.h"
#include "MatchMakingManager.h"
#include "Colors.h"
#include "PerThreadData.h"
#include "SwgCuiChatWindowBindings.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiChatWindowTabEditor.h"
#include "SwgCuiCommunityMessages.h"
#include "Transceiver.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace W1801;

namespace
{
    typedef SwgCuiChatWindow::ChannelId ChannelId;
    typedef SwgCuiChatWindow::Tab Tab;

    std::vector<std::string> s_reports;
    void collectReport(int, const char *text) { s_reports.push_back(text); }
    void fatalHook(const char *text) { std::printf("FATAL: %s\n", text); }

    // the string tables the receivers read (the texts are the test's; the variables are the client's %TU / %TO / %DI)
    ct::Tables tables()
    {
        ct::Tables t;
        t["ui"]["im_received_prose"] = "%TU tells you, '%TO'";
        t["ui"]["im_received_brief_prose"] = "%TU: %TO";
        t["ui_pm"]["new_message_received"] = "You have new mail.";
        t["ui_chatroom"]["created"] = "Room created.";
        t["ui_chatroom"]["destroyed_self"] = "You destroyed the room.";
        t["ui_chatroom"]["destroyed_other_prose"] = "%TU destroyed the room.";
        t["ui_chatroom"]["self_join"] = "You joined the room.";
        t["ui_chatroom"]["self_left"] = "You left the room.";
        t["ui_chatroom"]["other_entered_prose"] = "%TU entered the room.";
        t["ui_chatroom"]["other_left_prose"] = "%TU left the room.";
        t["ui_who"]["title"] = "Who:";
        t["ui_who"]["empty"] = "Nobody found.";
        t["ui_who"]["found_one"] = "Found one.";
        t["ui_who"]["found_many"] = "Found %DI.";
        t["ui_who"]["found_truncated"] = "Truncated.";
        t["ui_who"]["friend_title"] = "Friends:";
        t["ui_who"]["friend_none"] = "No friends.";
        t["ui_who"]["friend_list_group_other"] = "Other";
        t["ui_who"]["friend_one"] = "One friend.";
        t["ui_who"]["friend_many"] = "%DI friends.";
        t["ui_who"]["friend_hidden"] = "%DI hidden.";
        t["ui_who"]["ignore_title"] = "Ignored:";
        t["ui_who"]["ignore_none"] = "Nobody ignored.";
        t["ui_who"]["ignore_one"] = "One ignored.";
        t["ui_who"]["ignore_many"] = "%DI ignored.";
        t["ui_cmnty"]["friend_online"] = "%TU is online.";
        t["ui_cmnty"]["friend_offline"] = "%TU is offline.";
        return t;
    }

    // the chat room manager's network side: the requests are recorded (the create answer needs the request's sequence)
    class RoomHost : public CuiChatRoomManager::Host
    {
    public:
        RoomHost() : lastCreateSequence(0) {}
        void sendNetworkMessage(const GameNetworkMessage &message, bool) override
        {
            names.push_back(message.getCmdName());
            if (const ChatCreateRoom *const create = dynamic_cast<const ChatCreateRoom *>(&message))
            {
                lastCreateSequence = create->getSequence();
                lastCreatePath = create->getPath();
            }
        }
        std::string getSceneId() override { return "tatooine"; }
        bool getAutoJoinChatRoomOnCreate() override { return false; }
        void installListener() override {}
        void removeListener() override {}

        std::vector<std::string> names;
        uint32_t lastCreateSequence;
        std::string lastCreatePath;
    };

    void dispatch(MessageDispatch::Receiver *receiver, const std::vector<uint8_t> &bytes)
    {
        Archive::ByteStream stream(bytes.data(), bytes.size());
        // the u32 message type after the u16 member count (little endian)
        const uint32_t type = static_cast<uint32_t>(bytes[2]) | (static_cast<uint32_t>(bytes[3]) << 8) | (static_cast<uint32_t>(bytes[4]) << 16) |
                              (static_cast<uint32_t>(bytes[5]) << 24);
        const GameMessageEnvelope envelope(type, stream);
        MessageDispatch::Emitter emitter;
        receiver->receiveMessage(emitter, envelope);
    }

    bool roomTraffic(const std::string &name, const std::vector<uint8_t> &bytes)
    {
        Archive::ByteStream stream(bytes.data(), bytes.size());
        Archive::ReadIterator it = stream.begin();
        const bool handled = CuiChatRoomManager::handleServerMessage(name, it);
        CHECK(handled);
        CHECK_EQ(it.getSize(), 0u);                                                     // the Core3 bytes are consumed exactly
        return handled;
    }

    std::vector<std::string> lines(const Tab &tab)
    {
        std::vector<std::string> out;
        const std::string text = N(tab.getText());
        size_t start = 0;
        while (start <= text.size())
        {
            const size_t end = text.find('\n', start);
            out.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        return out;
    }

    std::string lastLine(const Tab &tab)
    {
        const std::vector<std::string> l = lines(tab);
        return l.empty() ? std::string() : l.back();
    }

    bool tabHas(const Tab &tab, const std::string &needle) { return has(tab.getText(), needle); }

    std::string colored(const std::string &text, ClientTextManager::TextType type) { return N(ClientTextManager::colorAndFilterText(W(text), type, false)); }

    class NoPlayerTextHost : public ClientTextManager::Host
    {
    public:
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) override { return false; }
    };
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&collectReport);
    FoundationDebug::setFatalHook(&fatalHook);
    PerThreadData::install();
    PerThreadData::threadInstall();
    ct::installLocalization(tables());
    DataTableManager::install(false);                                                  // no table is served: the readers warn and go without
    // the colour codes of the chat text (the reset code "\#.", white for every text type without datatables/chat/default_text_colors.iff); no player
    // profile is read or written
    NoPlayerTextHost textHost;
    ClientTextManager::setHost(&textHost);
    ClientTextManager::install();

    TestChatHost chatHost(CuiChatHost::get());
    CuiChatHost::set(&chatHost);
    ct::TestHost systemHost;
    CuiChatSystemHost::setHost(&systemHost);
    ct::AfkHost afk;
    AwayFromKeyBoardManager::setHost(&afk);
    ct::CommunityHost community;
    CommunityManager::setHost(&community);
    CommunityManager::resetForTest();
    RoomHost roomHost;
    CuiChatRoomManager::resetForTest();
    CuiChatRoomManager::setHost(&roomHost);
    CuiInstantMessageManager::resetForTest();
    CuiInstantMessageManager::install();
    CuiPersistentMessageManager::install();
    SwgCuiCommandParserDefault::resetHost();
    SwgCuiChatWindowMediator::resetHooks();
    SwgCuiChatWindowBindings::install();
    CHECK(SwgCuiChatWindowBindings::isInstalled());

    UIPage *top = loadChatTop();
    CHECK(top != nullptr);
    if (!top)
        return 1;
    UIPage *const page = dynamic_cast<UIPage *>(top->GetObjectFromPath("chat"));
    SwgCuiChatWindowMediator *const chat = new SwgCuiChatWindowMediator(*page, 0, true);
    chat->fetch();
    SwgCuiChatWindow &core = chat->getCore();
    CHECK_EQ(core.getTabCount(), 4);                                                   // spatial, combat, planet, quest

    // tells: the instant message channel is shown by the first two tabs
    {
        dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Bria", "Han", "hello there"));
        const std::string expected = "Han tells you, '" + colored("hello there", ClientTextManager::TT_tell) + "'";
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), expected.c_str());
        CHECK_STR(lastLine(*core.getTab(1)).c_str(), expected.c_str());
        CHECK(!tabHas(*core.getTab(2), "hello there"));
        CHECK(!tabHas(*core.getTab(3), "hello there"));
        // the brief style (CuiChatManager::getChatStyle 0 -> im_received_brief_prose); the prose style upper-cases the first letter of the name, the brief one not
        CuiChatManager::setChatStyle(CuiChatManager::CS_Brief);
        dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Bria", "lando", "brief one"));
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), ("lando: " + colored("brief one", ClientTextManager::TT_tell)).c_str());
        CuiChatManager::setChatStyle(CuiChatManager::CS_Prose);
        // a tell of another galaxy carries the galaxy in the name
        dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Eclipse", "Chewie", "far away"));
        CHECK(has(W(lastLine(*core.getTab(0))), "Eclipse.Chewie tells you, '"));
        // an ignored sender (CommunityManager::isIgnored) reaches no tab
        CommunityManager::UnicodeStringSet ignored;
        ignored.insert(W("Greedo"));
        CommunityManager::setIgnoreList(ignored);
        dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Bria", "Greedo", "shoot first"));
        CHECK(!tabHas(*core.getTab(0), "shoot first"));
        CommunityManager::setIgnoreList(CommunityManager::UnicodeStringSet());
    }

    // a torn-off window with a tell tab gets the tells as well (every window connects the callbacks)
    UIPage *top2 = loadChatTop();
    SwgCuiChatWindowMediator *torn = nullptr;
    if (top2)
    {
        torn = new SwgCuiChatWindowMediator(*dynamic_cast<UIPage *>(top2->GetObjectFromPath("chat")), 0, false);
        torn->fetch();
        torn->addTab(ChannelId(SwgCuiChatWindow::CT_instantMessage), Unicode::String());
        dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Bria", "Han", "to both"));
        CHECK(tabHas(*torn->getCore().getTab(0), "to both"));
        CHECK(tabHas(*core.getTab(0), "to both"));
    }

    // ---- chat rooms: the room list, the planet room, a public and a private room, the group room -----------------------------------------------------------
    {
        std::vector<Core3::Room> rooms;
        rooms.push_back({ 2, true, false, "SWG.Bria.tatooine.Planet", "SYSTEM", "SYSTEM", "" });
        rooms.push_back({ 5, true, false, "SWG.Bria.Chat.General", "SYSTEM", "SYSTEM", "General chat" });
        rooms.push_back({ 6, false, false, "SWG.Bria.Chat.Secret", "tester", "tester", "Secret" });
        rooms.push_back({ 9, false, false, "SWG.Bria.group.1234.GroupChat", "SYSTEM", "SYSTEM", "" });
        roomTraffic("ChatRoomList", Core3::roomList("Bria", rooms));

        // the planet room: the server puts the player in (only updates the parser); its messages reach the planet tab (2) only
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Tester", 2, 0, 0));
        CHECK_EQ(CuiChatRoomManager::getPlanetRoomId(), 2u);
        CHECK_EQ(core.getTabCount(), 4);
        roomTraffic("ChatRoomMessage", Core3::roomMessage("Luke", "Bria", "hello planet", 2));
        const std::string planetLine = "[Planet] luke\\>032: " + colored("hello planet", ClientTextManager::TT_chatChannel) + "\\>000";
        CHECK_STR(lastLine(*core.getTab(2)).c_str(), planetLine.c_str());
        CHECK(!tabHas(*core.getTab(0), "hello planet"));

        // the group room: the root window opens a group tab that also shows tells, group messages go to the group channel (tab 0 shows it too)
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Tester", 9, 0, 0));
        CHECK_EQ(CuiChatRoomManager::getGroupRoomId(), 9u);
        CHECK_EQ(core.getTabCount(), 5);
        Tab *const groupTab = core.getTab(4);
        CHECK(groupTab && groupTab->getDefaultChannel().type == SwgCuiChatWindow::CT_group);
        CHECK(groupTab && groupTab->hasChannel(ChannelId(SwgCuiChatWindow::CT_instantMessage)));
        roomTraffic("ChatRoomMessage", Core3::roomMessage("Leia", "Bria", "group up", 9));
        const std::string groupLine = "[GroupChat] leia\\>032: " + colored("group up", ClientTextManager::TT_chatChannelGroup) + "\\>000";
        if (groupTab)
            CHECK_STR(lastLine(*groupTab).c_str(), groupLine.c_str());
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), groupLine.c_str());
        // a second group room id change finds the group tab: no other tab opens
        roomTraffic("ChatOnLeaveRoom", Core3::onLeaveRoom("Bria", "Tester", 9));
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Tester", 9, 0, 0));
        CHECK_EQ(core.getTabCount(), 5);

        // the public room: the self join opens a tab for the room and announces the join on every tab
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Tester", 5, 0, 0));
        CHECK_EQ(core.getTabCount(), 6);
        Tab *const generalTab = core.getTab(5);
        CHECK(generalTab && generalTab->getDefaultChannel().type == SwgCuiChatWindow::CT_chatRoom);
        CHECK(generalTab && generalTab->getDefaultChannel().getLowerName() == "swg.bria.chat.general");
        for (int i = 0; i < core.getTabCount(); ++i)
            CHECK_STR(lastLine(*core.getTab(i)).c_str(), "[General] You joined the room.");
        roomTraffic("ChatRoomMessage", Core3::roomMessage("Luke", "Bria", "hello room", 5));
        const std::string roomLine = "[General] luke\\>032: " + colored("hello room", ClientTextManager::TT_chatChannel) + "\\>000";
        if (generalTab)
            CHECK_STR(lastLine(*generalTab).c_str(), roomLine.c_str());
        CHECK(!tabHas(*core.getTab(0), "hello room"));
        CHECK(std::find(roomHost.names.begin(), roomHost.names.end(), "ChatQueryRoom") != roomHost.names.end());   // the manager queries the room it entered
        // another avatar entering / leaving a PUBLIC room is not announced (test the room type)
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Wedge", 5, 0, 0));
        roomTraffic("ChatOnLeaveRoom", Core3::onLeaveRoom("Bria", "Wedge", 5));
        if (generalTab)
            CHECK(!tabHas(*generalTab, "Wedge"));
        // self left: announced in the room's channel, then the channel leaves every tab; later traffic of the room reaches nothing
        roomTraffic("ChatOnLeaveRoom", Core3::onLeaveRoom("Bria", "Tester", 5));
        if (generalTab)
        {
            CHECK_STR(lastLine(*generalTab).c_str(), "[General] You left the room.");
            CHECK(!generalTab->hasChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, "SWG.Bria.Chat.General")));
        }
        roomTraffic("ChatRoomMessage", Core3::roomMessage("Luke", "Bria", "nobody hears", 5));
        for (int i = 0; i < core.getTabCount(); ++i)
            CHECK(!tabHas(*core.getTab(i), "nobody hears"));

        // the private room: other avatars entering and leaving are announced in its channel
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Tester", 6, 0, 0));
        CHECK_EQ(core.getTabCount(), 7);
        Tab *const secretTab = core.getTab(6);
        roomTraffic("ChatOnEnteredRoom", Core3::onEnteredRoom("Bria", "Wedge", 6, 0, 0));
        if (secretTab)
            CHECK_STR(lastLine(*secretTab).c_str(), "[Secret] Wedge entered the room.");
        roomTraffic("ChatOnLeaveRoom", Core3::onLeaveRoom("Bria", "Wedge", 6));
        if (secretTab)
            CHECK_STR(lastLine(*secretTab).c_str(), "[Secret] Wedge left the room.");
        CHECK(!tabHas(*core.getTab(0), "Wedge"));

        // created: the answer to the player's own create request is announced on every tab
        CuiChatRoomManager::createRoom("myroom", false, true, W("My room"));
        CHECK(roomHost.lastCreateSequence != 0);
        const Core3::Room created = { 21, true, false, roomHost.lastCreatePath, "tester", "tester", "My room" };
        roomTraffic("ChatOnCreateRoom", Core3::onCreateRoom("Bria", created, roomHost.lastCreateSequence, 0));
        const std::string createdLine = "[myroom] Room created.";
        for (int i = 0; i < core.getTabCount(); ++i)
            CHECK_STR(lastLine(*core.getTab(i)).c_str(), createdLine.c_str());
        // destroyed by another avatar: no tab shows the room, so nothing is announced
        roomTraffic("ChatOnDestroyRoom", Core3::onDestroyRoom("Bria", "luke", 21, 0, 0));
        CHECK(CuiChatRoomManager::findRoomNode(21u) == nullptr);
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), createdLine.c_str());
        // the private room destroyed by its owner, the player: announced on every tab, the channel leaves the room's tab
        roomTraffic("ChatOnDestroyRoom", Core3::onDestroyRoom("Bria", "Tester", 6, 0, 0));
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), "[Secret] You destroyed the room.");
        if (secretTab)
            CHECK(!secretTab->hasChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, "SWG.Bria.Chat.Secret")));
    }

    // mail: a new header is announced, a read one not
    {
        dispatch(CuiPersistentMessageManager::getReceiver(), Core3::mailHeader("Luke", 77, "Hi", 'N', 1000));
        for (int i = 0; i < core.getTabCount(); ++i)
            CHECK_STR(lastLine(*core.getTab(i)).c_str(), "You have new mail.");
        dispatch(CuiPersistentMessageManager::getReceiver(), Core3::mailHeader("Luke", 78, "Old", 'R', 1000));
        CHECK_EQ(count(core.getTab(0)->getText(), "You have new mail."), 1);
    }

    // match making: the match making channel (tabs 0 and 1), match making colour
    {
        const MessageDispatch::Transceiver<const Unicode::String &, MatchMakingManager::Messages::MatchFoundResultString> match;
        const MessageDispatch::Transceiver<const Unicode::String &, MatchMakingManager::Messages::QuickMatchFoundResultString> quick;
        match.emitMessage(W("A match: Han"));
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), colored("A match: Han", ClientTextManager::TT_matchMaking).c_str());
        CHECK_STR(lastLine(*core.getTab(1)).c_str(), colored("A match: Han", ClientTextManager::TT_matchMaking).c_str());
        CHECK(!tabHas(*core.getTab(2), "A match"));
        quick.emitMessage(W("Quick match: Leia"));
        CHECK_STR(lastLine(*core.getTab(1)).c_str(), colored("Quick match: Leia", ClientTextManager::TT_matchMaking).c_str());
    }

    // who: the results go to the current tab (tab 0)
    {
        const std::string white = N(ClientTextManager::getColorCode(PackedRgb::solidWhite));
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(SwgCuiCommunityMessages::CharacterMatchResults());
        std::vector<std::string> l = lines(*core.getTab(0));
        CHECK(l.size() >= 2 && l[l.size() - 2] == white + "Who:" && l.back() == white + "Nobody found.");
        CHECK(!tabHas(*core.getTab(1), "Who:"));

        // one result: the count is the number of LINES of WhoManager::buildResultStrings (divides the vector's byte size by 0xc), and that function always
        // appends the player's own line (empty here: the player is not in the list; the tab drops the empty text) -- so the original prints "found_many" with 2
        SwgCuiCommunityMessages::CharacterMatchResults results(1);
        results[0].setName(W("Han"));
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(results);
        l = lines(*core.getTab(0));
        CHECK(l.size() >= 3 && l[l.size() - 3] == white + "Who:" && l[l.size() - 2].find("Han") != std::string::npos && l.back() == white + "Found 2.");

        results.resize(33);
        for (size_t i = 0; i < results.size(); ++i)
        {
            char name[16];
            std::snprintf(name, sizeof(name), "Pilot%02d", static_cast<int>(i));
            results[i].setName(W(name));
        }
        SwgCuiCommunityMessages::emitCharacterMatchRetrieved(results);
        l = lines(*core.getTab(0));
        // 32 players at most plus the own line, then the truncation note (33 results > s_maximumResults 0x20)
        CHECK(l.size() >= 2 && l[l.size() - 2] == white + "Found 33." && l.back() == white + "Truncated.");
        CHECK(!tabHas(*core.getTab(0), "Pilot32"));
    }

    // the friend list, the ignore list, a friend's online status
    {
        const std::string green = N(ClientTextManager::getColorCode(PackedRgb::solidGreen));
        const std::string reset = N(ClientTextManager::getResetTagCode());
        CommunityManager::showFriendList();
        std::vector<std::string> l = lines(*core.getTab(0));
        CHECK(l.size() >= 2 && l[l.size() - 2] == "Friends:" && l.back() == "No friends.");

        CommunityManager::addFriend(W("leia"), W("Rebels"), W(""), true);              // not a friend yet: pending with its group until the server's list
        CommunityManager::UnicodeStringSet friends;
        friends.insert(W("leia"));                                                      // the names as the server keeps them (lower case)
        friends.insert(W("han"));
        friends.insert(W("wedge"));
        CommunityManager::setFriendList(friends);
        CommunityManager::addFriend(W("han"), W(""), W(""), false);                    // a friend that does not show its status: hidden
        CommunityManager::showFriendList();
        l = lines(*core.getTab(0));
        // "Friends:", the groups in order ("Other" < "Rebels"), their friends by lower case name with five spaces (4 push_back + append(1, ' ')), then
        // "3 friends.  1 hidden."
        const std::vector<std::string> expected = { "Friends:", green + "Other" + reset, "     wedge", green + "Rebels" + reset, "     leia", "3 friends.  1 hidden." };
        CHECK(l.size() >= expected.size());
        if (l.size() >= expected.size())
            for (size_t i = 0; i < expected.size(); ++i)
                CHECK_STR(l[l.size() - expected.size() + i].c_str(), expected[i].c_str());
        // offline friends hidden: every friend counts as hidden
        CommunityManager::setHideOfflineFriends(true);
        CommunityManager::showFriendList();
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), "3 friends.  3 hidden.");
        CommunityManager::setHideOfflineFriends(false);

        CommunityManager::showIgnoreList();
        l = lines(*core.getTab(0));
        CHECK(l.size() >= 2 && l[l.size() - 2] == "Ignored:" && l.back() == "Nobody ignored.");
        CommunityManager::UnicodeStringSet ignored;
        ignored.insert(W("Jabba"));
        ignored.insert(W("Greedo"));
        CommunityManager::setIgnoreList(ignored);
        CommunityManager::showIgnoreList();
        l = lines(*core.getTab(0));
        CHECK(l.size() >= 4 && l[l.size() - 4] == "Ignored:" && l[l.size() - 3] == "Greedo" && l[l.size() - 2] == "Jabba" && l.back() == "2 ignored.");
        ignored.erase(W("Jabba"));
        CommunityManager::setIgnoreList(ignored);
        CommunityManager::showIgnoreList();
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), "One ignored.");

        // the online status line (the community manager's queue emits it once the friend list is loaded; emitted here as the manager does)
        const MessageDispatch::Transceiver<const Unicode::String &, CommunityManager::Messages::FriendOnlineStatusChanged> status;
        status.emitMessage(W("leia"));
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), colored("leia Rebels is offline.", ClientTextManager::TT_onlineStatus).c_str());
        status.emitMessage(W("Stranger"));
        CHECK_STR(lastLine(*core.getTab(0)).c_str(), colored("Stranger is offline.", ClientTextManager::TT_onlineStatus).c_str());
    }

    // the tab editor's ChangeCompleted: the edited copy replaces the tab of the same id (its text stays)
    {
        Tab edited(*core.getTab(2));
        edited.setTabId(core.getTab(2)->getTabId());
        edited.setUserAssignedName(W("My planet"));
        edited.addChannel(ChannelId(SwgCuiChatWindow::CT_guild));
        const Unicode::String textBefore = core.getTab(2)->getText();
        const MessageDispatch::Transceiver<const Tab &, SwgCuiChatWindowTabEditor::Messages::ChangeCompleted> completed;
        completed.emitMessage(edited);
        CHECK(core.getTab(2)->hasUserAssignedName());
        CHECK_STR(N(core.getTab(2)->getUserAssignedName()).c_str(), "My planet");
        CHECK(core.getTab(2)->hasChannel(ChannelId(SwgCuiChatWindow::CT_guild)));
        CHECK(core.getTab(2)->getText() == textBefore);
    }

    if (torn)
        torn->release();
    chat->release();
    CuiMediator::updateAll(0.0f);
    CuiMediator::garbageCollect(true);
    CHECK(SwgCuiChatWindow::getWindows(0).empty());
    // after the windows went no receiver is left: the traffic reaches nothing (no crash)
    dispatch(CuiInstantMessageManager::getReceiver(), Core3::instantMessageToClient("Bria", "Han", "after"));

    // the "commands" parser's CSR display group (CuiCommandTableParser::rebuild) reads the [ClientGame] 0fd345d9 switch that
    // ConfigClientGame::install stores, through the production binding
    {
        CHECK(static_cast<bool>(CuiCommandTableParser::host().getCsrCommandsEnabled));
        ConfigClientGame::installDefaults();
        CHECK(!CuiCommandTableParser::host().getCsrCommandsEnabled());               // default false (the install's third argument)
        ConfigFile on;
        CHECK(on.loadString("[ClientGame]\n0fd345d9=1\n", ".", "<w18-final>"));
        ConfigClientGame::install(on);
        CHECK(ConfigClientGame::getAdminEnabled());
        CHECK(CuiCommandTableParser::host().getCsrCommandsEnabled());
        ConfigFile off;
        CHECK(off.loadString("[ClientGame]\nprofanityFiltered=0\n", ".", "<w18-final>"));
        ConfigClientGame::install(off);                                                 // the key absent: false again
        CHECK(!CuiCommandTableParser::host().getCsrCommandsEnabled());
        ConfigClientGame::remove();
        ConfigClientGame::installDefaults();
    }

    SwgCuiChatWindowBindings::remove();
    CHECK(!SwgCuiChatWindowBindings::isInstalled());
    CuiPersistentMessageManager::remove();
    CuiInstantMessageManager::remove();
    CuiChatRoomManager::setHost(nullptr);
    CuiChatHost::set(nullptr);

    std::printf("w18_01_chat_window_replay_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
