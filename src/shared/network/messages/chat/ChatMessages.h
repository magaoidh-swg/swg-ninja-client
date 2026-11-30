// ChatMessages.h -- the remaining chat / persistent-message / chat-room / friends-list network messages of the client (those
// that are not ObjController payloads).
//
// Every class is a GameNetworkMessage: wire = u16 memberCount (incl. the type member), u32 type (Crc of the message name, which
// is the class name), then the members in addVariable order.  Each class has a "build" constructor that takes the values and an
// "unpack" constructor that reads them from a ReadIterator.  The comment at each class lists the members with their offsets in
// the original object (the members start at +0x38).
//
// Element encodings (all via Archive::put / get found by ADL):
//   u32 / bool (1 byte)   raw little-endian image
//   std::string           u16 length (0xFFFF + u32 for longer) + bytes
//   Unicode::String       u32 character count + UTF-16LE units
//   ChatAvatarId          3 x std::string game, galaxy, name (GameMessageTypes.h)
//   NetworkId             int64
#ifndef SWG_NETWORK_MESSAGES_CHAT_CHATMESSAGES_H
#define SWG_NETWORK_MESSAGES_CHAT_CHATMESSAGES_H

#include "GameMessageTypes.h"
#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>

// Boilerplate of every ReadIterator constructor: default-constructed members, addVariable(), AutoByteStream::unpack.
#define SWG_CHATMSG_UNPACK_CTOR(Class)                                                                        \
    explicit Class(Archive::ReadIterator &source) : GameNetworkMessage(kMessageName)                         \
    {                                                                                                         \
        init();                                                                                               \
        unpack(source);                                                                                       \
    }

// ---------------------------------------------------------------------------------------------------------------------
// persistent messages (mail)
// ---------------------------------------------------------------------------------------------------------------------

// ChatPersistentMessageToServer
//   members (object offsets): +0x38 Unicode message, +0x48 Unicode outOfBand, +0x58 u32 sequence, +0x60 Unicode subject,
//   +0x70 ChatAvatarId toCharacterName.  The build ctor stores message.substr(0, 4000) (basic_string::substr with
//   n = 4000): longer mail bodies are truncated.
class ChatPersistentMessageToServer : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatPersistentMessageToServer";
    static constexpr size_t MAX_MESSAGE_SIZE = 4000;
    ChatPersistentMessageToServer(uint32_t sequence, const ChatAvatarId &to, const std::u16string &subject, const std::u16string &message,
                                  const std::u16string &outOfBand);
    SWG_CHATMSG_UNPACK_CTOR(ChatPersistentMessageToServer)
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }
    const std::u16string &getSubject() const { return m_subject.get(); }
    const ChatAvatarId &getToCharacterName() const { return m_toCharacterName.get(); }

private:
    void init()
    {
        addVariable(m_message);
        addVariable(m_outOfBand);
        addVariable(m_sequence);
        addVariable(m_subject);
        addVariable(m_toCharacterName);
    }
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
    Archive::AutoVariable<uint32_t> m_sequence;
    Archive::AutoVariable<std::u16string> m_subject;
    Archive::AutoVariable<ChatAvatarId> m_toCharacterName;
};

// ChatOnSendPersistentMessage
//   +0x38 u32 result, +0x40 u32 sequence.  Build ctor parameters are (sequence, result): the second goes to +0x38, the first to +0x40.
class ChatOnSendPersistentMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatOnSendPersistentMessage";
    ChatOnSendPersistentMessage(uint32_t sequence, uint32_t result) : GameNetworkMessage(kMessageName), m_result(result), m_sequence(sequence) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatOnSendPersistentMessage)
    uint32_t getResult() const { return m_result.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<uint32_t> m_result, m_sequence;
};

// ChatDeletePersistentMessage
//   +0x38 u32 messageId.
class ChatDeletePersistentMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatDeletePersistentMessage";
    explicit ChatDeletePersistentMessage(uint32_t messageId) : GameNetworkMessage(kMessageName), m_messageId(messageId) { init(); }
    explicit ChatDeletePersistentMessage(Archive::ReadIterator &source) : GameNetworkMessage(kMessageName)
    {
        init();
        unpack(source);
    }
    uint32_t getMessageId() const { return m_messageId.get(); }

