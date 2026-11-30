// ObjControllerMessages.cpp -- see ObjControllerMessages.h.
#include "ObjControllerMessages.h"

#include "Crc.h"
#include "ControllerPayloads.h"

#include <cctype>
#include <cstring>
#include <string>

// ---- payloads ------------------------------------------------------------------------------------------------------
void DataTransformData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, counter);
    put(target, transform);
    Archive::put(target, speed);
}
void DataTransformData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, counter);
    get(source, transform);
    Archive::get(source, speed);
}

void DataTransformWithParentData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, counter);
    Archive::put(target, cellId);
    put(target, transform);
    Archive::put(target, speed);
}
void DataTransformWithParentData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, counter);
    Archive::get(source, cellId);
    get(source, transform);
    Archive::get(source, speed);
}

void CommandQueueEnqueueData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, sequence);
    Archive::put(t, commandHash);
    Archive::put(t, target);
    Archive::put(t, params);
}
void CommandQueueEnqueueData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, sequence);
    Archive::get(s, commandHash);
    Archive::get(s, target);
    Archive::get(s, params);
}

void ObjectMenuData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, target);
    Archive::put(t, requestor);
    Archive::put(t, static_cast<uint32_t>(entries.size()));
    for (const RadialMenuEntry &e : entries)
    {
        Archive::put(t, e.id);
        Archive::put(t, e.parent);
        Archive::put(t, e.radialType);
        Archive::put(t, e.flags);
        Archive::put(t, e.label);
    }
    Archive::put(t, sequence);
}
void ObjectMenuData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, target);
    Archive::get(s, requestor);
    uint32_t count = 0;
    Archive::get(s, count);
    if (count > s.getSize())
        throw Archive::ReadException("ObjectMenuData - entry count exceeds stream");
    entries.assign(count, RadialMenuEntry());
    for (RadialMenuEntry &e : entries)
    {
        Archive::get(s, e.id);
        Archive::get(s, e.parent);
        Archive::get(s, e.radialType);
        Archive::get(s, e.flags);
        Archive::get(s, e.label);
    }
    Archive::get(s, sequence);
}

void WeaponRangesData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, weapon);
    Archive::put(t, idealRange);
    Archive::put(t, maxRange);
    Archive::put(t, pointBlankAccuracy);
    Archive::put(t, idealAccuracy);
    Archive::put(t, maxRangeAccuracy);
}
void WeaponRangesData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, weapon);
    Archive::get(s, idealRange);
    Archive::get(s, maxRange);
    Archive::get(s, pointBlankAccuracy);
    Archive::get(s, idealAccuracy);
    Archive::get(s, maxRangeAccuracy);
}

void ShowFlyTextData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, target);
    Archive::put(t, file);
    Archive::put(t, spacer);
    Archive::put(t, text);
    Archive::put(t, scale);
    Archive::put(t, r);
    Archive::put(t, g);
    Archive::put(t, b);
    Archive::put(t, flags);
}
void ShowFlyTextData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, target);
    Archive::get(s, file);
    Archive::get(s, spacer);
    Archive::get(s, text);
    Archive::get(s, scale);
    Archive::get(s, r);
    Archive::get(s, g);
    Archive::get(s, b);
    Archive::get(s, flags);
}

void EmoteData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, sender);
    Archive::put(t, emoteTarget);
    Archive::put(t, emoteId);
    Archive::put(t, flags);
}
void EmoteData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, sender);
    Archive::get(s, emoteTarget);
    Archive::get(s, emoteId);
    Archive::get(s, flags);
}

void SpatialChatData::pack(Archive::ByteStream &t) const
{
    Archive::put(t, sender);
    Archive::put(t, chatTarget);
    Archive::put(t, message);
    Archive::put(t, volume);
    Archive::put(t, chatType);
    Archive::put(t, mood);
    Archive::put(t, flags);
    Archive::put(t, language);
    Archive::put(t, outOfBand);
    Archive::put(t, secondText);
    if (!trailer.empty())
        t.put(trailer.data(), trailer.size());
}
void SpatialChatData::unpack(Archive::ReadIterator &s)
{
    Archive::get(s, sender);
    Archive::get(s, chatTarget);
    Archive::get(s, message);
    Archive::get(s, volume);
    Archive::get(s, chatType);
    Archive::get(s, mood);
    Archive::get(s, flags);
    Archive::get(s, language);
    Archive::get(s, outOfBand);
    Archive::get(s, secondText);
    const size_t rest = s.getSize(); // the payload is the last thing in the message: keep what the original's unpack leaves unread
    trailer.assign(s.getBuffer(), s.getBuffer() + rest);
    s.advance(rest);
}

