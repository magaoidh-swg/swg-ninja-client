// unit_community.cpp -- CommunityManager unit tests (see communitymanagers_unit_test.cpp).
#include "UnitCommon.h"

#include "CommunityManager.h"
#include "TradeMessages.h"
#include "Transceiver.h"

using namespace CommunityTest;
using namespace UnitCommon;

namespace
{
    // taps on the six CommunityManager transceivers
    class FriendListChangedTap : public MessageDispatch::Transceiver<const CommunityManager::Messages::FriendListChanged::Status &, CommunityManager::Messages::FriendListChanged>
    {
    public:
        explicit FriendListChangedTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const bool &s) override { m_log.push_back(std::string("friendListChanged:") + (s ? "1" : "0")); }
        std::vector<std::string> &m_log;
    };
    class ShowFriendListTap : public MessageDispatch::Transceiver<const CommunityManager::Messages::ShowFriendListMessage::Status &, CommunityManager::Messages::ShowFriendListMessage>
    {
    public:
        explicit ShowFriendListTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const bool &s) override { m_log.push_back(std::string("showFriendList:") + (s ? "1" : "0")); }
        std::vector<std::string> &m_log;
    };
    class OnlineStatusTap : public MessageDispatch::Transceiver<const CommunityManager::Messages::FriendOnlineStatusChanged::Name &, CommunityManager::Messages::FriendOnlineStatusChanged>
    {
    public:
        explicit OnlineStatusTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const Unicode::String &n) override { m_log.push_back("online:" + hexOf(n)); }
        std::vector<std::string> &m_log;
    };
    class IgnoreListChangedTap : public MessageDispatch::Transceiver<const CommunityManager::Messages::IgnoreListChanged::Status &, CommunityManager::Messages::IgnoreListChanged>
    {
    public:
        explicit IgnoreListChangedTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const bool &s) override { m_log.push_back(std::string("ignoreListChanged:") + (s ? "1" : "0")); }
        std::vector<std::string> &m_log;
    };
    class ShowIgnoreListTap : public MessageDispatch::Transceiver<const CommunityManager::Messages::ShowIgnoreListMessage::Status &, CommunityManager::Messages::ShowIgnoreListMessage>
    {
    public:
        explicit ShowIgnoreListTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const bool &s) override { m_log.push_back(std::string("showIgnoreList:") + (s ? "1" : "0")); }
        std::vector<std::string> &m_log;
    };
    class VerifyResponseTap
        : public MessageDispatch::Transceiver<const CommunityManager::Messages::RequestVerifyPlayerNameResponse::Response &, CommunityManager::Messages::RequestVerifyPlayerNameResponse>
    {
    public:
        explicit VerifyResponseTap(std::vector<std::string> &log) : m_log(log) { listenForAny(); }
        void receiveMessage(const std::pair<bool, Unicode::String> &r) override { m_log.push_back(std::string("verify:") + (r.first ? "1:" : "0:") + hexOf(r.second)); }
        std::vector<std::string> &m_log;
    };

    CommunityManager::UnicodeStringSet setOf(const char *a, const char *b = 0, const char *c = 0)
    {
        CommunityManager::UnicodeStringSet s;
        s.insert(wide(a));
        if (b)
            s.insert(wide(b));
        if (c)
            s.insert(wide(c));
        return s;
    }
}

