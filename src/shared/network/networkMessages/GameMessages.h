// GameMessages.h -- in-world (game layer) network messages: scene/object streaming, chat, and the small request/response
// pairs observed in the captures. Every class is a GameNetworkMessage: wire = u16 memberCount (incl. type), u32 type
// (Crc of the name), members in addVariable order (see GameNetworkMessage.h).
//
//
//   SceneCreateObjectByCrc  vtable ctor unpack  NetworkId, Transform, u32 templateCrc, bool hyperspace  V C
//   SceneCreateObjectByName  vtable ctor unpack  NetworkId, Transform, std::string, bool  V (not in the capture)
//   SceneEndBaselines  vtable (GenericValueType<NetworkId> ctor unpack)  V C
//   SceneDestroyObject  vtable ctor unpack  NetworkId, bool hyperspace  V C
//   UpdateContainmentMessage vtable ctor unpack  NetworkId, NetworkId parent, i32 slot  V C
//   UpdateTransformMessage  vtable ctor unpack  NetworkId, i16 x, i16 y, i16 z (4 units per
//                            metre -- Core3/capture), i32 sequence, i8 speed, i8 direction  V C
//   UpdateTransformWithParentMessage vtable ctor unpack  NetworkId cell(parent), NetworkId object, i16 x3, i32, i8, i8
//                            V C (both ids have the same type; which is which is proven by the capture: the first id is always a cell
//                            created earlier by SceneCreateObjectByCrc, the second the moving object)
//   UpdatePvpStatusMessage  vtable ctor unpack  u32 flags, u32 factionCrc, NetworkId  V C
//   UpdateCellPermissionMessage vtable ctor unpack  bool allowed, NetworkId cell  V C
//   AttributeListMessage  vtable ctor unpack  NetworkId, u32 count + {std::string name
//                            Unicode value}*  V C (the ctor adds a 4th member, a 32-bit value, that the server does not send)
//   ServerWeatherMessage  vtable ctor unpack  i32 weatherId, Vector wind  V C
//   UpdatePostureMessage     NOT PRESENT in this client (no RTTI/string): posture travels in ObjControllerMessage 0x131 and
//                            CREO deltas.
//   ChatSystemMessage  vtable ctor unpack  u8 flags, Unicode message, Unicode outOfBand  V C
//   ChatPersistentMessageToClient vtable ctor unpack  PersistentMailData  V C
//   ChatInstantMessageToCharacter ctor  ChatAvatarId to, Unicode, Unicode oob, u32 seq  V
//   ChatInstantMessageToClient ctor  ChatAvatarId from, Unicode, Unicode oob  V
//   ChatOnSendInstantMessage ctor  u32 result, u32 sequence  V
//   ChatSendToRoom ctor  Unicode message, Unicode oob, u32 roomId, u32 sequence  V
//   ChatRoomMessage ctor  ChatAvatarId from, u32 roomId, Unicode message, Unicode oob  V
//   ChatCreateRoom ctor  bool isPublic, bool isModerated, std::string reserved (empty; Core3
//                            parses the same 2 bytes as a u16), std::string path, std::string title, u32 sequence  V C
//   ChatEnterRoomById ctor  u32 sequence, u32 roomId  V C
//   ChatQueryRoom ctor  u32 sequence, std::string path  V C
//   ChatRequestRoomList (no members)  V C
//   ChatOnCreateRoom ctor  u32 result, ChatRoomData, u32 sequence  V C
//   ChatOnEnteredRoom / ChatOnDestroyRoom / ChatOnLeaveRoom  ChatAvatarId, u32 result
//                            u32 roomId, u32 sequence  V C
//   ChatRoomList ctor  u32 count + ChatRoomData*  V C
//   ChatQueryRoomResults ctor  ChatAvatarId participants (+0x38), invitees (+0x48)
//                            moderators (+0x58), banned (+0x68), u32 sequence (+0x100), ChatRoomData (+0x78)  V C
//   ChatServerStatus         bool (7 bytes)  C; ChatOnGetFriendsList / ChatOnGetIgnoreList: NetworkId + u32 count (+ names) C
//   ConnectPlayerMessage (u32) / ConnectPlayerResponseMessage (i32)  V C
//   RequestCategoriesMessage (std::string language) / RequestCategoriesResponseMessage (i32 result
//                            u32 count + CustomerServiceCategory*, element layout not recovered: kept raw)  V C(empty list)
//   NewTicketActivityMessage (u32) / NewTicketActivityResponseMessage (bool, u32)  V C
//   CommoditiesItemTypeListRequest/Response: no RTTI class (GenericValueType-like); request = std::string, response =
//                            std::string + u32 count (+ raw)  C (inferred)
//   NewbieTutorialResponse (std::string)  V C
//   FactionRequestMessage (empty) / FactionResponseMessage ctor: std::string
//                            faction, i32 x3, std::string[] names, f32[] values  V C
//   StomachRequestMessage (empty), PlayerMoneyRequest (empty) / PlayerMoneyResponse (i32 bank
//                            i32 cash -- order = CREO1 baseline order, C)  V C
//   GuildRequestMessage (NetworkId) / GuildResponseMessage (NetworkId, std::string, std::string)  V C
//   CharacterSheetResponseMessage ctor: i32, i32, Vector bind, std::string bindPlanet, Vector
//                            bank, std::string, Vector home, std::string, Unicode spouse, i32 lots, i32 faction, i32 status  V C
//   BadgesResponseMessage ctor: NetworkId, u32 count + u32 bitmask*  V C
//   ObjectMenuSelectMessage  vtable ctor unpack: NetworkId, u8 selection; message name string is
//                            "ObjectMenuSelectMessage::MESSAGE_TYPE" (type 0x7CA18726)  V C
//
// UNPACKING NOTE: AutoByteStream::unpack does not check the member count; ours neither.
#ifndef SWG_NETWORKMESSAGES_GAMEMESSAGES_H
#define SWG_NETWORKMESSAGES_GAMEMESSAGES_H

