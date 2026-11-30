// PlayerMessageBindings.cpp -- see PlayerMessageBindings.h.
#include "PlayerMessageBindings.h"
#include "CombatActionBindings.h"

#include "ClientSecureTradeManager.h"
#include "CuiCombatManager.h"
#include "CuiConversationManager.h"
#include "CreatureBuildingExternals.h"
#include "CuiManagersHost.h"
#include "CuiModifierManager.h"
#include "CuiMissionManager.h"
#include "CuiRadialMenuManager.h"
#include "CuiResourceManager.h"
#include "CuiSocials.h"
#include "CuiSocialsManager.h"
#include "CuiChatTypes.h"
#include "ControllerWirePayload.h"
#include "DraftSchematicManager.h"
#include "ExamineMessages.h"
#include "ImageDesignerMessages.h"
#include "MessageQueueCombatSpam.h"
#include "MissionMessages.h"
#include "PlayerMessageExternals.h"
#include "QuestJournalManager.h"
#include "SwgCuiAvatarLocation2.h"
#include "SwgCuiBiographyEdit.h"
#include "SwgCuiHudFactory.h"
#include "CuiMediatorFactory.h"
#include "Transceiver.h"
#include "SwgCuiCharacterMessages.h"

#include <cstring>
#include <memory>
#include <utility>

namespace
{
    void conversationStart(const NetworkId &npc, uint32_t appearanceCrc) { CuiConversationManager::setTarget(npc, appearanceCrc); }
    void conversationStop(const NetworkId &npc) { CuiConversationManager::onServerStopConversing(npc); }
    void conversationMessage(const std::u16string &text) { CuiConversationManager::issueMessage(text); }
    void conversationResponses(const std::vector<std::u16string> &responses)
    {
        CuiConversationManager::StringVector copy(responses.begin(), responses.end());
        CuiConversationManager::setResponses(copy);
    }

    // the chat record the executable builds (MessageQueueSpatialChat, constructor) from the unpacked wire message
    void spatialChat(const SpatialChatData &wire)
    {
        MessageQueueSpatialChat chat;
        chat.text = wire.message;
        chat.sourceId = wire.sender;
        chat.targetId = wire.chatTarget;
        chat.volume = wire.volume;
        chat.chatType = wire.chatType;
        chat.mood = wire.mood;
        chat.flags = wire.flags;
        chat.language = wire.language;
        chat.outOfBand = wire.outOfBand;
        chat.sourceName = wire.secondText;
        CuiManagersHost::get().processSpatialChat(chat, true, true);
    }

    // MessageQueueSocial: bit 0 of the flags the animation may play, bit 1 the text may print
    void social(const EmoteData &wire)
    {
        const MessageQueueSocial social(wire.sender, wire.emoteTarget, wire.emoteId, (wire.flags & 1) != 0, (wire.flags & 2) != 0);
        CuiSocialsManager::processMessage(social);
    }

    // CuiMissionManager::handleControllerMessage takes the queue classes of MissionMessages.h
    void missionMessage(int message, const MessageQueue::Data *data)
    {
        const MessageQueueWirePayload *const wire = dynamic_cast<const MessageQueueWirePayload *>(data);
        if (!wire)
            return;
        std::unique_ptr<MessageQueue::Data> queueData;
        switch (message)
        {
        case MissionControllerMessage::DetailsResponse:
            if (const MissionDetailsResponseData *const details = wire->as<MissionDetailsResponseData>())
                queueData.reset(new MessageQueueMissionDetailsResponse(*details));
            break;
        case MissionControllerMessage::AcceptResponse:
        case MissionControllerMessage::RemoveResponse:
            if (const MissionGenericResponseData *const generic = wire->as<MissionGenericResponseData>())
                queueData.reset(new MessageQueueMissionGenericResponse(*generic));
            break;
        case MissionControllerMessage::Abort:
            if (const NetworkIdData *const abort = wire->as<NetworkIdData>())
                queueData.reset(new MessageQueueNetworkId(NetworkId(abort->networkId)));
            break;
        default:
            break;
        }
        if (queueData)
            CuiMissionManager::handleControllerMessage(message, queueData.get());
    }