private:
    void init() { addVariable(m_messageId); }
    Archive::AutoVariable<uint32_t> m_messageId;
};

// ChatDeleteAllPersistentMessages
//   +0x38 NetworkId sourceNetworkId, +0x48 NetworkId targetNetworkId (build ctor takes both by const reference).
class ChatDeleteAllPersistentMessages : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatDeleteAllPersistentMessages";
    ChatDeleteAllPersistentMessages(int64_t sourceNetworkId, int64_t targetNetworkId)
        : GameNetworkMessage(kMessageName), m_sourceNetworkId(sourceNetworkId), m_targetNetworkId(targetNetworkId) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatDeleteAllPersistentMessages)
    int64_t getSourceNetworkId() const { return m_sourceNetworkId.get(); }
    int64_t getTargetNetworkId() const { return m_targetNetworkId.get(); }

private:
    void init()
    {
        addVariable(m_sourceNetworkId);
        addVariable(m_targetNetworkId);
    }
    Archive::AutoVariable<int64_t> m_sourceNetworkId, m_targetNetworkId;
};

// ChatOnDeleteAllPersistentMessages
//   +0x38 std::string targetName, +0x48 bool success.
class ChatOnDeleteAllPersistentMessages : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatOnDeleteAllPersistentMessages";
    ChatOnDeleteAllPersistentMessages(const std::string &targetName, bool success) : GameNetworkMessage(kMessageName), m_targetName(targetName), m_success(success) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatOnDeleteAllPersistentMessages)
    const std::string &getTargetName() const { return m_targetName.get(); }
    bool getSuccess() const { return m_success.get(); }

private:
    void init()
    {
        addVariable(m_targetName);
        addVariable(m_success);
    }
    Archive::AutoVariable<std::string> m_targetName;
    Archive::AutoVariable<bool> m_success;
};

// ChatRequestPersistentMessage
//   wire: +0x40 u32 sequence FIRST, then +0x38 u32 messageId (the addVariable order); build ctor (sequence, messageId):
//   the first goes to +0x40, the second to +0x38.
class ChatRequestPersistentMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatRequestPersistentMessage";
    ChatRequestPersistentMessage(uint32_t sequence, uint32_t messageId) : GameNetworkMessage(kMessageName), m_messageId(messageId), m_sequence(sequence) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatRequestPersistentMessage)
    uint32_t getMessageId() const { return m_messageId.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_sequence);
        addVariable(m_messageId);
    }
    Archive::AutoVariable<uint32_t> m_messageId, m_sequence;
};

// ---------------------------------------------------------------------------------------------------------------------
// friends list
// ---------------------------------------------------------------------------------------------------------------------

// ChatAddFriend
//   +0x38 ChatAvatarId characterName, +0x60 u32 sequence.  (This client has no ChatRemoveFriend message.)
class ChatAddFriend : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatAddFriend";
    ChatAddFriend(uint32_t sequence, const ChatAvatarId &characterName) : GameNetworkMessage(kMessageName), m_characterName(characterName), m_sequence(sequence) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatAddFriend)
    const ChatAvatarId &getCharacterName() const { return m_characterName.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_characterName);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<ChatAvatarId> m_characterName;
    Archive::AutoVariable<uint32_t> m_sequence;
};

// ChatFriendsListUpdate
//   +0x38 ChatAvatarId characterName, +0x60 bool isOnline.
class ChatFriendsListUpdate : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatFriendsListUpdate";
    ChatFriendsListUpdate(const ChatAvatarId &characterName, bool isOnline) : GameNetworkMessage(kMessageName), m_characterName(characterName), m_isOnline(isOnline) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatFriendsListUpdate)
    const ChatAvatarId &getCharacterName() const { return m_characterName.get(); }
    bool getIsOnline() const { return m_isOnline.get(); }