#include "GameMessageTypes.h"

// Declares the three boilerplate parts of a message class: the ReadIterator constructor + init().
#define SWG_GAMEMSG_UNPACK_CTOR(Class, Name)                      \
    explicit Class(Archive::ReadIterator &source) : GameNetworkMessage(Name) \
    {                                                             \
        init();                                                   \
        unpack(source);                                           \
    }

// ---- scene / object streaming (server -> client) ------------------------------------------------------------------------
class SceneCreateObjectByCrc : public GameNetworkMessage
{
public:
    SceneCreateObjectByCrc(int64_t objectId, const NetTransform &transform, uint32_t templateCrc, bool hyperspace)
        : GameNetworkMessage("SceneCreateObjectByCrc"), m_objectId(objectId), m_transform(transform), m_templateCrc(templateCrc), m_hyperspace(hyperspace)
    {
        init();
    }
    SWG_GAMEMSG_UNPACK_CTOR(SceneCreateObjectByCrc, "SceneCreateObjectByCrc")
    int64_t getObjectId() const { return m_objectId.get(); }
    const NetTransform &getTransform() const { return m_transform.get(); }
    uint32_t getTemplateCrc() const { return m_templateCrc.get(); }
    bool getHyperspace() const { return m_hyperspace.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_transform);
        addVariable(m_templateCrc);
        addVariable(m_hyperspace);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<NetTransform> m_transform;
    Archive::AutoVariable<uint32_t> m_templateCrc;
    Archive::AutoVariable<bool> m_hyperspace;
};

class SceneCreateObjectByName : public GameNetworkMessage
{
public:
    SceneCreateObjectByName(int64_t objectId, const NetTransform &transform, const std::string &templateName, bool hyperspace)
        : GameNetworkMessage("SceneCreateObjectByName"), m_objectId(objectId), m_transform(transform), m_templateName(templateName), m_hyperspace(hyperspace)
    {
        init();
    }
    SWG_GAMEMSG_UNPACK_CTOR(SceneCreateObjectByName, "SceneCreateObjectByName")
    int64_t getObjectId() const { return m_objectId.get(); }
    const NetTransform &getTransform() const { return m_transform.get(); }
    const std::string &getTemplateName() const { return m_templateName.get(); }
    bool getHyperspace() const { return m_hyperspace.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_transform);
        addVariable(m_templateName);
        addVariable(m_hyperspace);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<NetTransform> m_transform;
    Archive::AutoVariable<std::string> m_templateName;
    Archive::AutoVariable<bool> m_hyperspace;
};

class SceneEndBaselines : public GameNetworkMessage
{
public:
    explicit SceneEndBaselines(int64_t objectId) : GameNetworkMessage("SceneEndBaselines"), m_objectId(objectId) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(SceneEndBaselines, "SceneEndBaselines")
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init() { addVariable(m_objectId); }
    Archive::AutoVariable<int64_t> m_objectId;
};

class SceneDestroyObject : public GameNetworkMessage
{
public:
    SceneDestroyObject(int64_t objectId, bool hyperspace) : GameNetworkMessage("SceneDestroyObject"), m_objectId(objectId), m_hyperspace(hyperspace) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(SceneDestroyObject, "SceneDestroyObject")
    int64_t getObjectId() const { return m_objectId.get(); }
    bool getHyperspace() const { return m_hyperspace.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_hyperspace);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<bool> m_hyperspace;
};

class UpdateContainmentMessage : public GameNetworkMessage
{
public:
    UpdateContainmentMessage(int64_t objectId, int64_t containerId, int32_t slot)
        : GameNetworkMessage("UpdateContainmentMessage"), m_objectId(objectId), m_containerId(containerId), m_slot(slot) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(UpdateContainmentMessage, "UpdateContainmentMessage")
    int64_t getObjectId() const { return m_objectId.get(); }
    int64_t getContainerId() const { return m_containerId.get(); }
    int32_t getSlot() const { return m_slot.get(); } // -1 = none/cell content, 4 = inventory slot seen for equipment (capture)

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_containerId);
        addVariable(m_slot);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<int64_t> m_containerId;
    Archive::AutoVariable<int32_t> m_slot;
};

