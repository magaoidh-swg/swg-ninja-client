// CuiChatRoomManager.h -- the chat room manager: the room tree built from the server's room list, the rooms this player has entered, the planet / group / guild
// and "named" room ids, and every request to and every answer from the chat server about rooms (enter, leave, create, destroy, query, invite, ban, moderator,
// kick, room messages, friends).  A static class, like the original.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMMANAGER_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMMANAGER_H

#include "CuiChatAvatarId.h"
#include "CuiChatRoomDataNode.h"
#include "GameMessageTypes.h"
#include "StringId.h"
#include "Transceiver.h"
#include "Unicode.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

class GameNetworkMessage;
class ChatOnAddModeratorToRoom;
class ChatOnBanAvatarFromRoom;
class ChatOnEnteredRoom;
class ChatOnLeaveRoom;
class ChatOnReceiveRoomInvitation;
class ChatOnRemoveModeratorFromRoom;
class ChatOnUnbanAvatarFromRoom;
class ChatQueryRoomResults;
class ChatRoomMessage;
namespace Archive { class ReadIterator; }

// the line a room command prints (sequence / room id of the request it answers; 0 / 0 for the unsolicited ones)
class CuiChatRoomManagerStatusMessage
{
public:
    CuiChatRoomManagerStatusMessage() : sequenceId(0), roomId(0), text() {}
    CuiChatRoomManagerStatusMessage(uint32_t _sequenceId, uint32_t _roomId, const Unicode::String &_text) : sequenceId(_sequenceId), roomId(_roomId), text(_text) {}

    uint32_t sequenceId;        // +0x00
    uint32_t roomId;            // +0x04
    Unicode::String text;       // +0x08
};

// a room message as the transceiver delivers it: +0x00 room id, +0x08 CuiChatAvatarId (name parts +0x08 / +0x14 / +0x20, NetworkId +0x30)
// +0x38 text, +0x44 out of band
class CuiChatRoomMessage
{
public:
    CuiChatRoomMessage(uint32_t _roomId, const CuiChatAvatarId &_from, const Unicode::String &_message, const Unicode::String &_outOfBand)
        : roomId(_roomId), from(_from), message(_message), outOfBand(_outOfBand) {}

    uint32_t roomId;
    CuiChatAvatarId from;
    Unicode::String message;
    Unicode::String outOfBand;
};

class CuiChatRoomManager
{
public:
    typedef std::vector<ChatAvatarId> AvatarVector;
    typedef std::vector<ChatRoomData> RoomDataVector;
    typedef std::vector<uint32_t> ChatRoomsEnteredVector;
    typedef CuiChatRoomManagerStatusMessage StatusMessage;

    // The transceiver message tags and payloads (the RTTI names of the binary: Transceiver<const Payload &, Messages::Tag>).
    struct Messages
    {
        typedef std::pair<const CuiChatRoomDataNode *, const CuiChatAvatarId *> RoomAvatarPair;
        typedef std::pair<const CuiChatAvatarId *, const CuiChatAvatarId *> AvatarPair;
        typedef std::pair<const CuiChatRoomDataNode *, AvatarPair> RoomAvatarPairPair;
        typedef std::pair<const CuiChatRoomDataNode *, Unicode::String> RoomStringPair;

        struct OtherEntered { typedef RoomAvatarPair Payload; };
        struct SelfEntered { typedef CuiChatRoomDataNode Payload; };
        struct JoinFailed { typedef Unicode::String Payload; };
        struct OtherLeft { typedef RoomAvatarPair Payload; };
        struct SelfLeft { typedef CuiChatRoomDataNode Payload; };
        struct Destroyed { typedef RoomAvatarPair Payload; };
        struct DestroyFailed { typedef RoomStringPair Payload; };
        struct Created { typedef CuiChatRoomDataNode Payload; };
        struct CreateFailed { typedef Unicode::String Payload; };
        struct Modified { typedef uint32_t Payload; };
        struct MessageReceived { typedef CuiChatRoomMessage Payload; };
        struct RoomMembersChanged { typedef CuiChatRoomDataNode Payload; };
        struct StatusMessage { typedef CuiChatRoomManagerStatusMessage Payload; };
        struct ModeratorAdded { typedef RoomAvatarPair Payload; };
        struct ModeratorRemoved { typedef RoomAvatarPair Payload; };
        struct PlanetRoomIdChanged { typedef uint32_t Payload; };
        struct GroupRoomIdChanged { typedef uint32_t Payload; };
        struct GuildRoomIdChanged { typedef uint32_t Payload; };
        struct NamedRoomIdChanged { typedef uint32_t Payload; };
        struct InviteeAdded { typedef RoomAvatarPairPair Payload; };
        struct InviteeRemoved { typedef RoomAvatarPairPair Payload; };
        struct Banned { typedef RoomAvatarPairPair Payload; };
        struct Unbanned { typedef RoomAvatarPairPair Payload; };
    };

