// ObjControllerMessages.h -- ObjControllerMessage and the controller ("MessageQueue") payloads it carries.
//
// Payload layouts, by controller message id:
//   0x0071 DataTransform: u32 counter, Transform (4 x f32 quaternion x,y,z,w; 3 x f32 position), f32 speed
//   0x00F1 DataTransformWithParent: u32 counter, NetworkId cell, Transform, f32 speed
//   0x0116 CommandQueueEnqueue: u32 sequence, u32 commandHash, NetworkId target, Unicode params
//   0x0126 TargetUpdate (and 0x114, 0x11C, 0x127, 0x142, 0x153, 0xE5-0xE9): NetworkId
//   0x013F TeleportAck: u32 sequence
//   0x0146 ObjectMenuRequest / 0x0147 ObjectMenuResponse (one layout): NetworkId target, NetworkId requestor,
//                                    u32 count + {u8 id, u8 parent, u8 radialType, u8 flags, Unicode label}*, u8 sequence
//   0x0140 WeaponRanges: NetworkId weapon, then five 4-byte values (f32 idealRange, f32 maxRange,
//                                    i32 pointBlank/ideal/maxRange accuracy)
//   0x01BD ShowFlyText: NetworkId, std::string file, u32, std::string text, f32 scale, u8 r,g,b, u8 flags
//   0x022A RemoveBuff: u32 buffCrc
//   0x00F2 Animation (0x139 and 0x13A use the same layout): std::string animation
//   0x012E Emote: NetworkId, NetworkId, u32 emote, u8 flags
//   0x00F4 SpatialChat (0x00F3 uses the same layout): NetworkId sender, NetworkId chatTarget, Unicode message, u16 volume,
//                                    u16 chatType, u16 mood, u8 flags, u8 language, Unicode outOfBand, Unicode second
//   0x0131 Posture: u8 posture, bool isClientImmediate
//   0x01DB Biography (0x3E8 and 0x3F7 use the same layout): NetworkId, Unicode text
// Every other registered id (the rest of the 139) is built by unpackExtendedControllerData(), declared in
// src/shared/network/messages/controller/ControllerPayloads.h.  Only ids that are not registered at all (the original
// fatals: "received a message %d which had no registered unpack function") come back as UnknownControllerData (raw bytes).
#ifndef SWG_NETWORKMESSAGES_OBJCONTROLLERMESSAGES_H
#define SWG_NETWORKMESSAGES_OBJCONTROLLERMESSAGES_H

#include "GameMessageTypes.h"

#include <memory>

namespace ControllerMessageId
{
    enum : int32_t
    {
        DataTransform = 0x71,
        DataTransformWithParent = 0xF1,
        Animation = 0xF2,
        SpatialChat = 0xF4,
        CommandQueueEnqueue = 0x116,
        CommandQueueRemove = 0x117,
        Emote = 0x12E,
        Posture = 0x131,
        TeleportAck = 0x13F,
        WeaponRanges = 0x140,
        ObjectMenuRequest = 0x146,
        TargetUpdate = 0x126,
        ObjectMenuResponse = 0x147,
        ShowFlyText = 0x1BD,
        Biography = 0x1DB,
        RemoveBuff = 0x22A,
    };
}

class ControllerMessageData
{
public:
    virtual ~ControllerMessageData() {}
    virtual int32_t getMessageId() const = 0;
    virtual const char *getName() const = 0;
    virtual void pack(Archive::ByteStream &target) const = 0;
    virtual bool isKnown() const { return true; }
};

// Factory (ControllerMessageFactory::unpack). Unknown ids are returned as UnknownControllerData holding all
// remaining bytes of the message.
std::unique_ptr<ControllerMessageData> unpackControllerData(int32_t messageId, Archive::ReadIterator &source);
const char *controllerMessageName(int32_t messageId); // "" when not one of ours

class UnknownControllerData : public ControllerMessageData
{
public:
    UnknownControllerData(int32_t id, std::vector<uint8_t> bytes) : id(id), bytes(std::move(bytes)) {}
    int32_t getMessageId() const override { return id; }
    const char *getName() const override { return "Unknown"; }
    void pack(Archive::ByteStream &target) const override { if (!bytes.empty()) target.put(bytes.data(), bytes.size()); }
    bool isKnown() const override { return false; }
    int32_t id;
    std::vector<uint8_t> bytes;
};