// Positions on the wire are int16 in 1/4 metre units (13829 -> 3457.25 m in the capture). `direction` is the yaw as a signed
class UpdateTransformMessage : public GameNetworkMessage
{
public:
    UpdateTransformMessage(int64_t objectId, int16_t x, int16_t y, int16_t z, int32_t sequence, int8_t speed, int8_t direction)
        : GameNetworkMessage("UpdateTransformMessage"), m_objectId(objectId), m_x(x), m_y(y), m_z(z), m_sequence(sequence), m_speed(speed), m_direction(direction)
    {
        init();
    }
    SWG_GAMEMSG_UNPACK_CTOR(UpdateTransformMessage, "UpdateTransformMessage")
    int64_t getObjectId() const { return m_objectId.get(); }
    int16_t getX() const { return m_x.get(); }
    int16_t getY() const { return m_y.get(); }
    int16_t getZ() const { return m_z.get(); }
    float getPositionX() const { return m_x.get() / 4.0f; }
    float getPositionY() const { return m_y.get() / 4.0f; } // height
    float getPositionZ() const { return m_z.get() / 4.0f; }
    int32_t getSequence() const { return m_sequence.get(); }
    int8_t getSpeed() const { return m_speed.get(); }
    int8_t getDirection() const { return m_direction.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_x);
        addVariable(m_y);
        addVariable(m_z);
        addVariable(m_sequence);
        addVariable(m_speed);
        addVariable(m_direction);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<int16_t> m_x, m_y, m_z;
    Archive::AutoVariable<int32_t> m_sequence;
    Archive::AutoVariable<int8_t> m_speed, m_direction;
};

class UpdateTransformWithParentMessage : public GameNetworkMessage
{
public:
    UpdateTransformWithParentMessage(int64_t cellId, int64_t objectId, int16_t x, int16_t y, int16_t z, int32_t sequence, int8_t speed, int8_t direction)
        : GameNetworkMessage("UpdateTransformWithParentMessage"), m_cellId(cellId), m_objectId(objectId), m_x(x), m_y(y), m_z(z), m_sequence(sequence), m_speed(speed), m_direction(direction)
    {
        init();
    }
    SWG_GAMEMSG_UNPACK_CTOR(UpdateTransformWithParentMessage, "UpdateTransformWithParentMessage")
    int64_t getObjectId() const { return m_objectId.get(); }
    int64_t getCellId() const { return m_cellId.get(); }
    int16_t getX() const { return m_x.get(); }
    int16_t getY() const { return m_y.get(); }
    int16_t getZ() const { return m_z.get(); }
    float getPositionX() const { return m_x.get() / 8.0f; }  // cell-local units (capture: 1/8 m -- HYP, see docs)
    float getPositionY() const { return m_y.get() / 8.0f; }
    float getPositionZ() const { return m_z.get() / 8.0f; }
    int32_t getSequence() const { return m_sequence.get(); }
    int8_t getSpeed() const { return m_speed.get(); }
    int8_t getDirection() const { return m_direction.get(); }

private:
    void init()
    {
        addVariable(m_cellId);
        addVariable(m_objectId);
        addVariable(m_x);
        addVariable(m_y);
        addVariable(m_z);
        addVariable(m_sequence);
        addVariable(m_speed);
        addVariable(m_direction);
    }
    Archive::AutoVariable<int64_t> m_cellId, m_objectId;
    Archive::AutoVariable<int16_t> m_x, m_y, m_z;
    Archive::AutoVariable<int32_t> m_sequence;
    Archive::AutoVariable<int8_t> m_speed, m_direction;
};

class UpdatePvpStatusMessage : public GameNetworkMessage
{
public:
    UpdatePvpStatusMessage(uint32_t flags, uint32_t factionCrc, int64_t objectId)
        : GameNetworkMessage("UpdatePvpStatusMessage"), m_flags(flags), m_factionCrc(factionCrc), m_objectId(objectId) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(UpdatePvpStatusMessage, "UpdatePvpStatusMessage")
    uint32_t getFlags() const { return m_flags.get(); }
    uint32_t getFactionCrc() const { return m_factionCrc.get(); }
    int64_t getObjectId() const { return m_objectId.get(); }

private:
    void init()
    {
        addVariable(m_flags);
        addVariable(m_factionCrc);
        addVariable(m_objectId);
    }
    Archive::AutoVariable<uint32_t> m_flags, m_factionCrc;
    Archive::AutoVariable<int64_t> m_objectId;
};

class UpdateCellPermissionMessage : public GameNetworkMessage
{
public:
    UpdateCellPermissionMessage(bool allowed, int64_t cellId) : GameNetworkMessage("UpdateCellPermissionMessage"), m_allowed(allowed), m_cellId(cellId) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(UpdateCellPermissionMessage, "UpdateCellPermissionMessage")
    bool getAllowed() const { return m_allowed.get(); }
    int64_t getCellId() const { return m_cellId.get(); }

private:
    void init()
    {
        addVariable(m_allowed);
        addVariable(m_cellId);
    }
    Archive::AutoVariable<bool> m_allowed;
    Archive::AutoVariable<int64_t> m_cellId;
};

typedef std::pair<std::string, std::u16string> AttributeEntry;
class AttributeListMessage : public GameNetworkMessage
{
public:
    AttributeListMessage(int64_t objectId, const std::vector<AttributeEntry> &attributes)
        : GameNetworkMessage("AttributeListMessage"), m_objectId(objectId), m_attributes(attributes) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(AttributeListMessage, "AttributeListMessage")
    int64_t getObjectId() const { return m_objectId.get(); }
    const std::vector<AttributeEntry> &getAttributes() const { return m_attributes.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_attributes);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoArray<AttributeEntry> m_attributes;
};

class ServerWeatherMessage : public GameNetworkMessage
{
public:
    ServerWeatherMessage(int32_t weatherId, const NetworkVector &wind) : GameNetworkMessage("ServerWeatherMessage"), m_weatherId(weatherId), m_wind(wind) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ServerWeatherMessage, "ServerWeatherMessage")
    int32_t getWeatherId() const { return m_weatherId.get(); }
    const NetworkVector &getWind() const { return m_wind.get(); }

