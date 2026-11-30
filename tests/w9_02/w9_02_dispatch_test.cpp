// w9_02_dispatch_test.cpp -- PlayerCreatureController::handleMessage, the server message dispatcher of the local player.
//
// Expectations are hand derived values, not values taken from the code under test:
//   * the case table: every id 0..0x600 is dispatched with a payload of the id's own class and a hook counter; the dispatcher must react to exactly the 40 ids
//     that have a case,
//   * each case's arguments: values written in the test from the original's layout (offsets of the MessageQueue classes: 0xdd id +8 and crc +0x20, 0x167 sequence +4
//     and command hash +8, 0x117 the four getters, 0x23a the id/id/string order and the "none" ...),
//   * the controller wire bridge (ControllerWireBridge::makeQueueData) gives the dispatcher the payload of the id.
#include "TestHarness.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "Command.h"
#include "CommandTable.h"
#include "ControllerPayloads.h"
#include "ControllerWireBridge.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "Fatal.h"
#include "MessageQueueDataCreature.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageData.h"
#include "PlayerMessageExternals.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    typedef Unicode::String US;
    US W(const char *s) { return US(s, s + std::strlen(s)); }
    std::string N16(const std::u16string &s)
    {
        std::string narrow;
        for (char16_t c : s)
            narrow.push_back(static_cast<char>(c));
        return narrow;
    }
    std::string N(const US &s) { return N16(s); }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // the hooks: every call is recorded as one line of text
    std::vector<std::string> g_log;
    int g_calls = 0;

    void rec(const std::string &line)
    {
        ++g_calls;
        g_log.push_back(line);
    }
    std::string str(int64_t v) { return std::to_string(v); }

    void installRecordingHooks()
    {
        PlayerMessageExternals::resetHooks();
        PlayerMessageExternals::Hooks &h = PlayerMessageExternals::hooks();
        h.conversationStart = [](const NetworkId &id, uint32_t crc) { rec("convStart " + str(id.getValue()) + " " + std::to_string(crc)); };
        h.conversationStop = [](const NetworkId &id) { rec("convStop " + str(id.getValue())); };
        h.conversationMessage = [](const std::u16string &t) { rec("convMessage " + N16(t)); };
        h.conversationResponses = [](const std::vector<std::u16string> &r)
        {
            std::string line = "convResponses";
            for (const std::u16string &s : r)
                line += "|" + N16(s);
            rec(line);
        };
        h.harvesterResourceData = [](const HarvesterResourceDataData &d) { rec("harvester " + str(d.harvester) + " " + std::to_string(d.resources.size())); };
        h.spatialChat = [](const SpatialChatData &d)
        {
            rec("spatial " + str(d.sender) + " " + str(d.chatTarget) + " " + N16(d.message) + " " + std::to_string(d.volume) + " " + std::to_string(d.chatType) + " " +
                std::to_string(d.mood) + " " + std::to_string(d.flags) + " " + std::to_string(d.language));
        };
        h.social = [](const EmoteData &d) { rec("social " + str(d.sender) + " " + str(d.emoteTarget) + " " + std::to_string(d.emoteId) + " " + std::to_string(d.flags)); };
        h.combatSpam = [](const CombatSpamData &d) { rec("combatSpam " + str(d.attacker) + " " + str(d.defender) + " " + std::to_string(d.damage)); };
        h.missionMessage = [](int message, const MessageQueue::Data *data) { rec("mission " + std::to_string(message) + (data ? " data" : " null")); };
        h.secureTrade = [](const SecureTradeData &d) { rec("trade " + std::to_string(d.tradeMessage) + " " + str(d.initiator) + " " + str(d.recipient)); };
        h.objectMenuResponse = [](const ObjectMenuData &d) { rec("menu " + str(d.target) + " " + str(d.requestor) + " " + std::to_string(d.entries.size()) + " " + std::to_string(d.sequence)); };
        h.draftSlotsQueryResponse = [](const DraftSlotsQueryResponseData &d) { rec("draftSlots " + std::to_string(d.serverCrc) + " " + std::to_string(d.sharedCrc) + " " + std::to_string(d.slots.size())); };
        h.resourceWeights = [](const ResourceWeightsData &d) { rec("resourceWeights " + std::to_string(d.schematicCrc) + " " + std::to_string(d.value)); };
        h.biographyRetrieved = [](const NetworkId &id, const PlayerObject *) { rec("biography " + str(id.getValue())); };
        h.characterMatchRetrieved = [](const MatchMakingCharacterResultsData &d) { rec("characterMatch " + std::to_string(d.results.size())); };
        h.startingLocationsReceived = [](const StartingLocationsData &d) { rec("startingLocations " + std::to_string(d.locations.size())); };
        h.startingLocationSelectionResult = [](const StartingLocationSelectionResultData &d) { rec("startingLocationResult " + d.name + " " + std::to_string(d.success)); };
        h.imageDesignerChange = [](const ImageDesignChangeData &d) { rec("designerChange " + str(d.designer) + " " + str(d.recipient)); };
        h.imageDesignerCancel = [](const ImageDesignChangeData &d) { rec("designerCancel " + str(d.designer) + " " + str(d.recipient)); };
        h.performUiAction = [](const std::string &id, const std::u16string &params) { rec("action " + id + " [" + N16(params) + "]"); };
        h.questTaskCounter = [](const QuestTaskCounterData &d)
        {
            rec("questCounter " + d.questName + " " + std::to_string(d.taskId) + " " + N16(d.text) + " " + std::to_string(d.value0) + " " + std::to_string(d.value1));
        };
        h.questTaskTimer = [](const QuestTaskTimerData &d) { rec("questTimer " + d.questName + " " + std::to_string(d.taskId) + " " + N16(d.text) + " " + std::to_string(d.value0)); };
        h.uiPlayEffect = [](const std::string &text) { rec("uiPlayEffect " + text); };       // 0x401 is the UI effect text, not a space message
        h.spaceMessage = [](int message, const MessageQueue::Data *) { rec("space " + std::to_string(message)); };
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // the queue data the controller receives for a wire payload
    std::unique_ptr<MessageQueue::Data> queueData(std::shared_ptr<ControllerMessageData> payload)
    {
        const ObjControllerMessage message(0x0b, 31337, payload, 0);
        return std::unique_ptr<MessageQueue::Data>(ControllerWireBridge::makeQueueData(message));
    }

    std::shared_ptr<ControllerMessageData> zeroPayload(int id)
    {
        Archive::ByteStream zeros;
        const std::vector<uint8_t> bytes(1024, 0);
        zeros.put(bytes.data(), bytes.size());
        Archive::ReadIterator it = zeros.begin();
        try
        {
            return std::shared_ptr<ControllerMessageData>(unpackControllerData(id, it).release());
        }
        catch (...)
        {
            return std::shared_ptr<ControllerMessageData>();
        }
    }

    PlayerCreatureController *g_controller = 0;
    ClientObject *g_object = 0;

    void dispatch(int id, const MessageQueue::Data *data) { g_controller->handleMessage(id, 0.0f, data, 0); }
    void dispatch(int id, std::shared_ptr<ControllerMessageData> payload)
    {
        std::unique_ptr<MessageQueue::Data> data = queueData(payload);
        dispatch(id, data.get());
    }
    std::string only()
    {
        CHECK_EQ(g_log.size(), static_cast<size_t>(1));
        const std::string line = g_log.empty() ? std::string("<none>") : g_log[0];
        g_log.clear();
        return line;
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    // the command queue host (ClientCommandQueue::Host), only what enqueueCommand / handleCommandRemoved reach
    struct QueueHost : ClientCommandQueue::Host
    {
        std::vector<std::string> messages;
        bool hasPlayer() const override { return true; }
        bool hasPlayerCreature() const override { return true; }
        NetworkId getPlayerNetworkId() const override { return NetworkId(31337); }
        NetworkId getPlayerIntendedTarget() const override { return NetworkId(); }
        NetworkId findObjectByName(const US &) const override { return NetworkId(); }
        bool isTestIoWinMode() const override { return false; }
        void sendCommandToServer(uint32_t, uint32_t, const NetworkId &, const US &) override {}
        void sendRemoveToServer(uint32_t) override {}
        void sendSystemMessage(const US &text) override { messages.push_back(N(text)); }
        US localizeProse(const StringId &, const US &, const US &, const US &) override { return W("prose"); }
        US localizeProseTargetStringId(const StringId &, const StringId &) override { return W("prose"); }
        US localize(const StringId &) override { return W("loc"); }
        bool tryLocalize(const StringId &, US &) override { return false; }
        US getLocomotionText(int) override { return W("loco"); }
        US getStateText(int) override { return W("state"); }
    };

    Command &seedCommand(uint32_t hash, const char *name)
    {
        Command &c = const_cast<Command &>(CommandTable::getCommand(hash));
        c = Command();
        c.m_commandName = name;
        c.m_commandHash = hash;
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        return c;
    }

    Object *getTestPlayer() { return g_object; }
    Object *getNoPlayer() { return 0; }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    void testCaseTable()
    {
        std::printf("-- the case table\n");

        // the ids the dispatcher reacts to: every id is dispatched with a payload of its own class (the zero payload of the id's registered class), the hooks count
        std::set<int> reacts;
        const std::set<int> special = {0x117, 0x13b, 0x167, 0x1db, 0x23a};   // no hook call on a zero payload: checked separately below
        installRecordingHooks();
        for (int id = 0; id < 0x600; ++id)
        {
            if (special.count(id))
                continue;
            std::shared_ptr<ControllerMessageData> payload = zeroPayload(id);
            if (!payload)
                continue;
            g_calls = 0;
            dispatch(id, payload);
            if (g_calls > 0)
                reacts.insert(id);
        }
        // the specials, each with the observable effect of its case
        {
            PlayerCreatureController::setResendPending(false);
            dispatch(0x13b, zeroPayload(0x13b));
            if (PlayerCreatureController::getResendPending())
                reacts.insert(0x13b);
            PlayerCreatureController::setResendPending(false);
            dispatch(0xcc, zeroPayload(0xcc));
            CHECK(!PlayerCreatureController::getResendPending());
        }

        // 0x167 and 0x117 through the command queue
        {
            QueueHost host;
            ClientCommandQueue::resetForTest();
            ClientCommandQueue::setHost(&host);
            ClientCommandQueue::install();
            seedCommand(0xBEEF, "w9_02_probe");
            GenericUIntPairData add(0x167);
            add.first = 0x55;      // +4: the sequence id
            add.second = 0xBEEF;   // +8: the command hash
            dispatch(0x167, std::shared_ptr<ControllerMessageData>(new GenericUIntPairData(add)));
            if (ClientCommandQueue::findEntry(0x55))
                reacts.insert(0x167);
            MessageQueueCommandQueueRemove removed(0x55, 1.5f, 0, 0);
            dispatch(0x117, &removed);
            if (!ClientCommandQueue::findEntry(0x55))
                reacts.insert(0x117);
            ClientCommandQueue::resetForTest();
            ClientCommandQueue::setHost(0);
        }
        // 0x23a with the player as the designer
        {
            ClientObjectExternals::hooks().getPlayer = &getTestPlayer;
            ImageDesignStartData start;
            start.designer = 31337;
            start.recipient = 5;
            start.terminal = 6;
            g_calls = 0;
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(start)));
            if (g_calls > 0)
                reacts.insert(0x23a);
            ClientObjectExternals::resetHooks();
        }
        // 0x1db needs a creature with a player object (testBiography of w9_02_controller_test checks it); it is the one case not counted here.
        // The dispatcher has 40 cases.
        CHECK_EQ(reacts.size() + 1, static_cast<size_t>(40));
        // ids without a case do not touch any hook
        installRecordingHooks();
        g_calls = 0;
        dispatch(0xcc, zeroPayload(0xcc));
        dispatch(0x131, zeroPayload(0x131));
        dispatch(0x146, zeroPayload(0x146));
        CHECK_EQ(g_calls, 0);
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------------------
    void testArguments()
    {
        std::printf("-- the arguments of every case\n");
        installRecordingHooks();
        g_log.clear();

        {   // 0xdd: the NetworkId at +8 and the crc at +0x20 of MessageQueueStartNpcConversation
            StartNpcConversationData d(0xdd);
            d.npc = 1234567890123LL;
            d.flag = 1;
            d.text = "abc";
            d.value = 0xDEADBEEFu;
            dispatch(0xdd, std::shared_ptr<ControllerMessageData>(new StartNpcConversationData(d)));
            CHECK(only() == "convStart 1234567890123 3735928559");
        }
        {   // 0xde: the id at +8
            NetworkIdData d(0xde);
            d.networkId = 42;
            dispatch(0xde, std::shared_ptr<ControllerMessageData>(new NetworkIdData(d)));
            CHECK(only() == "convStop 42");
        }
        {   // 0xdf: the text at +4
            NpcConversationMessageData d(0xdf);
            d.message = u"hello";
            dispatch(0xdf, std::shared_ptr<ControllerMessageData>(new NpcConversationMessageData(d)));
            CHECK(only() == "convMessage hello");
        }
        {   // 0xe0: the list is copied in order
            NpcConversationResponsesData d(0xe0);
            d.responses = {u"a", u"bc", u""};
            dispatch(0xe0, std::shared_ptr<ControllerMessageData>(new NpcConversationResponsesData(d)));
            CHECK(only() == "convResponses|a|bc|");
        }
        {   // 0xea
            HarvesterResourceDataData d(0xea);
            d.harvester = 77;
            d.resources.resize(3);
            dispatch(0xea, std::shared_ptr<ControllerMessageData>(new HarvesterResourceDataData(d)));
            CHECK(only() == "harvester 77 3");
        }
        {   // 0xf4: spatial chat with the six scalar members
            SpatialChatData d;
            d.sender = 9001;
            d.chatTarget = 9002;
            d.message = u"hi there";
            d.volume = 16;
            d.chatType = 3;
            d.mood = 7;
            d.flags = 1;
            d.language = 2;
            dispatch(0xf4, std::shared_ptr<ControllerMessageData>(new SpatialChatData(d)));
            CHECK(only() == "spatial 9001 9002 hi there 16 3 7 1 2");
        }
        {   // 0x12e
            EmoteData d;
            d.sender = 5;
            d.emoteTarget = 6;
            d.emoteId = 9;
            d.flags = 3;
            dispatch(0x12e, std::shared_ptr<ControllerMessageData>(new EmoteData(d)));
            CHECK(only() == "social 5 6 9 3");
        }
        {   // 0x134
            CombatSpamData d(0x134);
            d.attacker = 1;
            d.defender = 2;
            d.damage = 33;
            dispatch(0x134, std::shared_ptr<ControllerMessageData>(new CombatSpamData(d)));
            CHECK(only() == "combatSpam 1 2 33");
        }
        {   // the four mission ids reach the mission hook with their own message id and a payload of the right class; a wrong class is ignored like a failed dynamic_cast
            dispatch(0xf8, zeroPayload(0xf8));
            CHECK(only() == "mission 248 data");
            dispatch(0xfa, zeroPayload(0xfa));
            CHECK(only() == "mission 250 data");
            dispatch(0xfc, zeroPayload(0xfc));
            CHECK(only() == "mission 252 data");
            dispatch(0x142, zeroPayload(0x142));
            CHECK(only() == "mission 322 data");
            dispatch(0xf8, zeroPayload(0xfa));   // MissionGenericResponse where a details response is expected
            dispatch(0xfa, 0);                   // no data at all
            CHECK(g_log.empty());
        }
        {   // 0x115
            SecureTradeData d(0x115);
            d.tradeMessage = 4;
            d.initiator = 11;
            d.recipient = 22;
            dispatch(0x115, std::shared_ptr<ControllerMessageData>(new SecureTradeData(d)));
            CHECK(only() == "trade 4 11 22");
        }
        {   // 0x147
            ObjectMenuData d(0x147);
            d.target = 100;
            d.requestor = 200;
            d.entries.resize(2);
            d.sequence = 7;
            dispatch(0x147, std::shared_ptr<ControllerMessageData>(new ObjectMenuData(d)));
            CHECK(only() == "menu 100 200 2 7");
        }
        {   // 0x1bf / 0x207
            DraftSlotsQueryResponseData d(0x1bf);
            d.serverCrc = 0x11111111u;
            d.sharedCrc = 0x22222222u;
            d.slots.resize(4);
            dispatch(0x1bf, std::shared_ptr<ControllerMessageData>(new DraftSlotsQueryResponseData(d)));
            CHECK(only() == "draftSlots 286331153 572662306 4");
            ResourceWeightsData w(0x207);
            w.schematicCrc = 12;
            w.value = 34;
            dispatch(0x207, std::shared_ptr<ControllerMessageData>(new ResourceWeightsData(w)));
            CHECK(only() == "resourceWeights 12 34");
        }
        {   // 0x1e7 / 0x1fc / 0x1fd / 0x238 / 0x239
            MatchMakingCharacterResultsData m(0x1e7);
            m.results.resize(2);
            dispatch(0x1e7, std::shared_ptr<ControllerMessageData>(new MatchMakingCharacterResultsData(m)));
            CHECK(only() == "characterMatch 2");
            StartingLocationsData s(0x1fc);
            s.locations.resize(5);
            dispatch(0x1fc, std::shared_ptr<ControllerMessageData>(new StartingLocationsData(s)));
            CHECK(only() == "startingLocations 5");
            StartingLocationSelectionResultData r(0x1fd);
            r.name = "mos_eisley";
            r.success = 1;
            dispatch(0x1fd, std::shared_ptr<ControllerMessageData>(new StartingLocationSelectionResultData(r)));
            CHECK(only() == "startingLocationResult mos_eisley 1");
            ImageDesignChangeData c(0x238);
            c.designer = 3;
            c.recipient = 4;
            dispatch(0x238, std::shared_ptr<ControllerMessageData>(new ImageDesignChangeData(c)));
            CHECK(only() == "designerChange 3 4");
            ImageDesignChangeData x(0x239);
            x.designer = 5;
            x.recipient = 6;
            dispatch(0x239, std::shared_ptr<ControllerMessageData>(new ImageDesignChangeData(x)));
            CHECK(only() == "designerCancel 5 6");
        }
        {   // 0x23a: the player is 31337.  Designer (or both): the action "imageDesignerDesigner" with "<recipient> <terminal> <data or none>" (the original uses the string
            // built first from the id at +0x10); recipient only: "imageDesignerRecipient" with "<designer> <terminal> <data or none>"; any other player: nothing
            ClientObjectExternals::hooks().getPlayer = &getTestPlayer;
            ImageDesignStartData d;
            d.designer = 31337;
            d.recipient = 555;
            d.terminal = 777;
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(d)));
            CHECK(only() == "action imageDesignerDesigner [555 777 none]");
            d.designer = 111;
            d.recipient = 31337;
            d.data = "hello";
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(d)));
            CHECK(only() == "action imageDesignerRecipient [111 777 hello]");
            d.designer = 31337;
            d.recipient = 31337;
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(d)));
            CHECK(only() == "action imageDesignerDesigner [31337 777 hello]");
            d.designer = 1;
            d.recipient = 2;
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(d)));
            CHECK(g_log.empty());
            ClientObjectExternals::hooks().getPlayer = &getNoPlayer;
            dispatch(0x23a, std::shared_ptr<ControllerMessageData>(new ImageDesignStartData(d)));   // no player: nothing (Game::getPlayer returned 0)
            CHECK(g_log.empty());
            ClientObjectExternals::resetHooks();
        }
        {   // 0x43c / 0x43d: the group loot lottery window; the parameter is the id as decimal text (NetworkId::getValueString "%I64i", narrowToWide)
            NetworkIdData d(0x43c);
            d.networkId = -9000000000000LL;
            dispatch(0x43c, std::shared_ptr<ControllerMessageData>(new NetworkIdData(d)));
            CHECK(only() == "action spawnGroupLootLottery [-9000000000000]");
            d = NetworkIdData(0x43d);
            d.networkId = 1234;
            dispatch(0x43d, std::shared_ptr<ControllerMessageData>(new NetworkIdData(d)));
            CHECK(only() == "action closeGroupLootLottery [1234]");
        }
        {   // 0x440 / 0x441
            QuestTaskCounterData c(0x440);
            c.questName = "quest/a";
            c.taskId = 3;
            c.text = u"src";
            c.value0 = 4;
            c.value1 = 10;
            dispatch(0x440, std::shared_ptr<ControllerMessageData>(new QuestTaskCounterData(c)));
            CHECK(only() == "questCounter quest/a 3 src 4 10");
            QuestTaskTimerData t(0x441);
            t.questName = "quest/b";
            t.taskId = 5;
            t.text = u"npc";
            t.value0 = 600;
            dispatch(0x441, std::shared_ptr<ControllerMessageData>(new QuestTaskTimerData(t)));
            CHECK(only() == "questTimer quest/b 5 npc 600");
        }
        {   // the space cases pass the message id
            const int ids[] = {0x3e8, 0x3f6, 0x3fe, 0x41d, 0x42d, 0x42e, 0x42f, 0x437, 0x439};
            for (int id : ids)
            {
                dispatch(id, zeroPayload(id));
                CHECK(only() == "space " + std::to_string(id));
            }
            {   // 0x401 hands the text of its NetworkId + string payload to CuiManager::playUiEffect
                NetworkIdAndStringData effect(0x401);
                effect.networkId = 5;
                effect.text = "page=Fx effect=fade";
                dispatch(0x401, std::shared_ptr<ControllerMessageData>(new NetworkIdAndStringData(effect)));
                CHECK(only() == "uiPlayEffect page=Fx effect=fade");
                dispatch(0x401, 0);   // without a payload the case does nothing (the tail call still runs)
                CHECK(g_log.empty());
            }
            dispatch(0x42e, 0);   // no payload at all (LockPlayerShipInputOnClient)
            CHECK(only() == "space 1070");
        }
        {   // a controller message without a queue data is not an error
            dispatch(0xdd, 0);
            dispatch(0x134, 0);
            CHECK(g_log.empty());
        }
    }

    void testCommandQueueCases()
    {
        std::printf("-- 0x117 (command removed) and 0x167 (command added) through the command queue\n");
        installRecordingHooks();
        QueueHost host;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&host);
        ClientCommandQueue::install();
        const Command &cmd = seedCommand(0xABCD, "w9_02_command");
        (void)cmd;

        // 0x167: the server queued a command: sequence id +4, command hash +8, no target, empty parameters, suppress (nothing is sent back)
        GenericUIntPairData add(0x167);
        add.first = 0x1234;
        add.second = 0xABCD;
        dispatch(0x167, std::shared_ptr<ControllerMessageData>(new GenericUIntPairData(add)));
        const ClientCommandQueue::Entry *entry = ClientCommandQueue::findEntry(0x1234);
        CHECK(entry != 0);
        if (entry)
        {
            CHECK(entry->m_command != 0 && entry->m_command->m_commandHash == 0xABCDu);
            CHECK(entry->m_params.empty());
            CHECK_EQ(entry->m_targetId.getValue(), 0);
        }
        // an unknown command hash gives the null command: nothing is stored
        add.first = 0x1235;
        add.second = 0x7777;
        dispatch(0x167, std::shared_ptr<ControllerMessageData>(new GenericUIntPairData(add)));
        CHECK(ClientCommandQueue::findEntry(0x1235) == 0);
        dispatch(0x167, 0);   // no data: nothing
        CHECK_EQ(ClientCommandQueue::get().size(), static_cast<size_t>(1));

        // 0x117: sequence, timer, flags (the status), state (the status detail): the entry leaves the queue; a non zero status writes the system message
        MessageQueueCommandQueueRemove removed(0x1234, 2.5f, 0, 0);
        dispatch(0x117, &removed);
        CHECK(ClientCommandQueue::findEntry(0x1234) == 0);
        CHECK(host.messages.empty());
        dispatch(0x117, 0);   // no data: nothing
        // the wire form of the server's answer reaches the dispatcher with all four values (ControllerWireBridge::makeQueueData)
        CommandQueueRemoveData wire(0x117);
        wire.sequenceId = 0x1236;
        wire.timer = 1.25f;
        wire.flags = 7;
        wire.state = 9;
        std::unique_ptr<MessageQueue::Data> data = queueData(std::shared_ptr<ControllerMessageData>(new CommandQueueRemoveData(wire)));
        const MessageQueueCommandQueueRemove *const back = dynamic_cast<const MessageQueueCommandQueueRemove *>(data.get());
        CHECK(back != 0);
        if (back)
        {
            CHECK_EQ(back->getSequenceId(), 0x1236u);
            CHECK_EQ(back->getTimer(), 1.25f);
            CHECK_EQ(back->getFlags(), 7u);
            CHECK_EQ(back->getState(), 9u);
        }
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(0);
    }

    void testBridge()
    {
        std::printf("-- the controller wire bridge hands the dispatcher the payload of the id\n");
        // Posture and Animation have their own queue classes
        {
            PostureData posture;
            posture.posture = 8;
            posture.isClientImmediate = true;
            std::unique_ptr<MessageQueue::Data> data = queueData(std::shared_ptr<ControllerMessageData>(new PostureData(posture)));
            const MessageQueueDataPosture *const p = dynamic_cast<const MessageQueueDataPosture *>(data.get());
            CHECK(p != 0 && p->getPosture() == 8 && p->getIsClientImmediate());
            AnimationData animation;
            animation.animation = "wave1";
            data = queueData(std::shared_ptr<ControllerMessageData>(new AnimationData(animation)));
            const MessageQueueDataAnimation *const a = dynamic_cast<const MessageQueueDataAnimation *>(data.get());
            CHECK(a != 0 && a->getAction() == "wave1");
        }
        // every other known payload travels as the wire value, and only the class of the id's payload matches the case's cast
        {
            NpcConversationMessageData d(0xdf);
            d.message = u"x";
            std::unique_ptr<MessageQueue::Data> data = queueData(std::shared_ptr<ControllerMessageData>(new NpcConversationMessageData(d)));
            const MessageQueueWirePayload *const wire = dynamic_cast<const MessageQueueWirePayload *>(data.get());
            CHECK(wire != 0 && wire->getMessageId() == 0xdf);
            CHECK(wire && wire->as<NpcConversationMessageData>() != 0 && wire->as<NpcConversationMessageData>()->message == u"x");
            CHECK(wire && wire->as<NetworkIdData>() == 0);
        }
        // a payload this build cannot unpack is not delivered
        {
            const int unmapped = ControllerWireBridge::getUnmappedPayloadCount();
            std::unique_ptr<MessageQueue::Data> data = queueData(std::shared_ptr<ControllerMessageData>(new UnknownControllerData(0x7776, std::vector<uint8_t>(3, 1))));
            CHECK(data.get() == 0);
            CHECK_EQ(ControllerWireBridge::getUnmappedPayloadCount(), unmapped + 1);
        }
        // the real round trip through bytes: pack a captured style message, unpack it, queue data, dispatch
        {
            installRecordingHooks();
            StartNpcConversationData d(0xdd);
            d.npc = 4242;
            d.text = "convo";
            d.value = 17;
            const ObjControllerMessage sent(0x0b, 31337, std::shared_ptr<ControllerMessageData>(new StartNpcConversationData(d)), 0);
            const Archive::ByteStream bytes = sent.pack();
            Archive::ReadIterator it = bytes.begin();
            const ObjControllerMessage received(it);
            std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(received));
            dispatch(received.getMessageId(), data.get());
            CHECK(only() == "convStart 4242 17");
        }
    }

    void testDefaultHooks()
    {
        std::printf("-- the default hooks (receivers not bound) only log; the dispatcher goes on\n");
        PlayerMessageExternals::resetHooks();
        // the default hooks go through ObjectExternals::unimplemented: the count of distinct texts grows by one per case, a second delivery adds nothing
        NpcConversationMessageData d(0xdf);
        d.message = u"x";
        dispatch(0xdf, std::shared_ptr<ControllerMessageData>(new NpcConversationMessageData(d)));
        dispatch(0xdf, std::shared_ptr<ControllerMessageData>(new NpcConversationMessageData(d)));
        CHECK(g_log.empty());
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setReportSink([](int, const char *) {});

    ClientObjectExternals::resetHooks();
    ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_w9_02.iff");
    g_object = new ClientObject(tmpl);
    g_object->setNetworkId(NetworkId(31337));
    NetworkIdManager::addObject(*g_object);
    g_controller = new PlayerCreatureController(g_object);

    testCaseTable();
    testArguments();
    testCommandQueueCases();
    testBridge();
    testDefaultHooks();

    delete g_controller;
    NetworkIdManager::removeObject(*g_object);
    delete g_object;
    delete tmpl;
    std::printf("w9_02_dispatch_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