class DataTransformData : public ControllerMessageData
{
public:
    DataTransformData() = default;
    DataTransformData(uint32_t counter, const NetTransform &t, float speed) : counter(counter), transform(t), speed(speed) {}
    int32_t getMessageId() const override { return ControllerMessageId::DataTransform; }
    const char *getName() const override { return "DataTransform"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    uint32_t counter = 0; // movement sequence number, +1 per update the client sends
    NetTransform transform;
    float speed = 0;
};

class DataTransformWithParentData : public ControllerMessageData
{
public:
    DataTransformWithParentData() = default;
    DataTransformWithParentData(uint32_t counter, int64_t cellId, const NetTransform &t, float speed) : counter(counter), cellId(cellId), transform(t), speed(speed) {}
    int32_t getMessageId() const override { return ControllerMessageId::DataTransformWithParent; }
    const char *getName() const override { return "DataTransformWithParent"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    uint32_t counter = 0;
    int64_t cellId = 0;
    NetTransform transform; // position is cell-local
    float speed = 0;
};

class CommandQueueEnqueueData : public ControllerMessageData
{
public:
    CommandQueueEnqueueData() = default;
    CommandQueueEnqueueData(uint32_t sequence, uint32_t commandHash, int64_t target, const std::u16string &params) : sequence(sequence), commandHash(commandHash), target(target), params(params) {}
    int32_t getMessageId() const override { return ControllerMessageId::CommandQueueEnqueue; }
    const char *getName() const override { return "CommandQueueEnqueue"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    uint32_t sequence = 0;
    uint32_t commandHash = 0; // Crc::calculate(lower-case command name), e.g. "spatialchatinternal" = 0x7C8D63D4
    int64_t target = 0;
    std::u16string params;
};

class TargetUpdateData : public ControllerMessageData
{
public:
    TargetUpdateData() = default;
    explicit TargetUpdateData(int64_t target) : target(target) {}
    int32_t getMessageId() const override { return ControllerMessageId::TargetUpdate; }
    const char *getName() const override { return "TargetUpdate"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, target); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, target); }
    int64_t target = 0;
};

class TeleportAckData : public ControllerMessageData
{
public:
    TeleportAckData() = default;
    explicit TeleportAckData(uint32_t sequence) : sequence(sequence) {}
    int32_t getMessageId() const override { return ControllerMessageId::TeleportAck; }
    const char *getName() const override { return "TeleportAck"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, sequence); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, sequence); }
    uint32_t sequence = 0;
};

struct RadialMenuEntry
{
    uint8_t id = 0, parent = 0, radialType = 0, flags = 0;
    std::u16string label;
};
class ObjectMenuData : public ControllerMessageData // 0x146 request / 0x147 response
{
public:
    ObjectMenuData(int32_t messageId = ControllerMessageId::ObjectMenuRequest) : messageId(messageId) {}
    int32_t getMessageId() const override { return messageId; }
    const char *getName() const override { return messageId == ControllerMessageId::ObjectMenuRequest ? "ObjectMenuRequest" : "ObjectMenuResponse"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int32_t messageId;
    int64_t target = 0;
    int64_t requestor = 0;
    std::vector<RadialMenuEntry> entries;
    uint8_t sequence = 0;
};

class WeaponRangesData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::WeaponRanges; }
    const char *getName() const override { return "WeaponRanges"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int64_t weapon = 0;
    float idealRange = 0, maxRange = 0;
    int32_t pointBlankAccuracy = 0, idealAccuracy = 0, maxRangeAccuracy = 0;
};

class ShowFlyTextData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::ShowFlyText; }
    const char *getName() const override { return "ShowFlyText"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int64_t target = 0;
    std::string file;
    uint32_t spacer = 0;
    std::string text;
    float scale = 1;
    uint8_t r = 255, g = 255, b = 255, flags = 0;
};

class RemoveBuffData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::RemoveBuff; }
    const char *getName() const override { return "RemoveBuff"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, buffCrc); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, buffCrc); }
    uint32_t buffCrc = 0;
};

class AnimationData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::Animation; }
    const char *getName() const override { return "Animation"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, animation); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, animation); }
    std::string animation;
};

class EmoteData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::Emote; }
    const char *getName() const override { return "Emote"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int64_t sender = 0, emoteTarget = 0;
    uint32_t emoteId = 0;
    uint8_t flags = 0;
};

