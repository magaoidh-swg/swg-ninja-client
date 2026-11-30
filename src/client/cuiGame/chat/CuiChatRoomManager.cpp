// CuiChatRoomManager.cpp -- see CuiChatRoomManager.h.
#include "CuiChatRoomManager.h"

#include "ChatMessages.h"
#include "CuiChatExternals.h"
#include "CuiChatManager.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "GameMessages.h"
#include "GameNetworkMessage.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cctype>
#include <ctype.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string.h>

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// The transceivers: one object per message type (the globals, constructed by the initialisers)
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
#define CUI_CHATROOM_TRANSCEIVER(Tag)                                                                                                       \
    template <>                                                                                                                              \
    CuiChatRoomManager::Emitter<CuiChatRoomManager::Messages::Tag>::Type &CuiChatRoomManager::getTransceiver<CuiChatRoomManager::Messages::Tag>() \
    {                                                                                                                                        \
        static Emitter<Messages::Tag>::Type s_transceiver;                                                                                   \
        return s_transceiver;                                                                                                                \
    }

CUI_CHATROOM_TRANSCEIVER(OtherEntered)          // emit
CUI_CHATROOM_TRANSCEIVER(OtherLeft)             // emit
CUI_CHATROOM_TRANSCEIVER(SelfEntered)
CUI_CHATROOM_TRANSCEIVER(JoinFailed)            // emit
CUI_CHATROOM_TRANSCEIVER(DestroyFailed)         // emit
CUI_CHATROOM_TRANSCEIVER(SelfLeft)              // emit
CUI_CHATROOM_TRANSCEIVER(Destroyed)             // emit
CUI_CHATROOM_TRANSCEIVER(Created)               // emit
CUI_CHATROOM_TRANSCEIVER(CreateFailed)          // emit
CUI_CHATROOM_TRANSCEIVER(Modified)              // emit
CUI_CHATROOM_TRANSCEIVER(MessageReceived)       // emit
CUI_CHATROOM_TRANSCEIVER(RoomMembersChanged)    // constructed, no emitter in the binary
CUI_CHATROOM_TRANSCEIVER(StatusMessage)         // emit
CUI_CHATROOM_TRANSCEIVER(ModeratorAdded)        // emit
CUI_CHATROOM_TRANSCEIVER(ModeratorRemoved)      // constructed, no emitter in the binary
CUI_CHATROOM_TRANSCEIVER(PlanetRoomIdChanged)
CUI_CHATROOM_TRANSCEIVER(GroupRoomIdChanged)
CUI_CHATROOM_TRANSCEIVER(GuildRoomIdChanged)
CUI_CHATROOM_TRANSCEIVER(NamedRoomIdChanged)    // emit
CUI_CHATROOM_TRANSCEIVER(InviteeAdded)          // emit
CUI_CHATROOM_TRANSCEIVER(InviteeRemoved)        // emit
CUI_CHATROOM_TRANSCEIVER(Banned)                // emit
CUI_CHATROOM_TRANSCEIVER(Unbanned)              // emit

#undef CUI_CHATROOM_TRANSCEIVER

namespace
{
    typedef CuiChatRoomManager Manager;
    typedef CuiChatRoomManager::Messages Msg;

    // ---- the static state of the class ------------------------------------------------------------------------------------------------------------------
    CuiChatRoomDataNode &tree()
    {
        static CuiChatRoomDataNode s_tree;
        return s_tree;
    }

    std::vector<uint32_t> s_roomsEntered;                    // chatRoomsEntered
    std::map<std::string, uint32_t> s_roomsEnteredNames;     // lower-cased path -> room id
    std::set<uint32_t> s_namedRoomIds;
    std::set<std::string> s_pendingEnters;                   // names the player asked for that the server did not list yet
    uint32_t s_planetRoomId = 0;
    uint32_t s_groupRoomId = 0;
    uint32_t s_guildRoomId = 0;
    bool s_installed = false;
    bool s_roomListRequested = false;

    // the request sequence numbers
    uint32_t s_enterSequence = 0;
    uint32_t s_sendSequence = 0;
    uint32_t s_createSequence = 0;
    uint32_t s_destroySequence = 0;
    uint32_t s_querySequence = 0;
    uint32_t s_inviteSequence = 0;
    uint32_t s_uninviteSequence = 0;
    uint32_t s_banSequence = 0;
    uint32_t s_unbanSequence = 0;
    uint32_t s_addModeratorSequence = 0;
    uint32_t s_removeModeratorSequence = 0;
    uint32_t s_friendSequence = 0;

    // the request history: what was asked for, keyed by the request sequence
    struct RoomAvatarRequest
    {
        RoomAvatarRequest() : roomId(0), avatarName() {}
        uint32_t roomId;
        std::string avatarName;
    };
    struct EnterRequest
    {
        EnterRequest() : roomId(0), path() {}
        uint32_t roomId;
        std::string path;
    };

    std::map<uint32_t, std::string> s_historyCreate;            // set  take
    std::map<uint32_t, EnterRequest> s_historyEnter;            // set  take
    std::map<uint32_t, std::string> s_historyDestroy;           // set  take
    std::map<uint32_t, std::string> s_historySend;              // set  take
    std::map<uint32_t, RoomAvatarRequest> s_historyInvite;      // set  take
    std::map<uint32_t, RoomAvatarRequest> s_historyUninvite;    // set  take
    std::map<uint32_t, RoomAvatarRequest> s_historyAddModerator;     // set  take
    std::map<uint32_t, RoomAvatarRequest> s_historyRemoveModerator;  // set  (the take is never called)

    // the entry is removed; nothing found gives the empty value
    std::string takeString(std::map<uint32_t, std::string> &history, uint32_t sequence)
    {
        std::map<uint32_t, std::string>::iterator it = history.find(sequence);
        if (it == history.end())
            return std::string();
        const std::string value = it->second;
        history.erase(it);
        return value;
    }

    template <typename T>
    T takeValue(std::map<uint32_t, T> &history, uint32_t sequence)
    {
        typename std::map<uint32_t, T>::iterator it = history.find(sequence);
        if (it == history.end())
            return T();
        const T value = it->second;
        history.erase(it);
        return value;
    }

    // the static strings of the search paths (initialised once ...) -
    bool s_gamePrefixInitialised = false;
    std::string s_gamePrefix;                  // lower(game + ".")
    bool s_shortGamePrefixInitialised = false;
    std::string s_shortGamePrefix;             // game + "."

    // ---- helpers ---------------------------------------------------------------------------------------------------------------------------------------------
    CuiChatRoomManager::Host &host() { return CuiChatRoomManager::getHost(); }

    StringId roomString(const char *name) { return StringId("ui_chatroom", name); }

    void appendLocalized(Unicode::String &result, const char *stringName) { result += host().localize(roomString(stringName)); }

    template <typename Tag>
    void emit(const typename Tag::Payload &payload)
    {
        CuiChatRoomManager::getTransceiver<Tag>().emitMessage(payload);
    }

    void emitModified(uint32_t roomId) { emit<Msg::Modified>(roomId); }

    void emitStatus(uint32_t sequenceId, uint32_t roomId, const Unicode::String &text)
    {
        emit<Msg::StatusMessage>(CuiChatRoomManagerStatusMessage(sequenceId, roomId, text));
    }

    bool sameName(const std::string &a, const std::string &b) { return _stricmp(a.c_str(), b.c_str()) == 0; }

