// CommunityManager.cpp -- see CommunityManager.h for the statics of the original and the Host seams.
#include "CommunityManager.h"

#include "Crc.h"
#include "LocalMachineOptionManager.h"
#include "ExitChain.h"
#include "CommunityFile.h"
#include "InstallTimer.h"
#include "Tag.h"
#include "TradeMessages.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdlib>
#include <exception>
#include <vector>

namespace
{
    CommunityManager::Host *s_host = nullptr;

    CommunityManager::Host &host()
    {
        if (!s_host)
        {
            std::fputs("CommunityManager: no Host installed (CommunityManager::setHost)\n", stderr);
            std::abort();
        }
        return *s_host;
    }

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CommunityManager::Messages::FriendListChanged::Status &, CommunityManager::Messages::FriendListChanged> friendListChanged;
        MessageDispatch::Transceiver<const CommunityManager::Messages::ShowFriendListMessage::Status &, CommunityManager::Messages::ShowFriendListMessage> showFriendListMessage;
        MessageDispatch::Transceiver<const CommunityManager::Messages::FriendOnlineStatusChanged::Name &, CommunityManager::Messages::FriendOnlineStatusChanged> friendOnlineStatusChanged;
        MessageDispatch::Transceiver<const CommunityManager::Messages::IgnoreListChanged::Status &, CommunityManager::Messages::IgnoreListChanged> ignoreListChanged;
        MessageDispatch::Transceiver<const CommunityManager::Messages::ShowIgnoreListMessage::Status &, CommunityManager::Messages::ShowIgnoreListMessage> showIgnoreListMessage;
        MessageDispatch::Transceiver<const CommunityManager::Messages::RequestVerifyPlayerNameResponse::Response &, CommunityManager::Messages::RequestVerifyPlayerNameResponse> requestVerifyPlayerNameResponse;
    }

    // the file statics of the original
    bool s_installed = false;
    bool s_chatSystemConnected = false;
    bool s_loaded = false;
    bool s_gameStart = false;
    bool s_saveRequested = false;
    bool s_hideOfflineFriends = false;
    const Tag s_tag = TAG(F, R, N, D);

    CommunityManager::FriendList s_friendList;
    CommunityManager::FriendList s_pendingFriendList;
    CommunityManager::IgnoreList s_ignoreList;
    CommunityManager::FriendList s_queuedFriendOnlineStatus;

    const Unicode::String &emptyString()
    {
        static const Unicode::String s_empty;
        return s_empty;
    }

    bool isPlayerInfoValid()
    {
        std::string loginId;
        std::string clusterName;
        Unicode::String playerName;
        NetworkId id;
        return host().getPlayerPath(loginId, clusterName, playerName, id);
    }

    // "profiles/<login>/<cluster>/friend_data.iff"
    std::string getFileNameOld()
    {
        std::string result;
        std::string loginId;
        std::string clusterName;
        Unicode::String playerName;
        NetworkId id;
        if (host().getPlayerPath(loginId, clusterName, playerName, id))
            result = "profiles/" + loginId + "/" + clusterName + "/friend_data.iff";
        return result;
    }

    // "profiles/<login>/<cluster>/<character id>_friend_data.iff"
    std::string getFileName()
    {
        std::string result;
        std::string loginId;
        std::string clusterName;
        Unicode::String playerName;
        NetworkId id;
        if (host().getPlayerPath(loginId, clusterName, playerName, id))
            result = "profiles/" + loginId + "/" + clusterName + "/" + id.getValueString() + "_friend_data.iff";
        return result;
    }

    void enqueue(const char *command, const Unicode::String &params)
    {
        const uint32_t hash = Crc::normalizeAndCalculate(command);
        host().enqueueCommand(hash, NetworkId::cms_invalid, params);
    }

    void requestFriendList() { enqueue("getFriendList", emptyString()); }
    void requestIgnoreList() { enqueue("getIgnoreList", emptyString()); }
    void requestRemoveFriend(const Unicode::String &name) { enqueue("removeFriend", name); }
    void requestAddFriend(const Unicode::String &name) { enqueue("addFriend", name); }
    void requestRemoveIgnore(const Unicode::String &name) { enqueue("removeIgnore", name); }
    void requestAddIgnore(const Unicode::String &name) { enqueue("addIgnore", name); }

    void load()
    {
        s_loaded = true;

        std::string fileName(getFileName());
        if (!CommunityFile::isReadable(fileName))
            fileName = getFileNameOld();

        s_friendList.clear();

        // Check for file corruption
        std::vector<uint8_t> bytes;
        if (CommunityFile::readValidIff(fileName, bytes))
        {
            Iff iff(bytes);
            // NB: the original continues blindly when a block is not there (reading what follows); this reconstruction stops
            if (iff.enterForm(s_tag) && iff.enterChunk(TAG(0, 0, 0, 0)))
            {
                try
                {
                    const int count = iff.read_int32();
                    for (int i = 0; i < count; ++i)
                    {
                        Unicode::String name(IffRead::unicodeString(iff));
                        Unicode::String group(IffRead::unicodeString(iff));
                        Unicode::String comment(IffRead::unicodeString(iff));
                        const bool notifyOnlineStatus = iff.read_int8() != 0;

                        // Possibly add the new name to the list; the data is updated in place, which prevents clobbering the online / offline status
                        CommunityManager::FriendData &friendData = s_friendList[Unicode::toLower(name)];
                        friendData.setName(name);
                        friendData.setGroup(group);
                        friendData.setComment(comment);
                        friendData.setNotifyOnlineStatus(notifyOnlineStatus);
                    }
                }
                catch (const std::exception &)
                {
                    // a truncated chunk: the original reads past the end of the chunk; the entries read so far stay
                }
            }
        }
    }

    void save()
    {
        IffWriter iff;

        iff.insertForm(s_tag);
        iff.insertChunk(TAG(0, 0, 0, 0));
        iff.insertChunkData(static_cast<int32_t>(s_friendList.size()));

        for (CommunityManager::FriendList::const_iterator it = s_friendList.begin(); it != s_friendList.end(); ++it)
        {
            const CommunityManager::FriendData &friendData = it->second;
            iff.insertChunkString(friendData.getName());
            iff.insertChunkString(friendData.getGroup());
            iff.insertChunkString(friendData.getComment());
            iff.insertChunkData<uint8_t>(friendData.isNotifyOnlineStatus() ? 1 : 0);
        }
        iff.exitChunk();
        iff.exitForm();

        const std::string fileName(getFileName());
        if (!fileName.empty())
            CommunityFile::writeIff(iff, fileName);
    }

    void processOnlineStatusMessages()
    {
        if (s_queuedFriendOnlineStatus.empty())
            return;

        for (CommunityManager::FriendList::const_iterator it = s_queuedFriendOnlineStatus.begin(); it != s_queuedFriendOnlineStatus.end(); ++it)
        {
            const Unicode::String &lowerName = it->first;
            const Unicode::String &name = it->second.getName();
            const bool online = it->second.isOnline();

            CommunityManager::FriendList::iterator iterFriendList = s_friendList.find(lowerName);
            if (iterFriendList != s_friendList.end())
            {
                // Friend already exists, change the status
                iterFriendList->second.setOnline(online);
            }
            else
            {
                CommunityManager::FriendList::iterator iterPendingFriendList = s_pendingFriendList.find(lowerName);
                if (iterPendingFriendList != s_pendingFriendList.end())
                {
                    // If the name is in the pending list, change the online status
                    iterPendingFriendList->second.setOnline(online);
                }
                else
                {
                    // This person must already be a friend but is not in the friend list yet (the server takes time to sync it): put them into the list
                    CommunityManager::FriendData &friendData = s_friendList[lowerName];
                    friendData.setName(name);
                    friendData.setOnline(online);
                }
            }

            // Possibly notify the player of the person's online status
            if (!CommunityManager::isIgnored(name) && CommunityManager::isNotifyOnlineStatus(name))
                Transceivers::friendOnlineStatusChanged.emitMessage(name);
        }

        s_queuedFriendOnlineStatus.clear();
    }
}