    // the type of the message selects the trade manager's receiver; type 1 reads the initiator, 3 / 4 / 5 the recipient
    void secureTrade(const SecureTradeData &trade)
    {
        switch (trade.tradeMessage)
        {
        case 1: ClientSecureTradeManager::onTradeRequested(NetworkId(trade.initiator)); break;
        case 3: ClientSecureTradeManager::onTradeRequestDenied(NetworkId(trade.recipient)); break;
        case 4: ClientSecureTradeManager::onTradeRequestDeniedPlayerBusy(NetworkId(trade.recipient)); break;
        case 5: ClientSecureTradeManager::onTradeRequestDeniedPlayerUnreachable(NetworkId(trade.recipient)); break;
        default: break;
        }
    }

    // the dispatcher hands the unpacked MessageQueueCombatSpam (U) to CuiCombatManager::receiveCombatSpam.  The unpacked StringId is the
    // table and text of the wire (its get leaves the index 0); the text is the Unicode message when it was on the wire, else empty; +0x24 stays 0 as the
    // constructors leave it
    void combatSpam(const CombatSpamData &wire)
    {
        const MessageQueueCombatSpam spam(NetworkId(wire.attacker), NetworkId(wire.defender), NetworkId(wire.weapon), static_cast<int>(wire.damage),
                                          StringId(wire.stringId.table, wire.stringId.text), wire.text, wire.flags);
        CuiCombatManager::receiveCombatSpam(spam);
    }

    void objectMenuResponse(const ObjectMenuData &menu) { CuiRadialMenuManager::handleObjectMenuRequestMessage(menu); }

    // the in-memory object is crc pair (+4), slots (+0xc), complexity (+0x18), manufacture schematic volume (+0x1c); the wire reads the two crcs, then the
    // values of +0x18 and +0x1c (the payload struct names them volume and value), a byte (+0x20) and the slots
    void draftSlotsQueryResponse(const DraftSlotsQueryResponseData &wire)
    {
        DraftSchematicInfo::SlotVector slots;
        for (const DraftSlotEntry &entry : wire.slots)
        {
            DraftSchematicInfo::Slot slot;
            slot.name = StringId(entry.name.table, entry.name.text);
            slot.optional = entry.flag != 0;
            slot.hardpoint = entry.resource;
            for (const DraftSlotEntry::Option &option : entry.options)
            {
                DraftSchematicInfo::Option converted;
                converted.name = StringId(option.name.table, option.name.text);
                converted.ingredient = option.text;
                converted.type = static_cast<Crafting::IngredientType>(option.type);
                converted.amountNeeded = static_cast<int>(option.value);
                slot.options.push_back(converted);
            }
            slots.push_back(slot);
        }
        DraftSchematicManager::receiveDraftSlotsQueryResponse(std::make_pair(wire.serverCrc, wire.sharedCrc), slots, static_cast<int>(wire.volume), static_cast<int>(wire.value));
    }

    DraftSchematicInfo::AttribWeightVector toWeights(const std::vector<std::vector<ResourceWeightsData::Weight>> &groups)
    {
        DraftSchematicInfo::AttribWeightVector result;
        for (const std::vector<ResourceWeightsData::Weight> &group : groups)
        {
            DraftSchematicInfo::WeightVector weights;
            for (const ResourceWeightsData::Weight &weight : group)
                weights.push_back(std::make_pair(static_cast<int>(weight.attribute), static_cast<int>(weight.weight)));
            result.push_back(weights);
        }
        return result;
    }

    // the crc pair is the object's +0x1c (the wire's schematic crc and its second u32), the weights +4 and +0x10
    void resourceWeights(const ResourceWeightsData &wire)
    {
        DraftSchematicManager::receiveResourceWeights(std::make_pair(wire.schematicCrc, wire.value), toWeights(wire.assemblyWeights), toWeights(wire.resourceMaxWeights));
    }