    enum
    {
        CHATRESULT_SUCCESS = 0,
        ERR_SRCAVATARDOESNTEXIST = 3,
        ERR_DESTAVATARDOESNTEXIST = 4,
        ERR_ADDRESSDOESNTEXIST = 5,
        ERR_ADDRESSNOTROOM = 6,
        ERR_ADDRESSNOTAID = 7,
        ERR_ROOM_UNKNOWNFAILURE = 9,
        ERR_ROOM_BANNEDAVATAR = 0xc,
        ERR_ROOM_PRIVATEROOM = 0xd,
        ERR_ROOM_NOPRIVILEGES = 0x10,
        ERR_ROOMALREADYEXISTS = 0x18,
        ERR_ROOM_ALREADYINROOM = 0x24
    };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the Host defaults
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiChatRoomManager::Host::sendNetworkMessage(const GameNetworkMessage &, bool)
{
    CuiChatExternals::unimplemented("CuiChatRoomManager::Host::sendNetworkMessage (GameNetwork::send): nothing is sent to the chat server");
}

ChatAvatarId CuiChatRoomManager::Host::getSelfAvatarId() { return CuiChatManager::getSelfAvatarId(); }
bool CuiChatRoomManager::Host::constructChatAvatarId(const std::string &name, ChatAvatarId &avatar) { return CuiChatManager::constructChatAvatarId(name, avatar); }
Unicode::String CuiChatRoomManager::Host::getShortName(const ChatAvatarId &avatar) { return CuiChatManager::getShortName(avatar); }

std::string CuiChatRoomManager::Host::getSceneId()
{
    CuiChatExternals::unimplemented("CuiChatRoomManager::Host::getSceneId (Game::getSceneId): the planet name is empty");
    return std::string();
}

Unicode::String CuiChatRoomManager::Host::localize(const StringId &id) { return id.localize(); }

Unicode::String CuiChatRoomManager::Host::process(const StringId &id, const std::string &source, const std::string &target)
{
    Unicode::String result;
    CuiStringVariablesManager::process(id, source, target, result);
    return result;
}

Unicode::String CuiChatRoomManager::Host::process(const StringId &id, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other)
{
    Unicode::String result;
    CuiStringVariablesManager::process(id, source, target, other, result);
    return result;
}

void CuiChatRoomManager::Host::sendFakeSystemMessage(const Unicode::String &)
{
    CuiChatExternals::unimplemented("CuiChatRoomManager::Host::sendFakeSystemMessage (CuiSystemMessageManager): the invitation is not shown");
}

bool CuiChatRoomManager::Host::getAutoJoinChatRoomOnCreate()
{
    CuiChatExternals::unimplemented("CuiChatRoomManager::Host::getAutoJoinChatRoomOnCreate (CuiPreferences): a created room is not entered automatically");
    return false;
}

void CuiChatRoomManager::Host::installListener()
{
    CuiChatExternals::unimplemented("CuiChatRoomManagerListener::install: the server messages must reach the receive functions through handleServerMessage");
}

void CuiChatRoomManager::Host::removeListener() {}      // removing a listener that was never installed does nothing

namespace
{
    CuiChatRoomManager::Host *s_host = nullptr;
}

void CuiChatRoomManager::setHost(Host *h) { s_host = h; }

CuiChatRoomManager::Host &CuiChatRoomManager::getHost()
{
    static Host s_defaultHost;
    return s_host ? *s_host : s_defaultHost;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// install / remove / reset
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatRoomManager::install()
{
    host().installListener();
    s_installed = true;
}

void CuiChatRoomManager::remove()
{
    host().removeListener();
    s_installed = false;
}

bool CuiChatRoomManager::isInstalled() { return s_installed; }

// forget the entered rooms and the tree
void CuiChatRoomManager::reset()
{
    s_roomsEntered.clear();
    s_roomsEnteredNames.clear();
    tree().purge();
}

// ask for the room list once per scene (the listener calls this on CmdStartScene; the flag is cleared by the list)
void CuiChatRoomManager::requestRoomsRefresh()
{
    if (!s_roomListRequested)
    {
        s_roomListRequested = true;
        const ChatRequestRoomList msg;
        host().sendNetworkMessage(msg, true);
    }
}

const CuiChatRoomDataNode &CuiChatRoomManager::getTree() { return tree(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the static room type names
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
const std::string &CuiChatRoomManager::getRoomTypeSystem() { static const std::string s("system"); return s; }
const std::string &CuiChatRoomManager::getRoomTypePlanet() { static const std::string s("Planet"); return s; }
const std::string &CuiChatRoomManager::getRoomTypeChat() { static const std::string s("Chat"); return s; }
const std::string &CuiChatRoomManager::getRoomTypeGroup() { static const std::string s("GroupChat"); return s; }
const std::string &CuiChatRoomManager::getRoomTypeGuild() { static const std::string s("GuildChat"); return s; }
const Unicode::String &CuiChatRoomManager::getCmdGroup() { static const Unicode::String s = Unicode::narrowToWide("GroupChat"); return s; }
const Unicode::String &CuiChatRoomManager::getCmdGuild() { static const Unicode::String s = Unicode::narrowToWide("GuildChat"); return s; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// finding rooms
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// the candidate full paths of a typed room name, in the order they are tried
void CuiChatRoomManager::getChatRoomSearchPathsLower(std::vector<std::string> &sv, const std::string &path)
{
    sv.clear();
    sv.reserve(6);

    const ChatAvatarId selfId = host().getSelfAvatarId();
    const std::string planetName = host().getSceneId();
    static const std::string dot(1, '.');

    const std::string lowerPath = Unicode::toLower(path);

    if (!s_gamePrefixInitialised)                                        // the statics are built on the first call, like the original's guard bits
    {
        s_gamePrefix = Unicode::toLower(selfId.game + dot);
        s_gamePrefixInitialised = true;
    }
    const std::string clusterPrefix = s_gamePrefix + Unicode::toLower(selfId.galaxy) + dot;
    const std::string planetPrefix = clusterPrefix + Unicode::toLower(planetName) + dot;
    const std::string chatPrefix = Unicode::toLower(getRoomTypeChat()) + dot;

    sv.push_back(lowerPath);
    sv.push_back(planetPrefix + lowerPath);
    sv.push_back(planetPrefix + chatPrefix + lowerPath);
    sv.push_back(clusterPrefix + lowerPath);
    sv.push_back(clusterPrefix + chatPrefix + lowerPath);
    sv.push_back(s_gamePrefix + lowerPath);
    sv.push_back(s_gamePrefix + chatPrefix + lowerPath);
}

// depth first over the tree; the root is looked at first, a node's children are pushed in order (so the last child is visited first)
CuiChatRoomDataNode *CuiChatRoomManager::findRoomNodeInternal(uint32_t id)
{
    if (id == 0)
        return nullptr;

    std::vector<CuiChatRoomDataNode *> rooms;
    rooms.push_back(&tree());

    while (!rooms.empty())
    {
        CuiChatRoomDataNode *const room = rooms.back();
        rooms.pop_back();

        if (room->data.roomId == id)
            return room;

        const CuiChatRoomDataNode::NodeVector &roomChildren = room->getChildren();
        for (CuiChatRoomDataNode::NodeVector::const_iterator it = roomChildren.begin(); it != roomChildren.end(); ++it)
            rooms.push_back(*it);
    }
    return nullptr;
}

CuiChatRoomDataNode *CuiChatRoomManager::findRoomNodeInternal(const std::string &path)
{
    std::vector<std::string> sv;
    getChatRoomSearchPathsLower(sv, path);

    for (std::vector<std::string>::const_iterator it = sv.begin(); it != sv.end(); ++it)
    {
        CuiChatRoomDataNode *const roomNode = tree().getChild(*it);
        if (roomNode)
            return roomNode;
    }
    return nullptr;
}

const CuiChatRoomDataNode *CuiChatRoomManager::findRoomNode(const std::string &fullPath) { return findRoomNodeInternal(fullPath); }
const CuiChatRoomDataNode *CuiChatRoomManager::findRoomNode(uint32_t id) { return findRoomNodeInternal(id); }

// the entered room whose (lower-cased) path is one of the candidates
const CuiChatRoomDataNode *CuiChatRoomManager::findEnteredRoomNode(const std::string &path)
{
    std::vector<std::string> sv;
    getChatRoomSearchPathsLower(sv, path);

    for (std::vector<std::string>::const_iterator it = sv.begin(); it != sv.end(); ++it)
    {
        const std::map<std::string, uint32_t>::const_iterator found = s_roomsEnteredNames.find(*it);
        if (found != s_roomsEnteredNames.end())
            return findRoomNode(found->second);
    }
    return nullptr;
}

void CuiChatRoomManager::getEnteredRooms(ChatRoomsEnteredVector &rv) { rv = s_roomsEntered; }

bool CuiChatRoomManager::isRoomEntered(uint32_t id) { return std::find(s_roomsEntered.begin(), s_roomsEntered.end(), id) != s_roomsEntered.end(); }

uint32_t CuiChatRoomManager::getPlanetRoomId() { return s_planetRoomId; }
uint32_t CuiChatRoomManager::getGroupRoomId() { return s_groupRoomId; }
uint32_t CuiChatRoomManager::getGuildRoomId() { return s_guildRoomId; }
bool CuiChatRoomManager::hasNamedRoom(uint32_t id) { return s_namedRoomIds.find(id) != s_namedRoomIds.end(); }

// group and guild rooms show their leaf name; every other room its path without the "game.", "cluster.", "planet." and "Chat." prefixes
void CuiChatRoomManager::getRoomShortPath(const CuiChatRoomDataNode &roomNode, std::string &shortPath)
{
    if (roomNode.data.roomId == getGroupRoomId() || roomNode.data.roomId == getGuildRoomId())
    {
        if (&roomNode.name != &shortPath)
            shortPath = roomNode.name;
        return;
    }

    if (&roomNode.data.path != &shortPath)
        shortPath = roomNode.data.path;

    const ChatAvatarId selfId = host().getSelfAvatarId();
    const std::string planetName = host().getSceneId();
    static const std::string dot(1, '.');

    const std::string prefixPlanet = planetName + dot;
    const std::string prefixCluster = selfId.galaxy + dot;
    if (!s_shortGamePrefixInitialised)
    {
        s_shortGamePrefix = selfId.game + dot;
        s_shortGamePrefixInitialised = true;
    }
    const std::string prefixChat = getRoomTypeChat() + dot;

    // _strnicmp of the prefix, then erase
    if (_strnicmp(shortPath.c_str(), s_shortGamePrefix.c_str(), s_shortGamePrefix.size()) == 0)
        shortPath.erase(0, s_shortGamePrefix.size());
    if (_strnicmp(shortPath.c_str(), prefixCluster.c_str(), prefixCluster.size()) == 0)
        shortPath.erase(0, prefixCluster.size());
    if (_strnicmp(shortPath.c_str(), prefixPlanet.c_str(), prefixPlanet.size()) == 0)
        shortPath.erase(0, prefixPlanet.size());
    if (_strnicmp(shortPath.c_str(), prefixChat.c_str(), prefixChat.size()) == 0)
        shortPath.erase(0, prefixChat.size());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// requests
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

bool CuiChatRoomManager::enterRoom(uint32_t id, const CuiChatRoomDataNode *room, Unicode::String &result)
{
    if (!room)
    {
        room = findRoomNode(id);
        if (!room)
        {
            appendLocalized(result, "not_found");
            return false;
        }
    }

    ++s_enterSequence;
    const ChatEnterRoomById msg(s_enterSequence, id);
    host().sendNetworkMessage(msg, true);

    EnterRequest request;
    request.roomId = id;
    request.path = room->data.path;
    s_historyEnter[s_enterSequence] = request;
    return true;
}

bool CuiChatRoomManager::enterRoom(const std::string &name, Unicode::String &result)
{
    if (name.empty())
        return false;

    const CuiChatRoomDataNode *const room = findRoomNode(name);
    if (room && room->data.roomId)
        return enterRoom(room->data.roomId, room, result);

    if (isdigit(static_cast<unsigned char>(name[0])))
        return enterRoom(static_cast<uint32_t>(atoi(name.c_str())), nullptr, result);

    // an unknown name: ask the server to create it (public, not moderated) and enter it when the room list arrives
    createRoom(name, false, true, Unicode::String());
    s_pendingEnters.insert(name);
    return false;
}

void CuiChatRoomManager::createRoom(const std::string &name, bool isModerated, bool isPublic, const Unicode::String &title)
{
    ++s_createSequence;
    const ChatCreateRoom msg(isPublic, isModerated, name, Unicode::wideToNarrow(title), s_createSequence);
    host().sendNetworkMessage(msg, true);
    s_historyCreate[s_createSequence] = name;
}

void CuiChatRoomManager::sendToRoom(uint32_t id, const Unicode::String &message, const Unicode::String &outOfBand)
{
    const CuiChatRoomDataNode *const room = findRoomNode(id);
    if (!room)
    {
        Warning("null room in sendToRoom");
        return;
    }

    ++s_sendSequence;
    s_historySend[s_sendSequence] = room->data.path;
    const ChatSendToRoom msg(message, outOfBand, id, s_sendSequence);
    host().sendNetworkMessage(msg, true);
}

int CuiChatRoomManager::parse(const Unicode::String &str, Unicode::String &result, bool anyRoom)
{
    static const Unicode::unicode_char_t separators[] = {u' ', u'\n', u'\r', u'\t', 0};      // L" \n\r\t"

    Unicode::String token;
    size_t endpos = 0;
    if (!Unicode::getFirstToken(str, 0, endpos, token, separators))
        return 0;                                                                // CommandParser::ERR_NONE

    const std::string path = Unicode::wideToNarrow(token);
    const CuiChatRoomDataNode *node = findEnteredRoomNode(path);
    if (!node && anyRoom)
        node = findRoomNode(path);
    if (!node)
        return 0;

    if (endpos == Unicode::String::npos)
    {
        appendLocalized(result, "send_err_no_message");
        return 2;                                                                // ERR_FAIL
    }

    const Unicode::String message = str.substr(endpos + 1);
    if (message.empty())
    {
        appendLocalized(result, "send_err_no_message");
        return 2;
    }

    sendToRoom(node->data.roomId, message, Unicode::String());
    return 1;                                                                    // ERR_SUCCESS
}

bool CuiChatRoomManager::destroyRoom(uint32_t id, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    const CuiChatRoomDataNode *const room = findRoomNodeInternal(id);
    if (!room)
    {
        appendLocalized(result, "not_found");
        return false;
    }

    ++s_destroySequence;
    const ChatDestroyRoom msg(s_destroySequence, id);
    host().sendNetworkMessage(msg, true);
    s_historyDestroy[s_destroySequence] = room->data.path;
    return true;
}

bool CuiChatRoomManager::destroyRoom(const std::string &name, Unicode::String &result)
{
    const CuiChatRoomDataNode *const room = findRoomNode(name);
    if (!room)
    {
        appendLocalized(result, "not_found");
        return false;
    }
    if (room->data.roomId == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }
    return destroyRoom(room->data.roomId, result);
}

// ChatRemoveAvatarFromRoom for an avatar of the room (the player himself in leaveRoom)
bool CuiChatRoomManager::kick(uint32_t id, const std::string &avatarName, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    const CuiChatRoomDataNode *const roomNode = findRoomNode(id);
    if (!roomNode)
    {
        appendLocalized(result, "not_found");
        return false;
    }

    CuiChatAvatarId cuiAvatar;
    if (!roomNode->findAvatarInRoom(avatarName, cuiAvatar, CuiChatRoomDataNode::ALT_members))
    {
        appendLocalized(result, "err_no_such_member");
        return false;
    }

    const ChatRemoveAvatarFromRoom msg(cuiAvatar.chatId, roomNode->data.path);
    host().sendNetworkMessage(msg, true);
    return true;
}

// the "not_found" append is the separate tail fragment
bool CuiChatRoomManager::kick(const std::string &roomName, const std::string &avatarName, Unicode::String &result)
{
    const CuiChatRoomDataNode *const roomNode = findRoomNode(roomName);
    if (roomNode)
        return kick(roomNode->data.roomId, avatarName, result);

    appendLocalized(result, "not_found");
    return false;
}

bool CuiChatRoomManager::leaveRoom(uint32_t id, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    if (!isRoomEntered(id))
    {
        appendLocalized(result, "err_entered_room_not_found");
        return false;
    }

    if (findRoomNode(id))
        return kick(id, CuiChatRoomAvatar::getFullName(host().getSelfAvatarId()), result);

    appendLocalized(result, "not_found");
    return false;
}

// tail fragment: the error text append: returns true whenever the room is an entered room, whatever leaveRoom(id) reports
bool CuiChatRoomManager::leaveRoom(const std::string &name, Unicode::String &result)
{
    const CuiChatRoomDataNode *const node = findEnteredRoomNode(name);
    if (node)
    {
        leaveRoom(node->data.roomId, result);
        return true;
    }

    appendLocalized(result, "err_entered_room_not_found");
    return false;
}

// the "not_found" append is the separate tail fragment
bool CuiChatRoomManager::queryRoom(uint32_t id, Unicode::String &result)
{
    const CuiChatRoomDataNode *const room = findRoomNode(id);
    if (room)
    {
        ++s_querySequence;
        const ChatQueryRoom msg(s_querySequence, room->data.path);
        host().sendNetworkMessage(msg, true);
        return true;
    }

    appendLocalized(result, "not_found");
    return false;
}

bool CuiChatRoomManager::queryRoom(const std::string &path, Unicode::String &result)
{
    const CuiChatRoomDataNode *const room = findRoomNode(path);
    if (!room)
    {
        appendLocalized(result, "not_found");
        return false;
    }
    if (room->data.roomId == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }
    queryRoom(room->data.roomId, result);
    return true;
}

bool CuiChatRoomManager::setInvited(uint32_t id, const std::string &avatarName, bool invited, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    const CuiChatRoomDataNode *const roomNode = findRoomNode(id);
    if (!roomNode)
    {
        appendLocalized(result, "not_found");
        return false;
    }

    ChatAvatarId avatar = CuiChatRoomAvatar::empty();
    if (!host().constructChatAvatarId(avatarName, avatar))
    {
        appendLocalized(result, "err_bad_avatar_name");
        return false;
    }

    RoomAvatarRequest request;
    request.roomId = id;
    request.avatarName = avatarName;

    if (invited)
    {
        ++s_inviteSequence;
        s_historyInvite[s_inviteSequence] = request;
        const ChatInviteAvatarToRoom msg(s_inviteSequence, avatar, roomNode->data.path);
        host().sendNetworkMessage(msg, true);
    }
    else
    {
        ++s_uninviteSequence;
        s_historyUninvite[s_uninviteSequence] = request;

        // in an entered room the id is taken from the invitee list (the typed name may be a short one)
        if (isRoomEntered(roomNode->data.roomId))
        {
            CuiChatAvatarId cuiAvatar;
            if (!roomNode->findAvatarInRoom(avatarName, cuiAvatar, CuiChatRoomDataNode::ALT_invitees))
            {
                appendLocalized(result, "err_no_such_invitee");
                return false;
            }
            avatar = cuiAvatar.chatId;
        }

        const ChatUninviteFromRoom msg(s_uninviteSequence, avatar, roomNode->data.path);
        host().sendNetworkMessage(msg, true);
    }
    return true;
}

bool CuiChatRoomManager::setInvited(const std::string &roomName, const std::string &avatarName, bool invited, Unicode::String &result)
{
    const CuiChatRoomDataNode *const room = findRoomNode(roomName);
    if (!room)
    {
        appendLocalized(result, "not_found");
        return false;
    }
    if (room->data.roomId == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }
    return setInvited(room->data.roomId, avatarName, invited, result);
}

bool CuiChatRoomManager::setBanned(uint32_t id, const std::string &avatarName, bool banned, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    const CuiChatRoomDataNode *const roomNode = findRoomNode(id);
    if (!roomNode)
    {
        appendLocalized(result, "not_found");
        return false;
    }

    ChatAvatarId avatar = CuiChatRoomAvatar::empty();
    if (!host().constructChatAvatarId(avatarName, avatar))
    {
        appendLocalized(result, "err_bad_avatar_name");
        return false;
    }

    if (banned)
    {
        ++s_banSequence;
        const ChatBanAvatarFromRoom msg(s_banSequence, avatar, roomNode->data.path);
        host().sendNetworkMessage(msg, true);
    }
    else
    {
        // in an entered room the typed text is sent as parsed (no game / cluster filled in)
        if (isRoomEntered(roomNode->data.roomId))
            avatar = CuiChatRoomAvatar::fromString(avatarName);

        ++s_unbanSequence;
        const ChatUnbanAvatarFromRoom msg(s_unbanSequence, avatar, roomNode->data.path);
        host().sendNetworkMessage(msg, true);
    }
    return true;
}

bool CuiChatRoomManager::setBanned(const std::string &roomName, const std::string &avatarName, bool banned, Unicode::String &result)
{
    const CuiChatRoomDataNode *const room = findRoomNode(roomName);
    if (!room)
    {
        appendLocalized(result, "not_found");
        return false;
    }
    if (room->data.roomId == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }
    return setBanned(room->data.roomId, avatarName, banned, result);
}

bool CuiChatRoomManager::setModerator(uint32_t id, const std::string &avatarName, bool moderator, Unicode::String &result)
{
    if (id == 0)
    {
        appendLocalized(result, "not_a_room");
        return false;
    }

    const CuiChatRoomDataNode *const roomNode = findRoomNode(id);
    if (!roomNode)
    {
        appendLocalized(result, "not_found");
        return false;
    }

    ChatAvatarId avatar = CuiChatRoomAvatar::empty();
    if (!host().constructChatAvatarId(avatarName, avatar))
    {
        appendLocalized(result, "err_bad_avatar_name");
        return false;
    }

    RoomAvatarRequest request;
    request.roomId = id;
    request.avatarName = avatarName;

    if (moderator)
    {
        ++s_addModeratorSequence;
        s_historyAddModerator[s_addModeratorSequence] = request;
        const ChatAddModeratorToRoom msg(s_addModeratorSequence, avatar, roomNode->data.path);
        host().sendNetworkMessage(msg, true);
        return true;
    }

    if (isRoomEntered(roomNode->data.roomId))
    {
        CuiChatAvatarId cuiAvatar;
        if (!roomNode->findAvatarInRoom(avatarName, cuiAvatar, CuiChatRoomDataNode::ALT_moderators))
        {
            appendLocalized(result, "err_no_such_moderator");
            return false;
        }
    }

    ++s_removeModeratorSequence;
    s_historyRemoveModerator[s_removeModeratorSequence] = request;
    const ChatRemoveModeratorFromRoom msg(s_removeModeratorSequence, avatar, roomNode->data.path);
    host().sendNetworkMessage(msg, true);
    return true;
}

// no message for an unknown room
bool CuiChatRoomManager::setModerator(const std::string &roomName, const std::string &avatarName, bool moderator, Unicode::String &result)
{
    const CuiChatRoomDataNode *const roomNode = findRoomNode(roomName);
    if (roomNode)
        return setModerator(roomNode->data.roomId, avatarName, moderator, result);
    return false;
}

void CuiChatRoomManager::addFriend(const ChatAvatarId &avatarId)
{
    ++s_friendSequence;
    const ChatAddFriend msg(s_friendSequence, avatarId);
    host().sendNetworkMessage(msg, true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the room ids
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
void CuiChatRoomManager::setPlanetRoomId(uint32_t roomId)
{
    s_planetRoomId = roomId;
    emit<Msg::PlanetRoomIdChanged>(roomId);
}

void CuiChatRoomManager::setGroupRoomId(uint32_t roomId)
{
    s_groupRoomId = roomId;
    emit<Msg::GroupRoomIdChanged>(roomId);
}

void CuiChatRoomManager::setGuildRoomId(uint32_t roomId)
{
    s_guildRoomId = roomId;
    emit<Msg::GuildRoomIdChanged>(roomId);
}

void CuiChatRoomManager::setNamedRoomId(uint32_t roomId)
{
    s_namedRoomIds.insert(roomId);
    emit<Msg::NamedRoomIdChanged>(roomId);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the server's answers
// ---------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatRoomManager::receiveRoomList(const RoomDataVector &v)
{
    s_roomListRequested = false;

    for (RoomDataVector::const_iterator it = v.begin(); it != v.end(); ++it)
        tree().insertData(*it);                 // the original has no check of the returned node

    emitModified(0);

    // the "list received" line is only for a bulk list
    if (v.size() > 1)
        emitStatus(0, 0, host().localize(roomString("list_received")));

    // enter the rooms the player asked for before they were known
    const std::set<std::string> pending = s_pendingEnters;
    for (std::set<std::string>::const_iterator it = pending.begin(); it != pending.end(); ++it)
    {
        Unicode::String none;
        enterRoom(*it, none);
    }
}

void CuiChatRoomManager::internalDestroyRoom(CuiChatRoomDataNode *&roomNode)
{
    // the room is no longer entered
    const std::vector<uint32_t>::iterator it = std::find(s_roomsEntered.begin(), s_roomsEntered.end(), roomNode->data.roomId);
    if (it != s_roomsEntered.end())
        s_roomsEntered.erase(it);

    s_roomsEnteredNames.erase(Unicode::toLower(roomNode->data.path));

    // a room with children stays in the tree as a category; a leaf is deleted together with its category ancestors that are left without a room or child
    if (roomNode->getChildren().empty())
    {
        CuiChatRoomDataNode *child = roomNode;
        CuiChatRoomDataNode *parent = child->parent;

        while (child && parent)
        {
            parent->removeNode(*child);
            delete child;

            child = parent;
            parent = child->parent;

            if (!child || child->data.roomId || !child->getChildren().empty())
                break;
        }
        roomNode = nullptr;
    }
    else
        roomNode->invalidateRoom();
}

void CuiChatRoomManager::receiveOnDestroyRoom(const ChatAvatarId &destroyer, uint32_t result, uint32_t roomId, uint32_t sequence)
{
    CuiChatRoomDataNode *roomNode = findRoomNodeInternal(roomId);

    if (!roomNode)
    {
        if (sequence != 0)
        {
            char buf[256];
            _snprintf(buf, sizeof(buf), "OnDestroyRoom for non-existant room [%d], destroyer [%s], result [%d], sequence [%d]", static_cast<int>(roomId),
                      CuiChatRoomAvatar::getFullName(destroyer).c_str(), static_cast<int>(result), static_cast<int>(sequence));
            buf[sizeof(buf) - 1] = 0;
            Warning("%s", buf);
            emitStatus(0, 0, Unicode::narrowToWide(buf));
        }
        return;
    }

    if (result == CHATRESULT_SUCCESS)
    {
        // after we destroy a room the server repeats the notice with sequence 0; that one does the work
        if (sequence == 0)
        {
            const CuiChatAvatarId cuiDestroyer(destroyer);
            emit<Msg::Destroyed>(Msg::RoomAvatarPair(roomNode, &cuiDestroyer));
            internalDestroyRoom(roomNode);
            emitModified(0);
        }
        return;
    }

    if (sequence == 0)
    {
        Warning("CuiChatRoomManager received a failed OnDestroyRoom with zero sequenceId");
        return;
    }

    const std::string attemptedRoomName = takeString(s_historyDestroy, sequence);
    const Unicode::String text = host().process(roomString("destroy_fail_prose"), attemptedRoomName, std::string());
    emit<Msg::DestroyFailed>(Msg::RoomStringPair(roomNode, text));
}

void CuiChatRoomManager::receiveRoomQueryResults(const ChatQueryRoomResults &msg)
{
    const bool wasInTree = findRoomNodeInternal(msg.getRoom().roomId) != nullptr;

    CuiChatRoomDataNode *const roomNode = tree().insertData(msg.getRoom());
    if (roomNode)
    {
        roomNode->setMembers(msg.getParticipants());
        roomNode->setModerators(msg.getModerators());
        roomNode->setInvitees(msg.getInvitees());
        roomNode->setBanned(msg.getBanned());
    }

    if (!wasInTree)
        emitModified(0);
    else
        emitModified(roomNode->data.roomId);

    emitStatus(0, 0, host().localize(roomString("query_received")));
}

void CuiChatRoomManager::sendGenericStatusMessage(uint32_t sequenceId, const StringId &prefixStringId, const CuiChatRoomDataNode *roomNode, const ChatAvatarId *avatarId)
{
    Unicode::String str;

    if (!prefixStringId.isInvalid())
        str = host().localize(prefixStringId);

    if (roomNode)
    {
        if (!str.empty())
            str.push_back(u' ');
        std::string shortPath;
        getRoomShortPath(*roomNode, shortPath);
        str += Unicode::narrowToWide(shortPath);
    }

    if (avatarId)
    {
        if (!str.empty())
            str.push_back(u' ');
        str += host().getShortName(*avatarId);
    }

    emitStatus(sequenceId, roomNode ? roomNode->data.roomId : 0, str);
}

// the listener calls it for result 0
void CuiChatRoomManager::receiveOnEnteredRoom(const ChatOnEnteredRoom &msg)
{
    const uint32_t roomId = msg.getRoomId();
    CuiChatRoomDataNode *const roomNode = findRoomNodeInternal(roomId);

    if (!roomNode)
    {
        Warning("received ChatOnEnteredRoom but room [%d] doesn't exist on client.", static_cast<int>(roomId));
        return;
    }

    s_pendingEnters.erase(roomNode->name);

    // the system room needs no bookkeeping
    if (sameName(roomNode->name, getRoomTypeSystem()))
        return;

    if (sameName(roomNode->name, getRoomTypePlanet()))
    {
        setPlanetRoomId(roomId);
        return;
    }
    if (sameName(roomNode->name, getRoomTypeGroup()))
    {
        setGroupRoomId(roomId);
        return;
    }
    if (sameName(roomNode->name, getRoomTypeGuild()))
    {
        setGuildRoomId(roomId);
        return;
    }

    // a room below "named": the server puts the client into those without a request (like the group and guild rooms)
    if (roomNode->parent && roomNode->parent->name == "named")
    {
        setNamedRoomId(roomId);
        return;
    }

    const ChatAvatarId selfAvatarId = host().getSelfAvatarId();
    const CuiChatAvatarId roomMember(msg.getAvatar());

    roomNode->setMember(roomMember, true);

    if (CuiChatRoomAvatar::equals(selfAvatarId, msg.getAvatar()))
    {
        if (msg.getSequence() != 0)
            takeValue(s_historyEnter, msg.getSequence());                    // the request is answered

        if (std::find(s_roomsEntered.begin(), s_roomsEntered.end(), roomId) == s_roomsEntered.end())
        {
            s_roomsEnteredNames[Unicode::toLower(roomNode->data.path)] = roomId;
            s_roomsEntered.push_back(roomId);
            emit<Msg::SelfEntered>(*roomNode);

            Unicode::String dummyResult;
            queryRoom(roomNode->data.path, dummyResult);
        }
        else
            Warning("received self ChatOnEnteredRoom for room already entered (%s).", roomNode->data.path.c_str());
    }
    else
        emit<Msg::OtherEntered>(Msg::RoomAvatarPair(roomNode, &roomMember));

    emitModified(roomId);
}

void CuiChatRoomManager::receiveOnLeaveRoom(const ChatOnLeaveRoom &msg)
{
    const ChatAvatarId selfAvatarId = host().getSelfAvatarId();
    const ChatAvatarId &avatar = msg.getAvatar();
    const uint32_t roomId = msg.getRoomId();
    CuiChatRoomDataNode *const roomNode = findRoomNodeInternal(roomId);

    if (!roomNode)
    {
        Warning("received receiveOnLeaveRoom but room [%d] doesn't exist on client.", static_cast<int>(roomId));
        return;
    }

    const bool isSelf = CuiChatRoomAvatar::equals(selfAvatarId, avatar);

    if (sameName(roomNode->name, getRoomTypeSystem()))
        return;

    if (sameName(roomNode->name, getRoomTypePlanet()))
    {
        if (s_planetRoomId == roomId && isSelf)
            setPlanetRoomId(0);
        return;
    }
    if (sameName(roomNode->name, getRoomTypeGroup()))
    {
        if (s_groupRoomId == roomId && isSelf)
            setGroupRoomId(0);
        return;
    }
    if (sameName(roomNode->name, getRoomTypeGuild()))
    {
        if (s_guildRoomId == roomId && isSelf)
            setGuildRoomId(0);
        return;
    }

    if (hasNamedRoom(roomId) && isSelf)
        s_namedRoomIds.erase(roomId);

    const CuiChatAvatarId cuiAvatar(avatar);
    roomNode->setMember(cuiAvatar, false);

    if (!isSelf)
        emit<Msg::OtherLeft>(Msg::RoomAvatarPair(roomNode, &cuiAvatar));
    else
    {
        const std::vector<uint32_t>::iterator it = std::find(s_roomsEntered.begin(), s_roomsEntered.end(), roomId);
        if (it == s_roomsEntered.end())
            Warning("received self ChatOnLeaveRoom for room not entered.");
        else
        {
            s_roomsEnteredNames.erase(Unicode::toLower(roomNode->data.path));
            s_roomsEntered.erase(it);
            emit<Msg::SelfLeft>(*roomNode);
        }
    }

    emitModified(roomId);
}

namespace
{
    // the text of an add / remove moderator answer: ids by result
    const char *moderatorStringName(bool add, uint32_t result)
    {
        switch (result)
        {
        case CHATRESULT_SUCCESS: return add ? "mod_add_success_prose" : "mod_remove_success_prose";
        case ERR_SRCAVATARDOESNTEXIST:
        case ERR_DESTAVATARDOESNTEXIST: return add ? "mod_add_fail_avatar_not_found_prose" : "mod_remove_fail_avatar_not_found_prose";
        case ERR_ADDRESSDOESNTEXIST:
        case ERR_ADDRESSNOTROOM:
        case ERR_ADDRESSNOTAID: return add ? "mod_add_fail_room_not_exist_prose" : "mod_remove_fail_room_not_exist_prose";
        case ERR_ROOM_UNKNOWNFAILURE: return add ? "mod_add_fail_room_not_moderated_prose" : "mod_remove_fail_room_not_moderated_prose";
        case ERR_ROOM_NOPRIVILEGES: return add ? "mod_add_fail_not_moderator_prose" : "mod_remove_fail_not_moderator_prose";
        default: return add ? "mod_add_fail_unknown_prose" : "mod_remove_fail_unknown_prose";
        }
    }

    // the failure line of a moderator answer: room path (the typed request's room when known) and the typed avatar name
    void emitModeratorFailure(bool add, uint32_t result, const RoomAvatarRequest &attempt)
    {
        std::string attemptedRoomName = "UNKNOWN";
        if (attempt.roomId)
        {
            const CuiChatRoomDataNode *const roomNode = CuiChatRoomManager::findRoomNode(attempt.roomId);
            if (roomNode)
                attemptedRoomName = roomNode->data.path;
        }
        const Unicode::String text = CuiChatRoomManager::getHost().process(roomString(moderatorStringName(add, result)), attemptedRoomName, attempt.avatarName);
        emitStatus(0, 0, text);
    }
}

void CuiChatRoomManager::receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &msg)
{
    const uint32_t result = msg.getResultCode();
    const RoomAvatarRequest attempt = takeValue(s_historyAddModerator, msg.getSequenceId());

    if (result != CHATRESULT_SUCCESS)
    {
        emitModeratorFailure(true, result, attempt);
        return;
    }

    CuiChatRoomDataNode *const roomNode = const_cast<CuiChatRoomDataNode *>(findRoomNode(msg.getRoomName()));
    if (!roomNode)
    {
        Warning("received ChatOnAddModeratorToRoom but room doesn't exist on client.");
        return;
    }

    const CuiChatAvatarId avatarId(msg.getAvatarId());
    roomNode->setModerator(avatarId, true);

    emit<Msg::ModeratorAdded>(Msg::RoomAvatarPair(roomNode, &avatarId));
    emitModified(roomNode->data.roomId);
}

void CuiChatRoomManager::receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &msg)
{
    const uint32_t result = msg.getResultCode();
    // The original takes the request from the INVITE history here, not from the remove-moderator history it fills.
    const RoomAvatarRequest attempt = takeValue(s_historyInvite, msg.getSequenceId());

    if (result != CHATRESULT_SUCCESS)
    {
        emitModeratorFailure(false, result, attempt);
        return;
    }

    CuiChatRoomDataNode *const roomNode = const_cast<CuiChatRoomDataNode *>(findRoomNode(msg.getRoomName()));
    if (!roomNode)
    {
        Warning("received ChatOnAddModeratorToRoom but room doesn't exist on client.");        // the original reuses this text
        return;
    }

    const CuiChatAvatarId avatarId(msg.getAvatarId());
    roomNode->setModerator(avatarId, false);

    // The binary has no ModeratorRemoved emitter: the ModeratorAdded transceiver (emit) is used here as well.
    emit<Msg::ModeratorAdded>(Msg::RoomAvatarPair(roomNode, &avatarId));
    emitModified(roomNode->data.roomId);
}

namespace
{
    const char *banStringName(bool ban, uint32_t result)
    {
        switch (result)
        {
        case CHATRESULT_SUCCESS: return ban ? "ban_success_prose" : "unban_success_prose";
        case ERR_SRCAVATARDOESNTEXIST:
        case ERR_DESTAVATARDOESNTEXIST: return ban ? "ban_fail_avatar_not_found_prose" : "unban_fail_avatar_not_found_prose";
        case ERR_ADDRESSDOESNTEXIST:
        case ERR_ADDRESSNOTROOM:
        case ERR_ADDRESSNOTAID: return ban ? "ban_fail_room_not_exist_prose" : "unban_fail_room_not_exist_prose";
        case ERR_ROOM_BANNEDAVATAR: return ban ? "ban_fail_banned_prose" : "unban_fail_banned_prose";
        case ERR_ROOM_NOPRIVILEGES: return ban ? "ban_fail_no_privs_prose" : "unban_fail_no_privs_prose";
        default: return ban ? "ban_fail_unknown_prose" : "unban_fail_unknown_prose";
        }
    }

    // the two bodies are the same up to the ids and the list operation
    void receiveBanResult(bool ban, const std::string &roomName, uint32_t result, const ChatAvatarId &actor, const ChatAvatarId &target)
    {
        const CuiChatAvatarId targetCui(target);
        const CuiChatAvatarId actorCui(actor);

        CuiChatRoomDataNode *const roomNode = const_cast<CuiChatRoomDataNode *>(CuiChatRoomManager::findRoomNode(roomName));
        if (!roomNode)
        {
            Warning("received ChatOnBanAvatarFromRoom but room [%s] doesn't exist on client.", roomName.c_str());
            return;
        }

        // the list is only changed by a success
        if (result == CHATRESULT_SUCCESS)
        {
            roomNode->setBanned(targetCui, ban);
            if (ban)
                emit<Msg::Banned>(Msg::RoomAvatarPairPair(roomNode, Msg::AvatarPair(&targetCui, &actorCui)));
            else
                emit<Msg::Unbanned>(Msg::RoomAvatarPairPair(roomNode, Msg::AvatarPair(&targetCui, &actorCui)));
            emitModified(roomNode->data.roomId);
        }

        std::string shortPath;
        CuiChatRoomManager::getRoomShortPath(*roomNode, shortPath);
        const Unicode::String shortName = CuiChatRoomManager::getHost().getShortName(targetCui.chatId);
        const Unicode::String text = CuiChatRoomManager::getHost().process(roomString(banStringName(ban, result)), shortPath, Unicode::wideToNarrow(shortName));
        emitStatus(0, 0, text);
    }
}

void CuiChatRoomManager::receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &msg)
{
    receiveBanResult(true, msg.getRoomName(), msg.getResult(), msg.getBanner(), msg.getBannee());
}

void CuiChatRoomManager::receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &msg)
{
    receiveBanResult(false, msg.getRoomName(), msg.getResult(), msg.getFirstAvatar(), msg.getSecondAvatar());
}

void CuiChatRoomManager::receiveOnCreateRoom(uint32_t sequence, uint32_t result, const ChatRoomData &roomData)
{
    const std::string attemptedRoomName = takeString(s_historyCreate, sequence);
    if (attemptedRoomName.empty())
    {
        // The format has four conversions and the original passes three arguments (sequence, path, result): the last "%d" prints whatever sits above them on the
        // stack, which in the retail build is the result again.
        Warning("CuiChatRoomManager receiveOnCreateRoom for invalid sequence=%d (%s, %d, result=%d)", static_cast<int>(sequence), roomData.path.c_str(),
                static_cast<int>(result), static_cast<int>(result));
        return;
    }

    const CuiChatRoomDataNode *const oldRoomNode = findRoomNode(roomData.roomId);
    if (oldRoomNode)
    {
        Warning("CuiChatRoomManager receiveOnCreateRoom for pre-existing room [%s] sequence=%d (%s, id=%d, result=%d)", oldRoomNode->data.path.c_str(),
                static_cast<int>(sequence), roomData.path.c_str(), static_cast<int>(roomData.roomId), static_cast<int>(result));
        return;
    }

    if (result == CHATRESULT_SUCCESS)
    {
        if (roomData.path.empty() || roomData.roomId == 0)
        {
            // the original passes (sequence, path, 0): the id prints as 0 and the last "%d" is the same stack slot as above
            Warning("CuiChatRoomManager received invalid ChatRoomData sequence=%d (%s, id=%d, result=%d)", static_cast<int>(sequence), roomData.path.c_str(), 0,
                    static_cast<int>(result));
            return;
        }

        const CuiChatRoomDataNode *const roomNode = tree().insertData(roomData);
        if (roomNode)
        {
            if (host().getAutoJoinChatRoomOnCreate())          // CuiPreferences
            {
                Unicode::String tmp;
                enterRoom(roomNode->data.roomId, roomNode, tmp);
            }

            emit<Msg::Created>(*roomNode);
            emitModified(0);
        }
        return;
    }

    // a failure: "already exists" (0x18) says nothing, a bad name and every other failure have a line
    const char *stringName = nullptr;
    if (result == ERR_ADDRESSNOTROOM)
        stringName = "create_create_fail_invalid_name_prose";
    else if (result != ERR_ROOMALREADYEXISTS)
        stringName = "create_create_fail_unknown_prose";

    if (stringName)
    {
        const Unicode::String str = host().process(roomString(stringName), attemptedRoomName, std::string());
        emit<Msg::CreateFailed>(str);
    }
}

void CuiChatRoomManager::receiveFailedEnterRoom(uint32_t sequence, uint32_t result)
{
    if (sequence == 0)
        return;

    const EnterRequest attempt = takeValue(s_historyEnter, sequence);
    std::string attemptedRoomName = attempt.path;
    if (attempt.roomId)
    {
        const CuiChatRoomDataNode *const roomNode = findRoomNode(attempt.roomId);
        if (roomNode)
            attemptedRoomName = roomNode->data.path;
    }

    const char *stringName = nullptr;
    switch (result)
    {
    case ERR_ROOM_BANNEDAVATAR: stringName = "join_fail_banned_prose"; break;
    case ERR_ROOM_PRIVATEROOM:
    case ERR_ROOM_NOPRIVILEGES: stringName = "join_fail_not_invited_prose"; break;
    case ERR_ADDRESSDOESNTEXIST: stringName = "join_fail_invalid_room_id_prose"; break;
    case ERR_ADDRESSNOTROOM: stringName = "join_fail_invalid_room_name_prose"; break;
    case ERR_ROOM_ALREADYINROOM: break;
    default: stringName = "join_fail_unknown_prose"; break;
    }

    if (stringName)
    {
        const Unicode::String str = host().process(roomString(stringName), attemptedRoomName, std::string());
        emit<Msg::JoinFailed>(str);
    }
}

void CuiChatRoomManager::receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &msg)
{
    CuiChatRoomDataNode *const roomNode = const_cast<CuiChatRoomDataNode *>(findRoomNode(msg.getRoomName()));
    if (!roomNode)
    {
        Warning("received receiveChatOnReceiveRoomInvitation but room doesn't exist on client.");
        return;
    }

    // the group and guild rooms announce themselves by an invitation
    if (sameName(roomNode->name, getRoomTypeGroup()))
    {
        setGroupRoomId(roomNode->data.roomId);
        return;
    }
    if (sameName(roomNode->name, getRoomTypeGuild()))
    {
        setGuildRoomId(roomNode->data.roomId);
        return;
    }

    const CuiChatAvatarId invitee(host().getSelfAvatarId());
    const CuiChatAvatarId avatarId(msg.getInvitorAvatar());
    roomNode->setInvitee(invitee, true);

    emit<Msg::InviteeAdded>(Msg::RoomAvatarPairPair(roomNode, Msg::AvatarPair(&invitee, &avatarId)));
    emitModified(roomNode->data.roomId);

    // tell the player (invited_prose: %TT the inviter, %TO the room)
    std::string shortPath;
    getRoomShortPath(*roomNode, shortPath);
    const Unicode::String shortName = host().getShortName(avatarId.chatId);
    const Unicode::String text = host().process(roomString("invited_prose"), Unicode::String(), shortName, Unicode::narrowToWide(shortPath));
    host().sendFakeSystemMessage(text);
}

void CuiChatRoomManager::receiveChatRoomMessage(const ChatRoomMessage &msg)
{
    const uint32_t roomId = msg.getRoomId();

    if (roomId == getPlanetRoomId() || roomId == getGroupRoomId() || roomId == getGuildRoomId() || isRoomEntered(roomId) || hasNamedRoom(roomId))
    {
        const CuiChatRoomMessage chatRoomMsg(roomId, CuiChatAvatarId(msg.getFrom(), NetworkId::cms_invalid), msg.getMessage(), msg.getOutOfBand());
        emit<Msg::MessageReceived>(chatRoomMsg);
    }
}

void CuiChatRoomManager::receiveChatOnSendRoomMessage(uint32_t result, uint32_t sequence)
{
    const std::string attemptedRoomName = takeString(s_historySend, sequence);

    if (result != CHATRESULT_SUCCESS)
    {
        const char *stringName = "send_err_unknown_prose";
        if (result == ERR_ROOM_NOPRIVILEGES)
            stringName = "send_err_insufficient_privs_prose";
        else if (result == ERR_ROOM_UNKNOWNFAILURE)
            stringName = "send_err_not_a_moderator_prose";

        emitStatus(0, 0, host().process(roomString(stringName), attemptedRoomName, std::string()));
    }
}

namespace
{
    const char *inviteStringName(bool invite, uint32_t result)
    {
        switch (result)
        {
        case CHATRESULT_SUCCESS: return invite ? "invite_success_prose" : "uninvite_success_prose";
        case ERR_SRCAVATARDOESNTEXIST:
        case ERR_DESTAVATARDOESNTEXIST: return invite ? "invite_fail_avatar_not_found_prose" : "uninvite_fail_avatar_not_found_prose";
        case ERR_ADDRESSDOESNTEXIST:
        case ERR_ADDRESSNOTROOM:
        case ERR_ADDRESSNOTAID: return invite ? "invite_fail_room_not_exist_prose" : "uninvite_fail_room_not_exist_prose";
        case ERR_ROOM_UNKNOWNFAILURE: return invite ? "invite_fail_room_not_private_prose" : "uninvite_fail_room_not_private_prose";
        case ERR_ROOM_PRIVATEROOM: return invite ? "invite_fail_unknown_prose" : "uninvite_fail_avatar_not_invited_prose";      // 0xD: only the uninvite has a line
        case ERR_ROOM_NOPRIVILEGES: return invite ? "invite_fail_not_moderator_prose" : "uninvite_fail_not_moderator_prose";
        default: return invite ? "invite_fail_unknown_prose" : "uninvite_fail_unknown_prose";
        }
    }

    void receiveInviteResult(bool invite, uint32_t result, const RoomAvatarRequest &attempt)
    {
        CuiChatRoomManager::Host &host = CuiChatRoomManager::getHost();
        const std::string &attemptedAvatarName = attempt.avatarName;
        std::string attemptedRoomName = "UNKNOWN";

        CuiChatRoomDataNode *roomNode = nullptr;
        if (attempt.roomId)
        {
            roomNode = const_cast<CuiChatRoomDataNode *>(CuiChatRoomManager::findRoomNode(attempt.roomId));
            if (roomNode)
                attemptedRoomName = roomNode->data.path;
        }

        // the list change happens before the line is built
        if (roomNode && result == CHATRESULT_SUCCESS)
        {
            ChatAvatarId inviteeId = CuiChatRoomAvatar::empty();
            host.constructChatAvatarId(attemptedAvatarName, inviteeId);      // the result is not tested
            const CuiChatAvatarId invitee(inviteeId);
            const CuiChatAvatarId avatarId(host.getSelfAvatarId());

            roomNode->setInvitee(invitee, invite);
            if (invite)
                emit<Msg::InviteeAdded>(Msg::RoomAvatarPairPair(roomNode, Msg::AvatarPair(&invitee, &avatarId)));
            else
                emit<Msg::InviteeRemoved>(Msg::RoomAvatarPairPair(roomNode, Msg::AvatarPair(&invitee, &avatarId)));
            emitModified(attempt.roomId);
        }

        emitStatus(0, 0, host.process(roomString(inviteStringName(invite, result)), attemptedRoomName, attemptedAvatarName));
    }
}

void CuiChatRoomManager::receiveOnInviteToRoom(uint32_t result, uint32_t sequence)
{
    receiveInviteResult(true, result, takeValue(s_historyInvite, sequence));
}

void CuiChatRoomManager::receiveOnUninviteFromRoom(uint32_t result, uint32_t sequence)
{
    receiveInviteResult(false, result, takeValue(s_historyUninvite, sequence));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// the dispatch of the room messages (restricted to this class)
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
const std::vector<std::string> &CuiChatRoomManager::getServerMessageNames()
{
    static const std::vector<std::string> s_names = {
        "ChatRoomList",
        "ChatQueryRoomResults",
        "ChatOnEnteredRoom",
        "ChatOnLeaveRoom",
        "ChatRoomMessage",
        "ChatOnCreateRoom",
        "ChatOnDestroyRoom",
        "ChatOnAddModeratorToRoom",
        "ChatOnRemoveModeratorFromRoom",
        "ChatOnReceiveRoomInvitation",
        "ChatOnSendRoomMessage",
        "ChatOnInviteToRoom",
        "ChatOnUninviteFromRoom",
        "ChatOnBanAvatarFromRoom",
        "ChatOnUnbanAvatarFromRoom"};
    return s_names;
}

bool CuiChatRoomManager::handleServerMessage(const std::string &name, Archive::ReadIterator &source)
{
    if (name == "ChatRoomList")
    {
        const ChatRoomList msg(source);
        receiveRoomList(msg.getRooms());
    }
    else if (name == "ChatQueryRoomResults")
    {
        const ChatQueryRoomResults msg(source);
        receiveRoomQueryResults(msg);
    }
    else if (name == "ChatOnEnteredRoom")
    {
        const ChatOnEnteredRoom msg(source);
        if (msg.getResult() == 0)
            receiveOnEnteredRoom(msg);
        else
            receiveFailedEnterRoom(msg.getSequence(), msg.getResult());
    }
    else if (name == "ChatOnLeaveRoom")
    {
        const ChatOnLeaveRoom msg(source);
        receiveOnLeaveRoom(msg);
    }
    else if (name == "ChatRoomMessage")
    {
        const ChatRoomMessage msg(source);
        receiveChatRoomMessage(msg);
    }
    else if (name == "ChatOnCreateRoom")
    {
        const ChatOnCreateRoom msg(source);
        receiveOnCreateRoom(msg.getSequence(), msg.getResult(), msg.getRoom());
    }
    else if (name == "ChatOnDestroyRoom")
    {
        const ChatOnDestroyRoom msg(source);
        receiveOnDestroyRoom(msg.getAvatar(), msg.getResult(), msg.getRoomId(), msg.getSequence());
    }
    else if (name == "ChatOnAddModeratorToRoom")
    {
        const ChatOnAddModeratorToRoom msg(source);
        receiveOnAddModeratorToRoom(msg);
    }
    else if (name == "ChatOnRemoveModeratorFromRoom")
    {
        const ChatOnRemoveModeratorFromRoom msg(source);
        receiveOnRemoveModeratorFromRoom(msg);
    }
    else if (name == "ChatOnReceiveRoomInvitation")
    {
        const ChatOnReceiveRoomInvitation msg(source);
        receiveChatOnReceiveRoomInvitation(msg);
    }
    else if (name == "ChatOnSendRoomMessage")
    {
        const ChatOnSendRoomMessage msg(source);
        receiveChatOnSendRoomMessage(msg.getResult(), msg.getSequence());
    }
    else if (name == "ChatOnInviteToRoom")
    {
        const ChatOnInviteToRoom msg(source);
        receiveOnInviteToRoom(msg.getResult(), msg.getSequence());
    }
    else if (name == "ChatOnUninviteFromRoom")
    {
        const ChatOnUninviteFromRoom msg(source);
        receiveOnUninviteFromRoom(msg.getResult(), msg.getSequence());
    }
    else if (name == "ChatOnBanAvatarFromRoom")
    {
        const ChatOnBanAvatarFromRoom msg(source);
        receiveOnBanAvatarFromRoom(msg);
    }
    else if (name == "ChatOnUnbanAvatarFromRoom")
    {
        const ChatOnUnbanAvatarFromRoom msg(source);
        receiveOnUnbanAvatarFromRoom(msg);
    }
    else
        return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// test support
// ---------------------------------------------------------------------------------------------------------------------------------------------------------
size_t CuiChatRoomManager::getPendingRequestCount()
{
    return s_historyCreate.size() + s_historyEnter.size() + s_historyDestroy.size() + s_historySend.size() + s_historyInvite.size() + s_historyUninvite.size() +
           s_historyAddModerator.size() + s_historyRemoveModerator.size();
}

size_t CuiChatRoomManager::getPendingNameCount() { return s_pendingEnters.size(); }

std::string CuiChatRoomManager::dumpEnteredNamesForTest()
{
    std::string s;
    for (std::map<std::string, uint32_t>::const_iterator it = s_roomsEnteredNames.begin(); it != s_roomsEnteredNames.end(); ++it)
        s += it->first + "=" + std::to_string(it->second) + ",";
    return s;
}

std::string CuiChatRoomManager::dumpNamedRoomsForTest()
{
    std::string s;
    for (std::set<uint32_t>::const_iterator it = s_namedRoomIds.begin(); it != s_namedRoomIds.end(); ++it)
        s += std::to_string(*it) + ",";
    return s;
}

std::string CuiChatRoomManager::dumpPendingNamesForTest()
{
    std::string s;
    for (std::set<std::string>::const_iterator it = s_pendingEnters.begin(); it != s_pendingEnters.end(); ++it)
        s += *it + ",";
    return s;
}

void CuiChatRoomManager::resetSequencesForTest()
{
    s_roomListRequested = false;
    s_enterSequence = s_sendSequence = s_createSequence = s_destroySequence = s_querySequence = 0;
    s_inviteSequence = s_uninviteSequence = s_banSequence = s_unbanSequence = s_addModeratorSequence = s_removeModeratorSequence = s_friendSequence = 0;
    s_historyCreate.clear();
    s_historyEnter.clear();
    s_historyDestroy.clear();
    s_historySend.clear();
    s_historyInvite.clear();
    s_historyUninvite.clear();
    s_historyAddModerator.clear();
    s_historyRemoveModerator.clear();
}

void CuiChatRoomManager::resetForTest()
{
    s_roomsEntered.clear();
    s_roomsEnteredNames.clear();
    s_namedRoomIds.clear();
    s_pendingEnters.clear();
    s_planetRoomId = s_groupRoomId = s_guildRoomId = 0;
    s_roomListRequested = false;
    s_enterSequence = s_sendSequence = s_createSequence = s_destroySequence = s_querySequence = 0;
    s_inviteSequence = s_uninviteSequence = s_banSequence = s_unbanSequence = s_addModeratorSequence = s_removeModeratorSequence = s_friendSequence = 0;
    s_historyCreate.clear();
    s_historyEnter.clear();
    s_historyDestroy.clear();
    s_historySend.clear();
    s_historyInvite.clear();
    s_historyUninvite.clear();
    s_historyAddModerator.clear();
    s_historyRemoveModerator.clear();
    s_gamePrefixInitialised = false;
    s_shortGamePrefixInitialised = false;
    tree().purge();
    tree().data = ChatRoomData();
    tree().data.owner = CuiChatRoomAvatar::empty();
    tree().data.creator = CuiChatRoomAvatar::empty();
}