void CommunityManager::setHost(Host *h) { s_host = h; }
CommunityManager::Host *CommunityManager::getHost() { return s_host; }

void CommunityManager::install()
{
    InstallTimer const installTimer("CommunityManager::install");

    s_loaded = false;

    CurrentUserOptionManager::registerOption(s_hideOfflineFriends, "ClientGame", "HideOfflineFriends");

    ExitChain::add(&CommunityManager::remove, "CommunityManager::remove", 0, false);
    s_installed = true;
}

void CommunityManager::remove()
{
    s_friendList.clear();
    s_ignoreList.clear();
    s_installed = false;
}

bool CommunityManager::isInstalled() { return s_installed; }

void CommunityManager::gameStart()
{
    s_gameStart = true;
    s_loaded = host().playerIsLastPlayer();
}

void CommunityManager::chatSystemConnected()
{
    s_chatSystemConnected = true;
}

void CommunityManager::alter(float)
{
    if (isPlayerInfoValid() && s_gameStart && !host().playerIsLastPlayer())
    {
        s_gameStart = false;
        load();
    }

    if (s_loaded)
    {
        if (s_chatSystemConnected)
        {
            s_chatSystemConnected = false;
            requestFriendList();
            requestIgnoreList();
        }

        // Handle any queued online status messages
        processOnlineStatusMessages();
    }

    if (s_saveRequested)
    {
        s_saveRequested = false;
        save();
    }
}

