// CommunityManager.h -- the player's friend list (names, group, comment, online status), ignore list and the player-name verification request.
//
//
// Seams (the Host): Game::getPlayerPath, Game::playerIsLastPlayer, ClientCommandQueue::enqueueCommand
// Game::getPlayer + Object::getNetworkId and GameNetwork::send.  The profile file goes through the real Iff
// (sharedFile) and FileNameUtils.
#ifndef SWG_CLIENT_GAME_COMMUNITY_COMMUNITYMANAGER_H
#define SWG_CLIENT_GAME_COMMUNITY_COMMUNITYMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>

class GameNetworkMessage;

class CommunityManager
{
public:
    // CommunityManager_FriendData
    class FriendData
    {
    public:
        FriendData() : m_name(), m_comment(), m_group(), m_online(false), m_notifyOnlineStatus(true) {}

        void setName(const Unicode::String &name) { m_name = name; }
        const Unicode::String &getName() const { return m_name; }
        void setComment(const Unicode::String &comment) { m_comment = comment; }
        const Unicode::String &getComment() const { return m_comment; }
        void setGroup(const Unicode::String &group) { m_group = group; }
        const Unicode::String &getGroup() const { return m_group; }
        void setOnline(bool online) { m_online = online; }
        bool isOnline() const { return m_online; }
        void setNotifyOnlineStatus(bool notify) { m_notifyOnlineStatus = notify; }
        bool isNotifyOnlineStatus() const { return m_notifyOnlineStatus; }

    private:
        Unicode::String m_name;
        Unicode::String m_comment;
        Unicode::String m_group;
        bool m_online;
        bool m_notifyOnlineStatus;
    };

    typedef std::map<Unicode::String, FriendData> FriendList;
    typedef std::map<Unicode::String, Unicode::String> IgnoreList;
    typedef std::set<Unicode::String> UnicodeStringSet;

    struct Messages
    {
        struct FriendListChanged { typedef bool Status; };
        struct ShowFriendListMessage { typedef bool Status; };
        struct FriendOnlineStatusChanged { typedef Unicode::String Name; };
        struct IgnoreListChanged { typedef bool Status; };
        struct ShowIgnoreListMessage { typedef bool Status; };
        struct RequestVerifyPlayerNameResponse { typedef std::pair<bool, Unicode::String> Response; };
    };

    // What the manager needs from the rest of the client (see the "Seams" paragraph above).
    class Host
    {
    public:
        virtual ~Host() {}
        // Game::getPlayerPath: the login id, cluster name, character name and id of the logged in player; false when there is none
        virtual bool getPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id) = 0;
        virtual bool playerIsLastPlayer() = 0;                                                    // Game::playerIsLastPlayer
        // ClientCommandQueue::enqueueCommand(commandHash, target, params, false, 0)
        virtual void enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) = 0;
        virtual bool getPlayerId(NetworkId &id) = 0;                                              // Game::getPlayer != 0, id = its NetworkId
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) = 0;   // GameNetwork::send
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();
    static bool isInstalled();

    static void gameStart();
    static void chatSystemConnected();
    static void alter(float deltaTime);

    static void requestVerifyPlayerName(const Unicode::String &playerName);
    static void requestVerifyPlayerNameResponse(bool valid, const Unicode::String &playerName);

    // Friend list
    static void setFriendList(const UnicodeStringSet &friendList);
    static void addFriend(const Unicode::String &name, const Unicode::String &group, const Unicode::String &comment, bool notifyOnlineStatus);
    static void removeFriend(const Unicode::String &name);
    static bool isFriend(const Unicode::String &name);
    static void showFriendList();
    static const FriendList &getFriendList();
    static void setFriendOnlineStatus(const Unicode::String &name, bool online);
    static bool isFriendOnline(const Unicode::String &name);
    static bool isNotifyOnlineStatus(const Unicode::String &name);
    static bool getFriendComment(const Unicode::String &name, Unicode::String &comment);
    static bool getFriendGroup(const Unicode::String &name, Unicode::String &group);
    static void setHideOfflineFriends(bool hide);
    static bool isHideOfflineFriends();

    // Ignore list
    static void setIgnoreList(const UnicodeStringSet &ignoreList);
    static void addIgnore(const Unicode::String &name);
    static void removeIgnore(const Unicode::String &name);
    static bool isIgnored(const Unicode::String &name);
    static void showIgnoreList();
    static const IgnoreList &getIgnoreList();

    // test support
    static void resetForTest();                                                                      // the process state of the image at startup
    static bool isLoadedForTest();
    static bool isSaveRequestedForTest();
    static bool isGameStartForTest();
    static bool isChatSystemConnectedForTest();
    static const FriendList &getPendingFriendListForTest();
    static const FriendList &getQueuedFriendOnlineStatusForTest();

    // The profile file names (CommunityManagerNamespace::getFileName / getFileNameOld)
    static std::string getFileNameForTest();
    static std::string getFileNameOldForTest();

private:
    CommunityManager();
};

#endif
