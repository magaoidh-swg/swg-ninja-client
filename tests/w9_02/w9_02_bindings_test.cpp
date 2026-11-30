// w9_02_bindings_test.cpp -- PlayerMessageBindings: the server messages PlayerCreatureController::handleMessage dispatches reach the managers of the user
// interface layer with the values the wire carried.  The messages are the real thing: wire payload -> ObjControllerMessage -> ControllerWireBridge::makeQueueData ->
// PlayerCreatureController::handleMessage -> the hook bound by PlayerMessageBindings::install -> CuiConversationManager / CuiManagersHost / CuiModifierManager /
// ExamineMessages / SwgCuiCharacterMessages / DraftSchematicManager.
//
// Expectations are hand derived from the dispatcher's cases (the callee of each case is named per group) and from the callee's own state after the call.
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "CreatureBuildingExternals.h"
#include "CuiChatTypes.h"
#include "CuiCombatManager.h"
#include "CuiConversationManager.h"
#include "CuiManagersHost.h"
#include "CuiModifierManager.h"
#include "Callback.h"
#include "ExamineMessages.h"
#include "Fatal.h"
#include "ImageDesignerMessages.h"
#include "LocalizationManager.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageBindings.h"
#include "PlayerMessageExternals.h"
#include "SwgCuiCharacterMessages.h"
#include "TreeFileFactory.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    std::string narrow(const std::u16string &s)
    {
        std::string out;
        for (char16_t c : s)
            out.push_back(static_cast<char>(c));
        return out;
    }

    // ---- the host the managers reach the game through ----------------------------------------------------------------------------------------------------
    struct Host : CuiManagersHost
    {
        std::vector<std::string> log;
        bool hasPlayer() override { return false; }
        bool hasPlayerCreature() override { return false; }
        void processSpatialChat(const MessageQueueSpatialChat &chat, bool chatBoxOk, bool chatBubbleOk) override
        {
            log.push_back("spatial " + std::to_string(chat.sourceId) + " " + std::to_string(chat.targetId) + " " + narrow(chat.text) + " " + std::to_string(chat.volume) + " " +
                          std::to_string(chat.chatType) + " " + std::to_string(chat.mood) + " " + std::to_string(chat.flags) + " " + std::to_string(chat.language) + " [" +
                          narrow(chat.outOfBand) + "] [" + narrow(chat.sourceName) + "] " + (chatBoxOk ? "box" : "nobox") + " " + (chatBubbleOk ? "bubble" : "nobubble"));
        }
        void performAction(const std::string &actionId, const Unicode::String &params) override { log.push_back("action " + actionId + " [" + narrow(params) + "]"); }
    };

    struct DesignerListener
    {
        std::vector<SharedImageDesignerManagerSession> changes;
        std::vector<SharedImageDesignerManagerSession> cancels;
        void onChange(const SharedImageDesignerManagerSession &session) { changes.push_back(session); }
        void onCancel(const SharedImageDesignerManagerSession &session) { cancels.push_back(session); }
    };

    struct Listener
    {
        std::vector<std::string> log;
        void onExamineBiography(const ExamineMessages::BiographyRetrieved::Payload &p) { log.push_back("examine " + std::to_string(p.first.getValue()) + " " + std::to_string(reinterpret_cast<uintptr_t>(p.second))); }
        void onCharacterBiography(const SwgCuiCharacterMessages::BiographyPayload &p) { log.push_back("character " + std::to_string(p.first.getValue()) + " " + std::to_string(reinterpret_cast<uintptr_t>(p.second))); }
    };

    PlayerCreatureController *g_controller = 0;

    void dispatch(int id, ControllerMessageData *payload)
    {
        const ObjControllerMessage message(0x0b, 31337, std::shared_ptr<ControllerMessageData>(payload), 0);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        g_controller->handleMessage(id, 0.0f, data.get(), 0);
    }

    void testConversation()
    {
        std::printf("-- conversation messages (0xdd / 0xdf / 0xe0 / 0xde) reach CuiConversationManager\n");
        CuiConversationManager::install();
        StartNpcConversationData start(0xdd);
        start.npc = 555;
        start.flag = 1;
        start.text = "npc";
        start.value = 0xA1B2C3D4u;
        dispatch(0xdd, new StartNpcConversationData(start));
        CHECK_EQ(CuiConversationManager::getTarget().getNetworkId().getValue(), 555);
        CHECK_EQ(CuiConversationManager::getAppearanceOverrideTemplateCrc(), 0xA1B2C3D4u);

        NpcConversationMessageData message(0xdf);
        message.message = u"Greetings, traveller";
        dispatch(0xdf, new NpcConversationMessageData(message));
        CHECK(CuiConversationManager::getLastMessage() == u"Greetings, traveller");

        NpcConversationResponsesData responses(0xe0);
        responses.responses = {u"Hello", u"Goodbye"};
        dispatch(0xe0, new NpcConversationResponsesData(responses));
        const CuiConversationManager::StringVector &stored = CuiConversationManager::getResponses();
        CHECK_EQ(stored.size(), static_cast<size_t>(2));
        CHECK(stored.size() == 2 && stored[0] == u"Hello" && stored[1] == u"Goodbye");

        // another npc stopping does nothing, the target's own stop clears it
        NetworkIdData other(0xde);
        other.networkId = 556;
        dispatch(0xde, new NetworkIdData(other));
        CHECK_EQ(CuiConversationManager::getTarget().getNetworkId().getValue(), 555);
        NetworkIdData stop(0xde);
        stop.networkId = 555;
        dispatch(0xde, new NetworkIdData(stop));
        CHECK(!CuiConversationManager::getTarget().isValid());
    }

    void testChatAndActions(Host &host)
    {
        std::printf("-- spatial chat (0xf4) and the UI actions (0x43c / 0x43d)\n");
        host.log.clear();
        SpatialChatData chat;
        chat.sender = 9001;
        chat.chatTarget = 9002;
        chat.message = u"hi there";
        chat.volume = 16;
        chat.chatType = 3;
        chat.mood = 7;
        chat.flags = 1;
        chat.language = 2;
        chat.outOfBand = u"oob";
        chat.secondText = u"Source Name";
        dispatch(0xf4, new SpatialChatData(chat));
        CHECK_EQ(host.log.size(), static_cast<size_t>(1));
        CHECK(host.log.size() == 1 && host.log[0] == "spatial 9001 9002 hi there 16 3 7 1 2 [oob] [Source Name] box bubble");

        host.log.clear();
        NetworkIdData lottery(0x43c);
        lottery.networkId = 8675309;
        dispatch(0x43c, new NetworkIdData(lottery));
        lottery = NetworkIdData(0x43d);
        lottery.networkId = 8675309;
        dispatch(0x43d, new NetworkIdData(lottery));
        CHECK_EQ(host.log.size(), static_cast<size_t>(2));
        CHECK(host.log.size() == 2 && host.log[0] == "action spawnGroupLootLottery [8675309]" && host.log[1] == "action closeGroupLootLottery [8675309]");
    }

    void testImageDesigner()
    {
        std::printf("-- image designer messages (0x238 / 0x239) become Sessions on the image designer transceivers\n");
        DesignerListener listener;
        MessageDispatch::Callback callback;
        callback.connect(listener, &DesignerListener::onChange, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));
        callback.connect(listener, &DesignerListener::onCancel, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));
        ImageDesignChangeData wire(0x238);
        wire.designer = 111;
        wire.recipient = 222;
        wire.terminal = 333;
        wire.flag0 = 1;
        wire.hairData = "hair/hair_human_male_s05.iff";
        wire.customizationData = "custom";
        wire.value0 = 1;      // design type: physical
        wire.value1 = 1234;   // starting time
        wire.value2 = 5000;   // the designer's required credits
        wire.value3 = 4000;   // the credits the recipient paid
        wire.flag1 = 1;       // accepted
        wire.value4 = 2;      // origin
        wire.flag2 = 1;       // stat migration
        wire.value5 = 10;     // body
        wire.value6 = 20;     // face
        wire.value7 = 30;     // markings
        wire.value8 = 40;     // hair
        const float half = 0.5f;
        const float quarter = 0.25f;
        int32_t halfBits, quarterBits;
        std::memcpy(&halfBits, &half, sizeof(halfBits));
        std::memcpy(&quarterBits, &quarter, sizeof(quarterBits));
        wire.morphParameters.push_back(std::make_pair(std::string("height"), halfBits));
        wire.morphParameters.push_back(std::make_pair(std::string("height"), quarterBits));   // a repeated key keeps its last value
        wire.indexParameters.push_back(std::make_pair(std::string("hair_color"), 3));
        wire.holoemote = "wave";
        dispatch(0x238, new ImageDesignChangeData(wire));
        CHECK_EQ(listener.changes.size(), static_cast<size_t>(1));
        CHECK_EQ(listener.cancels.size(), static_cast<size_t>(0));
        if (listener.changes.size() == 1)
        {
            const SharedImageDesignerManagerSession &session = listener.changes[0];
            CHECK_EQ(session.designerId.getValue(), 111);
            CHECK_EQ(session.recipientId.getValue(), 222);
            CHECK_EQ(session.terminalId.getValue(), 333);
            CHECK(session.newHairSet);
            CHECK(session.newHairAsset == "hair/hair_human_male_s05.iff");
            CHECK(session.hairCustomizationData == "custom");
            CHECK_EQ(session.designType, 1);
            CHECK_EQ(session.startingTime, 1234);
            CHECK_EQ(session.designerRequiredCredits, 5000);
            CHECK_EQ(session.recipientPaidCredits, 4000);
            CHECK(session.accepted);
            CHECK(session.statMigration);
            CHECK_EQ(session.bodySkillMod, 10);
            CHECK_EQ(session.faceSkillMod, 20);
            CHECK_EQ(session.markingsSkillMod, 30);
            CHECK_EQ(session.hairSkillMod, 40);
            CHECK_EQ(session.morphChanges.size(), static_cast<size_t>(1));
            CHECK(session.morphChanges.count("height") == 1 && session.morphChanges.find("height")->second == 0.25f);
            CHECK(session.indexChanges.count("hair_color") == 1 && session.indexChanges.find("hair_color")->second == 3);
            CHECK(session.holoEmote == "wave");
        }
        ImageDesignChangeData reject(0x239);
        reject.designer = 5;
        reject.recipient = 6;
        dispatch(0x239, new ImageDesignChangeData(reject));
        CHECK_EQ(listener.changes.size(), static_cast<size_t>(1));
        CHECK_EQ(listener.cancels.size(), static_cast<size_t>(1));
        CHECK(listener.cancels.size() == 1 && listener.cancels[0].designerId.getValue() == 5 && listener.cancels[0].recipientId.getValue() == 6);
    }

    void testBiographyReceivers()
    {
        std::printf("-- BiographyRetrieved reaches the examine page and the character sheet receivers\n");
        Listener listener;
        MessageDispatch::Callback callback;
        callback.connect(listener, &Listener::onExamineBiography, static_cast<ExamineMessages::BiographyRetrieved *>(nullptr));
        callback.connect(listener, &Listener::onCharacterBiography, static_cast<SwgCuiCharacterMessages::BiographyRetrieved *>(nullptr));
        const PlayerObject *const player = reinterpret_cast<const PlayerObject *>(static_cast<uintptr_t>(0x1000));
        PlayerMessageExternals::hooks().biographyRetrieved(NetworkId(4711), player);
        CHECK_EQ(listener.log.size(), static_cast<size_t>(2));
        bool examine = false;
        bool character = false;
        for (const std::string &line : listener.log)
        {
            examine = examine || line == "examine 4711 4096";
            character = character || line == "character 4711 4096";
        }
        CHECK(examine);
        CHECK(character);
    }

    // The 0x134 hook is bound to CuiCombatManager::receiveCombatSpam, whose line arrives on the CombatSpam transceiver.
    // A plain text line (empty StringId: the Unicode message is on the wire) is expanded without variables; the colour is the hit case of the original's
    // switch with the defender being the client player: 5.
    struct SpamListener
    {
        std::vector<CuiCombatManager::Messages::CombatSpam::Payload> lines;
        void onSpam(const CuiCombatManager::Messages::CombatSpam::Payload &p) { lines.push_back(p); }
    };

    void testCombatSpam()
    {
        std::printf("-- combat spam (0x134) reaches CuiCombatManager::receiveCombatSpam and its CombatSpam transceiver\n");
        static int s_attacker = 0, s_defender = 0;
        // the variable expansion fetches the grammar table first: a localization manager without string tables (the line has no variables)
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new MemoryFileFactory, locales, false);
        CuiCombatManager::resetServices();
        CuiCombatManager::services().findObject = [](const NetworkId &id) -> CuiCombatManager::ObjectHandle {
            return id.getValue() == 71 ? static_cast<const void *>(&s_attacker) : id.getValue() == 72 ? static_cast<const void *>(&s_defender) : nullptr;
        };
        CuiCombatManager::services().getClientPlayer = []() -> CuiCombatManager::ObjectHandle { return &s_defender; };
        SpamListener listener;
        MessageDispatch::Callback callback;
        callback.connect(listener, &SpamListener::onSpam, static_cast<CuiCombatManager::Messages::CombatSpam *>(nullptr));
        CombatSpamData spam(0x134);
        spam.attacker = 71;
        spam.defender = 72;
        spam.weapon = 73;
        spam.damage = 33;
        spam.flags = 1;   // hit
        spam.text = u"The bantha hits you.";
        dispatch(0x134, new CombatSpamData(spam));
        CHECK_EQ(listener.lines.size(), static_cast<size_t>(1));
        CHECK(listener.lines.size() == 1 && listener.lines[0].first == u"The bantha hits you." && listener.lines[0].second == 5);
        CuiCombatManager::resetServices();
        LocalizationManager::remove();
    }

    void testBuffHooks()
    {
        std::printf("-- the buff hooks of CreatureController::handleMessage are bound to CuiModifierManager (not installed here: no effect, no crash)\n");
        CreatureBuildingExternals::resetHooks();
        void (*const defaultAdd)(uint32_t, float) = CreatureBuildingExternals::hooks().addModifier;
        void (*const defaultRemove)(uint32_t) = CreatureBuildingExternals::hooks().removeModifier;
        PlayerMessageBindings::install();
        CHECK(CreatureBuildingExternals::hooks().addModifier != defaultAdd);
        CHECK(CreatureBuildingExternals::hooks().removeModifier != defaultRemove);
        CreatureBuildingExternals::hooks().addModifier(0x1234u, 30.0f);
        CreatureBuildingExternals::hooks().removeModifier(0x1234u);
        CHECK(!CuiModifierManager::isInstalled());
        CHECK(!CuiModifierManager::isActive(0x1234u));
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setReportSink([](int, const char *) {});
    ClientObjectExternals::resetHooks();
    CreatureBuildingExternals::resetHooks();
    PlayerMessageExternals::resetHooks();

    Host host;
    CuiManagersHost::setHost(&host);
    PlayerMessageBindings::install();

    ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_w9_02_bindings.iff");
    ClientObject *object = new ClientObject(tmpl);
    object->setNetworkId(NetworkId(31337));
    NetworkIdManager::addObject(*object);
    g_controller = new PlayerCreatureController(object);

    testConversation();
    testChatAndActions(host);
    testImageDesigner();
    testBiographyReceivers();
    testCombatSpam();
    testBuffHooks();

    delete g_controller;
    NetworkIdManager::removeObject(*object);
    delete object;
    delete tmpl;
    CuiManagersHost::setHost(0);
    std::printf("w9_02_bindings_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