private:
    void init()
    {
        addVariable(m_weatherId);
        addVariable(m_wind);
    }
    Archive::AutoVariable<int32_t> m_weatherId;
    Archive::AutoVariable<NetworkVector> m_wind;
};

// ---- chat -----------------------------------------------------------------------------------------------------------
class ChatSystemMessage : public GameNetworkMessage
{
public:
    ChatSystemMessage(uint8_t flags, const std::u16string &message, const std::u16string &outOfBand)
        : GameNetworkMessage("ChatSystemMessage"), m_flags(flags), m_message(message), m_outOfBand(outOfBand) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatSystemMessage, "ChatSystemMessage")
    uint8_t getFlags() const { return m_flags.get(); }
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }

private:
    void init()
    {
        addVariable(m_flags);
        addVariable(m_message);
        addVariable(m_outOfBand);
    }
    Archive::AutoVariable<uint8_t> m_flags;
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
};

class ChatPersistentMessageToClient : public GameNetworkMessage
{
public:
    explicit ChatPersistentMessageToClient(const PersistentMailData &data) : GameNetworkMessage("ChatPersistentMessageToClient"), m_data(data) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatPersistentMessageToClient, "ChatPersistentMessageToClient")
    const PersistentMailData &getData() const { return m_data.get(); }

private:
    void init() { addVariable(m_data); }
    Archive::AutoVariable<PersistentMailData> m_data;
};

class ChatInstantMessageToCharacter : public GameNetworkMessage
{
public:
    ChatInstantMessageToCharacter(const ChatAvatarId &to, const std::u16string &message, const std::u16string &outOfBand, uint32_t sequence)
        : GameNetworkMessage("ChatInstantMessageToCharacter"), m_to(to), m_message(message), m_outOfBand(outOfBand), m_sequence(sequence) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatInstantMessageToCharacter, "ChatInstantMessageToCharacter")
    const ChatAvatarId &getTo() const { return m_to.get(); }
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_to);
        addVariable(m_message);
        addVariable(m_outOfBand);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<ChatAvatarId> m_to;
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
    Archive::AutoVariable<uint32_t> m_sequence;
};

class ChatInstantMessageToClient : public GameNetworkMessage
{
public:
    ChatInstantMessageToClient(const ChatAvatarId &from, const std::u16string &message, const std::u16string &outOfBand)
        : GameNetworkMessage("ChatInstantMessageToClient"), m_from(from), m_message(message), m_outOfBand(outOfBand) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatInstantMessageToClient, "ChatInstantMessageToClient")
    const ChatAvatarId &getFrom() const { return m_from.get(); }
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }

private:
    void init()
    {
        addVariable(m_from);
        addVariable(m_message);
        addVariable(m_outOfBand);
    }
    Archive::AutoVariable<ChatAvatarId> m_from;
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
};

class ChatOnSendInstantMessage : public GameNetworkMessage
{
public:
    ChatOnSendInstantMessage(uint32_t result, uint32_t sequence) : GameNetworkMessage("ChatOnSendInstantMessage"), m_result(result), m_sequence(sequence) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatOnSendInstantMessage, "ChatOnSendInstantMessage")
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

class ChatSendToRoom : public GameNetworkMessage
{
public:
    ChatSendToRoom(const std::u16string &message, const std::u16string &outOfBand, uint32_t roomId, uint32_t sequence)
        : GameNetworkMessage("ChatSendToRoom"), m_message(message), m_outOfBand(outOfBand), m_roomId(roomId), m_sequence(sequence) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatSendToRoom, "ChatSendToRoom")
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }
    uint32_t getRoomId() const { return m_roomId.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_message);
        addVariable(m_outOfBand);
        addVariable(m_roomId);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
    Archive::AutoVariable<uint32_t> m_roomId, m_sequence;
};

class ChatRoomMessage : public GameNetworkMessage
{
public:
    ChatRoomMessage(const ChatAvatarId &from, uint32_t roomId, const std::u16string &message, const std::u16string &outOfBand)
        : GameNetworkMessage("ChatRoomMessage"), m_from(from), m_roomId(roomId), m_message(message), m_outOfBand(outOfBand) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatRoomMessage, "ChatRoomMessage")
    const ChatAvatarId &getFrom() const { return m_from.get(); }
    uint32_t getRoomId() const { return m_roomId.get(); }
    const std::u16string &getMessage() const { return m_message.get(); }
    const std::u16string &getOutOfBand() const { return m_outOfBand.get(); }

private:
    void init()
    {
        addVariable(m_from);
        addVariable(m_roomId);
        addVariable(m_message);
        addVariable(m_outOfBand);
    }
    Archive::AutoVariable<ChatAvatarId> m_from;
    Archive::AutoVariable<uint32_t> m_roomId;
    Archive::AutoVariable<std::u16string> m_message, m_outOfBand;
};