void testCommunityManager()
{
    std::printf("-- CommunityManager\n");
    installLocalization();
    const std::string originalDirectory = enterScratchDirectory("communitymanagers_unit_scratch");
    World world;
    makeProfileDirectories(world);
    CommunityHost host(world);
    CommunityManager::setHost(&host);
    CommunityManager::resetForTest();

    std::vector<std::string> tapLog;
    FriendListChangedTap friendTap(tapLog);
    ShowFriendListTap showFriendTap(tapLog);
    OnlineStatusTap onlineTap(tapLog);
    IgnoreListChangedTap ignoreTap(tapLog);
    ShowIgnoreListTap showIgnoreTap(tapLog);
    VerifyResponseTap verifyTap(tapLog);

    CommunityManager::install();
    CHK(CommunityManager::isInstalled() && !CommunityManager::isLoadedForTest(), "install");
    CommunityManager::setHideOfflineFriends(true);
    CHK(CommunityManager::isHideOfflineFriends(), "hide offline friends flag");

    // names of the profile files
    CHK(CommunityManager::getFileNameForTest() == "profiles/player/example.org/4660_friend_data.iff", CommunityManager::getFileNameForTest().c_str());
    CHK(CommunityManager::getFileNameOldForTest() == "profiles/player/example.org/friend_data.iff", "old file name");

    // friends: a new name is pending until the server confirms it with the friend list
    CommunityManager::addFriend(wide("  Bob  "), wide(" buddies "), wide("\tnice\n"), true);
    CHK(world.events.size() == 1 && world.events[0] == logCommand(crc("addFriend"), 0, wide("Bob")), "addFriend asks the server with the trimmed name");
    CHK(!CommunityManager::isFriend(wide("bob")) && CommunityManager::getFriendList().empty(), "the name is only pending");
    CommunityManager::addFriend(Unicode::String(), wide("g"), wide("c"), true);
    CHK(world.events.size() == 1, "an empty name is ignored");

    {
        tapLog.clear();
        CommunityManager::setFriendList(setOf("bob", "carl"));
        CHK(tapLog.size() == 1 && tapLog[0] == "friendListChanged:1", "setFriendList emits friendListChanged");
        const CommunityManager::FriendList &list = CommunityManager::getFriendList();
        CHK(list.size() == 2 && list.count(wide("bob")) == 1 && list.count(wide("carl")) == 1, "keys are the lower case names");
        const CommunityManager::FriendData &bob = list.find(wide("bob"))->second;
        CHK(bob.getName() == wide("bob") && bob.getGroup() == wide("buddies") && bob.getComment() == wide("nice") && bob.isNotifyOnlineStatus() && !bob.isOnline(),
            "the pending group / comment move to the friend (the name is the server's)");
        const CommunityManager::FriendData &carl = list.find(wide("carl"))->second;
        CHK(carl.getName() == wide("carl") && carl.getGroup().empty() && carl.getComment().empty() && carl.isNotifyOnlineStatus() && !carl.isOnline(),
            "a friend the server added has default data (notify on)");
        CHK(CommunityManager::isSaveRequestedForTest(), "a save was requested");
    }

    CHK(CommunityManager::isFriend(wide("BOB")) && CommunityManager::isFriend(wide("cArL")) && !CommunityManager::isFriend(wide("dan")), "isFriend ignores the case");
    Unicode::String text;
    CHK(CommunityManager::getFriendGroup(wide("Bob"), text) && text == wide("buddies"), "getFriendGroup");
    CHK(CommunityManager::getFriendComment(wide("Bob"), text) && text == wide("nice"), "getFriendComment");
    text = wide("keep");
    CHK(!CommunityManager::getFriendGroup(wide("nobody"), text) && text == wide("keep") && !CommunityManager::getFriendComment(wide("nobody"), text), "unknown friend");

    // an existing friend: update in place and emit
    world.events.clear();
    tapLog.clear();
    CommunityManager::addFriend(wide("Carl"), wide(" g2 "), wide(" c2 "), false);
    {
        const CommunityManager::FriendData &carl = CommunityManager::getFriendList().find(wide("carl"))->second;
        CHK(carl.getGroup() == wide("g2") && carl.getComment() == wide("c2") && !carl.isNotifyOnlineStatus() && world.events.empty() && tapLog.size() == 1,
            "addFriend of a friend updates it, sends nothing and emits friendListChanged");
    }
    CommunityManager::removeFriend(wide("Carl"));
    CommunityManager::removeFriend(Unicode::String());
    CHK(world.events.size() == 1 && world.events[0] == logCommand(crc("removeFriend"), 0, wide("Carl")), "removeFriend asks the server (an empty name does nothing)");

    // a new list without bob removes him
    CommunityManager::setFriendList(setOf("carl"));
    CHK(CommunityManager::getFriendList().size() == 1 && !CommunityManager::isFriend(wide("bob")), "friends missing from the server's list are removed");
    // the removal pass looks the LOWER CASE key up in the server's set (original behaviour): a name sent with an upper case letter is removed again at once
    CommunityManager::setFriendList(setOf("carl", "Erin"));
    CHK(CommunityManager::getFriendList().size() == 1 && !CommunityManager::isFriend(wide("erin")), "an upper case name of the server does not survive the removal pass");

    // online status: queued, applied by alter() once the friend data is loaded
    world.events.clear();
    tapLog.clear();
    CommunityManager::setFriendOnlineStatus(wide("CARL"), true);
    CommunityManager::setFriendOnlineStatus(wide("Stranger"), true);
    CHK(!CommunityManager::isFriendOnline(wide("carl")), "queued status is not applied yet");
    CommunityManager::setIgnoreList(setOf("Pest"));
    CHK(tapLog.size() == 1 && tapLog[0] == "ignoreListChanged:1" && CommunityManager::isIgnored(wide("PEST")) && !CommunityManager::isIgnored(wide("x")), "ignore list");
    CHK(CommunityManager::getIgnoreList().size() == 1 && CommunityManager::getIgnoreList().begin()->second == wide("Pest"), "ignore list data");
    tapLog.clear();
    world.lastPlayer = true;
    CommunityManager::gameStart();
    CHK(CommunityManager::isLoadedForTest(), "gameStart of the last player marks the data loaded");
    CommunityManager::chatSystemConnected();
    CommunityManager::alter(0.1f);
    CHK(world.events.size() == 2 && world.events[0] == logCommand(crc("getFriendList"), 0, Unicode::String()) &&
            world.events[1] == logCommand(crc("getIgnoreList"), 0, Unicode::String()),
        "alter requests both lists once the chat system is connected");
    CHK(CommunityManager::isFriendOnline(wide("carl")), "the status was applied");
    {
        std::string joined;
        for (size_t i = 0; i < tapLog.size(); ++i)
            joined += tapLog[i] + ";";
        CHKS(joined, "online:" + hexOf(wide("Stranger")) + ";",
             "carl was added with notifications off (no event); a stranger shoved into the list is a friend with notify on (name as queued)");
    }
    CHK(CommunityManager::isFriend(wide("stranger")) && CommunityManager::isFriendOnline(wide("Stranger")), "an unknown name is shoved into the friend list");
    {
        const CommunityManager::FriendData &stranger = CommunityManager::getFriendList().find(wide("stranger"))->second;
        CHK(stranger.getName() == wide("Stranger") && stranger.isOnline(), "stranger data");
    }
    // ignored friends are not announced; the notify flag is honoured
    CommunityManager::setIgnoreList(setOf("carl"));
    tapLog.clear();
    CommunityManager::setFriendOnlineStatus(wide("Carl"), false);
    CommunityManager::alter(0.1f);
    CHK(tapLog.empty() && !CommunityManager::isFriendOnline(wide("carl")), "an ignored friend is not announced");
    CommunityManager::setIgnoreList(CommunityManager::UnicodeStringSet());
    CommunityManager::addFriend(wide("Carl"), wide("g"), wide("c"), false);
    tapLog.clear();
    CommunityManager::setFriendOnlineStatus(wide("Carl"), true);
    CommunityManager::alter(0.1f);
    CHK(tapLog.empty() && CommunityManager::isFriendOnline(wide("carl")), "no announcement when notifyOnlineStatus is off");
    CHK(!CommunityManager::isNotifyOnlineStatus(wide("carl")) && CommunityManager::isNotifyOnlineStatus(wide("stranger")) && !CommunityManager::isNotifyOnlineStatus(wide("zz")),
        "isNotifyOnlineStatus");

    // a pending friend gets the online status before the server confirms it
    world.events.clear();
    CommunityManager::addFriend(wide("Dora"), wide("dg"), wide("dc"), true);
    CommunityManager::setFriendOnlineStatus(wide("dora"), true);
    CommunityManager::alter(0.1f);
    CommunityManager::setFriendList(setOf("carl", "stranger", "dora"));
    {
        const CommunityManager::FriendData &dora = CommunityManager::getFriendList().find(wide("dora"))->second;
        CHK(dora.isOnline() && dora.getGroup() == wide("dg") && dora.getComment() == wide("dc"), "the online flag of a pending friend is kept");
    }

    // show lists
    tapLog.clear();
    CommunityManager::showFriendList();
    CommunityManager::showIgnoreList();
    CHK(tapLog.size() == 2 && tapLog[0] == "showFriendList:1" && tapLog[1] == "showIgnoreList:1", "show messages");

    // ignore requests
    world.events.clear();
    CommunityManager::addIgnore(wide("Pest"));
    CommunityManager::removeIgnore(wide("Pest"));
    CommunityManager::addIgnore(Unicode::String());
    CommunityManager::removeIgnore(Unicode::String());
    CHK(world.events.size() == 2 && world.events[0] == logCommand(crc("addIgnore"), 0, wide("Pest")) && world.events[1] == logCommand(crc("removeIgnore"), 0, wide("Pest")),
        "ignore requests");

    // player name verification
    world.events.clear();
    tapLog.clear();
    CommunityManager::requestVerifyPlayerName(Unicode::String());
    CHK(tapLog.size() == 1 && tapLog[0] == "verify:0:" && world.events.empty(), "an empty name fails at once");
    // Unicode::getTrim returns an all-white-space string UNCHANGED, so a blank name is a name for the server
    tapLog.clear();
    CommunityManager::requestVerifyPlayerName(wide("   "));
    CHK(tapLog.empty() && world.events.size() == 1, "a blank (not empty) name is sent to the server");
    world.events.clear();
    tapLog.clear();
    CommunityManager::requestVerifyPlayerName(wide("Jedi Master"));
    CHK(tapLog.empty() && world.events.size() == 1 &&
            world.events[0] == logSend(packBytes(VerifyPlayerNameMessage(wide("Jedi Master"), 0x1234)), true),
        "the verify request goes to the server with the player's id");
    world.playerPresent = false;
    world.events.clear();
    CommunityManager::requestVerifyPlayerName(wide("Jedi Master"));
    CHK(world.events.empty(), "no player, no request");
    world.playerPresent = true;
    CommunityManager::requestVerifyPlayerNameResponse(true, wide("Jedi Master"));
    CHK(tapLog.size() == 1 && tapLog[0] == "verify:1:" + hexOf(wide("Jedi Master")), "verify response event");

    // ---- the profile file -----------------------------------------------------------------------------------------------------------------
    CommunityManager::resetForTest();
    world.events.clear();
    tapLog.clear();
    {
        CommunityManager::addFriend(wide("Alpha"), wide("grp"), wide("com"), true);
        CommunityManager::addFriend(wide("beta"), wide("g2"), wide("c2"), false);
        CommunityManager::setFriendList(setOf("alpha", "beta"));
        const std::string fileName = "profiles\\player\\example.org\\4660_friend_data.iff";
        removeFile(fileName);
        CommunityManager::alter(0.0f);
        bool exists = false;
        const std::string bytes = readFileBytes(fileName, &exists);
        std::string payload;
        CmTables::le32(payload, 2);
        // map order: "alpha", "beta"
        payload += utf16Chunk(wide("alpha")) + utf16Chunk(wide("grp")) + utf16Chunk(wide("com")) + std::string(1, '\1');
        payload += utf16Chunk(wide("beta")) + utf16Chunk(wide("g2")) + utf16Chunk(wide("c2")) + std::string(1, '\0');
        const std::string expected = CmTables::form("FRND", CmTables::chunk("0000", payload));
        CHK(exists && bytes == expected, "alter() saves FORM FRND / chunk 0000 (count, name, group, comment, notify byte per friend)");
        CHK(!CommunityManager::isSaveRequestedForTest(), "the save request is consumed");

        // load it back
        CommunityManager::resetForTest();
        world.lastPlayer = false;
        CommunityManager::gameStart();
        CHK(!CommunityManager::isLoadedForTest(), "gameStart of a player that is not the last one does not load yet");
        CommunityManager::alter(0.0f);
        CHK(CommunityManager::isLoadedForTest(), "alter loads the file for the first player");
        const CommunityManager::FriendList &list = CommunityManager::getFriendList();
        CHK(list.size() == 2, "two friends loaded");
        if (list.size() == 2)
        {
            const CommunityManager::FriendData &alpha = list.find(wide("alpha"))->second;
            const CommunityManager::FriendData &beta = list.find(wide("beta"))->second;
            CHK(alpha.getName() == wide("alpha") && alpha.getGroup() == wide("grp") && alpha.getComment() == wide("com") && alpha.isNotifyOnlineStatus(), "alpha");
            CHK(beta.getName() == wide("beta") && beta.getGroup() == wide("g2") && beta.getComment() == wide("c2") && !beta.isNotifyOnlineStatus(), "beta");
        }

        // the old file name is used when the new one does not exist
        CommunityManager::resetForTest();
        removeFile(fileName);
        writeFileBytes("profiles\\player\\example.org\\friend_data.iff", expected);
        world.lastPlayer = false;
        CommunityManager::gameStart();
        CommunityManager::alter(0.0f);
        CHK(CommunityManager::getFriendList().size() == 2, "the old friend_data.iff is loaded when there is no <id>_friend_data.iff");
        removeFile("profiles\\player\\example.org\\friend_data.iff");

        // a broken file loads nothing (structure check)
        CommunityManager::resetForTest();
        writeFileBytes(fileName, expected.substr(0, expected.size() - 3));
        world.lastPlayer = false;
        CommunityManager::gameStart();
        CommunityManager::alter(0.0f);
        CHK(CommunityManager::getFriendList().empty() && CommunityManager::isLoadedForTest(), "a corrupt file leaves the list empty");
        removeFile(fileName);

        // no player information: nothing is loaded
        CommunityManager::resetForTest();
        world.playerPresent = false;
        world.lastPlayer = false;
        CommunityManager::gameStart();
        CommunityManager::alter(0.0f);
        CHK(CommunityManager::getFriendList().empty(), "no player: nothing to load");
        world.playerPresent = true;
    }

    CommunityManager::remove();
    CHK(!CommunityManager::isInstalled() && CommunityManager::getFriendList().empty() && CommunityManager::getIgnoreList().empty(), "remove");
    CommunityManager::setHost(nullptr);
    SetCurrentDirectoryA(originalDirectory.c_str());
}