private:
    void init()
    {
        addVariable(m_characterName);
        addVariable(m_isOnline);
    }
    Archive::AutoVariable<ChatAvatarId> m_characterName;
    Archive::AutoVariable<bool> m_isOnline;
};

// ---------------------------------------------------------------------------------------------------------------------
// chat-room requests (client -> server).  The six "avatar x room" messages share one layout: +0x38 ChatAvatarId, +0x60 std::string
// roomName, +0x70 u32 sequence (build ctor (sequence, avatar, roomName)).
// ---------------------------------------------------------------------------------------------------------------------
class ChatAvatarRoomRequest : public GameNetworkMessage
{
public:
    const ChatAvatarId &getAvatarId() const { return m_avatarId.get(); }
    const std::string &getRoomName() const { return m_roomName.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

protected:
    ChatAvatarRoomRequest(const char *name, uint32_t sequence, const ChatAvatarId &avatarId, const std::string &roomName)
        : GameNetworkMessage(name), m_avatarId(avatarId), m_roomName(roomName), m_sequence(sequence) { init(); }
    ChatAvatarRoomRequest(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        init();
        unpack(source);
    }

private:
    void init()
    {
        addVariable(m_avatarId);
        addVariable(m_roomName);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<ChatAvatarId> m_avatarId;
    Archive::AutoVariable<std::string> m_roomName;
    Archive::AutoVariable<uint32_t> m_sequence;
};

#define SWG_CHATMSG_ROOM_REQUEST(Class)                                                                       \
public:                                                                                                       \
    static constexpr const char *kMessageName = #Class;                                                       \
    Class(uint32_t sequence, const ChatAvatarId &avatarId, const std::string &roomName)                       \
        : ChatAvatarRoomRequest(kMessageName, sequence, avatarId, roomName) {}                                \
    explicit Class(Archive::ReadIterator &source) : ChatAvatarRoomRequest(kMessageName, source) {}

class ChatInviteAvatarToRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatInviteAvatarToRoom)
};
class ChatUninviteFromRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatUninviteFromRoom)
};
class ChatBanAvatarFromRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatBanAvatarFromRoom)
};
class ChatUnbanAvatarFromRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatUnbanAvatarFromRoom)
};
// (the original's unpack ctor also zero-initialises the u32; the siblings leave it indeterminate until unpack, which cannot be observed)
class ChatAddModeratorToRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatAddModeratorToRoom)
};
class ChatRemoveModeratorFromRoom : public ChatAvatarRoomRequest
{
    SWG_CHATMSG_ROOM_REQUEST(ChatRemoveModeratorFromRoom)
};

// ChatRemoveAvatarFromRoom
//   +0x38 ChatAvatarId avatar, +0x60 std::string roomName (no sequence).
class ChatRemoveAvatarFromRoom : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatRemoveAvatarFromRoom";
    ChatRemoveAvatarFromRoom(const ChatAvatarId &avatarId, const std::string &roomName) : GameNetworkMessage(kMessageName), m_avatarId(avatarId), m_roomName(roomName) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatRemoveAvatarFromRoom)
    const ChatAvatarId &getAvatarId() const { return m_avatarId.get(); }
    const std::string &getRoomName() const { return m_roomName.get(); }

private:
    void init()
    {
        addVariable(m_avatarId);
        addVariable(m_roomName);
    }
    Archive::AutoVariable<ChatAvatarId> m_avatarId;
    Archive::AutoVariable<std::string> m_roomName;
};

// ChatDestroyRoom
//   +0x38 u32 roomId, +0x40 u32 sequence; build ctor (sequence, roomId): the second goes to +0x38, the first to +0x40.
class ChatDestroyRoom : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatDestroyRoom";
    ChatDestroyRoom(uint32_t sequence, uint32_t roomId) : GameNetworkMessage(kMessageName), m_roomId(roomId), m_sequence(sequence) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatDestroyRoom)
    uint32_t getRoomId() const { return m_roomId.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_roomId);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<uint32_t> m_roomId, m_sequence;
};

