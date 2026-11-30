// PlayerMessageExternals.h -- the receivers of the server messages PlayerCreatureController::handleMessage dispatches.
//
//
// A hook that is not bound logs "UNIMPLEMENTED: <what> (owner <package>)" once per distinct text through ObjectExternals::
// unimplemented() and does nothing else; it never reports success for work it did not do.  Payloads are the unpacked wire values (ControllerPayloads.h /
// ObjControllerMessages.h): the same members, same order, same widths as the MessageQueue* classes the original passes.
#ifndef SWG_CLIENT_GAME_PLAYER_PLAYERMESSAGEEXTERNALS_H
#define SWG_CLIENT_GAME_PLAYER_PLAYERMESSAGEEXTERNALS_H

#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "MessageQueue.h"
#include "NetworkId.h"
#include "ObjControllerMessages.h"

#include <string>
#include <vector>

class PlayerObject;

namespace PlayerMessageExternals
{
    struct Hooks
    {
        // ---- conversation (CuiConversationManager) ----------------------------------------------------------------------------------------------------
        // 0xdd -> setTarget(npc id, appearance override crc = the payload's last u32)
        void (*conversationStart)(const NetworkId &npc, uint32_t appearanceCrc);
        // 0xde -> onServerStopConversing(id)
        void (*conversationStop)(const NetworkId &npc);
        // 0xdf -> issueMessage(text)
        void (*conversationMessage)(const std::u16string &text);
        // 0xe0 -> setResponses(copy of the string list)
        void (*conversationResponses)(const std::vector<std::u16string> &responses);

        // ---- harvester ---------------------------------------------------------------------------------------------------------------------------------
        // 0xea: emits the Transceiver<MessageQueueHarvesterResourceData const &, PlayerCreatureController> (type)
        void (*harvesterResourceData)(const HarvesterResourceDataData &data);

        // ---- chat --------------------------------------------------------------------------------------------------------------------------------------
        // 0xf4 -> CuiSpatialChatManager::processMessage(chat, chatBoxOk = true, chatBubbleOk = true)
        void (*spatialChat)(const SpatialChatData &chat);
        // 0x12e -> CuiSocialsManager (the social / emote received: animation + text)
        void (*social)(const EmoteData &emote);
        // 0x134 -> CuiCombatManager::receiveCombatSpam
        void (*combatSpam)(const CombatSpamData &spam);

        // missions: CuiMissionManager::handleControllerMessage (the jump table targets)
        void (*missionMessage)(int message, const MessageQueue::Data *data);

        // ---- trade -------------------------------------------------------------------------------------------------------------------------------------
        // 0x115 ->: the SecureTrade message type (1, 3, 4, 5) -> ClientSecureTradeManager
        void (*secureTrade)(const SecureTradeData &trade);

        // ---- object menu / crafting --------------------------------------------------------------------------------------------------------------------
        // 0x147 -> CuiRadialMenuManager::handleObjectMenuRequestMessage
        void (*objectMenuResponse)(const ObjectMenuData &menu);
        // 0x1bf -> DraftSchematicManager::receiveDraftSlotsQueryResponse
        void (*draftSlotsQueryResponse)(const DraftSlotsQueryResponseData &response);
        // 0x207 -> DraftSchematicManager::receiveResourceWeights
        void (*resourceWeights)(const ResourceWeightsData &weights);

        // ---- the player object -------------------------------------------------------------------------------------------------------------------------
        // 0x1db, after PlayerObject::setBiography and setBiographyRetrieved: Transceiver<pair<NetworkId, PlayerObject const *>
        // PlayerCreatureController::Messages::BiographyRetrieved> (type)
        void (*biographyRetrieved)(const NetworkId &id, const PlayerObject *player);
        // 0x1e7: Transceiver<vector<MatchMakingCharacterResult> const &, CharacterMatchRetrieved> (type)
        void (*characterMatchRetrieved)(const MatchMakingCharacterResultsData &results);
        // 0x1fc: Transceiver<vector<pair<StartingLocationData, bool>> const &, StartingLocationsReceived> (type)
        void (*startingLocationsReceived)(const StartingLocationsData &locations);
        // 0x1fd: Transceiver<pair<std::string, bool> const &, StartingLocationSelectionResult> (type)
        void (*startingLocationSelectionResult)(const StartingLocationSelectionResultData &result);

        // ---- image designer ----------------------------------------------------------------------------------------------------------------------------
        // 0x238: Session(message), then the Transceiver<SharedImageDesignerManagerSession const &, ImageDesignerChangeReceived> (type)
        void (*imageDesignerChange)(const ImageDesignChangeData &change);
        // 0x239: Session(message), then on the static transceiver (ImageDesignerCancelReceived, type)
        void (*imageDesignerCancel)(const ImageDesignChangeData &change);

        // user interface actions: CuiActionManager::performAction(action id, parameter string)
        // used by 0x23a ("imageDesignerDesigner" / "imageDesignerRecipient"), 0x43c ("spawnGroupLootLottery") and 0x43d ("closeGroupLootLottery")
        void (*performUiAction)(const std::string &actionId, const std::u16string &params);
        // 0x401: the text of the server's UiPlayEffect -> CuiManager::playUiEffect (only when the payload exists)
        void (*uiPlayEffect)(const std::string &effect);

        // ---- quests (QuestJournalManager) ----------------------------------------------------------------------------------------------------------------
        // 0x440 -> setCounter(quest name, task id, source name, counter, counter max)
        void (*questTaskCounter)(const QuestTaskCounterData &data);
        // 0x441 -> setTimer(quest name, task id, source name, timer end)
        void (*questTaskTimer)(const QuestTaskTimerData &data);

        // ---- space: the space expansion is not implemented; the cases are named so they are not dropped silently --------
        // 0x3e8 (FormManagerClient), 0x3f6 (ClientAsteroidManager), 0x3fe (hyperspace effect), 0x41d,
        // 0x42d / 0x42e / 0x42f (PlayerShipController), 0x437, 0x439
        void (*spaceMessage)(int message, const MessageQueue::Data *data);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
