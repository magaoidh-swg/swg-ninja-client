// PlayerCreatureControllerMessages.cpp -- PlayerCreatureController::handleMessage, the dispatcher of the server messages (controller messages) the local
// player's controller receives.
//
#include "PlayerCreatureController.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ControllerWirePayload.h"
#include "CreatureObject.h"
#include "NetworkId.h"
#include "PlayerMessageData.h"
#include "PlayerMessageExternals.h"
#include "PlayerObject.h"
#include "UnicodeUtils.h"

#include <string>

namespace
{
    PlayerMessageExternals::Hooks &messageHooks() { return PlayerMessageExternals::hooks(); }

    template <class T>
    const T *payload(const MessageQueue::Data *data)
    {
        return MessageQueueWirePayload::payloadOf<T>(data);
    }

    // the creature with that network id (NULL when the object is not a CreatureObject)
    CreatureObject *findCreature(const NetworkId &id)
    {
        Object *const object = CachedNetworkId(id).getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : 0;
        return clientObject ? clientObject->asCreatureObject() : 0;
    }

    // Game::getPlayerObject: the "ghost" of the player's creature
    PlayerObject *getLocalPlayerObject()
    {
        Object *const player = ClientObjectExternals::hooks().getPlayer();
        ClientObject *const clientObject = player ? player->asClientObject() : 0;
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : 0;
        return creature ? creature->getPlayerObject() : 0;
    }

    // the text part of the image designer start message: "<id> <id> <data or none>" (NetworkId::getValueString; the empty data string
    // is replaced by the literal "none")
    std::string imageDesignerParams(int64_t first, int64_t terminal, const std::string &data)
    {
        std::string text = NetworkId(first).getValueString();
        text += ' ';
        text += NetworkId(terminal).getValueString();
        text += ' ';
        if (data.empty())
            text += "none";
        else
            text += data;   // the whole range of the data string
        return text;
    }
}

