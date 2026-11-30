// WorldControllerMessages.h -- ObjController ("MessageQueue::Data") payloads of the image designer, quest task and droid programming
// systems. They travel inside ObjControllerMessage; the ids come from the registrations of
// ControllerMessageFactory::register. In the original every payload is a
// MessageQueue::Data subclass with a vtable (dtor only), a default/value constructor and a static pack/unpack pair that the factory calls.
//
//   id 0x238 ImageDesignChange / 0x239 ImageDesignReject (same functions).
//        Wire: NetworkId designer, recipient, terminal; bool newHairSet; std::string newHairAsset; std::string hairCustomizationData;
//        int32 designType; int32 startingTime; int32 designerRequiredCredits; int32 recipientPaidCredits; bool accepted; int32 origin; bool (+0x54, unnamed);
//        int32 bodySkillMod, faceSkillMod, markingsSkillMod, hairSkillMod; u32 count + {std::string, float} (morph parameter changes, std::map order);
//        u32 count + {std::string, int32} (index parameter changes); std::string holoEmote.
//        The unpack stores the credits as read: the original's clamp of a negative value to 0 is overwritten by the next store.
//   id 0x23A ImageDesignStart
//        Wire: NetworkId designer, recipient, terminal; std::string currentHoloEmote.
//   id 0x441 MessageQueueQuestTaskTimerMessage
//        Wire: std::string questName; int32 taskId; Unicode sourceName; int32 timerLength.
//   id 0x440 MessageQueueQuestTaskCounterMessage
//        Wire: std::string questName; int32 taskId; Unicode sourceName; int32 counterValue; int32 counterMax.
//   id 0x435 DroidCommandProgrammingMessage
//        Wire: u32 count + std::string commands; u32 count + NetworkId chipsToAdd; u32 count + NetworkId chipsToRemove; NetworkId droidControlDevice.
#ifndef SWG_NETWORKMESSAGES_WORLD_WORLDCONTROLLERMESSAGES_H
#define SWG_NETWORKMESSAGES_WORLD_WORLDCONTROLLERMESSAGES_H

#include "ObjControllerMessages.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace WorldControllerMessageId
{
    enum : int32_t
    {
        ImageDesignChange = 0x238,
        ImageDesignReject = 0x239,
        ImageDesignStart = 0x23A,
        DroidCommandProgramming = 0x435,
        QuestTaskCounter = 0x440,
        QuestTaskTimer = 0x441,
    };
}

// These five payload classes also exist as global structs of
// src/shared/network/messages/controller/ControllerPayloads.h (the ObjControllerMessage registry uses those). Both libraries end up
// in one link (swg_shared_network_messages links the controller payload library), so these classes live in this namespace to avoid an ODR clash
// (same mangled vtable / member names). Not merged: the in-memory models differ (std::map with the original's sort / last-value-wins
// here, wire-order vectors there; morph values float here, int32 there). See, integration tech debt.
namespace WorldControllerPayload
{

class ImageDesignChangeData : public ControllerMessageData
{
public:
    enum DesignType { DT_COSMETIC, DT_PHYSICAL, DT_STAT_MIGRATION, DT_UNKNOWN };
    enum Origin { O_DESIGNER, O_RECIPIENT, O_SERVER, O_UNKNOWN };

    explicit ImageDesignChangeData(int32_t messageId = WorldControllerMessageId::ImageDesignChange) : messageId(messageId) {}
    int32_t getMessageId() const override { return messageId; }
    const char *getName() const override { return messageId == WorldControllerMessageId::ImageDesignReject ? "ImageDesignReject" : "ImageDesignChange"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);

    int32_t messageId;
    int64_t designerId = 0, recipientId = 0, terminalId = 0;
    bool newHairSet = false;
    std::string newHairAsset;
    std::string hairCustomizationData;
    int32_t designType = DT_COSMETIC;    // constructor default: +0x3C is zero, +0x50 (origin) is 3
    int32_t startingTime = 0;
    int32_t designerRequiredCredits = 0;
    int32_t recipientPaidCredits = 0;
    bool accepted = false;
    int32_t origin = O_UNKNOWN;
    bool unknownFlag = false;            // byte at +0x54, between origin and the skill mods
    int32_t bodySkillMod = 0, faceSkillMod = 0, markingsSkillMod = 0, hairSkillMod = 0;
    std::map<std::string, float> morphParameterChanges;
    std::map<std::string, int32_t> indexParameterChanges;
    std::string holoEmote;
};

class ImageDesignStartData : public ControllerMessageData
{
public:
    ImageDesignStartData() = default;
    ImageDesignStartData(int64_t designerId, int64_t recipientId, int64_t terminalId, const std::string &currentHoloEmote)
        : designerId(designerId), recipientId(recipientId), terminalId(terminalId), currentHoloEmote(currentHoloEmote) {}
    int32_t getMessageId() const override { return WorldControllerMessageId::ImageDesignStart; }
    const char *getName() const override { return "ImageDesignStart"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    int64_t designerId = 0, recipientId = 0, terminalId = 0;
    std::string currentHoloEmote;
};

class QuestTaskTimerData : public ControllerMessageData
{
public:
    QuestTaskTimerData() = default;
    QuestTaskTimerData(const std::string &questName, int32_t taskId, const std::u16string &sourceName, int32_t timerLength)
        : questName(questName), taskId(taskId), sourceName(sourceName), timerLength(timerLength) {}
    int32_t getMessageId() const override { return WorldControllerMessageId::QuestTaskTimer; }
    const char *getName() const override { return "MessageQueueQuestTaskTimerMessage"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    std::string questName;
    int32_t taskId = 0;
    std::u16string sourceName;
    int32_t timerLength = 0;
};

class QuestTaskCounterData : public ControllerMessageData
{
public:
    QuestTaskCounterData() = default;
    QuestTaskCounterData(const std::string &questName, int32_t taskId, const std::u16string &sourceName, int32_t counterValue, int32_t counterMax)
        : questName(questName), taskId(taskId), sourceName(sourceName), counterValue(counterValue), counterMax(counterMax) {}
    int32_t getMessageId() const override { return WorldControllerMessageId::QuestTaskCounter; }
    const char *getName() const override { return "MessageQueueQuestTaskCounterMessage"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    std::string questName;
    int32_t taskId = 0;
    std::u16string sourceName;
    int32_t counterValue = 0;
    int32_t counterMax = 0;
};

class DroidCommandProgrammingData : public ControllerMessageData
{
public:
    int32_t getMessageId() const override { return WorldControllerMessageId::DroidCommandProgramming; }
    const char *getName() const override { return "DroidCommandProgrammingMessage"; }
    void pack(Archive::ByteStream &target) const override;
    void unpack(Archive::ReadIterator &source);
    std::vector<std::string> commands;
    std::vector<int64_t> chipsToAdd;
    std::vector<int64_t> chipsToRemove;
    int64_t droidControlDevice = 0;
};

// Unpacks the payloads of this file. Returns null when `messageId` is not one of ours (the caller then falls back to
// unpackControllerData in ObjControllerMessages.cpp). Throws Archive::ReadException on truncated input.
std::unique_ptr<ControllerMessageData> unpackWorldControllerData(int32_t messageId, Archive::ReadIterator &source);

} // namespace WorldControllerPayload

#endif