class ChatCreateRoom : public GameNetworkMessage
{
public:
    ChatCreateRoom(bool isPublic, bool isModerated, const std::string &path, const std::string &title, uint32_t sequence)
        : GameNetworkMessage("ChatCreateRoom"), m_isPublic(isPublic), m_isModerated(isModerated), m_reserved(), m_path(path), m_title(title), m_sequence(sequence) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatCreateRoom, "ChatCreateRoom")
    bool getIsPublic() const { return m_isPublic.get(); }
    bool getIsModerated() const { return m_isModerated.get(); }
    const std::string &getReserved() const { return m_reserved.get(); } // always empty in the capture (Core3 reads it as a u16 = 0)
    const std::string &getPath() const { return m_path.get(); }
    const std::string &getTitle() const { return m_title.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_isPublic);
        addVariable(m_isModerated);
        addVariable(m_reserved);
        addVariable(m_path);
        addVariable(m_title);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<bool> m_isPublic, m_isModerated;
    Archive::AutoVariable<std::string> m_reserved, m_path, m_title;
    Archive::AutoVariable<uint32_t> m_sequence;
};

class ChatEnterRoomById : public GameNetworkMessage
{
public:
    ChatEnterRoomById(uint32_t sequence, uint32_t roomId) : GameNetworkMessage("ChatEnterRoomById"), m_sequence(sequence), m_roomId(roomId) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatEnterRoomById, "ChatEnterRoomById")
    uint32_t getSequence() const { return m_sequence.get(); }
    uint32_t getRoomId() const { return m_roomId.get(); }

private:
    void init()
    {
        addVariable(m_sequence);
        addVariable(m_roomId);
    }
    Archive::AutoVariable<uint32_t> m_sequence, m_roomId;
};

class ChatQueryRoom : public GameNetworkMessage
{
public:
    ChatQueryRoom(uint32_t sequence, const std::string &path) : GameNetworkMessage("ChatQueryRoom"), m_sequence(sequence), m_path(path) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatQueryRoom, "ChatQueryRoom")
    uint32_t getSequence() const { return m_sequence.get(); }
    const std::string &getPath() const { return m_path.get(); }

private:
    void init()
    {
        addVariable(m_sequence);
        addVariable(m_path);
    }
    Archive::AutoVariable<uint32_t> m_sequence;
    Archive::AutoVariable<std::string> m_path;
};

class ChatRequestRoomList : public GameNetworkMessage
{
public:
    ChatRequestRoomList() : GameNetworkMessage("ChatRequestRoomList") {}
    explicit ChatRequestRoomList(Archive::ReadIterator &source) : GameNetworkMessage("ChatRequestRoomList") { unpack(source); }
};

class ChatOnCreateRoom : public GameNetworkMessage
{
public:
    ChatOnCreateRoom(uint32_t result, const ChatRoomData &room, uint32_t sequence)
        : GameNetworkMessage("ChatOnCreateRoom"), m_result(result), m_room(room), m_sequence(sequence) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatOnCreateRoom, "ChatOnCreateRoom")
    uint32_t getResult() const { return m_result.get(); }
    const ChatRoomData &getRoom() const { return m_room.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_room);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<uint32_t> m_result;
    Archive::AutoVariable<ChatRoomData> m_room;
    Archive::AutoVariable<uint32_t> m_sequence;
};

// ChatOnEnteredRoom / ChatOnDestroyRoom / ChatOnLeaveRoom share one layout (ChatAvatarId, result, roomId, sequence).
class ChatRoomEventMessage : public GameNetworkMessage
{
public:
    const ChatAvatarId &getAvatar() const { return m_avatar.get(); }
    uint32_t getResult() const { return m_result.get(); }
    uint32_t getRoomId() const { return m_roomId.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }

protected:
    ChatRoomEventMessage(const char *name, const ChatAvatarId &avatar, uint32_t result, uint32_t roomId, uint32_t sequence)
        : GameNetworkMessage(name), m_avatar(avatar), m_result(result), m_roomId(roomId), m_sequence(sequence) { init(); }
    ChatRoomEventMessage(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        init();
        unpack(source);
    }

private:
    void init()
    {
        addVariable(m_avatar);
        addVariable(m_result);
        addVariable(m_roomId);
        addVariable(m_sequence);
    }
    Archive::AutoVariable<ChatAvatarId> m_avatar;
    Archive::AutoVariable<uint32_t> m_result, m_roomId, m_sequence;
};
class ChatOnEnteredRoom : public ChatRoomEventMessage
{
public:
    ChatOnEnteredRoom(const ChatAvatarId &a, uint32_t result, uint32_t roomId, uint32_t seq) : ChatRoomEventMessage("ChatOnEnteredRoom", a, result, roomId, seq) {}
    explicit ChatOnEnteredRoom(Archive::ReadIterator &s) : ChatRoomEventMessage("ChatOnEnteredRoom", s) {}
};
class ChatOnDestroyRoom : public ChatRoomEventMessage
{
public:
    ChatOnDestroyRoom(const ChatAvatarId &a, uint32_t result, uint32_t roomId, uint32_t seq) : ChatRoomEventMessage("ChatOnDestroyRoom", a, result, roomId, seq) {}
    explicit ChatOnDestroyRoom(Archive::ReadIterator &s) : ChatRoomEventMessage("ChatOnDestroyRoom", s) {}
};
class ChatOnLeaveRoom : public ChatRoomEventMessage
{
public:
    ChatOnLeaveRoom(const ChatAvatarId &a, uint32_t result, uint32_t roomId, uint32_t seq) : ChatRoomEventMessage("ChatOnLeaveRoom", a, result, roomId, seq) {}
    explicit ChatOnLeaveRoom(Archive::ReadIterator &s) : ChatRoomEventMessage("ChatOnLeaveRoom", s) {}
};