class SpatialChatData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::SpatialChat; }
    const char *getName() const override { return "SpatialChat"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int64_t sender = 0, chatTarget = 0;
    std::u16string message;
    uint16_t volume = 0, chatType = 0, mood = 0;
    uint8_t flags = 0, language = 0;
    // The original packs/unpacks (MessageQueueSpatialChat; differential test in
    // tests/controllerPayloads) two more Unicode::Strings here: the out-of-band text and a second string. Core3 sends 16 bytes
    // (NetworkId + 2 x u32 of zeros) in the same place, which the original leaves partly unread; the bytes after the two strings
    // are kept verbatim in `trailer` so captured messages re-pack byte for byte.
    std::u16string outOfBand, secondText;
    std::vector<uint8_t> trailer;
};

class PostureData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::Posture; }
    const char *getName() const override { return "Posture"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, posture); Archive::put(t, isClientImmediate); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, posture); Archive::get(s, isClientImmediate); }
    uint8_t posture = 0;
    bool isClientImmediate = false;
};

class BiographyData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return ControllerMessageId::Biography; }
    const char *getName() const override { return "Biography"; }
    void pack(Archive::ByteStream &t) const override { Archive::put(t, owner); Archive::put(t, text); }
    void unpack(Archive::ReadIterator &s) { Archive::get(s, owner); Archive::get(s, text); }
    int64_t owner = 0;
    std::u16string text;
};

// ---- the message -------------------------------------------------------------------------------------------------------
class ObjControllerMessage : public GameNetworkMessage
{
public:
    // flags: 0x0B/0x1B server style, 0x21 unreliable client transform, 0x23 reliable client command (see header comment)
    ObjControllerMessage(uint32_t flags, int64_t actorId, std::shared_ptr<ControllerMessageData> data, uint32_t valueBits = 0);
    explicit ObjControllerMessage(Archive::ReadIterator &source);

    void pack(Archive::ByteStream &target) const override;
    using GameNetworkMessage::pack;
    void unpack(Archive::ReadIterator &source) override;

    uint32_t getFlags() const { return m_flags.get(); }
    int32_t getMessageId() const { return m_message.get(); }
    int64_t getActorId() const { return m_actor.get(); }
    uint32_t getValueBits() const { return m_value.get(); }
    float getValue() const;
    const ControllerMessageData *getData() const { return m_data.get(); }
    // the controller queue data (MessageQueueWirePayload) shares the unpacked payload instead of copying it
    std::shared_ptr<const ControllerMessageData> getSharedData() const { return m_data; }
    template <typename T>
    const T *dataAs() const { return dynamic_cast<const T *>(m_data.get()); }

private:
    void init();
    Archive::AutoVariable<uint32_t> m_flags;
    Archive::AutoVariable<int32_t> m_message;
    Archive::AutoVariable<int64_t> m_actor;
    Archive::AutoVariable<uint32_t> m_value;
    std::shared_ptr<ControllerMessageData> m_data;
};

// Command hash helper: Crc::calculate of the lower-case command name (CommandQueueEnqueue.commandHash).
uint32_t commandHash(const char *lowerCaseName);

// Client-side builders (the original client's sends).
// flags 0x21 = unreliable (210 of 231 captured transforms), 0x23 = the same message sent reliably (21: start/stop of movement --
// capture); bit 0x02 is the "reliable" bit, which the sender must honour when it hands the message to the connection.
std::unique_ptr<ObjControllerMessage> makeDataTransformMessage(int64_t playerId, uint32_t syncStamp, uint32_t counter, const NetTransform &t, float speed, uint32_t flags = 0x21);
// params string = "<targetId> <chatType> <mood> <chatFlags> <language> <text>" (capture: "0 0 0 0 1 test 123"; Core3
// ChatManager::handleSpatialChatInternalMessage tokenises the same fields), sent as the command "spatialchatinternal".
std::unique_ptr<ObjControllerMessage> makeSpatialChatMessage(int64_t playerId, uint32_t sequence, const std::u16string &text, uint32_t chatType = 0, uint32_t mood = 0, uint32_t chatFlags = 0, uint32_t language = 1, int64_t target = 0);
std::unique_ptr<ObjControllerMessage> makeObjectMenuRequestMessage(int64_t playerId, int64_t target, const std::vector<RadialMenuEntry> &entries, uint8_t sequence);
std::unique_ptr<ObjControllerMessage> makeCommandMessage(int64_t playerId, uint32_t sequence, const char *lowerCaseName, int64_t target, const std::u16string &params);

#endif