void CommunityManager::requestVerifyPlayerName(const Unicode::String &playerName)
{
    const Unicode::String trimmedName(Unicode::getTrim(playerName));

    if (trimmedName.empty())
    {
        requestVerifyPlayerNameResponse(false, playerName);
    }
    else
    {
        NetworkId playerId;
        if (host().getPlayerId(playerId))
            host().sendNetworkMessage(VerifyPlayerNameMessage(playerName, playerId.getValue()), true);
    }
}

void CommunityManager::requestVerifyPlayerNameResponse(bool valid, const Unicode::String &playerName)
{
    const Messages::RequestVerifyPlayerNameResponse::Response response(valid, playerName);
    Transceivers::requestVerifyPlayerNameResponse.emitMessage(response);
}

void CommunityManager::setFriendList(const UnicodeStringSet &friendList)
{
    {
        // Add all the new friends to the list
        for (UnicodeStringSet::const_iterator it = friendList.begin(); it != friendList.end(); ++it)
        {
            const Unicode::String &name = *it;
            const Unicode::String lowerName(Unicode::toLower(name));

            if (s_friendList.find(lowerName) == s_friendList.end())
            {
                FriendData friendData;
                friendData.setName(name);

                // See if we have any new group or comment information for this name
                FriendList::iterator iterPendingFriendList = s_pendingFriendList.find(lowerName);
                if (iterPendingFriendList != s_pendingFriendList.end())
                {
                    friendData.setGroup(iterPendingFriendList->second.getGroup());
                    friendData.setComment(iterPendingFriendList->second.getComment());
                    friendData.setOnline(iterPendingFriendList->second.isOnline());
                    friendData.setNotifyOnlineStatus(iterPendingFriendList->second.isNotifyOnlineStatus());
                    s_pendingFriendList.erase(iterPendingFriendList);
                }

                s_friendList[lowerName] = friendData;
            }
        }

        // This throws out any pending people that were never added successfully to the friend list
        if (s_pendingFriendList.size() > 1000)
            s_pendingFriendList.clear();
    }

    {
        // Build a list of friends that are in the existing list but not in the new list
        UnicodeStringSet removeList;
        for (FriendList::const_iterator it = s_friendList.begin(); it != s_friendList.end(); ++it)
        {
            if (friendList.find(it->first) == friendList.end())
                removeList.insert(it->first);
        }

        // Remove anyone who is not in the new list
        for (UnicodeStringSet::const_iterator it = removeList.begin(); it != removeList.end(); ++it)
        {
            FriendList::iterator iterExistingFriendList = s_friendList.find(*it);
            if (iterExistingFriendList != s_friendList.end())
                s_friendList.erase(iterExistingFriendList);
        }
    }

    const Messages::FriendListChanged::Status status = true;
    Transceivers::friendListChanged.emitMessage(status);

    s_saveRequested = true;
}

void CommunityManager::addFriend(const Unicode::String &name, const Unicode::String &group, const Unicode::String &comment, bool notifyOnlineStatus)
{
    const Unicode::String trimName(Unicode::getTrim(name));

    if (!trimName.empty())
    {
        // See if the friend is already in the friend list
        FriendList::iterator iterFriendList = s_friendList.find(Unicode::toLower(name));

        if (iterFriendList != s_friendList.end())
        {
            s_saveRequested = true;

            // They are already a friend, update the group and comment
            iterFriendList->second.setGroup(Unicode::getTrim(group));
            iterFriendList->second.setComment(Unicode::getTrim(comment));
            iterFriendList->second.setNotifyOnlineStatus(notifyOnlineStatus);

            // Let any UI know the group and comment changed
            const Messages::FriendListChanged::Status status = true;
            Transceivers::friendListChanged.emitMessage(status);
        }
        else
        {
            // They are not in the friend list: add the friend to the pending list while we wait for the server's verification
            FriendData friendData;
            friendData.setName(trimName);
            friendData.setGroup(Unicode::getTrim(group));
            friendData.setComment(Unicode::getTrim(comment));
            friendData.setNotifyOnlineStatus(notifyOnlineStatus);
            s_pendingFriendList[Unicode::toLower(trimName)] = friendData;

            requestAddFriend(trimName);
        }
    }
}