// factory (ControllerMessageFactory::unpack) -
namespace
{
    template <typename T>
    std::unique_ptr<ControllerMessageData> make(Archive::ReadIterator &source)
    {
        std::unique_ptr<T> d(new T());
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
}

std::unique_ptr<ControllerMessageData> unpackControllerData(int32_t id, Archive::ReadIterator &source)
{
    using namespace ControllerMessageId;
    switch (id)
    {
    case DataTransform: return make<DataTransformData>(source);
    case DataTransformWithParent: return make<DataTransformWithParentData>(source);
    case CommandQueueEnqueue: return make<CommandQueueEnqueueData>(source);
    case TargetUpdate: return make<TargetUpdateData>(source);
    case TeleportAck: return make<TeleportAckData>(source);
    case ObjectMenuRequest:
    case ObjectMenuResponse:
    {
        std::unique_ptr<ObjectMenuData> d(new ObjectMenuData(id));
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    case WeaponRanges: return make<WeaponRangesData>(source);
    case ShowFlyText: return make<ShowFlyTextData>(source);
    case RemoveBuff: return make<RemoveBuffData>(source);
    case Animation: return make<AnimationData>(source);
    case Emote: return make<EmoteData>(source);
    case SpatialChat: return make<SpatialChatData>(source);
    case Posture: return make<PostureData>(source);
    case Biography: return make<BiographyData>(source);
    default:
        // every other registered id (b05-messages-objcontroller-payloads); unregistered ids come back as UnknownControllerData
        return unpackExtendedControllerData(id, source);
    }
}

const char *controllerMessageName(int32_t id)
{
    using namespace ControllerMessageId;
    switch (id)
    {
    case DataTransform: return "DataTransform";
    case DataTransformWithParent: return "DataTransformWithParent";
    case CommandQueueEnqueue: return "CommandQueueEnqueue";
    case TargetUpdate: return "TargetUpdate";
    case TeleportAck: return "TeleportAck";
    case ObjectMenuRequest: return "ObjectMenuRequest";
    case ObjectMenuResponse: return "ObjectMenuResponse";
    case WeaponRanges: return "WeaponRanges";
    case ShowFlyText: return "ShowFlyText";
    case RemoveBuff: return "RemoveBuff";
    case Animation: return "Animation";
    case Emote: return "Emote";
    case SpatialChat: return "SpatialChat";
    case Posture: return "Posture";
    case Biography: return "Biography";
    default: return extendedControllerMessageName(id);
    }
}

// ---- ObjControllerMessage ---------------------------------------------------------------------------------------------
ObjControllerMessage::ObjControllerMessage(uint32_t flags, int64_t actorId, std::shared_ptr<ControllerMessageData> data, uint32_t valueBits)
    : GameNetworkMessage("ObjControllerMessage"), m_flags(flags), m_message(data ? data->getMessageId() : 0), m_actor(actorId), m_value(valueBits), m_data(std::move(data))
{
    init();
}

ObjControllerMessage::ObjControllerMessage(Archive::ReadIterator &source) : GameNetworkMessage("ObjControllerMessage")
{
    init();
    unpack(source);
}

void ObjControllerMessage::init()
{
    addVariable(m_flags);
    addVariable(m_message);
    addVariable(m_actor);
    addVariable(m_value);
}

void ObjControllerMessage::pack(Archive::ByteStream &target) const
{
    GameNetworkMessage::pack(target);
    if (m_data)
        m_data->pack(target);
}

void ObjControllerMessage::unpack(Archive::ReadIterator &source)
{
    GameNetworkMessage::unpack(source);
    m_data = unpackControllerData(m_message.get(), source);
}

float ObjControllerMessage::getValue() const
{
    const uint32_t bits = m_value.get();
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

uint32_t commandHash(const char *lowerCaseName)
{
    std::string s(lowerCaseName);
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return Crc::calculate(s.c_str());
}

// ---- builders -----------------------------------------------------------------------------------------------------------
std::unique_ptr<ObjControllerMessage> makeDataTransformMessage(int64_t playerId, uint32_t syncStamp, uint32_t counter, const NetTransform &t, float speed, uint32_t flags)
{
    std::shared_ptr<ControllerMessageData> d(new DataTransformData(counter, t, speed));
    return std::unique_ptr<ObjControllerMessage>(new ObjControllerMessage(flags, playerId, d, syncStamp));
}

std::unique_ptr<ObjControllerMessage> makeCommandMessage(int64_t playerId, uint32_t sequence, const char *lowerCaseName, int64_t target, const std::u16string &params)
{
    std::shared_ptr<ControllerMessageData> d(new CommandQueueEnqueueData(sequence, commandHash(lowerCaseName), target, params));
    return std::unique_ptr<ObjControllerMessage>(new ObjControllerMessage(0x23, playerId, d, 0));
}

std::unique_ptr<ObjControllerMessage> makeSpatialChatMessage(int64_t playerId, uint32_t sequence, const std::u16string &text, uint32_t chatType, uint32_t mood, uint32_t chatFlags, uint32_t language, int64_t target)
{
    const std::string head = std::to_string(static_cast<unsigned long long>(target)) + " " + std::to_string(chatType) + " " +
                             std::to_string(mood) + " " + std::to_string(chatFlags) + " " + std::to_string(language) + " ";
    std::u16string params(head.begin(), head.end());
    params += text;
    return makeCommandMessage(playerId, sequence, "spatialchatinternal", 0, params);
}

std::unique_ptr<ObjControllerMessage> makeObjectMenuRequestMessage(int64_t playerId, int64_t target, const std::vector<RadialMenuEntry> &entries, uint8_t sequence)
{
    std::shared_ptr<ObjectMenuData> d(new ObjectMenuData(ControllerMessageId::ObjectMenuRequest));
    d->target = target;
    d->requestor = playerId;
    d->entries = entries;
    d->sequence = sequence;
    return std::unique_ptr<ObjControllerMessage>(new ObjControllerMessage(0x23, playerId, d, 0));
}