// ---------------------------------------------------------------------------------------------------------------------
// chat-room responses (server -> client)
// ---------------------------------------------------------------------------------------------------------------------

// The four "avatar x avatar x room" results share one layout: +0x38 std::string roomName, +0x48 ChatAvatarId banner/inviter/...,
// +0x70 ChatAvatarId bannee/invitee/..., +0x98 u32 result, +0xA0 u32 sequence; build ctor (sequence, result, roomName, first, second).
class ChatOnAvatarRoomResult : public GameNetworkMessage
{
public:
    const std::string &getRoomName() const { return m_roomName.get(); }
    const ChatAvatarId &getFirstAvatar() const { return m_first.get(); }
    const ChatAvatarId &getSecondAvatar() const { return m_second.get(); }
    uint32_t getResult() const { return m_result.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

protected:
    ChatOnAvatarRoomResult(const char *name, uint32_t sequence, uint32_t result, const std::string &roomName, const ChatAvatarId &first, const ChatAvatarId &second)
        : GameNetworkMessage(name), m_roomName(roomName), m_first(first), m_second(second), m_result(result), m_sequence(sequence) { init(); }
    ChatOnAvatarRoomResult(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        init();
        unpack(source);
    }

private:
    void init()
    {
        addVariable(m_roomName);
        addVariable(m_first);
        addVariable(m_second);
        addVariable(m_result);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<std::string> m_roomName;
    Archive::AutoVariable<ChatAvatarId> m_first, m_second;
    Archive::AutoVariable<uint32_t> m_result, m_sequence;
};

#define SWG_CHATMSG_ON_ROOM_RESULT(Class)                                                                     \
public:                                                                                                       \
    static constexpr const char *kMessageName = #Class;                                                       \
    Class(uint32_t sequence, uint32_t result, const std::string &roomName, const ChatAvatarId &first, const ChatAvatarId &second) \
        : ChatOnAvatarRoomResult(kMessageName, sequence, result, roomName, first, second) {}                  \
    explicit Class(Archive::ReadIterator &source) : ChatOnAvatarRoomResult(kMessageName, source) {}

// the two avatars are (banner, bannee)
class ChatOnBanAvatarFromRoom : public ChatOnAvatarRoomResult
{
    SWG_CHATMSG_ON_ROOM_RESULT(ChatOnBanAvatarFromRoom)
    const ChatAvatarId &getBanner() const { return getFirstAvatar(); }
    const ChatAvatarId &getBannee() const { return getSecondAvatar(); }
};
// the two avatars are (unbanner, unbannee)
class ChatOnUnbanAvatarFromRoom : public ChatOnAvatarRoomResult
{
    SWG_CHATMSG_ON_ROOM_RESULT(ChatOnUnbanAvatarFromRoom)
};
// the two avatars are (invitor, invitee)
class ChatOnInviteToRoom : public ChatOnAvatarRoomResult
{
    SWG_CHATMSG_ON_ROOM_RESULT(ChatOnInviteToRoom)
};
// the two avatars are (uninvitor, uninvitee)
class ChatOnUninviteFromRoom : public ChatOnAvatarRoomResult
{
    SWG_CHATMSG_ON_ROOM_RESULT(ChatOnUninviteFromRoom)
};

// ChatOnReceiveRoomInvitation
//   +0x38 ChatAvatarId invitorAvatar, +0x60 std::string roomName; build ctor (roomName, invitor): the first goes to +0x60, the second to +0x38.
class ChatOnReceiveRoomInvitation : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatOnReceiveRoomInvitation";
    ChatOnReceiveRoomInvitation(const std::string &roomName, const ChatAvatarId &invitorAvatar)
        : GameNetworkMessage(kMessageName), m_invitorAvatar(invitorAvatar), m_roomName(roomName) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatOnReceiveRoomInvitation)
    const ChatAvatarId &getInvitorAvatar() const { return m_invitorAvatar.get(); }
    const std::string &getRoomName() const { return m_roomName.get(); }

private:
    void init()
    {
        addVariable(m_invitorAvatar);
        addVariable(m_roomName);
    }
    Archive::AutoVariable<ChatAvatarId> m_invitorAvatar;
    Archive::AutoVariable<std::string> m_roomName;
};