void PlayerCreatureController::handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags)
{
    switch (message)
    {
    case 0xdd:   // MessageQueueStartNpcConversation -> CuiConversationManager::setTarget(id +8, appearance crc +0x20)
        if (const StartNpcConversationData *const start = payload<StartNpcConversationData>(data))
            messageHooks().conversationStart(NetworkId(start->npc), start->value);
        break;
    case 0xde:   // MessageQueueStopNpcConversation -> CuiConversationManager::onServerStopConversing(id +8)
        if (const NetworkIdData *const stop = payload<NetworkIdData>(data))
            messageHooks().conversationStop(NetworkId(stop->networkId));
        break;
    case 0xdf:   // MessageQueueNpcConversationMessage -> CuiConversationManager::issueMessage(text +4)
        if (const NpcConversationMessageData *const text = payload<NpcConversationMessageData>(data))
            messageHooks().conversationMessage(text->message);
        break;
    case 0xe0:   // MessageQueueStringList -> a copy of the list (vector<Unicode::String>, per element) -> CuiConversationManager::setResponses
        if (const NpcConversationResponsesData *const responses = payload<NpcConversationResponsesData>(data))
            messageHooks().conversationResponses(responses->responses);
        break;
    case 0xea:   // MessageQueueHarvesterResourceData -> emit Transceiver<..., PlayerCreatureController> (type)
        if (const HarvesterResourceDataData *const resources = payload<HarvesterResourceDataData>(data))
            messageHooks().harvesterResourceData(*resources);
        break;
    case 0xf4:   // MessageQueueSpatialChat -> CuiSpatialChatManager::processMessage(chat, true, true)
        if (const SpatialChatData *const chat = payload<SpatialChatData>(data))
            messageHooks().spatialChat(*chat);
        break;
    case 0xf8:   // MessageQueueMissionDetailsResponse -> CuiMissionManager::receiveDetails (the original has no null check)
        if (payload<MissionDetailsResponseData>(data))
            messageHooks().missionMessage(message, data);
        break;
    case 0xfa:   // MessageQueueMissionGenericResponse -> CuiMissionManager::receiveResponseAccept
    case 0xfc:   // the same class -> CuiMissionManager::receiveResponseRemove
        if (payload<MissionGenericResponseData>(data))
            messageHooks().missionMessage(message, data);
        break;
    case 0x142:  // MessageQueueNetworkId -> CuiMissionManager::receiveResponseAbort
        if (payload<NetworkIdData>(data))
            messageHooks().missionMessage(message, data);
        break;
    case 0x115:  // MessageQueueSecureTrade -> (the type switch 1 / 3 / 4 / 5 of the trade messages)
        if (const SecureTradeData *const trade = payload<SecureTradeData>(data))
            messageHooks().secureTrade(*trade);
        break;
    case 0x117:  // the command left the server queue -> ClientCommandQueue::handleCommandRemoved(sequence id, timer, flags, state)
        if (const MessageQueueCommandQueueRemove *const removed = dynamic_cast<const MessageQueueCommandQueueRemove *>(data))
            ClientCommandQueue::handleCommandRemoved(removed->getSequenceId(), removed->getTimer(), static_cast<int>(removed->getFlags()), static_cast<int>(removed->getState()));
        break;
    case 0x12e:  // MessageQueueSocial -> CuiSocialsManager
        if (const EmoteData *const emote = payload<EmoteData>(data))
            messageHooks().social(*emote);
        break;
    case 0x134:  // MessageQueueCombatSpam -> CuiCombatManager::receiveCombatSpam
        if (const CombatSpamData *const spam = payload<CombatSpamData>(data))
            messageHooks().combatSpam(*spam);
        break;
    case 0x13b:  // sit on object: the transform is resent (the resend burst of the movement code = 1); no payload access, no null check
        setResendPending(true);
        break;
    case 0x147:  // MessageQueueObjectMenuRequest (the response) -> CuiRadialMenuManager::handleObjectMenuRequestMessage
        if (const ObjectMenuData *const menu = payload<ObjectMenuData>(data))
            messageHooks().objectMenuResponse(*menu);
        break;
    case 0x167:  // the server queued a command for the client: ClientCommandQueue::enqueueCommand(crc +8, invalid target, "", suppress = true, sequence +4)
        if (const GenericUIntPairData *const add = payload<GenericUIntPairData>(data))
            ClientCommandQueue::enqueueCommand(add->second, NetworkId::cms_invalid, Unicode::String(), true, add->first);
        break;
    case 0x1bf:  // MessageQueueDraftSlotsQueryResponse -> DraftSchematicManager::receiveDraftSlotsQueryResponse
        if (const DraftSlotsQueryResponseData *const response = payload<DraftSlotsQueryResponseData>(data))
            messageHooks().draftSlotsQueryResponse(*response);
        break;
    case 0x1db:  // the biography of a player: PlayerObject::setBiography(text, it is the local player), setBiographyRetrieved(true), then the
                 // BiographyRetrieved transceiver (pair<NetworkId, PlayerObject const *>)
        if (const BiographyData *const biography = payload<BiographyData>(data))
            if (CreatureObject *const creature = findCreature(NetworkId(biography->owner)))
                if (PlayerObject *const player = creature->getPlayerObject())
                {
                    player->setBiography(biography->text, getLocalPlayerObject() == player);
                    player->setBiographyRetrieved(true);
                    messageHooks().biographyRetrieved(NetworkId(biography->owner), player);
                }
        break;
    case 0x1e7:  // vector<MatchMakingCharacterResult> -> CharacterMatchRetrieved transceiver (type)
        if (const MatchMakingCharacterResultsData *const results = payload<MatchMakingCharacterResultsData>(data))
            messageHooks().characterMatchRetrieved(*results);
        break;
    case 0x1fc:  // vector<pair<StartingLocationData, bool>> -> StartingLocationsReceived transceiver (type)
        if (const StartingLocationsData *const locations = payload<StartingLocationsData>(data))
            messageHooks().startingLocationsReceived(*locations);
        break;
    case 0x1fd:  // pair<std::string, bool> -> StartingLocationSelectionResult transceiver (type)
        if (const StartingLocationSelectionResultData *const result = payload<StartingLocationSelectionResultData>(data))
            messageHooks().startingLocationSelectionResult(*result);
        break;
    case 0x207:  // MessageQueueResourceWeights -> DraftSchematicManager::receiveResourceWeights
        if (const ResourceWeightsData *const weights = payload<ResourceWeightsData>(data))
            messageHooks().resourceWeights(*weights);
        break;
    case 0x238:  // SharedImageDesignerManager::Session(message) -> ImageDesignerChangeReceived transceiver (type)
        if (const ImageDesignChangeData *const change = payload<ImageDesignChangeData>(data))
            messageHooks().imageDesignerChange(*change);
        break;
    case 0x239:  // Session(message) -> on the transceiver (ImageDesignerCancelReceived)
        if (const ImageDesignChangeData *const change = payload<ImageDesignChangeData>(data))
            messageHooks().imageDesignerCancel(*change);
        break;
    case 0x23a:  // the image designer session starts: the designer and the recipient get their own UI action
        if (const ImageDesignStartData *const start = payload<ImageDesignStartData>(data))
            if (Object *const player = ClientObjectExternals::hooks().getPlayer())
            {
                const int64_t self = player->getNetworkId().getValue();
                const bool isDesigner = self == start->designer;
                const bool isRecipient = self == start->recipient;
                if (isDesigner)
                    // "imageDesignerDesigner" (static, initialised): "<recipient> <terminal> <data>"; also when designer and recipient are the player
                    messageHooks().performUiAction("imageDesignerDesigner", Unicode::narrowToWide(imageDesignerParams(start->recipient, start->terminal, start->data)));
                else if (isRecipient)
                    // "imageDesignerRecipient": "<designer> <terminal> <data>"
                    messageHooks().performUiAction("imageDesignerRecipient", Unicode::narrowToWide(imageDesignerParams(start->designer, start->terminal, start->data)));
            }
        break;
    case 0x401:  // UiPlayEffect -> CuiManager::playUiEffect(&text), the string after the network id (+0x10), when the payload is there
        if (const NetworkIdAndStringData *const effect = payload<NetworkIdAndStringData>(data))
            messageHooks().uiPlayEffect(effect->text);
        break;
    case 0x3e8:  // FormDataForEdit, 0x3f6 ServerAsteroidDebugData, 0x3fe AboutToHyperspace, 0x41d SpaceTerminalResponse, 0x42d / 0x42e / 0x42f
    case 0x3f6:  // ship hyperspace input, 0x437 AskGroupMemberToLaunchIntoSpace, 0x439 RelayGroupMemberInvitationToLaunchAnswer (the space expansion; see the hook)
    case 0x3fe:
    case 0x41d:
    case 0x42d:
    case 0x42e:
    case 0x42f:
    case 0x437:
    case 0x439:
        messageHooks().spaceMessage(message, data);
        break;
    case 0x43c:  // the group loot lottery window opens: CuiActionManager::performAction("spawnGroupLootLottery", narrowToWide(id string))
        if (const NetworkIdData *const lottery = payload<NetworkIdData>(data))
            messageHooks().performUiAction("spawnGroupLootLottery", Unicode::narrowToWide(NetworkId(lottery->networkId).getValueString()));
        break;
    case 0x43d:  // the group loot lottery window closes: performAction("closeGroupLootLottery", ...)
        if (const NetworkIdData *const lottery = payload<NetworkIdData>(data))
            messageHooks().performUiAction("closeGroupLootLottery", Unicode::narrowToWide(NetworkId(lottery->networkId).getValueString()));
        break;
    case 0x440:  // MessageQueueQuestTaskCounterMessage -> QuestJournalManager::setCounter
        if (const QuestTaskCounterData *const counter = payload<QuestTaskCounterData>(data))
            messageHooks().questTaskCounter(*counter);
        break;
    case 0x441:  // MessageQueueQuestTaskTimerMessage -> QuestJournalManager::setTimer
        if (const QuestTaskTimerData *const timer = payload<QuestTaskTimerData>(data))
            messageHooks().questTaskTimer(*timer);
        break;
    default:
        break;
    }
    CreatureController::handleMessage(message, value, data, flags);   // for every message, handled above or not
}
