// WorldControllerMessages.cpp -- see WorldControllerMessages.h.
#include "WorldControllerMessages.h"

namespace
{
    // The std::map<std::string, T> walks of the original (RB-tree in-order = ascending key order).
    template <typename T>
    void putMap(Archive::ByteStream &target, const std::map<std::string, T> &m)
    {
        Archive::put(target, static_cast<int32_t>(m.size()));
        for (typename std::map<std::string, T>::const_iterator it = m.begin(); it != m.end(); ++it)
        {
            Archive::put(target, it->first);
            Archive::put(target, it->second);
        }
    }
    template <typename T>
    void getMap(Archive::ReadIterator &source, std::map<std::string, T> &m)
    {
        int32_t count = 0;
        Archive::get(source, count);
        m.clear();
        for (int32_t i = 0; i < count; ++i) // `for (i = 0; i < count; ++i)` -- a negative count reads nothing
        {
            std::string key;
            T value = T();
            Archive::get(source, key);
            Archive::get(source, value);
            m[key] = value; // map[key] = value, later duplicates win
        }
    }
}

namespace WorldControllerPayload
{

// ---- ImageDesignChange ---------------------------------------------------------------------------------------------------
// pack
void ImageDesignChangeData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, designerId);
    Archive::put(target, recipientId);
    Archive::put(target, terminalId);
    Archive::put(target, newHairSet);
    Archive::put(target, newHairAsset);
    Archive::put(target, hairCustomizationData);
    Archive::put(target, designType);
    Archive::put(target, startingTime);
    Archive::put(target, designerRequiredCredits);
    Archive::put(target, recipientPaidCredits);
    Archive::put(target, accepted);
    Archive::put(target, origin);
    Archive::put(target, unknownFlag);
    Archive::put(target, bodySkillMod);
    Archive::put(target, faceSkillMod);
    Archive::put(target, markingsSkillMod);
    Archive::put(target, hairSkillMod);
    putMap(target, morphParameterChanges);
    putMap(target, indexParameterChanges);
    Archive::put(target, holoEmote);
}

// unpack
void ImageDesignChangeData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, designerId);
    Archive::get(source, recipientId);
    Archive::get(source, terminalId);
    Archive::get(source, newHairSet);
    Archive::get(source, newHairAsset);
    Archive::get(source, hairCustomizationData);
    Archive::get(source, designType);
    Archive::get(source, startingTime);
    Archive::get(source, designerRequiredCredits);
    Archive::get(source, recipientPaidCredits);
    Archive::get(source, accepted);
    Archive::get(source, origin);
    Archive::get(source, unknownFlag);
    Archive::get(source, bodySkillMod);
    Archive::get(source, faceSkillMod);
    Archive::get(source, markingsSkillMod);
    Archive::get(source, hairSkillMod);
    getMap(source, morphParameterChanges);
    getMap(source, indexParameterChanges);
    Archive::get(source, holoEmote);
}

// ---- ImageDesignStart ----------------------------------------------------------------------------------------------------
// pack / unpack
void ImageDesignStartData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, designerId);
    Archive::put(target, recipientId);
    Archive::put(target, terminalId);
    Archive::put(target, currentHoloEmote);
}
void ImageDesignStartData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, designerId);
    Archive::get(source, recipientId);
    Archive::get(source, terminalId);
    Archive::get(source, currentHoloEmote);
}

// ---- quest task timer / counter -------------------------------------------------------------------------------------------
// pack / unpack
void QuestTaskTimerData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, questName);
    Archive::put(target, taskId);
    Archive::put(target, sourceName);
    Archive::put(target, timerLength);
}
void QuestTaskTimerData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, questName);
    Archive::get(source, taskId);
    Archive::get(source, sourceName);
    Archive::get(source, timerLength);
}

// pack / unpack
void QuestTaskCounterData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, questName);
    Archive::put(target, taskId);
    Archive::put(target, sourceName);
    Archive::put(target, counterValue);
    Archive::put(target, counterMax);
}
void QuestTaskCounterData::unpack(Archive::ReadIterator &source)
{
    Archive::get(source, questName);
    Archive::get(source, taskId);
    Archive::get(source, sourceName);
    Archive::get(source, counterValue);
    Archive::get(source, counterMax);
}

// ---- droid command programming --------------------------------------------------------------------------------------------
// pack / unpack
void DroidCommandProgrammingData::pack(Archive::ByteStream &target) const
{
    Archive::put(target, static_cast<int32_t>(commands.size()));
    for (size_t i = 0; i < commands.size(); ++i)
        Archive::put(target, commands[i]);
    Archive::put(target, static_cast<int32_t>(chipsToAdd.size()));
    for (size_t i = 0; i < chipsToAdd.size(); ++i)
        Archive::put(target, chipsToAdd[i]);
    Archive::put(target, static_cast<int32_t>(chipsToRemove.size()));
    for (size_t i = 0; i < chipsToRemove.size(); ++i)
        Archive::put(target, chipsToRemove[i]);
    Archive::put(target, droidControlDevice);
}
void DroidCommandProgrammingData::unpack(Archive::ReadIterator &source)
{
    int32_t count = 0;
    Archive::get(source, count);
    commands.clear();
    for (int32_t i = 0; i < count; ++i)
    {
        std::string s;
        Archive::get(source, s);
        commands.push_back(s);
    }
    chipsToAdd.clear();
    Archive::get(source, count);
    for (int32_t i = 0; i < count; ++i)
    {
        int64_t id = 0;
        Archive::get(source, id);
        chipsToAdd.push_back(id);
    }
    chipsToRemove.clear();
    Archive::get(source, count);
    for (int32_t i = 0; i < count; ++i)
    {
        int64_t id = 0;
        Archive::get(source, id);
        chipsToRemove.push_back(id);
    }
    Archive::get(source, droidControlDevice);
}

std::unique_ptr<ControllerMessageData> unpackWorldControllerData(int32_t messageId, Archive::ReadIterator &source)
{
    switch (messageId)
    {
    case WorldControllerMessageId::ImageDesignChange:
    case WorldControllerMessageId::ImageDesignReject:
    {
        std::unique_ptr<ImageDesignChangeData> d(new ImageDesignChangeData(messageId));
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    case WorldControllerMessageId::ImageDesignStart:
    {
        std::unique_ptr<ImageDesignStartData> d(new ImageDesignStartData());
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    case WorldControllerMessageId::QuestTaskTimer:
    {
        std::unique_ptr<QuestTaskTimerData> d(new QuestTaskTimerData());
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    case WorldControllerMessageId::QuestTaskCounter:
    {
        std::unique_ptr<QuestTaskCounterData> d(new QuestTaskCounterData());
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    case WorldControllerMessageId::DroidCommandProgramming:
    {
        std::unique_ptr<DroidCommandProgrammingData> d(new DroidCommandProgrammingData());
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
    default:
        return std::unique_ptr<ControllerMessageData>();
    }
}

} // namespace WorldControllerPayload