class ChatRoomList : public GameNetworkMessage
{
public:
    explicit ChatRoomList(const std::vector<ChatRoomData> &rooms) : GameNetworkMessage("ChatRoomList"), m_rooms(rooms) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatRoomList, "ChatRoomList")
    const std::vector<ChatRoomData> &getRooms() const { return m_rooms.get(); }

private:
    void init() { addVariable(m_rooms); }
    Archive::AutoArray<ChatRoomData> m_rooms;
};

class ChatQueryRoomResults : public GameNetworkMessage
{
public:
    ChatQueryRoomResults(const std::vector<ChatAvatarId> &participants, const std::vector<ChatAvatarId> &invitees,
                         const std::vector<ChatAvatarId> &moderators, const std::vector<ChatAvatarId> &banned, uint32_t sequence, const ChatRoomData &room)
        : GameNetworkMessage("ChatQueryRoomResults"), m_participants(participants), m_invitees(invitees), m_moderators(moderators), m_banned(banned), m_sequence(sequence), m_room(room) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ChatQueryRoomResults, "ChatQueryRoomResults")
    const std::vector<ChatAvatarId> &getParticipants() const { return m_participants.get(); }
    const std::vector<ChatAvatarId> &getInvitees() const { return m_invitees.get(); }
    const std::vector<ChatAvatarId> &getModerators() const { return m_moderators.get(); }
    const std::vector<ChatAvatarId> &getBanned() const { return m_banned.get(); }
    uint32_t getSequence() const { return m_sequence.get(); }
    const ChatRoomData &getRoom() const { return m_room.get(); }

private:
    void init()
    {
        addVariable(m_participants);
        addVariable(m_invitees);
        addVariable(m_moderators);
        addVariable(m_banned);
        addVariable(m_sequence);
        addVariable(m_room);
    }
    Archive::AutoArray<ChatAvatarId> m_participants, m_invitees, m_moderators, m_banned;
    Archive::AutoVariable<uint32_t> m_sequence;
    Archive::AutoVariable<ChatRoomData> m_room;
};

// ChatOnGetFriendsList / ChatOnGetIgnoreList (no RTTI class; capture layout NetworkId + list of names, empty in the capture)
class ChatOnGetNameList : public GameNetworkMessage
{
public:
    int64_t getPlayerId() const { return m_playerId.get(); }
    const std::vector<ChatAvatarId> &getNames() const { return m_names.get(); }

protected:
    ChatOnGetNameList(const char *name, int64_t playerId, const std::vector<ChatAvatarId> &names) : GameNetworkMessage(name), m_playerId(playerId), m_names(names) { init(); }
    ChatOnGetNameList(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name)
    {
        init();
        unpack(source);
    }

private:
    void init()
    {
        addVariable(m_playerId);
        addVariable(m_names);
    }
    Archive::AutoVariable<int64_t> m_playerId;
    Archive::AutoArray<ChatAvatarId> m_names; // element layout inferred (only count 0 seen)
};
class ChatOnGetFriendsList : public ChatOnGetNameList
{
public:
    ChatOnGetFriendsList(int64_t id, const std::vector<ChatAvatarId> &n) : ChatOnGetNameList("ChatOnGetFriendsList", id, n) {}
    explicit ChatOnGetFriendsList(Archive::ReadIterator &s) : ChatOnGetNameList("ChatOnGetFriendsList", s) {}
};
class ChatOnGetIgnoreList : public ChatOnGetNameList
{
public:
    ChatOnGetIgnoreList(int64_t id, const std::vector<ChatAvatarId> &n) : ChatOnGetNameList("ChatOnGetIgnoreList", id, n) {}
    explicit ChatOnGetIgnoreList(Archive::ReadIterator &s) : ChatOnGetNameList("ChatOnGetIgnoreList", s) {}
};

// ---- misc request/response pairs observed after CmdSceneReady ----------------------------------------------------------
class ConnectPlayerMessage : public GenericValueTypeMessage<uint32_t>
{
public:
    explicit ConnectPlayerMessage(uint32_t stationId) : GenericValueTypeMessage<uint32_t>("ConnectPlayerMessage", stationId) {}
    explicit ConnectPlayerMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<uint32_t>("ConnectPlayerMessage", s) {}
};
class ConnectPlayerResponseMessage : public GenericValueTypeMessage<int32_t>
{
public:
    explicit ConnectPlayerResponseMessage(int32_t result) : GenericValueTypeMessage<int32_t>("ConnectPlayerResponseMessage", result) {}
    explicit ConnectPlayerResponseMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<int32_t>("ConnectPlayerResponseMessage", s) {}
};
class NewTicketActivityMessage : public GenericValueTypeMessage<uint32_t>
{
public:
    explicit NewTicketActivityMessage(uint32_t v) : GenericValueTypeMessage<uint32_t>("NewTicketActivityMessage", v) {}
    explicit NewTicketActivityMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<uint32_t>("NewTicketActivityMessage", s) {}
};
class RequestCategoriesMessage : public GenericValueTypeMessage<std::string>
{
public:
    explicit RequestCategoriesMessage(const std::string &language) : GenericValueTypeMessage<std::string>("RequestCategoriesMessage", language) {}
    explicit RequestCategoriesMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<std::string>("RequestCategoriesMessage", s) {}
};
class NewbieTutorialResponse : public GenericValueTypeMessage<std::string>
{
public:
    explicit NewbieTutorialResponse(const std::string &response) : GenericValueTypeMessage<std::string>("NewbieTutorialResponse", response) {}
    explicit NewbieTutorialResponse(Archive::ReadIterator &s) : GenericValueTypeMessage<std::string>("NewbieTutorialResponse", s) {}
};
class CommoditiesItemTypeListRequest : public GenericValueTypeMessage<std::string>
{
public:
    explicit CommoditiesItemTypeListRequest(const std::string &v) : GenericValueTypeMessage<std::string>("CommoditiesItemTypeListRequest", v) {}
    explicit CommoditiesItemTypeListRequest(Archive::ReadIterator &s) : GenericValueTypeMessage<std::string>("CommoditiesItemTypeListRequest", s) {}
};
class ChatServerStatus : public GenericValueTypeMessage<bool>
{
public:
    explicit ChatServerStatus(bool online) : GenericValueTypeMessage<bool>("ChatServerStatus", online) {}
    explicit ChatServerStatus(Archive::ReadIterator &s) : GenericValueTypeMessage<bool>("ChatServerStatus", s) {}
};

