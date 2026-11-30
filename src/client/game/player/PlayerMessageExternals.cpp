// PlayerMessageExternals.cpp -- default implementations of the player message receivers (see PlayerMessageExternals.h).  Every default logs
// "UNIMPLEMENTED: ..." once per distinct text and does nothing else.
#include "PlayerMessageExternals.h"

#include "ObjectExternals.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    // each text once, however often the message arrives
    void pending(const char *what, const char *owner)
    {
        static std::set<std::string> s_logged;
        char text[256];
        std::snprintf(text, sizeof(text), "%s (owner %s)", what, owner);
        if (s_logged.insert(text).second)
            ObjectExternals::unimplemented(text);
    }

    void defaultConversationStart(const NetworkId &, uint32_t) { pending("PlayerCreatureController::handleMessage 0xdd: CuiConversationManager::setTarget", "conversation binding"); }
    void defaultConversationStop(const NetworkId &) { pending("PlayerCreatureController::handleMessage 0xde: CuiConversationManager::onServerStopConversing", "conversation binding"); }
    void defaultConversationMessage(const std::u16string &) { pending("PlayerCreatureController::handleMessage 0xdf: CuiConversationManager::issueMessage", "conversation binding"); }
    void defaultConversationResponses(const std::vector<std::u16string> &) { pending("PlayerCreatureController::handleMessage 0xe0: CuiConversationManager::setResponses", "conversation binding"); }
    void defaultHarvesterResourceData(const HarvesterResourceDataData &) { pending("PlayerCreatureController::handleMessage 0xea: HarvesterResourceData transceiver (survey / harvester window)", "survey and harvester UI package"); }
    void defaultSpatialChat(const SpatialChatData &) { pending("PlayerCreatureController::handleMessage 0xf4: CuiSpatialChatManager::processMessage", "spatial chat binding"); }
    void defaultSocial(const EmoteData &) { pending("PlayerCreatureController::handleMessage 0x12e: CuiSocialsManager social received", "socials binding"); }
    void defaultCombatSpam(const CombatSpamData &) { pending("PlayerCreatureController::handleMessage 0x134: CuiCombatManager::receiveCombatSpam", "combat spam binding"); }
    void defaultMissionMessage(int, const MessageQueue::Data *) { pending("PlayerCreatureController::handleMessage 0xf8 / 0xfa / 0xfc / 0x142: CuiMissionManager::handleControllerMessage", "missions binding"); }
    void defaultSecureTrade(const SecureTradeData &) { pending("PlayerCreatureController::handleMessage 0x115: secure trade message -> ClientSecureTradeManager", "secure trade binding"); }
    void defaultObjectMenuResponse(const ObjectMenuData &) { pending("PlayerCreatureController::handleMessage 0x147: CuiRadialMenuManager::handleObjectMenuRequestMessage", "radial menu binding"); }
    void defaultDraftSlotsQueryResponse(const DraftSlotsQueryResponseData &) { pending("PlayerCreatureController::handleMessage 0x1bf: DraftSchematicManager::receiveDraftSlotsQueryResponse", "crafting binding"); }
    void defaultResourceWeights(const ResourceWeightsData &) { pending("PlayerCreatureController::handleMessage 0x207: DraftSchematicManager::receiveResourceWeights", "crafting binding"); }
    void defaultBiographyRetrieved(const NetworkId &, const PlayerObject *) { pending("PlayerCreatureController::handleMessage 0x1db: BiographyRetrieved transceiver", "examine / character sheet binding"); }
    void defaultCharacterMatchRetrieved(const MatchMakingCharacterResultsData &) { pending("PlayerCreatureController::handleMessage 0x1e7: CharacterMatchRetrieved transceiver", "find-friend / matchmaking window package"); }
    void defaultStartingLocationsReceived(const StartingLocationsData &) { pending("PlayerCreatureController::handleMessage 0x1fc: StartingLocationsReceived transceiver", "avatar creation start location page"); }
    void defaultStartingLocationSelectionResult(const StartingLocationSelectionResultData &) { pending("PlayerCreatureController::handleMessage 0x1fd: StartingLocationSelectionResult transceiver", "avatar creation start location page"); }
    void defaultImageDesignerChange(const ImageDesignChangeData &) { pending("PlayerCreatureController::handleMessage 0x238: ImageDesignerChangeReceived transceiver", "image designer binding"); }
    void defaultImageDesignerCancel(const ImageDesignChangeData &) { pending("PlayerCreatureController::handleMessage 0x239: ImageDesignerCancelReceived transceiver", "image designer binding"); }
    void defaultPerformUiAction(const std::string &, const std::u16string &) { pending("PlayerCreatureController::handleMessage 0x23a / 0x43c / 0x43d: CuiActionManager::performAction", "action manager binding"); }
    void defaultUiPlayEffect(const std::string &) { pending("PlayerCreatureController::handleMessage 0x401: CuiManager::playUiEffect", "UI effect binding"); }
    void defaultQuestTaskCounter(const QuestTaskCounterData &) { pending("PlayerCreatureController::handleMessage 0x440: QuestJournalManager::setCounter", "datapad binding"); }
    void defaultQuestTaskTimer(const QuestTaskTimerData &) { pending("PlayerCreatureController::handleMessage 0x441: QuestJournalManager::setTimer", "datapad binding"); }
    void defaultSpaceMessage(int message, const MessageQueue::Data *)
    {
        char what[160];
        std::snprintf(what, sizeof(what), "PlayerCreatureController::handleMessage 0x%x: space expansion message", message);
        pending(what, "space: SpaceLiveBindings (0x3fe / 0x42d / 0x42e / 0x42f), ShipScreenHost (0x41d), GroupSpaceLaunch (0x437 / 0x439)");
    }

    PlayerMessageExternals::Hooks makeDefaults()
    {
        PlayerMessageExternals::Hooks h;
        h.conversationStart = &defaultConversationStart;
        h.conversationStop = &defaultConversationStop;
        h.conversationMessage = &defaultConversationMessage;
        h.conversationResponses = &defaultConversationResponses;
        h.harvesterResourceData = &defaultHarvesterResourceData;
        h.spatialChat = &defaultSpatialChat;
        h.social = &defaultSocial;
        h.combatSpam = &defaultCombatSpam;
        h.missionMessage = &defaultMissionMessage;
        h.secureTrade = &defaultSecureTrade;
        h.objectMenuResponse = &defaultObjectMenuResponse;
        h.draftSlotsQueryResponse = &defaultDraftSlotsQueryResponse;
        h.resourceWeights = &defaultResourceWeights;
        h.biographyRetrieved = &defaultBiographyRetrieved;
        h.characterMatchRetrieved = &defaultCharacterMatchRetrieved;
        h.startingLocationsReceived = &defaultStartingLocationsReceived;
        h.startingLocationSelectionResult = &defaultStartingLocationSelectionResult;
        h.imageDesignerChange = &defaultImageDesignerChange;
        h.imageDesignerCancel = &defaultImageDesignerCancel;
        h.performUiAction = &defaultPerformUiAction;
        h.uiPlayEffect = &defaultUiPlayEffect;
        h.questTaskCounter = &defaultQuestTaskCounter;
        h.questTaskTimer = &defaultQuestTaskTimer;
        h.spaceMessage = &defaultSpaceMessage;
        return h;
    }

    PlayerMessageExternals::Hooks &storage()
    {
        static PlayerMessageExternals::Hooks s_hooks = makeDefaults();
        return s_hooks;
    }
}

namespace PlayerMessageExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
}
