// w18_02_conversation_test -- the NPC conversation end to end with the bytes the Core3 server writes
// (MMOCoreORB/src/server/zone/packets/object/StartNpcConversation.h, NpcConversationMessage.h, StringList.h, StopNpcConversation.h and
// NpcConversation{Start,Select,Stop}Command.h) and the real receivers of the client:
//
//   the player talks to an NPC (radial menu CONVERSE_START / the "conversationStart" command) -> "npcConversationStart" at the NPC
//   StartNpcConversation (controller message 0xDD)  ObjControllerMessage -> ControllerWireBridge::makeQueueData -> PlayerCreatureController::handleMessage ->
//      PlayerMessageBindings -> CuiConversationManager::setTarget
//   NpcConversationMessage (0xDF)  a Unicode line, or Core3's StringIdChatParameter (the out-of-band prose package after a NUL) -> issueMessage -> the NPC "says" it
//   StringList (0xE0)  the response list -> setResponses (ResponsesChanged, the console text)
//   the player picks a response (the conversationResponseN actions, the conversation menu) -> "npcConversationSelect" with the index as Core3's
//      Integer::valueOf reads it
//   StopNpcConversation (0xDE) / "conversationStop" -> "npcConversationStop"
//
// No client install needed (the string tables are missing: StringId::localize gives "[table]:text").
#include "TestHarness.h"
#include "W1802Support.h"

#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "CommandCppFuncs.h"
#include "CommandHandlers.h"
#include "CommandTable.h"
#include "ControllerWireBridge.h"
#include "CreatureBuildingExternals.h"
#include "CuiActionManager.h"
#include "CuiChatTypes.h"
#include "CuiConversationManager.h"
#include "CuiManagersHost.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageBindings.h"
#include "PlayerMessageExternals.h"
#include "ProsePackageManagerClient.h"
#include "Transform.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace W1802;

namespace
{
    const int64_t kPlayer = 4242;
    const int64_t kNpc = 0x0000000700000011ll;

    // the host the manager reaches the game through: the command queue, the player, the spatial chat sink and the conversation actions (ClientGameHosts' ManagersHost does the
    // same over Game; its registration of the six actions is checked in w17_01_hosts_test)
    struct ConversationAction : public CuiAction
    {
        virtual bool performAction(const std::string &id, const Unicode::String &) const { return CuiConversationManager::performAction(id); }
    };
    ConversationAction g_action;

    struct SpatialLine
    {
        int64_t source, target;
        std::string text;
        int volume;
        bool chatBox, bubble;
    };
    std::vector<SpatialLine> g_spoken;
    std::vector<int64_t> g_bubblesCleared;

    class Host : public CuiManagersHost
    {
    public:
        virtual bool hasPlayer() { return true; }
        virtual bool hasPlayerCreature() { return true; }
        virtual bool playerHasController() { return true; }
        virtual NetworkId getPlayerNetworkId() { return NetworkId(kPlayer); }
        virtual bool isOfflineMode() { return false; }
        virtual int getPlayerSeatType() { return 0; }
        virtual uint32_t enqueueCommand(uint32_t hash, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(hash, target, params); }
        virtual uint32_t enqueueCommand(const std::string &name, const NetworkId &target, const Unicode::String &params) { return ClientCommandQueue::enqueueCommand(name, target, params); }
        virtual void processSpatialChat(const MessageQueueSpatialChat &chat, bool chatBoxOk, bool chatBubbleOk)
        {
            SpatialLine l = { chat.sourceId, chat.targetId, text(chat.text), chat.volume, chatBoxOk, chatBubbleOk };
            g_spoken.push_back(l);
        }
        virtual void clearChatBubblesFor(const NetworkId &id) { g_bubblesCleared.push_back(id.getValue()); }
        virtual void performAction(const std::string &id, const Unicode::String &params) { CuiActionManager::performAction(id, params); }
        virtual void addConversationActions()
        {
            for (int i = 0; i < 6; ++i)
                CuiActionManager::addAction(CuiConversationManager::cs_actionNames[i], &g_action, false);
        }
        virtual void removeConversationActions() { CuiActionManager::removeAction(&g_action); }
    };