class NewTicketActivityResponseMessage : public GameNetworkMessage
{
public:
    NewTicketActivityResponseMessage(bool ok, uint32_t count) : GameNetworkMessage("NewTicketActivityResponseMessage"), m_ok(ok), m_count(count) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(NewTicketActivityResponseMessage, "NewTicketActivityResponseMessage")
    bool getOk() const { return m_ok.get(); }
    uint32_t getCount() const { return m_count.get(); }

private:
    void init()
    {
        addVariable(m_ok);
        addVariable(m_count);
    }
    Archive::AutoVariable<bool> m_ok;
    Archive::AutoVariable<uint32_t> m_count;
};

class RequestCategoriesResponseMessage : public GameNetworkMessage
{
public:
    RequestCategoriesResponseMessage(int32_t result, const RawTail &categories) : GameNetworkMessage("RequestCategoriesResponseMessage"), m_result(result), m_categories(categories) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(RequestCategoriesResponseMessage, "RequestCategoriesResponseMessage")
    int32_t getResult() const { return m_result.get(); }
    const RawTail &getCategories() const { return m_categories.get(); } // u32 count + elements (layout not recovered)

private:
    void init()
    {
        addVariable(m_result);
        addVariable(m_categories);
    }
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoVariable<RawTail> m_categories;
};

class CommoditiesItemTypeListResponse : public GameNetworkMessage
{
public:
    CommoditiesItemTypeListResponse(const std::string &version, const RawTail &entries) : GameNetworkMessage("CommoditiesItemTypeListResponse"), m_version(version), m_entries(entries) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(CommoditiesItemTypeListResponse, "CommoditiesItemTypeListResponse")
    const std::string &getVersion() const { return m_version.get(); }
    const RawTail &getEntries() const { return m_entries.get(); } // u32 count + elements (layout not recovered)

private:
    void init()
    {
        addVariable(m_version);
        addVariable(m_entries);
    }
    Archive::AutoVariable<std::string> m_version;
    Archive::AutoVariable<RawTail> m_entries;
};

class FactionRequestMessage : public GameNetworkMessage
{
public:
    FactionRequestMessage() : GameNetworkMessage("FactionRequestMessage") {}
    explicit FactionRequestMessage(Archive::ReadIterator &source) : GameNetworkMessage("FactionRequestMessage") { unpack(source); }
};
class StomachRequestMessage : public GameNetworkMessage
{
public:
    StomachRequestMessage() : GameNetworkMessage("StomachRequestMessage") {}
    explicit StomachRequestMessage(Archive::ReadIterator &source) : GameNetworkMessage("StomachRequestMessage") { unpack(source); }
};
class PlayerMoneyRequest : public GameNetworkMessage
{
public:
    PlayerMoneyRequest() : GameNetworkMessage("PlayerMoneyRequest") {}
    explicit PlayerMoneyRequest(Archive::ReadIterator &source) : GameNetworkMessage("PlayerMoneyRequest") { unpack(source); }
};

class FactionResponseMessage : public GameNetworkMessage
{
public:
    FactionResponseMessage(const std::string &faction, int32_t a, int32_t b, int32_t c, const std::vector<std::string> &names, const std::vector<float> &values)
        : GameNetworkMessage("FactionResponseMessage"), m_faction(faction), m_a(a), m_b(b), m_c(c), m_names(names), m_values(values) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(FactionResponseMessage, "FactionResponseMessage")
    const std::string &getFaction() const { return m_faction.get(); }
    int32_t getStanding0() const { return m_a.get(); }
    int32_t getStanding1() const { return m_b.get(); }
    int32_t getStanding2() const { return m_c.get(); }
    const std::vector<std::string> &getNames() const { return m_names.get(); }
    const std::vector<float> &getValues() const { return m_values.get(); }

private:
    void init()
    {
        addVariable(m_faction);
        addVariable(m_a);
        addVariable(m_b);
        addVariable(m_c);
        addVariable(m_names);
        addVariable(m_values);
    }
    Archive::AutoVariable<std::string> m_faction;
    Archive::AutoVariable<int32_t> m_a, m_b, m_c;
    Archive::AutoArray<std::string> m_names;
    Archive::AutoArray<float> m_values;
};