// The two moderator results: +0x38 ChatAvatarId avatar, +0x60 ChatAvatarId granter/revoker, +0x88 u32 resultCode, +0x90 std::string
// roomName, +0xA0 u32 sequence; build ctor (resultCode, sequence, avatar, granter, roomName).
class ChatOnModeratorResult : public GameNetworkMessage
{
public:
    const ChatAvatarId &getAvatarId() const { return m_avatarId.get(); }
    const ChatAvatarId &getGranterId() const { return m_granterId.get(); }
    uint32_t getResultCode() const { return m_resultCode.get(); }
    const std::string &getRoomName() const { return m_roomName.get(); }
    uint32_t getSequenceId() const { return m_sequenceId.get(); }

protected:
    ChatOnModeratorResult(const char *name, uint32_t resultCode, uint32_t sequenceId, const ChatAvatarId &avatarId, const ChatAvatarId &granterId, const std::string &roomName)
        : GameNetworkMessage(name), m_avatarId(avatarId), m_granterId(granterId), m_resultCode(resultCode), m_roomName(roomName), m_sequenceId(sequenceId) { init(); }
    ChatOnModeratorResult(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        init();
        unpack(source);
    }

private:
    void init()
    {
        addVariable(m_avatarId);
        addVariable(m_granterId);
        addVariable(m_resultCode);
        addVariable(m_roomName);
        addVariable(m_sequenceId);
    }
    Archive::AutoVariable<ChatAvatarId> m_avatarId, m_granterId;
    Archive::AutoVariable<uint32_t> m_resultCode;
    Archive::AutoVariable<std::string> m_roomName;
    Archive::AutoVariable<uint32_t> m_sequenceId;
};

#define SWG_CHATMSG_ON_MODERATOR(Class)                                                                       \
public:                                                                                                       \
    static constexpr const char *kMessageName = #Class;                                                       \
    Class(uint32_t resultCode, uint32_t sequenceId, const ChatAvatarId &avatarId, const ChatAvatarId &granterId, const std::string &roomName) \
        : ChatOnModeratorResult(kMessageName, resultCode, sequenceId, avatarId, granterId, roomName) {}       \
    explicit Class(Archive::ReadIterator &source) : ChatOnModeratorResult(kMessageName, source) {}

class ChatOnAddModeratorToRoom : public ChatOnModeratorResult
{
    SWG_CHATMSG_ON_MODERATOR(ChatOnAddModeratorToRoom)
};
class ChatOnRemoveModeratorFromRoom : public ChatOnModeratorResult
{
    SWG_CHATMSG_ON_MODERATOR(ChatOnRemoveModeratorFromRoom)
};

// ChatOnSendRoomMessage
//   +0x38 u32 result, +0x40 u32 sequence; build ctor (sequence, result): the second goes to +0x38, the first to +0x40.
class ChatOnSendRoomMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatOnSendRoomMessage";
    ChatOnSendRoomMessage(uint32_t sequence, uint32_t result) : GameNetworkMessage(kMessageName), m_result(result), m_sequence(sequence) { init(); }
    SWG_CHATMSG_UNPACK_CTOR(ChatOnSendRoomMessage)
    uint32_t getResult() const { return m_result.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<uint32_t> m_result, m_sequence;
};

// ChatOnConnectAvatar
//   no members: the packed message is u16 count 1 + u32 type (6 bytes).
class ChatOnConnectAvatar : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "ChatOnConnectAvatar";
    ChatOnConnectAvatar() : GameNetworkMessage(kMessageName) {}
    explicit ChatOnConnectAvatar(Archive::ReadIterator &source) : GameNetworkMessage(kMessageName) { unpack(source); }
};

#endif