    // Everything outside this package the manager needs.  The default implementation of each method is the original function where one is reconstructed
    // (StringId::localize, CuiStringVariablesManager, CuiChatManager) and otherwise logs UNIMPLEMENTED once and returns a neutral value.
    class Host
    {
    public:
        virtual ~Host() {}
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable);                  // GameNetwork::send
        virtual ChatAvatarId getSelfAvatarId();                                                             // CuiChatManager::getSelfAvatarId
        virtual bool constructChatAvatarId(const std::string &name, ChatAvatarId &avatar);                  // CuiChatManager::constructChatAvatarId
        virtual Unicode::String getShortName(const ChatAvatarId &avatar);                                   // CuiChatManager::getShortName
        virtual std::string getSceneId();                                                                   // Game::getSceneId
        virtual Unicode::String localize(const StringId &id);                                               // StringId::localize
        virtual Unicode::String process(const StringId &id, const std::string &source, const std::string &target);   // CuiStringVariablesManager
        virtual Unicode::String process(const StringId &id, const Unicode::String &source, const Unicode::String &target, const Unicode::String &other);
        virtual void sendFakeSystemMessage(const Unicode::String &message);                                 // CuiSystemMessageManager::sendFakeSystemMessage
        virtual bool getAutoJoinChatRoomOnCreate();                                                         // CuiPreferences::getAutoJoinChatRoomOnCreate
        virtual void installListener();                                                                     // CuiChatRoomManagerListener::install
        virtual void removeListener();                                                                      // CuiChatRoomManagerListener::remove
    };

    static void setHost(Host *host);        // null restores the default host
    static Host &getHost();

    static void install();                  // installs the listener and sets the installed flag
    static void remove();
    static void reset();
    static bool isInstalled();
    static void requestRoomsRefresh();      // the CmdStartScene case of the listener

    static bool enterRoom(uint32_t id, const CuiChatRoomDataNode *room, Unicode::String &result);
    static bool enterRoom(const std::string &name, Unicode::String &result);
    static void sendToRoom(uint32_t id, const Unicode::String &message, const Unicode::String &outOfBand);
    static void createRoom(const std::string &name, bool isModerated, bool isPublic, const Unicode::String &title);

    static bool destroyRoom(const std::string &name, Unicode::String &result);
    static bool destroyRoom(uint32_t id, Unicode::String &result);
    static bool leaveRoom(const std::string &name, Unicode::String &result);
    static bool leaveRoom(uint32_t id, Unicode::String &result);
    static bool queryRoom(const std::string &path, Unicode::String &result);
    static bool queryRoom(uint32_t id, Unicode::String &result);
    static bool setInvited(uint32_t id, const std::string &avatarName, bool invited, Unicode::String &result);
    static bool setInvited(const std::string &roomName, const std::string &avatarName, bool invited, Unicode::String &result);
    static bool setBanned(uint32_t id, const std::string &avatarName, bool banned, Unicode::String &result);
    static bool setBanned(const std::string &roomName, const std::string &avatarName, bool banned, Unicode::String &result);
    static bool setModerator(uint32_t id, const std::string &avatarName, bool moderator, Unicode::String &result);
    static bool setModerator(const std::string &roomName, const std::string &avatarName, bool moderator, Unicode::String &result);
    static bool kick(uint32_t id, const std::string &avatarName, Unicode::String &result);
    static bool kick(const std::string &roomName, const std::string &avatarName, Unicode::String &result);
    static bool hasNamedRoom(uint32_t id);
    static void addFriend(const ChatAvatarId &avatarId);

    static const CuiChatRoomDataNode &getTree();

    // a status line "<prefix> <short room path> <short avatar name>" (each part only when given).  The 2005 binary defines it and nothing calls it.
    static void sendGenericStatusMessage(uint32_t sequenceId, const StringId &prefixStringId, const CuiChatRoomDataNode *roomNode, const ChatAvatarId *avatarId);

    // the server's answers
    static void receiveRoomList(const RoomDataVector &v);
    static void receiveRoomQueryResults(const ChatQueryRoomResults &msg);
    static void receiveOnDestroyRoom(const ChatAvatarId &destroyer, uint32_t result, uint32_t roomId, uint32_t sequence);
    static void receiveOnEnteredRoom(const ChatOnEnteredRoom &msg);
    static void receiveOnCreateRoom(uint32_t sequence, uint32_t result, const ChatRoomData &roomData);
    static void receiveFailedEnterRoom(uint32_t sequence, uint32_t result);                                             // ChatOnEnteredRoom with a result
    static void receiveOnLeaveRoom(const ChatOnLeaveRoom &msg);
    static void receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &msg);
    static void receiveChatRoomMessage(const ChatRoomMessage &msg);
    static void receiveChatOnSendRoomMessage(uint32_t result, uint32_t sequence);
    static void receiveOnInviteToRoom(uint32_t result, uint32_t sequence);
    static void receiveOnUninviteFromRoom(uint32_t result, uint32_t sequence);
    static void receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &msg);
    static void receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &msg);
    static void receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &msg);
    static void receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &msg);

    // The dispatch of restricted to the chat room messages: decodes the message `name` (ChatRoomList, ChatQueryRoomResults, ChatOnEnteredRoom, ChatOnLeaveRoom
    // ChatRoomMessage, ChatOnCreateRoom, ChatOnDestroyRoom, ChatOnAddModeratorToRoom, ChatOnRemoveModeratorFromRoom, ChatOnReceiveRoomInvitation, ChatOnSendRoomMessage,
    // ChatOnInviteToRoom, ChatOnUninviteFromRoom, ChatOnBanAvatarFromRoom, ChatOnUnbanAvatarFromRoom) from `source` and calls the receive function.  False for any other
    // name.  Throws Archive::ReadException on a malformed body, like the message constructors.
    static bool handleServerMessage(const std::string &name, Archive::ReadIterator &source);
    static const std::vector<std::string> &getServerMessageNames();

    static const CuiChatRoomDataNode *findRoomNode(const std::string &fullPath);
    static const CuiChatRoomDataNode *findRoomNode(uint32_t id);
    static const CuiChatRoomDataNode *findEnteredRoomNode(const std::string &path);

    // "/<room> <text>" -> sendToRoom.  Returns CommandParser::ERR_NONE (0) when the first word is no (entered) room, ERR_FAIL (2) after appending an error to
    // `result`, ERR_SUCCESS (1) when the text was sent.
    static int parse(const Unicode::String &str, Unicode::String &result, bool anyRoom = false);

    static void getEnteredRooms(ChatRoomsEnteredVector &rv);
    static void getRoomShortPath(const CuiChatRoomDataNode &roomNode, std::string &shortPath);
    static bool isRoomEntered(uint32_t id);
    static uint32_t getPlanetRoomId();
    static uint32_t getGroupRoomId();
    static uint32_t getGuildRoomId();

    // the room type names (system, Universe, Galaxy, Planet, Chat, GroupChat, GuildChat)
    // and the wide copies of the last two (initialisers)
    static const std::string &getRoomTypeSystem();
    static const std::string &getRoomTypePlanet();
    static const std::string &getRoomTypeChat();
    static const std::string &getRoomTypeGroup();
    static const std::string &getRoomTypeGuild();
    static const Unicode::String &getCmdGroup();
    static const Unicode::String &getCmdGuild();

    // The transceivers (one static object per message type, like the globals of the original).
    template <typename Tag>
    struct Emitter
    {
        typedef MessageDispatch::Transceiver<const typename Tag::Payload &, Tag> Type;
    };
    template <typename Tag>
    static typename Emitter<Tag>::Type &getTransceiver();

    // ---- test support (not in the original) ------------------------------------------------------------------------------------------------------------
    static size_t getPendingRequestCount();             // the sum of the eight request history maps
    static size_t getPendingNameCount();                // the std::set
    static std::string dumpEnteredNamesForTest();       // "key=id," in key order (the map)
    static std::string dumpNamedRoomsForTest();         // "id," ascending (the set)
    static std::string dumpPendingNamesForTest();       // "name," ascending (the set)
    static void resetSequencesForTest();                // the request counters and the request history only
    static void resetForTest();                         // forgets every id, the tree, the histories and the sequence counters

private:
    static CuiChatRoomDataNode *findRoomNodeInternal(uint32_t id);
    static CuiChatRoomDataNode *findRoomNodeInternal(const std::string &path);
    static void internalDestroyRoom(CuiChatRoomDataNode *&roomNode);
    static void setPlanetRoomId(uint32_t roomId);
    static void setGroupRoomId(uint32_t roomId);
    static void setGuildRoomId(uint32_t roomId);
    static void setNamedRoomId(uint32_t roomId);
    static void getChatRoomSearchPathsLower(std::vector<std::string> &sv, const std::string &path);
};

#endif