class PlayerMoneyResponse : public GameNetworkMessage
{
public:
    PlayerMoneyResponse(int32_t bank, int32_t cash) : GameNetworkMessage("PlayerMoneyResponse"), m_bank(bank), m_cash(cash) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(PlayerMoneyResponse, "PlayerMoneyResponse")
    int32_t getBank() const { return m_bank.get(); }
    int32_t getCash() const { return m_cash.get(); }

private:
    void init()
    {
        addVariable(m_bank);
        addVariable(m_cash);
    }
    Archive::AutoVariable<int32_t> m_bank, m_cash;
};

class GuildRequestMessage : public GenericValueTypeMessage<int64_t>
{
public:
    explicit GuildRequestMessage(int64_t id) : GenericValueTypeMessage<int64_t>("GuildRequestMessage", id) {}
    explicit GuildRequestMessage(Archive::ReadIterator &s) : GenericValueTypeMessage<int64_t>("GuildRequestMessage", s) {}
};
class GuildResponseMessage : public GameNetworkMessage
{
public:
    GuildResponseMessage(int64_t id, const std::string &guildName, const std::string &guildAbbrev)
        : GameNetworkMessage("GuildResponseMessage"), m_id(id), m_name(guildName), m_abbrev(guildAbbrev) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(GuildResponseMessage, "GuildResponseMessage")
    int64_t getId() const { return m_id.get(); }
    const std::string &getName() const { return m_name.get(); }
    const std::string &getAbbrev() const { return m_abbrev.get(); }

private:
    void init()
    {
        addVariable(m_id);
        addVariable(m_name);
        addVariable(m_abbrev);
    }
    Archive::AutoVariable<int64_t> m_id;
    Archive::AutoVariable<std::string> m_name, m_abbrev;
};

class CharacterSheetResponseMessage : public GameNetworkMessage
{
public:
    CharacterSheetResponseMessage()
        : GameNetworkMessage("CharacterSheetResponseMessage") { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(CharacterSheetResponseMessage, "CharacterSheetResponseMessage")
    int32_t spacer0() const { return m_spacer0.get(); }
    int32_t spacer1() const { return m_spacer1.get(); }
    const NetworkVector &bindLocation() const { return m_bind.get(); }
    const std::string &bindPlanet() const { return m_bindPlanet.get(); }
    const NetworkVector &bankLocation() const { return m_bank.get(); }
    const std::string &bankPlanet() const { return m_bankPlanet.get(); }
    const NetworkVector &homeLocation() const { return m_home.get(); }
    const std::string &homePlanet() const { return m_homePlanet.get(); }
    const std::u16string &spouse() const { return m_spouse.get(); }
    int32_t lotsRemaining() const { return m_lots.get(); }
    int32_t factionCrc() const { return m_faction.get(); }
    int32_t factionStatus() const { return m_status.get(); }

private:
    void init()
    {
        addVariable(m_spacer0);
        addVariable(m_spacer1);
        addVariable(m_bind);
        addVariable(m_bindPlanet);
        addVariable(m_bank);
        addVariable(m_bankPlanet);
        addVariable(m_home);
        addVariable(m_homePlanet);
        addVariable(m_spouse);
        addVariable(m_lots);
        addVariable(m_faction);
        addVariable(m_status);
    }
    Archive::AutoVariable<int32_t> m_spacer0, m_spacer1;
    Archive::AutoVariable<NetworkVector> m_bind, m_bank, m_home;
    Archive::AutoVariable<std::string> m_bindPlanet, m_bankPlanet, m_homePlanet;
    Archive::AutoVariable<std::u16string> m_spouse;
    Archive::AutoVariable<int32_t> m_lots, m_faction, m_status;
};

class BadgesResponseMessage : public GameNetworkMessage
{
public:
    BadgesResponseMessage(int64_t playerId, const std::vector<uint32_t> &bitmasks) : GameNetworkMessage("BadgesResponseMessage"), m_playerId(playerId), m_bitmasks(bitmasks) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(BadgesResponseMessage, "BadgesResponseMessage")
    int64_t getPlayerId() const { return m_playerId.get(); }
    const std::vector<uint32_t> &getBitmasks() const { return m_bitmasks.get(); }

private:
    void init()
    {
        addVariable(m_playerId);
        addVariable(m_bitmasks);
    }
    Archive::AutoVariable<int64_t> m_playerId;
    Archive::AutoArray<uint32_t> m_bitmasks;
};

// c2s: radial menu pick. The name string is "ObjectMenuSelectMessage::MESSAGE_TYPE" in the exe (verified by the capture).
class ObjectMenuSelectMessage : public GameNetworkMessage
{
public:
    ObjectMenuSelectMessage(int64_t objectId, uint8_t selection) : GameNetworkMessage("ObjectMenuSelectMessage::MESSAGE_TYPE"), m_objectId(objectId), m_selection(selection) { init(); }
    SWG_GAMEMSG_UNPACK_CTOR(ObjectMenuSelectMessage, "ObjectMenuSelectMessage::MESSAGE_TYPE")
    int64_t getObjectId() const { return m_objectId.get(); }
    uint8_t getSelection() const { return m_selection.get(); }

private:
    void init()
    {
        addVariable(m_objectId);
        addVariable(m_selection);
    }
    Archive::AutoVariable<int64_t> m_objectId;
    Archive::AutoVariable<uint8_t> m_selection;
};

#endif