void CommunityManager::removeFriend(const Unicode::String &name)
{
    if (!name.empty())
        requestRemoveFriend(name);
}

bool CommunityManager::isFriend(const Unicode::String &name)
{
    return s_friendList.find(Unicode::toLower(name)) != s_friendList.end();
}

void CommunityManager::showFriendList()
{
    const Messages::ShowFriendListMessage::Status status = true;
    Transceivers::showFriendListMessage.emitMessage(status);
}

const CommunityManager::FriendList &CommunityManager::getFriendList()
{
    return s_friendList;
}

void CommunityManager::setFriendOnlineStatus(const Unicode::String &name, bool online)
{
    FriendData &friendData = s_queuedFriendOnlineStatus[Unicode::toLower(name)];
    friendData.setName(name);
    friendData.setOnline(online);
}

bool CommunityManager::isFriendOnline(const Unicode::String &name)
{
    FriendList::const_iterator it = s_friendList.find(Unicode::toLower(name));
    return it != s_friendList.end() ? it->second.isOnline() : false;
}

bool CommunityManager::getFriendComment(const Unicode::String &name, Unicode::String &comment)
{
    FriendList::const_iterator it = s_friendList.find(Unicode::toLower(name));
    if (it == s_friendList.end())
        return false;
    comment = it->second.getComment();
    return true;
}

bool CommunityManager::getFriendGroup(const Unicode::String &name, Unicode::String &group)
{
    FriendList::const_iterator it = s_friendList.find(Unicode::toLower(name));
    if (it == s_friendList.end())
        return false;
    group = it->second.getGroup();
    return true;
}

void CommunityManager::setIgnoreList(const UnicodeStringSet &ignoreList)
{
    s_ignoreList.clear();

    for (UnicodeStringSet::const_iterator it = ignoreList.begin(); it != ignoreList.end(); ++it)
        s_ignoreList[Unicode::toLower(*it)] = *it;

    const Messages::IgnoreListChanged::Status status = true;
    Transceivers::ignoreListChanged.emitMessage(status);
}

void CommunityManager::addIgnore(const Unicode::String &name)
{
    if (!name.empty())
        requestAddIgnore(name);
}

void CommunityManager::removeIgnore(const Unicode::String &name)
{
    if (!name.empty())
        requestRemoveIgnore(name);
}

bool CommunityManager::isIgnored(const Unicode::String &name)
{
    return s_ignoreList.find(Unicode::toLower(name)) != s_ignoreList.end();
}

void CommunityManager::showIgnoreList()
{
    const Messages::ShowIgnoreListMessage::Status status = true;
    Transceivers::showIgnoreListMessage.emitMessage(status);
}

const CommunityManager::IgnoreList &CommunityManager::getIgnoreList()
{
    return s_ignoreList;
}

bool CommunityManager::isNotifyOnlineStatus(const Unicode::String &name)
{
    FriendList::const_iterator it = s_friendList.find(Unicode::toLower(name));
    return it != s_friendList.end() ? it->second.isNotifyOnlineStatus() : false;
}

void CommunityManager::setHideOfflineFriends(bool hide) { s_hideOfflineFriends = hide; }

bool CommunityManager::isHideOfflineFriends() { return s_hideOfflineFriends; }

void CommunityManager::resetForTest()
{
    s_installed = false;
    s_chatSystemConnected = false;
    s_loaded = false;
    s_gameStart = false;
    s_saveRequested = false;
    s_hideOfflineFriends = false;
    s_friendList.clear();
    s_pendingFriendList.clear();
    s_ignoreList.clear();
    s_queuedFriendOnlineStatus.clear();
}

bool CommunityManager::isLoadedForTest() { return s_loaded; }
bool CommunityManager::isSaveRequestedForTest() { return s_saveRequested; }
bool CommunityManager::isGameStartForTest() { return s_gameStart; }
bool CommunityManager::isChatSystemConnectedForTest() { return s_chatSystemConnected; }
const CommunityManager::FriendList &CommunityManager::getPendingFriendListForTest() { return s_pendingFriendList; }
const CommunityManager::FriendList &CommunityManager::getQueuedFriendOnlineStatusForTest() { return s_queuedFriendOnlineStatus; }
std::string CommunityManager::getFileNameForTest() { return getFileName(); }
std::string CommunityManager::getFileNameOldForTest() { return getFileNameOld(); }