    // 0x238 / 0x239: the global wire struct of ControllerPayloads.h (generic member names) as the fields of SharedImageDesignerManager::Session(message).  The wire
    // order is the one of WorldControllerPayload::ImageDesignChangeData::unpack: designer, recipient, terminal, newHairSet (flag0), new hair asset (hairData)
    // hair customization data, design type (value0), starting time (value1), required credits (value2), paid credits (value3), accepted (flag1), origin (value4), the stat
    // migration flag (flag2), the four skill mods (value5 .. value8), the morph map (the values are floats on the wire), the index map, the holo emote.  A repeated key
    // keeps its last value, as the original's map assignment does.
    ImageDesignChangeFields toFields(const ImageDesignChangeData &wire)
    {
        ImageDesignChangeFields fields;
        fields.designerId = NetworkId(wire.designer);
        fields.recipientId = NetworkId(wire.recipient);
        fields.terminalId = NetworkId(wire.terminal);
        fields.newHairSet = wire.flag0 != 0;
        fields.newHairAsset = wire.hairData;
        fields.hairCustomizationData = wire.customizationData;
        fields.designType = static_cast<int>(wire.value0);
        fields.startingTime = static_cast<int>(wire.value1);
        fields.designerRequiredCredits = static_cast<int>(wire.value2);
        fields.recipientPaidCredits = static_cast<int>(wire.value3);
        fields.accepted = wire.flag1 != 0;
        fields.origin = static_cast<int>(wire.value4);
        fields.statMigration = wire.flag2 != 0;
        fields.bodySkillMod = static_cast<int>(wire.value5);
        fields.faceSkillMod = static_cast<int>(wire.value6);
        fields.markingsSkillMod = static_cast<int>(wire.value7);
        fields.hairSkillMod = static_cast<int>(wire.value8);
        for (std::vector<std::pair<std::string, int32_t> >::const_iterator i = wire.morphParameters.begin(); i != wire.morphParameters.end(); ++i)
        {
            float value;
            std::memcpy(&value, &i->second, sizeof(value));
            fields.morphParameterChanges[i->first] = value;
        }
        for (std::vector<std::pair<std::string, int32_t> >::const_iterator i = wire.indexParameters.begin(); i != wire.indexParameters.end(); ++i)
            fields.indexParameterChanges[i->first] = i->second;
        fields.holoEmote = wire.holoemote;
        return fields;
    }

    void imageDesignerChange(const ImageDesignChangeData &wire) { ImageDesignerMessages::handleImageDesignChangeMessage(toFields(wire)); }
    void imageDesignerCancel(const ImageDesignChangeData &wire) { ImageDesignerMessages::handleImageDesignRejectMessage(toFields(wire)); }

    // the one original transceiver BiographyRetrieved has four receivers: the examine page, the character sheet and the community character page (one tag)
    // and the administrator's biography editor, each tag with its own emit
    void biographyRetrieved(const NetworkId &id, const PlayerObject *player)
    {
        ExamineMessages::emitBiographyRetrieved(id, player);
        SwgCuiCharacterMessages::emitBiographyRetrieved(SwgCuiCharacterMessages::BiographyPayload(id, player));
        SwgCuiBiographyEdit::emitBiographyRetrieved(id.getValue(), player);
    }

    // StartingLocationsReceived transceiver.  The listener is the HUD window manager (callback, connected)
    // CuiMediatorFactory::activate("AvatarLocation2", 0, 1), SwgCuiHudFactory::setHudActive(false), then SwgCuiAvatarLocation2::setLocations
    // on the page.  The wire entry: name, planet, x (+0x18), z (+0x20), cellId, image, descriptionId, then the available byte (+0x48).
    SwgCuiAvatarLocation2::LocationStatusVector toLocationStatus(const StartingLocationsData &wire)
    {
        SwgCuiAvatarLocation2::LocationStatusVector result;
        for (size_t i = 0; i < wire.locations.size(); ++i)
        {
            const StartingLocationsData::Location &in = wire.locations[i];
            SwgCuiCreationHost::StartingLocationData d;
            d.name = in.name;
            d.planet = in.planet;
            std::memcpy(&d.x, &in.value0, sizeof(float));
            std::memcpy(&d.z, &in.value1, sizeof(float));
            d.cellId = in.text0;
            d.image = in.text1;
            d.descriptionId = in.text2;
            result.push_back(std::make_pair(d, in.available != 0));
        }
        return result;
    }

    // the sender emits the StartingLocationsReceived transceiver (payload: the vector); its receivers are the HUD window manager's callback
    // (GroundHudToolbar.cpp ContainerSink::onStartingLocations, which activates the page and calls setLocations) and, while the page is
    // open, the page's own callback -- the original applies the list twice then.
    void startingLocationsReceived(const StartingLocationsData &wire)
    {
        const SwgCuiAvatarLocation2::LocationStatusVector locations = toLocationStatus(wire);
        MessageDispatch::Transceiver<const SwgCuiAvatarLocation2::Messages::StartingLocationsReceived::Payload &, SwgCuiAvatarLocation2::Messages::StartingLocationsReceived> emitter;
        emitter.emitMessage(locations);
    }

    // StartingLocationSelectionResult transceiver; the receiver is the page
    void startingLocationSelectionResult(const StartingLocationSelectionResultData &wire)
    {
        const SwgCuiAvatarLocation2::Messages::StartingLocationSelectionResult::Payload payload(wire.name, wire.success != 0);
        MessageDispatch::Transceiver<const SwgCuiAvatarLocation2::Messages::StartingLocationSelectionResult::Payload &, SwgCuiAvatarLocation2::Messages::StartingLocationSelectionResult> emitter;
        emitter.emitMessage(payload);
    }