    // the prose package manager's seams: the objects by id, no grammar table, the variables left alone
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        virtual void *getObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
        virtual bool getRawMessage(const StringId &, void *, void *, Unicode::String &) { return false; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &) { return raw; }
    };

    struct Emits
    {
        Emits() { cb.connect(*this, &Emits::onTarget, static_cast<CuiConversationManager::Messages::TargetChanged *>(nullptr));
                  cb.connect(*this, &Emits::onResponses, static_cast<CuiConversationManager::Messages::ResponsesChanged *>(nullptr));
                  cb.connect(*this, &Emits::onConsole, static_cast<CuiConversationManager::Messages::ConsoleOutput *>(nullptr));
                  cb.connect(*this, &Emits::onEnded, static_cast<CuiConversationManager::Messages::ConversationEnded *>(nullptr)); }
        ~Emits() { cb.disconnect(*this, &Emits::onTarget, static_cast<CuiConversationManager::Messages::TargetChanged *>(nullptr));
                   cb.disconnect(*this, &Emits::onResponses, static_cast<CuiConversationManager::Messages::ResponsesChanged *>(nullptr));
                   cb.disconnect(*this, &Emits::onConsole, static_cast<CuiConversationManager::Messages::ConsoleOutput *>(nullptr));
                   cb.disconnect(*this, &Emits::onEnded, static_cast<CuiConversationManager::Messages::ConversationEnded *>(nullptr)); }
        void onTarget(const bool &) { log.push_back("target"); }
        void onResponses(const bool &) { log.push_back("responses"); }
        void onConsole(const Unicode::String &t) { log.push_back("console:" + text(t)); }
        void onEnded(const bool &) { log.push_back("ended"); }
        int count(const std::string &e) const { int n = 0; for (size_t i = 0; i < log.size(); ++i) n += log[i] == e ? 1 : 0; return n; }
        std::vector<std::string> log;
        MessageDispatch::Callback cb;
    };

    PlayerCreatureController *g_controller = nullptr;
    RecordingQueueHost *g_queue = nullptr;

    // GameNetwork::receiveObjControllerMessage: the message unpacked from the Core3 bytes, its payload as the controller's queue data, then the controller
    void receive(const Core3Writer &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const ObjControllerMessage message(ri);
        std::unique_ptr<MessageQueue::Data> data(ControllerWireBridge::makeQueueData(message));
        CHECK(data != nullptr);
        g_controller->handleMessage(message.getMessageId(), message.getValue(), data.get(), message.getFlags());
    }

    // server/zone/packets/object/StartNpcConversation.h
    Core3Writer startNpcConversation(uint64_t npc, uint8_t starter, const std::string &ascii, uint32_t crc)
    {
        Core3Writer w = objectControllerMessage(kPlayer, 0x0B, 0xDD);
        w.insertLong(npc);
        w.insertByte(starter);
        w.insertAscii(ascii);
        w.insertInt(crc);
        return w;
    }

    // NpcConversationMessage(creo, UnicodeString)
    Core3Writer npcConversationMessage(const std::string &message)
    {
        Core3Writer w = objectControllerMessage(kPlayer, 0x0B, 0xDF);
        w.insertUnicode(message);
        return w;
    }

    // NpcConversationMessage(creo, StringIdChatParameter&): int size (UTF-16 units), short 0, then ChatParameter::insertToMessage: a short placeholder (1 when the length is
    // odd, with one pad byte), the type byte 1, the int 0xFFFFFFFF (position -1) and StringIdChatParameter::addToPacketStream
    Core3Writer npcConversationStringId(const std::string &file, const std::string &id, int digit = 0)
    {
        Core3Writer w = objectControllerMessage(kPlayer, 0x0B, 0xDF);
        const size_t sizeOffset = w.engineSize();
        w.insertInt(0);
        w.insertShort(0);
        const size_t offset = w.engineSize();
        w.insertShort(0);
        w.insertByte(1);
        w.insertInt(0xFFFFFFFFu);
        w.insertAscii(file);
        w.insertInt(0);
        w.insertAscii(id);
        for (int i = 0; i < 3; ++i)                                                            // TU, TT, TO: no pointer, no file, no string id, no text
        {
            w.insertLong(0);
            w.insertAscii("");
            w.insertInt(0);
            w.insertAscii("");
            w.insertUnicode("");
        }
        w.insertInt(static_cast<uint32_t>(digit));
        w.insertFloat(0.0f);
        w.insertByte(0);
        if ((w.engineSize() - offset) & 1)
        {
            w.insertByte(0);
            w.putShortAt(offset, 1);
        }
        w.putIntAt(sizeOffset, static_cast<uint32_t>((w.engineSize() - sizeOffset - 4) / 2));
        return w;
    }

    // StringList: a placeholder count byte at engine offset 30 that insertOption updates
    Core3Writer stringList(const std::vector<std::string> &options)
    {
        Core3Writer w = objectControllerMessage(kPlayer, 0x0B, 0xE0);
        w.insertByte(0);
        for (size_t i = 0; i < options.size(); ++i)
            w.insertUnicode(options[i]);
        w.b[30 - Core3Writer::kEngineHeader] = static_cast<uint8_t>(options.size());
        return w;
    }

    // StopNpcConversation
    Core3Writer stopNpcConversation(uint64_t npc)
    {
        Core3Writer w = objectControllerMessage(kPlayer, 0x0B, 0xDE);
        w.insertLong(npc);
        return w;
    }

    // =========================================================================================================================================================== 1
    void testWholeConversation()
    {
        std::printf("-- a conversation: conversationStart, StartNpcConversation, NpcConversationMessage x2, StringList, the response, StopNpcConversation (Core3 bytes)\n");
        CuiActionManager::install();
        Host host;
        CuiManagersHost::setHost(&host);
        CuiConversationManager::install();                                                    // addConversationActions through the host
        CuiConversationManager::resetForTest();
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);
        Emits emits;
        g_spoken.clear();
        g_queue->sent.clear();

        // the player starts the conversation: the NPC gets "npcConversationStart" ("0 ": CS_Player, no further argument; NpcConversationStartCommand ignores them)
        run("conversationStart", kNpc);
        CHECK(g_queue->hasCommand("npcConversationStart", kNpc, "0 "));
        CHECK(!CuiConversationManager::getTarget().isValid());                                   // nothing happens until the server answers

        // StartNpcConversation(creo, npc, starter 0, "", crc 0): the partner is set, the old chat bubbles of the NPC go
        receive(startNpcConversation(static_cast<uint64_t>(kNpc), 0, "", 0));
        CHECK(CuiConversationManager::getTarget().getNetworkId().getValue() == kNpc);
        CHECK_EQ(CuiConversationManager::getAppearanceOverrideTemplateCrc(), 0u);
        CHECK_EQ(emits.count("target"), 1);
        CHECK(g_bubblesCleared.size() == 1 && g_bubblesCleared[0] == kNpc);

        // NpcConversationMessage(creo, UnicodeString): the NPC says the line (the chat box, no bubble; the source is the NPC, the target the player, volume 255)
        receive(npcConversationMessage("Greetings, traveller. What brings you to Mos Eisley?"));
        CHECK(text(CuiConversationManager::getLastMessage()) == "Greetings, traveller. What brings you to Mos Eisley?");
        CHECK_EQ(g_spoken.size(), static_cast<size_t>(1));
        if (g_spoken.size() == 1)
        {
            CHECK(g_spoken[0].source == kNpc && g_spoken[0].target == kPlayer && g_spoken[0].volume == 255);
            CHECK(g_spoken[0].chatBox && !g_spoken[0].bubble);
            CHECK(g_spoken[0].text == "Greetings, traveller. What brings you to Mos Eisley?");
        }

        // NpcConversationMessage(creo, StringIdChatParameter): NUL, then the out-of-band package (position -1, type 1 = ProsePackage); the line is the localized string id
        receive(npcConversationStringId("conversation/c_newbie_hunter", "s_1100", 0));         // an even length
        CHECK(text(CuiConversationManager::getLastMessage()) == "[conversation/c_newbie_hunter]:s_1100");
        receive(npcConversationStringId("conversation/c_newbie_hunter", "s_110", 7));          // an odd length: Core3 pads one byte and sets the placeholder to 1
        CHECK(text(CuiConversationManager::getLastMessage()) == "[conversation/c_newbie_hunter]:s_110");
        CHECK_EQ(g_spoken.size(), static_cast<size_t>(3));

        // StringList: the options (a string id reference and a plain text); the console text numbers them
        emits.log.clear();
        receive(stringList({ "@conversation/c_newbie_hunter:s_1101", "Goodbye." }));
        CHECK_EQ(CuiConversationManager::getResponses().size(), static_cast<size_t>(2));
        if (CuiConversationManager::getResponses().size() == 2)
        {
            CHECK(text(CuiConversationManager::getResponses()[0]) == "@conversation/c_newbie_hunter:s_1101");
            CHECK(text(CuiConversationManager::getResponses()[1]) == "Goodbye.");
        }
        CHECK_EQ(emits.count("responses"), 1);
        CHECK(emits.count("console:0    @conversation/c_newbie_hunter:s_1101\n1    Goodbye.\n") == 1);

        // the player picks the second response (hot key 2 -> the action conversationResponse1 -> respond): "npcConversationSelect" with "1", Integer::valueOf reads it;
        // the list is gone until the server sends the next one
        g_queue->sent.clear();
        emits.log.clear();
        CHECK(CuiActionManager::performAction("conversationResponse1", Unicode::String()));
        {
            const SentCommand *const c = g_queue->find("npcConversationSelect");
            CHECK(c != nullptr);
            if (c)
            {
                CHECK(c->target == 0);
                Core3Tokenizer t(c->params);
                CHECK(t.hasMoreTokens() && t.getIntToken() == 1);
            }
        }
        CHECK(CuiConversationManager::getResponses().empty());
        CHECK_EQ(emits.count("responses"), 1);
        // a response that does not exist, and a second pick before the next list: nothing is sent
        g_queue->sent.clear();
        CHECK(CuiActionManager::performAction("conversationResponse5", Unicode::String()));   // the action is performed, respond() refuses
        CHECK(g_queue->find("npcConversationSelect") == nullptr);

        // the NPC answers, offers new options, then ends the conversation (StopNpcConversation): the partner is cleared, ConversationEnded is emitted; no extra line is spoken
        // because the player has answered since the last line
        receive(npcConversationMessage("Farewell."));
        receive(stringList({ "Thanks" }));
        CHECK_EQ(CuiConversationManager::getResponses().size(), static_cast<size_t>(1));
        emits.log.clear();
        g_spoken.clear();
        receive(stopNpcConversation(static_cast<uint64_t>(kNpc) + 1));                          // another NPC: ignored
        CHECK(CuiConversationManager::getTarget().getNetworkId().getValue() == kNpc);
        receive(stopNpcConversation(static_cast<uint64_t>(kNpc)));
        CHECK(!CuiConversationManager::getTarget().isValid());
        CHECK(CuiConversationManager::getResponses().empty());
        CHECK_EQ(emits.count("ended"), 1);
        CHECK_EQ(emits.count("target"), 1);

        ProsePackageManagerClient::setHost(nullptr);
        CuiManagersHost::setHost(nullptr);
        CuiConversationManager::remove();
        CuiActionManager::remove();
    }

    // =========================================================================================================================================================== 2
    void testStopFromTheClient()
    {
        std::printf("-- the player ends the conversation: conversationStop (Escape in the conversation menu does the same) -> \"npcConversationStop\"\n");
        CuiActionManager::install();
        Host host;
        CuiManagersHost::setHost(&host);
        CuiConversationManager::resetForTest();
        CuiConversationManager::install();
        Emits emits;
        receive(startNpcConversation(static_cast<uint64_t>(kNpc), 1, "", 0x12345678u));
        CHECK(CuiConversationManager::getTarget().getNetworkId().getValue() == kNpc);
        CHECK_EQ(CuiConversationManager::getAppearanceOverrideTemplateCrc(), 0x12345678u);     // the JTL appearance crc of Core3's trailing int
        g_queue->sent.clear();
        emits.log.clear();
        run("conversationStop", 0);
        CHECK(g_queue->hasCommand("npcConversationStop", 0, ""));
        CHECK(!CuiConversationManager::getTarget().isValid());
        CHECK_EQ(emits.count("ended"), 1);
        // the server's StopNpcConversation for the conversation that just ended is accepted too (the last target is remembered)
        emits.log.clear();
        receive(stopNpcConversation(static_cast<uint64_t>(kNpc)));
        CHECK_EQ(emits.count("ended"), 1);
        // starting a second conversation while one runs ends the first one on the server
        receive(startNpcConversation(static_cast<uint64_t>(kNpc), 0, "", 0));
        g_queue->sent.clear();
        run("conversationStart", kNpc + 5);
        CHECK(g_queue->hasCommand("npcConversationStop", 0, ""));
        CHECK(g_queue->hasCommand("npcConversationStart", kNpc + 5, "0 "));
        CuiManagersHost::setHost(nullptr);
        CuiConversationManager::remove();
        CuiActionManager::remove();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    CellProperty::install();
    installLocalization();
    ClientObjectExternals::resetHooks();
    CreatureBuildingExternals::resetHooks();
    PlayerMessageExternals::resetHooks();
    PlayerMessageBindings::install();

    CommandTable::clear();
    CommandCppFuncs::install();
    CommandHandlers::install();
    registerCommand("conversationStart", "conversationStart");
    registerCommand("conversationStop", "conversationStop");
    registerCommand("npcConversationStart");
    registerCommand("npcConversationStop");
    registerCommand("npcConversationSelect");

    RecordingQueueHost queue(kPlayer);
    g_queue = &queue;
    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&queue);
    ClientCommandQueue::install();

    ClientObjectTemplate *const tmpl = new ClientObjectTemplate("object/test/shared_w18_02_conversation.iff");
    ClientObject *const object = new ClientObject(tmpl);
    object->setNetworkId(NetworkId(kPlayer));
    g_controller = new PlayerCreatureController(object);

    const auto guarded = [](const char *name, const std::function<void()> &section) {
        try
        {
            section();
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL %s: exception: %s\n", name, e.what());
        }
    };
    guarded("conversation", []() { testWholeConversation(); });
    guarded("client stop", []() { testStopFromTheClient(); });

    delete g_controller;
    CommandHandlers::remove();
    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();
    std::printf("\nw18_02_conversation_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