    void performUiAction(const std::string &actionId, const std::u16string &params) { CuiManagersHost::get().performAction(actionId, params); }

    void questTaskCounter(const QuestTaskCounterData &data)
    {
        QuestJournalManager::setCounter(data.questName, static_cast<int>(data.taskId), data.text, static_cast<int>(data.value0), static_cast<int>(data.value1));
    }
    void questTaskTimer(const QuestTaskTimerData &data)
    {
        QuestJournalManager::setTimer(data.questName, static_cast<int>(data.taskId), data.text, static_cast<int>(data.value0));
    }

    // 0xea: the Transceiver<MessageQueueHarvesterResourceData const &, PlayerCreatureController> has one receiver, the callback
    // CuiResourceManager::install creates and connects (handler); before the install (and after the remove) nobody listens
    void harvesterResourceData(const HarvesterResourceDataData &data)
    {
        if (CuiResourceManager::isInstalled())
            CuiResourceManager::receiveResourcePoolData(data);
    }

    // ClientController::handleMessage: case 0xee does dynamic_cast<MessageQueueGenericResponse *>(data) and calls
    // CuiResourceManager with it; the other ids of the hook keep the consumer that was installed before
    void (*s_previousClientControllerMessage)(ClientController &, int, const MessageQueue::Data *) = 0;
    void clientControllerMessage(ClientController &controller, int message, const MessageQueue::Data *data)
    {
        if (message == 0xcc)
        {
            // case 0xcc: the combat action -> ClientCombatPlaybackManager; a payload this build cannot unpack is dropped
            if (const CombatActionData *const action = MessageQueueWirePayload::payloadOf<CombatActionData>(data))
                CombatActionBindings::receiveCombatAction(*action);
            return;
        }
        if (message == 0xee)
        {
            // the original passes the cast result on without a test (reads +4 at once); a missing payload is dropped here
            if (const GenericResponseData *const response = MessageQueueWirePayload::payloadOf<GenericResponseData>(data))
                CuiResourceManager::receiveGenericResponse(*response);
            return;
        }
        if (s_previousClientControllerMessage)
            s_previousClientControllerMessage(controller, message, data);
    }
}

void PlayerMessageBindings::install()
{
    PlayerMessageExternals::Hooks &h = PlayerMessageExternals::hooks();
    h.conversationStart = &conversationStart;
    h.conversationStop = &conversationStop;
    h.conversationMessage = &conversationMessage;
    h.conversationResponses = &conversationResponses;
    h.spatialChat = &spatialChat;
    h.social = &social;
    h.missionMessage = &missionMessage;
    h.secureTrade = &secureTrade;
    h.combatSpam = &combatSpam;
    h.objectMenuResponse = &objectMenuResponse;
    h.draftSlotsQueryResponse = &draftSlotsQueryResponse;
    h.resourceWeights = &resourceWeights;
    h.biographyRetrieved = &biographyRetrieved;
    h.imageDesignerChange = &imageDesignerChange;
    h.imageDesignerCancel = &imageDesignerCancel;
    h.performUiAction = &performUiAction;
    h.startingLocationsReceived = &startingLocationsReceived;                          // 0x1fc
    h.startingLocationSelectionResult = &startingLocationSelectionResult;              // 0x1fd
    h.questTaskCounter = &questTaskCounter;
    h.questTaskTimer = &questTaskTimer;
    // the buff messages CreatureController::handleMessage handles for every creature (cases 0x229 / 0x22a)
    CreatureBuildingExternals::hooks().addModifier = [](uint32_t modifierId, float duration) { CuiModifierManager::addModifier(modifierId, duration); };
    CreatureBuildingExternals::hooks().removeModifier = [](uint32_t modifierId) { CuiModifierManager::removeModifier(modifierId); };
    h.harvesterResourceData = &harvesterResourceData;                                  // 0xea
    CreatureBuildingExternals::Hooks &creature = CreatureBuildingExternals::hooks();
    if (creature.clientControllerMessage != &clientControllerMessage)
    {
        s_previousClientControllerMessage = creature.clientControllerMessage;
        creature.clientControllerMessage = &clientControllerMessage;                   // case 0xee
    }
    // left on their defaults (UNIMPLEMENTED naming the owner): characterMatchRetrieved, spaceMessage
}
