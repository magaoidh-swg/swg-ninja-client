// w18_02_handlers_test -- the client command functions of CommandCppFuncs (CommandHandlers.h), run the way the
// game runs them: a command row with a cppHook is enqueued in the real ClientCommandQueue (the radial menu, the toolbar, the command line, a macro) and
// ClientCommandQueue::executeClientCommands calls the hook with (command, actor, target, params).  Every expectation is derived by hand from the behaviour of the
// original client, or from what the Core3 server
// parses, never from the code under test.  No client install needed; the data tables the commands read are built in memory.
//
//   1. the binding table (48 functions under their original addresses, install / remove, the unbound space commands, the neighbours' handlers are left alone)
//   2. examine / notepad / questJournal (CuiActionManager::performAction)
//   3. open / openNewWindow / itemMail / destroyObject / conversationStart / conversationStop
//   4. pickup / equip / unequip / drop on a player creature with an inventory (the commands the server receives)
//   5. addMapLocation / getMapLocations (the messages as Core3 parses them) and the parameter parsers
//   6. consider, sysgroup, chatterSpeech, the friend / ignore commands, language
//   7. the CSR commands behind the administrator switch: the "/remote ..." lines
//   8. the managers host binding of the bank slot
#include "TestHarness.h"
#include "W1802World.h"

#include "CachedNetworkId.h"
#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CommandHandlers.h"
#include "CommandTable.h"
#include "CommunityManager.h"
#include "ConfigSharedObject.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCombatManager.h"
#include "CuiConversationManager.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMessageQueueManager.h"
#include "CuiPersistentMessageManager.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "GameLanguageManager.h"
#include "GameNetworkMessage.h"
#include "GameDataLocalization.h"
#include "MapLocationMessages.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NoRenderAppearance.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlanetMapManager.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "SpatialChatManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace W1802;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------- the world
    // (the object fixtures are in W1802Support.h: makeHolder / makeItem / addSlots / setArrangements / parentOf, the hooks bindObjectHooks)
    int64_t &g_nextId = W1802::nextId();
    bool &g_offline = W1802::offlineFlag();
    Object *&g_player = W1802::playerObject();

    // ---------------------------------------------------------------------------------------------------------------------------------- recording
    struct Recorder
    {
        std::vector<std::string> log;
        void clear() { log.clear(); }
        bool has(const std::string &e) const { for (size_t i = 0; i < log.size(); ++i) if (log[i] == e) return true; return false; }
    };

    // the chat output of the command functions (CommandCppFuncs::Services::printToChat) and the system messages (CuiSystemMessageManager)
    std::vector<std::string> g_chat;
    struct SystemMessages
    {
        std::vector<std::string> texts;
        void onReceived(const CuiSystemMessageManager::Messages::Received::Payload &data) { texts.push_back(text(data.translated)); }
    };

    // the "/remote ..." command lines (CuiMessageQueueManager::executeCommandByString emits them; the chat command parser answers them in the client)
    std::vector<std::string> g_remote;
    struct RemoteReceiver
    {
        void onRequest(std::pair<const std::string, bool> &request) { g_remote.push_back(request.first); }
    };

    // the commands the client sent to the server (the queue's host)
    RecordingQueueHost *g_queue = nullptr;

    void bindChat() { CommandCppFuncs::services().printToChat = [](const Unicode::String &t) { g_chat.push_back(text(t)); }; }

    void clearAll()
    {
        g_queue->sent.clear();
        g_queue->messages.clear();
        g_chat.clear();
        g_remote.clear();
    }

    std::string lastSentParams(const char *name)
    {
        const SentCommand *const c = g_queue->find(name);
        return c ? c->params : std::string("<none>");
    }

    // =========================================================================================================================================================== 1
    void testBindings()
    {
        std::printf("-- the binding table: every function under its original address (CommandCppFuncs::install registers the forwarders)\n");
        CommandHandlers::remove();
        const CommandHandlers::Binding *const bindings = CommandHandlers::bindings();
        const int count = CommandHandlers::bindingCount();
        CHECK_EQ(count, 48);
        std::set<uint32_t> addresses;
        for (int i = 0; i < count; ++i)
        {
            bool found = false;
            for (int e = 0; e < CommandCppFuncs::entryCount(); ++e)
                if (CommandCppFuncs::entries()[e].originalAddress == bindings[i].originalAddress)
                {
                    found = true;
                    CHECK_STR(CommandCppFuncs::entries()[e].name, bindings[i].name);
                }
            CHECK(found);
            addresses.insert(bindings[i].originalAddress);
            CHECK(CommandCppFuncs::getHandler(bindings[i].originalAddress) == nullptr);         // forwarders until bound
        }
        CHECK_EQ(addresses.size(), static_cast<size_t>(count));                                 // distinct functions

        // the space commands, the neighbours' commands and the functions CommandCppFuncs implements itself are not in the table
        const uint32_t notHere[] = { 0x0048dbf0, 0x0048df20, 0x0048e0e0, 0x0048e220, 0x0048e350, 0x0048e500, 0x0048e540, 0x0048de40, 0x0048e520, 0x0048e640,   // ship commands
                                     0x004891f0, 0x00489540, 0x00489560, 0x00489c30, 0x00489de0, 0x00489420, 0x004894b0,                                     // attack, trade, auctionUse, split, survey
                                     0x0048a870, 0x0048a980, 0x0048aa90, 0x0048aba0 };                                                                        // the tells
        for (size_t i = 0; i < sizeof(notHere) / sizeof(notHere[0]); ++i)
            CHECK(addresses.count(notHere[i]) == 0);

        // install / remove: a handler somebody else bound at one of the addresses comes back
        CommandCppFuncs::Func sentinel = [](const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) {};
        CommandCppFuncs::setHandler(0x00489a50, sentinel);
        CommandCppFuncs::setHandler(0x004891f0, sentinel);                                      // attack: a neighbour's handler stays
        CHECK(!CommandHandlers::isInstalled());
        CommandHandlers::install();
        CHECK(CommandHandlers::isInstalled());
        for (int i = 0; i < count; ++i)
            CHECK(CommandCppFuncs::getHandler(bindings[i].originalAddress) == bindings[i].function);
        CHECK(CommandCppFuncs::getHandler(0x004891f0) == sentinel);
        CommandHandlers::install();                                                             // idempotent
        CHECK(CommandCppFuncs::getHandler(0x00489a50) == bindings[9].function || CommandCppFuncs::getHandler(0x00489a50) != sentinel);
        CommandHandlers::remove();
        CHECK(!CommandHandlers::isInstalled());
        CHECK(CommandCppFuncs::getHandler(0x00489a50) == sentinel);
        for (int i = 0; i < count; ++i)
            if (bindings[i].originalAddress != 0x00489a50)
                CHECK(CommandCppFuncs::getHandler(bindings[i].originalAddress) == nullptr);
        CommandCppFuncs::setHandler(0x00489a50, nullptr);
        CommandCppFuncs::setHandler(0x004891f0, nullptr);
        CommandHandlers::install();
    }

    // =========================================================================================================================================================== 2
    void testActions()
    {
        std::printf("-- examine / notepad / questJournal: CuiActionManager::performAction\n");
        CuiActionManager::install();
        RecordingAction examine, notepad, journal;
        CuiActionManager::addAction("examine", &examine, false);
        CuiActionManager::addAction("notepad", &notepad, false);
        CuiActionManager::addAction("questJournal", &journal, false);

        // a target: its id as text (NetworkId::getValueString, "%I64i"), widened; the parameters are not read
        run("examine", 7001, "ignored");
        CHECK(examine.calls.size() == 1 && examine.calls[0] == "examine:7001");
        // no target: the parameters go through as they are (the "@<id>" form of the toolbar)
        run("examine", 0, "@12 two words");
        CHECK(examine.calls.size() == 2 && examine.calls[1] == "examine:@12 two words");
        // a 64 bit id keeps all its digits
        run("examine", 0x0000000500000001ll, "");
        CHECK(examine.calls.size() == 3 && examine.calls[2] == "examine:21474836481");
        // notepad / questJournal: always the empty string (the original pushes it)
        run("notepad", 0, "some text");
        run("notepad", 7001, "");
        CHECK(notepad.calls.size() == 2 && notepad.calls[0] == "notepad:" && notepad.calls[1] == "notepad:");
        run("questJournal", 7001, "x");
        CHECK(journal.calls.size() == 1 && journal.calls[0] == "questJournal:");
        // an action nobody registered does not fail
        CuiActionManager::removeAction(&examine);
        run("examine", 5, "");
        CHECK_EQ(examine.calls.size(), static_cast<size_t>(3));
        CuiActionManager::removeAction(&notepad);
        CuiActionManager::removeAction(&journal);
        CuiActionManager::remove();
    }

    // =========================================================================================================================================================== 3
    struct OpenLog
    {
        std::vector<std::string> log;
        void onOpen(const CuiInventoryManager::Messages::ItemOpenRequest::Payload &p) { log.push_back("open:" + std::to_string(p.first->getNetworkId().getValue()) + ":" + p.second); }
        void onOpenNew(const CuiInventoryManager::Messages::ItemOpenRequestNewWindow::Payload &p) { log.push_back("window:" + std::to_string(p.first->getNetworkId().getValue()) + ":" + p.second); }
    };
    struct MailLog
    {
        std::vector<int64_t> attached;
        void onAttach(const ClientObject &o) { attached.push_back(o.getNetworkId().getValue()); }
    };

    void testContainerCommands(TestManagers &managers)
    {
        std::printf("-- open / openNewWindow (requestItemOpen), itemMail, destroyObject, conversationStart / Stop\n");
        g_offline = false;
        ClientObject *const chest = makeHolder();
        const int64_t chestId = chest->getNetworkId().getValue();

        // open: online and not observed yet, the server is asked: "openContainer" with "<sequence> <slot>" (Core3 OpenContainerCommand reads the arguments), nothing opens yet
        OpenLog opened;
        MessageDispatch::Callback callback;
        callback.connect(opened, &OpenLog::onOpen, static_cast<CuiInventoryManager::Messages::ItemOpenRequest *>(nullptr));
        callback.connect(opened, &OpenLog::onOpenNew, static_cast<CuiInventoryManager::Messages::ItemOpenRequestNewWindow *>(nullptr));
        clearAll();
        run("open", chestId);
        {
            const SentCommand *const c = g_queue->find("openContainer");
            CHECK(c != nullptr && c->target == chestId);
            if (c)
            {
                // "%d %s" of the sequence and the empty slot name
                Core3Tokenizer t(c->params);
                CHECK(t.hasMoreTokens());
                CHECK(t.getIntToken() >= 1);
                CHECK(!t.hasMoreTokens());
                CHECK(c->params.size() > 1 && c->params[c->params.size() - 1] == ' ');
            }
            CHECK(opened.log.empty());
        }
        // a vanished object does nothing
        clearAll();
        run("open", 424242);
        CHECK(g_queue->find("openContainer") == nullptr);

        // the server answered (ClientOpenContainerMessage -> handleItemOpen): the container is observed, the next open reaches the window directly
        CuiInventoryManager::handleItemOpen(*chest, std::string(), 0, 0, true, 1);
        opened.log.clear();
        clearAll();
        run("open", chestId);
        CHECK(g_queue->find("openContainer") == nullptr);
        CHECK(opened.log.size() == 1 && opened.log[0] == "open:" + std::to_string(chestId) + ":");
        // openNewWindow: the same call with newWindow set -> the other transceiver
        opened.log.clear();
        run("openNewWindow", chestId);
        CHECK(opened.log.size() == 1 && opened.log[0] == "window:" + std::to_string(chestId) + ":");
        CuiInventoryManager::resetForTest();

        // itemMail: the object is attached to the compose window; a vanished object does nothing
        MailLog mail;
        callback.connect(mail, &MailLog::onAttach, static_cast<CuiPersistentMessageManager::Messages::AttachObject *>(nullptr));
        CuiPersistentMessageManager::install();
        run("itemMail", chestId);
        CHECK(mail.attached.size() == 1 && mail.attached[0] == chestId);
        run("itemMail", 424242);
        CHECK_EQ(mail.attached.size(), static_cast<size_t>(1));
        callback.disconnect(mail, &MailLog::onAttach, static_cast<CuiPersistentMessageManager::Messages::AttachObject *>(nullptr));
        CuiPersistentMessageManager::remove();
        callback.disconnect(opened, &OpenLog::onOpen, static_cast<CuiInventoryManager::Messages::ItemOpenRequest *>(nullptr));
        callback.disconnect(opened, &OpenLog::onOpenNew, static_cast<CuiInventoryManager::Messages::ItemOpenRequestNewWindow *>(nullptr));

        // destroyObject: destroyObject(target, confirmed = false) -- with the confirm option the box comes first, the command only after "yes"
        TangibleObject *const junk = makeItem();
        const int64_t junkId = junk->getNetworkId().getValue();
        managers.confirmDelete = true;
        managers.confirmTexts.clear();
        clearAll();
        run("destroyObject", junkId);
        CHECK_EQ(managers.confirmTexts.size(), static_cast<size_t>(1));
        CHECK(g_queue->find("serverDestroyObject") == nullptr);
        CuiInventoryManager::onConfirmDeleteAnswered(true);
        CHECK(g_queue->hasCommand("serverDestroyObject", junkId, "1"));
        managers.confirmDelete = false;
        clearAll();
        run("destroyObject", junkId);
        CHECK(g_queue->hasCommand("serverDestroyObject", junkId, "1"));
        CHECK(managers.confirmTexts.size() == 1);
        clearAll();
        run("destroyObject", 424242);                                                           // no such object
        CHECK(g_queue->find("serverDestroyObject") == nullptr);
        clearAll();
        run("destroyObject", g_player->getNetworkId().getValue());                              // the player is never destroyed
        CHECK(g_queue->find("serverDestroyObject") == nullptr);
        delete junk;

        // conversationStart: CuiConversationManager::start(target) -> "npcConversationStart" at the NPC with "0 " (CS_Player and an empty second argument); conversationStop ->
        // "npcConversationStop" once a conversation runs
        CuiConversationManager::install();
        CuiConversationManager::resetForTest();
        registerCommand("npcConversationStart");
        registerCommand("npcConversationStop");
        registerCommand("npcConversationSelect");
        clearAll();
        run("conversationStart", 555);
        CHECK(g_queue->hasCommand("npcConversationStart", 555, "0 "));
        // the server answers StartNpcConversation: the conversation partner is set; conversationStop ends it with the command
        CuiConversationManager::setTarget(NetworkId(555), 0);
        clearAll();
        run("conversationStop", 0);
        CHECK(g_queue->hasCommand("npcConversationStop", 0, ""));
        CHECK(!CuiConversationManager::getTarget().isValid());
        clearAll();
        run("conversationStop", 0);                                                             // nobody to stop: nothing is sent
        CHECK(g_queue->find("npcConversationStop") == nullptr);
        CuiConversationManager::remove();
        delete chest;
    }

    // =========================================================================================================================================================== 4
    void testItemTransfers(TestManagers &managers)
    {
        std::printf("-- pickup / equip / unequip / drop: the transfer commands of the player's inventory (CuiInventoryManager)\n");
        g_offline = false;
        PlayerWorld world;                                                                      // a creature wearing an inventory
        CHECK(world.build());
        if (!world.creature)
            return;
        CreatureObject *const creature = world.creature;
        ClientObject *const inventory = world.inventory;
        const Object *const previousPlayer = g_player;
        Object *const previousCreature = managers.creature;
        g_player = creature;
        managers.creature = creature;
        g_queue->playerId = creature->getNetworkId().getValue();
        const int64_t inventoryId = inventory->getNetworkId().getValue();
        const int64_t creatureId = creature->getNetworkId().getValue();

        // pickup: a world item -> "transferItemMisc" at the item with " <inventory> -1 0.000000 0.000000 0.000000" (ContainerInterface::transferItemToVolumeContainer, online)
        TangibleObject *const loot = makeItem();
        clearAll();
        run("pickup", loot->getNetworkId().getValue());
        CHECK_EQ(g_queue->sent.size(), static_cast<size_t>(2));                                 // the row "pickup" itself (the server runs its own handler) and the transfer
        CHECK(g_queue->find("pickup") != nullptr);
        CHECK(g_queue->hasCommand("transferItemMisc", loot->getNetworkId().getValue(), (" " + std::to_string(inventoryId) + " -1 0.000000 0.000000 0.000000").c_str()));
        CHECK_EQ(parentOf(*loot), static_cast<int64_t>(0));                                     // nothing moves until the server's UpdateContainmentMessage
        // an unknown id: only the command row itself goes to the server
        clearAll();
        run("pickup", 424242);
        CHECK(g_queue->sent.size() == 1 && g_queue->find("pickup") != nullptr);                  // only the command "pickup" itself reaches the server (the row is sent too)
        CHECK(g_queue->find("transferItemMisc") == nullptr);

        // equip: an item with a "hat" arrangement in the inventory -> the transfer to the creature, arrangement 0; unequip -> back to the inventory
        TangibleObject *const hat = makeItem(std::vector<const char *>{ "hat" });
        clearAll();
        run("equip", hat->getNetworkId().getValue());
        CHECK(g_queue->hasCommand("transferItemMisc", hat->getNetworkId().getValue(), (" " + std::to_string(creatureId) + " 0 0.000000 0.000000 0.000000").c_str()));
        clearAll();
        run("unequip", hat->getNetworkId().getValue());
        CHECK(g_queue->hasCommand("transferItemMisc", hat->getNetworkId().getValue(), (" " + std::to_string(inventoryId) + " -1 0.000000 0.000000 0.000000").c_str()));
        clearAll();
        run("equip", 424242);
        CHECK(g_queue->find("transferItemMisc") == nullptr);

        // drop: only what the player carries (inventory / equipment) goes to the world, one meter in front of the player (the object frame K), at the player's height without terrain
        creature->setPosition_p(Vector(100.0f, 7.0f, -50.0f));
        const Vector k = creature->getObjectFrameK_p();
        TangibleObject *const carried = makeItem();
        g_offline = true;                                                                       // fixture step: move the item into the inventory locally
        CHECK(ContainerInterface::transferItemToVolumeContainer(*inventory, *carried));
        CHECK_EQ(parentOf(*carried), inventoryId);
        g_offline = false;
        clearAll();
        run("drop", carried->getNetworkId().getValue());
        {
            const SentCommand *const c = g_queue->find("transferItemMisc");
            CHECK(c != nullptr && c->target == carried->getNetworkId().getValue());
            if (c)
            {
                // " 0 -1 <x> <y> <z>" with %f: the world (invalid container id), no arrangement, the destination position
                char expected[160];
                std::snprintf(expected, sizeof(expected), " 0 -1 %f %f %f", static_cast<double>(100.0f + k.x), static_cast<double>(7.0f + k.y), static_cast<double>(-50.0f + k.z));
                CHECK(c->params == expected);
            }
        }
        clearAll();
        run("drop", loot->getNetworkId().getValue());                                           // not carried: nothing
        CHECK(g_queue->find("transferItemMisc") == nullptr);

        g_player = const_cast<Object *>(previousPlayer);
        managers.creature = previousCreature;
        g_queue->playerId = 9999;
        delete carried;
        delete hat;
        delete loot;
        world.destroy();
    }

    // =========================================================================================================================================================== 5
    std::string g_sentMessage;
    bool g_sentReliable = false;
    std::vector<uint8_t> g_sentBytes;
    void captureMessage(const GameNetworkMessage &message, bool reliable)
    {
        g_sentMessage = message.getCmdName();
        g_sentReliable = reliable;
        const Archive::ByteStream bytes = message.pack();
        g_sentBytes.assign(bytes.getBuffer(), bytes.getBuffer() + bytes.getSize());
    }

    void testMapLocations(W1802::MapProvider &provider)
    {
        std::printf("-- addMapLocation / getMapLocations and the parameter parsers nextStringParm / nextIntParm\n");
        // the category table: name, index, three unused columns, faction, factionVisibleOnly (PlanetMapManager reads them by index)
        {
            std::vector<iffw::Row> rows;
            const char *const names[] = { "none", "city", "shuttleport", "cantina", "trainer", "waypoint", "poi" };
            for (int i = 0; i < 7; ++i)
            {
                iffw::Row r;
                r.push_back(names[i]);
                r.push_back(std::to_string(i));
                r.push_back("a"); r.push_back("b"); r.push_back("c");
                r.push_back("");
                r.push_back("0");
                rows.push_back(r);
            }
            iffw::Row cols; cols.push_back("name"); cols.push_back("index"); cols.push_back("c2"); cols.push_back("c3"); cols.push_back("c4"); cols.push_back("faction"); cols.push_back("visible");
            iffw::Row types; types.push_back("s"); types.push_back("i"); types.push_back("s"); types.push_back("s"); types.push_back("s"); types.push_back("s"); types.push_back("i");
            provider.files["datatables/player/planet_map_cat.iff"] = iffw::table(cols, types, rows);
        }
        CommandHandlers::Services &services = CommandHandlers::services();
        void (*previousSend)(const GameNetworkMessage &, bool) = services.sendMessage;
        services.sendMessage = &captureMessage;

        // the parsers: white space separated tokens (" \n\r\t"), the position moves behind the token; no token -> "" / -1 and the position stays
        {
            size_t pos = 0;
            const Unicode::String params = wide("  alpha\tbeta  \n gamma 12 -7x zz");
            CHECK(CommandHandlers::nextStringParm(params, pos) == "alpha");
            CHECK(CommandHandlers::nextStringParm(params, pos) == "beta");
            CHECK(CommandHandlers::nextStringParm(params, pos) == "gamma");
            CHECK(CommandHandlers::nextIntParm(params, pos) == 12);
            CHECK(CommandHandlers::nextIntParm(params, pos) == -7);                             // the CRT atoi stops at the 'x'
            CHECK(CommandHandlers::nextStringParm(params, pos) == "zz");
            const size_t end = pos;
            CHECK(CommandHandlers::nextStringParm(params, pos) == "");
            CHECK(pos == end);
            CHECK(CommandHandlers::nextIntParm(params, pos) == -1);
            size_t zero = 0;
            CHECK(CommandHandlers::nextIntParm(wide("0"), zero) == 0);                          // "0" is a token, not "no token"
        }

        // addMapLocation: planet, id, name, x, y, category, subCategory -> the message of the commerce library, reliable
        g_sentMessage.clear();
        run("addMapLocation", 0, "tatooine 4503599627370501 Mos_Eisley 3500 -4800 cantina trainer");
        CHECK(g_sentMessage == "AddMapLocationMessage" && g_sentReliable);
        {
            // parse the bytes the way Core3's AddMapLocationMessage readers would: u16 operand count, u32 crc, ascii planet, u64 id, unicode name, f32 x, f32 y, u8 category, u8 sub
            Core3Reader r(g_sentBytes.data(), g_sentBytes.size());
            CHECK(r.parseShort() == 8);
            r.parseInt();
            const uint32_t planetLen = r.parseShort();
            std::string planet;
            for (uint32_t i = 0; i < planetLen; ++i)
                planet.push_back(static_cast<char>(r.parseByte()));
            CHECK(planet == "tatooine");
            CHECK(r.parseLong() == 4503599627370501ull);
            CHECK(r.parseUnicode() == "Mos_Eisley");
            CHECK(r.parseFloat() == 3500.0f);
            CHECK(r.parseFloat() == -4800.0f);
            CHECK(r.parseByte() == 3);                                                          // "cantina" is row 3
            CHECK(r.parseByte() == 4);                                                          // "trainer" is row 4
            CHECK(!r.overrun && r.remaining() == 0);
        }
        // missing tokens: -1 coordinates (nextIntParm), the category 0 for an unknown / empty name (PlanetMapManager::findCategory)
        g_sentMessage.clear();
        run("addMapLocation", 0, "naboo 7 Theed");
        {
            CHECK(g_sentMessage == "AddMapLocationMessage");
            Core3Reader r(g_sentBytes.data(), g_sentBytes.size());
            r.parseShort(); r.parseInt();
            const uint32_t planetLen = r.parseShort();
            for (uint32_t i = 0; i < planetLen; ++i) r.parseByte();
            CHECK(r.parseLong() == 7);
            CHECK(r.parseUnicode() == "Theed");
            CHECK(r.parseFloat() == -1.0f && r.parseFloat() == -1.0f);
            CHECK(r.parseByte() == 0 && r.parseByte() == 0);
        }

        // getMapLocations: GetMapLocationsMessage(planet, 0, 0, 0)
        g_sentMessage.clear();
        run("getMapLocations", 0, "corellia extra ignored");
        CHECK(g_sentMessage == "GetMapLocationsMessage" && g_sentReliable);
        {
            Core3Reader r(g_sentBytes.data(), g_sentBytes.size());
            CHECK(r.parseShort() == 5);
            r.parseInt();
            const uint32_t planetLen = r.parseShort();
            std::string planet;
            for (uint32_t i = 0; i < planetLen; ++i)
                planet.push_back(static_cast<char>(r.parseByte()));
            CHECK(planet == "corellia");
            CHECK(r.parseInt() == 0 && r.parseInt() == 0 && r.parseInt() == 0);
            CHECK(!r.overrun && r.remaining() == 0);
        }
        services.sendMessage = previousSend;
        // without a message hook and without a GameNetwork the message is dropped (the default seam)
        g_sentMessage.clear();
        run("getMapLocations", 0, "corellia");
        CHECK(g_sentMessage.empty());
    }

    // =========================================================================================================================================================== 6
    class FakeVariablesHost : public CuiStringVariablesManager::Host
    {
    public:
        virtual const void *asCreature(const void *) { return nullptr; }
        virtual Unicode::String getLocalizedName(const void *object)
        {
            const ClientObject *const o = static_cast<const ClientObject *>(object);
            return wide("<" + std::to_string(o->getNetworkId().getValue()) + ">");
        }
        virtual int getCreatureGender(const void *) { return 2; }
        virtual Unicode::String getSpeciesString(const void *) { return Unicode::String(); }
        virtual Unicode::String getGameObjectTypeName(const void *) { return Unicode::String(); }
        virtual bool getPlayerTitle(const void *, Unicode::String &) { return false; }
    };

    class FakeCommunityHost : public CommunityManager::Host
    {
    public:
        virtual bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) { return false; }
        virtual bool playerIsLastPlayer() { return false; }
        virtual void enqueueCommand(uint32_t, const NetworkId &, const Unicode::String &) {}
        virtual bool getPlayerId(NetworkId &) { return false; }
        virtual void sendNetworkMessage(const GameNetworkMessage &, bool) {}
    };

    int g_friendListShown = 0, g_ignoreListShown = 0;
    struct ListShown
    {
        void onFriends(const bool &) { ++g_friendListShown; }
        void onIgnores(const bool &) { ++g_ignoreListShown; }
    };

    struct ConversationLog
    {
        std::vector<std::string> sent;
    };

    // CuiSpatialChatManager::sendMessage arguments of chatterSpeech
    struct SpatialCall
    {
        int64_t target;
        uint32_t chatType, mood, language;
        std::string text;
        bool isPrivate, skipSource;
    };
    std::vector<SpatialCall> g_spatial;
    void captureSpatial(int64_t target, uint32_t chatType, uint32_t mood, const Unicode::String &t, bool isPrivate, bool skipSource, uint32_t language)
    {
        SpatialCall c = { target, chatType, mood, language, text(t), isPrivate, skipSource };
        g_spatial.push_back(c);
    }

    void testConsider(TestManagers &managers)
    {
        std::printf("-- consider: the con text of the target (the look-at target without one) in the chat window\n");
        CuiCombatManager::resetServices();
        ClientCreatureObjectTemplate *const ct = new ClientCreatureObjectTemplate("object/creature/test/shared_w18_02c.iff");
        CreatureObject *const me = dynamic_cast<CreatureObject *>(ct->createObject());
        CreatureObject *const mob = dynamic_cast<CreatureObject *>(ct->createObject());
        CreatureObject *const other = dynamic_cast<CreatureObject *>(ct->createObject());
        CHECK(me && mob && other);
        if (!me || !mob || !other)
            return;
        me->setNetworkId(NetworkId(g_nextId++));
        mob->setNetworkId(NetworkId(g_nextId++));
        other->setNetworkId(NetworkId(g_nextId++));
        const Object *const previousPlayer = g_player;
        g_player = me;
        managers.creature = me;
        g_queue->playerId = me->getNetworkId().getValue();                                      // the actor ClientCommandQueue::executeClientCommands passes

        CuiCombatManager::Services &cs = CuiCombatManager::services();
        cs.getPlayerCreature = [&]() -> CuiCombatManager::ObjectHandle { return me; };
        cs.getCreatureLevel = [&](CuiCombatManager::ObjectHandle h) { return h == me ? 10 : 30; };
        cs.getLocalizedName = [](CuiCombatManager::ObjectHandle h) { return wide("mob" + std::to_string(static_cast<const ClientObject *>(h)->getNetworkId().getValue())); };

        CommandCppFuncs::Services &services = CommandCppFuncs::services();
        void (*const previousChat)(const Unicode::String &) = services.printToChat;
        services.printToChat = [](const Unicode::String &t) { g_chat.push_back(text(t)); };
        services.getPlayerCreature = [] { return dynamic_cast<CreatureObject *>(g_player); };
        FakeVariablesHost variablesHost;
        CuiStringVariablesManager::setHost(&variablesHost);

        registerCommand("consider", "consider");
        // a target that is not a creature: "No valid target for /consider."
        g_chat.clear();
        run("consider", 424242);
        CHECK(g_chat.size() == 1 && g_chat[0] == "No valid target for /consider.");
        // a creature: the con text (the colour code and the capitalised localized row) in the chat window
        g_chat.clear();
        run("consider", mob->getNetworkId().getValue());
        CHECK_EQ(g_chat.size(), static_cast<size_t>(1));
        if (g_chat.size() == 1)
        {
            Unicode::String expected;
            CuiCombatManager::getConText(mob, expected);
            CHECK(g_chat[0] == text(expected));
            CHECK(g_chat[0].size() > 4 && g_chat[0][0] == '\\' && g_chat[0][1] == '#');
        }
        // no target: the look-at target of the player
        me->setLookAtTarget(CachedNetworkId(mob->getNetworkId()));
        g_chat.clear();
        run("consider", 0);
        {
            Unicode::String expected;
            CuiCombatManager::getConText(mob, expected);
            CHECK(g_chat.size() == 1 && g_chat[0] == text(expected));
        }
        // the player's own creature is allowed (the con self row)
        g_chat.clear();
        run("consider", me->getNetworkId().getValue());
        {
            Unicode::String expected;
            CuiCombatManager::getConText(me, expected);
            CHECK(g_chat.size() == 1 && g_chat[0] == text(expected));
        }
        // an actor who is not the player's creature: nothing
        g_chat.clear();
        {
            const Command &c = CommandTable::getCommand(Crc::normalizeAndCalculate("consider"));
            CommandHandlers::consider(c, NetworkId(1), mob->getNetworkId(), Unicode::String());
        }
        CHECK(g_chat.empty());
        // a dead creature is not a valid target
        CreatureBuildingExternals::hooks().detachSounds = [](Object &, float) {};
        CreatureBuildingExternals::hooks().sendPostureMessage = [](const StringId &) {};
        mob->setVisualPosture(CreatureObject::P_dead);
        g_chat.clear();
        run("consider", mob->getNetworkId().getValue());
        CHECK(g_chat.size() == 1 && g_chat[0] == "No valid target for /consider.");

        CuiStringVariablesManager::setHost(nullptr);
        services.printToChat = previousChat;
        CommandCppFuncs::resetServices();
        bindChat();
        CuiCombatManager::resetServices();
        g_queue->playerId = 9999;
        g_player = const_cast<Object *>(previousPlayer);
        managers.creature = const_cast<Object *>(previousPlayer);
        delete other;
        delete mob;
        delete me;
    }

    void testSysgroupAndChatter()
    {
        std::printf("-- sysgroup (serversysgroup with the text expanded by CuiStringVariablesManager::process), chatterSpeech, emptyMail, mailSave\n");
        FakeVariablesHost variablesHost;
        CuiStringVariablesManager::setHost(&variablesHost);
        ClientCreatureObjectTemplate *const ct = new ClientCreatureObjectTemplate("object/creature/test/shared_w18_02s.iff");
        CreatureObject *const me = dynamic_cast<CreatureObject *>(ct->createObject());
        CHECK(me != nullptr);
        if (!me)
            return;
        me->setNetworkId(NetworkId(g_nextId++));
        TangibleObject *const looked = makeItem();
        TangibleObject *const named = makeItem();
        registerCommand("serversysgroup");
        // the actor is the player: source = the actor, target = the look-at target, other = the command target
        me->setLookAtTarget(CachedNetworkId(looked->getNetworkId()));
        g_queue->sent.clear();
        {
            const Command &c = CommandTable::getCommand(Crc::normalizeAndCalculate("sysgroup"));
            CommandHandlers::sysgroup(c, me->getNetworkId(), named->getNetworkId(), wide("%TU greets %TT and %TO"));
        }
        {
            const SentCommand *const s = g_queue->find("serversysgroup");
            CHECK(s != nullptr && s->target == 0);
            if (s)
            {
                const std::string expected = "<" + std::to_string(me->getNetworkId().getValue()) + "> greets <" + std::to_string(looked->getNetworkId().getValue()) + "> and <" +
                                             std::to_string(named->getNetworkId().getValue()) + ">";
                CHECK(s->params == expected);
            }
        }
        // an actor that is not a creature: nothing is sent
        g_queue->sent.clear();
        {
            const Command &c = CommandTable::getCommand(Crc::normalizeAndCalculate("sysgroup"));
            CommandHandlers::sysgroup(c, named->getNetworkId(), NetworkId(), wide("hello"));
        }
        CHECK(g_queue->find("serversysgroup") == nullptr);
        CuiStringVariablesManager::setHost(nullptr);

        // chatterSpeech: StringId("chatter_speech", params).localize() is said as "say" (the player's mood, private as the type says, the spoken language)
        CommandHandlers::Services &services = CommandHandlers::services();
        auto previousChat = services.sendSpatialChat;
        auto previousHas = services.hasPlayerObject;
        auto previousLanguage = services.getPlayerSpokenLanguage;
        services.sendSpatialChat = &captureSpatial;
        services.hasPlayerObject = []() { return true; };
        services.getPlayerSpokenLanguage = []() { return 3; };
        CommandCppFuncs::services().getPlayerCreature = [] { return static_cast<CreatureObject *>(nullptr); };
        g_spatial.clear();
        run("chatterSpeech", 0, "greeting_1");
        CHECK_EQ(g_spatial.size(), static_cast<size_t>(1));
        if (g_spatial.size() == 1)
        {
            CHECK(g_spatial[0].text == localized("chatter_speech", "greeting_1"));
            CHECK(g_spatial[0].target == 0 && !g_spatial[0].skipSource);
            CHECK(g_spatial[0].chatType == SpatialChatManager::getChatTypeByName("say"));       // 0 here: the chat type table is not loaded
            CHECK(g_spatial[0].language == 3 && g_spatial[0].mood == 0);                        // no creature -> mood 0
        }
        services.hasPlayerObject = []() { return false; };
        g_spatial.clear();
        run("chatterSpeech", 0, "x");
        CHECK(g_spatial.size() == 1 && g_spatial[0].language == 0);                             // without a PlayerObject the language is 0
        services.sendSpatialChat = previousChat;
        services.hasPlayerObject = previousHas;
        services.getPlayerSpokenLanguage = previousLanguage;
        CommandCppFuncs::resetServices();
        bindChat();
        delete named;
        delete looked;
        delete me;
    }

    void testFriends()
    {
        std::printf("-- friendComment / friendGroup / friend / friendList / ignore / ignoreList\n");
        CommunityManager::resetForTest();
        FakeCommunityHost host;
        CommunityManager::setHost(&host);
        FakeVariablesHost variablesHost;
        CuiStringVariablesManager::setHost(&variablesHost);

        ListShown shown;
        MessageDispatch::Callback callback;
        callback.connect(shown, &ListShown::onFriends, static_cast<CommunityManager::Messages::ShowFriendListMessage *>(nullptr));
        callback.connect(shown, &ListShown::onIgnores, static_cast<CommunityManager::Messages::ShowIgnoreListMessage *>(nullptr));
        CommunityManager::UnicodeStringSet friends;
        friends.insert(wide("luke"));
        CommunityManager::setFriendList(friends);

        // usage: fewer than two tokens
        g_chat.clear();
        run("friendComment", 0, "luke");
        CHECK(g_chat.size() == 1 && g_chat[0] == localized("ui_cmnty", "friend_comment_usage"));
        g_chat.clear();
        run("friendGroup", 0, "");
        CHECK(g_chat.size() == 1 && g_chat[0] == localized("ui_cmnty", "friend_group_usage"));
        // a name that is not a friend: friend_invalid with the name as the source name
        g_chat.clear();
        run("friendComment", 0, "han solo captain");
        CHECK_EQ(g_chat.size(), static_cast<size_t>(1));
        {
            CuiStringVariablesData data;
            data.sourceName = wide("han");
            Unicode::String expected;
            CuiStringVariablesManager::process(StringId("ui_cmnty", "friend_invalid"), data, expected);
            CHECK(g_chat.size() == 1 && g_chat[0] == text(expected));
        }
        // a friend: the comment (everything after the name and ONE separator) is stored, the group is cleared (addFriend(name, "", comment, true))
        g_chat.clear();
        run("friendComment", 0, "luke  Jedi   master");
        {
            Unicode::String comment, group;
            CHECK(CommunityManager::getFriendComment(wide("luke"), comment) && text(comment) == "Jedi   master");   // trimmed; the first separator after the name is skipped
            CHECK(CommunityManager::getFriendGroup(wide("luke"), group) && group.empty());
            CuiStringVariablesData data;
            data.sourceName = wide("luke");
            Unicode::String expected;
            CuiStringVariablesManager::process(StringId("ui_cmnty", "friend_comment_success"), data, expected);
            CHECK(g_chat.size() == 1 && g_chat[0] == text(expected));
        }
        // friendGroup: the group is stored, the comment is cleared
        g_chat.clear();
        run("friendGroup", 0, "luke rebels");
        {
            Unicode::String comment, group;
            CHECK(CommunityManager::getFriendGroup(wide("luke"), group) && text(group) == "rebels");
            CHECK(CommunityManager::getFriendComment(wide("luke"), comment) && comment.empty());
            CuiStringVariablesData data;
            data.sourceName = wide("luke");
            Unicode::String expected;
            CuiStringVariablesManager::process(StringId("ui_cmnty", "friend_group_success"), data, expected);
            CHECK(g_chat.size() == 1 && g_chat[0] == text(expected));
        }
        // friend / friendList / ignore / ignoreList: the lists are shown (the messages the community window listens to), nothing is printed
        g_chat.clear();
        run("friend", 0, "luke");
        run("friendList", 0, "");
        CHECK_EQ(g_friendListShown, 2);
        run("ignore", 0, "");
        run("ignoreList", 0, "");
        CHECK_EQ(g_ignoreListShown, 2);
        CHECK(g_chat.empty());

        callback.disconnect(shown, &ListShown::onFriends, static_cast<CommunityManager::Messages::ShowFriendListMessage *>(nullptr));
        callback.disconnect(shown, &ListShown::onIgnores, static_cast<CommunityManager::Messages::ShowIgnoreListMessage *>(nullptr));
        CuiStringVariablesManager::setHost(nullptr);
        CommunityManager::setHost(nullptr);
        CommunityManager::resetForTest();
    }

    void testLanguage(W1802::MapProvider &provider)
    {
        std::printf("-- language: the spoken languages, the current one, switching (PlayerObject)\n");
        // the language table (GameLanguageManager::install reads the 26 letter columns, stringId, audible and the two skill mod names)
        {
            iffw::Row cols, types;
            for (char c = 'a'; c <= 'z'; ++c)
            {
                cols.push_back(c == 'i' ? "h" : std::string(1, c));   // the binary's table repeats "h" for the ninth letter
                types.push_back("s");
            }
            cols.push_back("stringId"); types.push_back("s");
            cols.push_back("audible"); types.push_back("i");
            cols.push_back("speakSkillModName"); types.push_back("s");
            cols.push_back("comprehendSkillModName"); types.push_back("s");
            std::vector<iffw::Row> rows;
            const char *const names[] = { "basic", "wookiee", "huttese" };
            for (int i = 0; i < 3; ++i)
            {
                iffw::Row r;
                for (int c = 0; c < 26; ++c)
                    r.push_back(std::string(1, static_cast<char>('a' + c)));
                r.push_back(names[i]);
                r.push_back("1");
                r.push_back(std::string("language_") + names[i] + "_speak");
                r.push_back(std::string("language_") + names[i] + "_comprehend");
                rows.push_back(r);
            }
            provider.files["datatables/game_language/game_language.iff"] = iffw::table(cols, types, rows);
        }
        GameDataLocalization::setLocalizer([](const std::string &table, const std::string &name, GameDataUnicodeString &out) {
            const Unicode::String t = StringId(table, name).localize();
            out.assign(t.begin(), t.end());
            return true;
        });
        GameLanguageManager::install();
        std::vector<std::string> languages;
        GameLanguageManager::getLanguages(languages);
        CHECK_EQ(languages.size(), static_cast<size_t>(3));
        const int basicId = GameLanguageManager::getLanguageId("basic");
        const int wookieeId = GameLanguageManager::getLanguageId("wookiee");
        const int huttId = GameLanguageManager::getLanguageId("huttese");
        CHECK(basicId != 0 && wookieeId != 0 && huttId != 0);

        // the player: speaks basic and wookiee, understands wookiee and huttese; speaks basic now
        static int s_spoken;
        static std::vector<int> s_set;
        s_spoken = basicId;
        s_set.clear();
        static std::set<int> s_speaks, s_comprehends;
        s_speaks.clear(); s_comprehends.clear();
        s_speaks.insert(basicId); s_speaks.insert(wookieeId);
        s_comprehends.insert(wookieeId); s_comprehends.insert(huttId);
        CommandHandlers::Services &services = CommandHandlers::services();
        services.hasPlayerObject = []() { return true; };
        services.playerSpeaksLanguage = [](int id) { return s_speaks.count(id) != 0; };
        services.playerComprehendsLanguage = [](int id) { return s_comprehends.count(id) != 0; };
        services.getPlayerSpokenLanguage = []() { return s_spoken; };
        services.setPlayerSpokenLanguage = [](int id) { s_set.push_back(id); };
        CommandCppFuncs::services().printToChat = [](const Unicode::String &t) { g_chat.push_back(text(t)); };
        FakeVariablesHost variablesHost;
        CuiStringVariablesManager::setHost(&variablesHost);

        // the list: header, one line per language the player speaks or understands (name, [speak], [comprehend], "\#.\n"), the counts, the current language
        g_chat.clear();
        run("language", 0, "");
        CHECK_EQ(g_chat.size(), static_cast<size_t>(1));
        if (g_chat.size() == 1)
        {
            const std::string &out = g_chat[0];
            CHECK(out.find(localized("game_language", "spoken_languages") + "\n") == 0);
            CHECK(out.find("basic") != std::string::npos && out.find("wookiee") != std::string::npos && out.find("huttese") != std::string::npos);
            // speak count 2 != comprehend count 2? basic+wookiee speak (2), wookiee+huttese comprehend (2): equal and > 1 -> fluent_many with the count
            {
                CuiStringVariablesData data;
                data.digit_i = 2;
                Unicode::String many;
                CuiStringVariablesManager::process(StringId("game_language", "fluent_many"), data, many);
                CHECK(out.find(text(many)) != std::string::npos);
            }
            // the speak marker colours: yellow bracket, green label, yellow bracket
            CHECK(out.find("[") != std::string::npos && out.find("]") != std::string::npos);
            CHECK(out.find(localized("game_language", "speak")) != std::string::npos);
            CHECK(out.find(localized("game_language", "comprehend")) != std::string::npos);
            CHECK(out.find("\\#.\n") != std::string::npos);
            // the current language
            CuiStringVariablesData data;
            Unicode::String localizedName;
            GameLanguageManager::getLocalizedLanguageName(basicId, localizedName);
            data.targetName = localizedName;
            Unicode::String current;
            CuiStringVariablesManager::process(StringId("game_language", "language_current"), data, current);
            CHECK(out.size() >= text(current).size() && out.compare(out.size() - text(current).size(), std::string::npos, text(current)) == 0);
        }
        // a language the player neither speaks nor understands is not listed: remove huttese's comprehension -> unequal counts -> prose_speak " " prose_comprehend
        s_comprehends.erase(huttId);
        g_chat.clear();
        run("language", 0, "");
        if (g_chat.size() == 1)
        {
            CHECK(g_chat[0].find("huttese") == std::string::npos);
            CuiStringVariablesData data;
            data.digit_i = 2;
            Unicode::String speak;
            CuiStringVariablesManager::process(StringId("game_language", "prose_speak"), data, speak);
            data.digit_i = 1;
            Unicode::String comprehend;
            CuiStringVariablesManager::process(StringId("game_language", "prose_comprehend"), data, comprehend);
            CHECK(g_chat[0].find(text(speak) + " " + text(comprehend)) != std::string::npos);
        }
        else
            CHECK(false);

        // one argument: an abbreviation of a language (at least five letters unless the whole name)
        s_set.clear();
        g_chat.clear();
        run("language", 0, "wookiee");                                                           // speaks it: switched
        CHECK(s_set.size() == 1 && s_set[0] == wookieeId && g_chat.empty());
        s_spoken = wookieeId;
        s_set.clear();
        run("language", 0, "wookiee");                                                           // already the current one: the current language is said, nothing is switched
        CHECK(s_set.empty() && g_chat.size() == 1);
        g_chat.clear();
        run("language", 0, "huttese");                                                           // understood but not spoken: not fluent
        CHECK(s_set.empty() && g_chat.size() == 1);
        if (g_chat.size() == 1)
        {
            CuiStringVariablesData data;
            Unicode::String localizedName;
            GameLanguageManager::getLocalizedLanguageName(std::string("huttese"), localizedName);
            data.targetName = localizedName;
            Unicode::String expected;
            CuiStringVariablesManager::process(StringId("game_language", "not_fluent_in_language"), data, expected);
            CHECK(g_chat[0] == text(expected));
        }
        g_chat.clear();
        run("language", 0, "klingon");                                                           // not a language at all
        CHECK(s_set.empty() && g_chat.size() == 1);
        if (g_chat.size() == 1)
        {
            CuiStringVariablesData data;
            data.targetName = wide("klingon");
            Unicode::String expected;
            CuiStringVariablesManager::process(StringId("game_language", "not_spoken_language"), data, expected);
            CHECK(g_chat[0] == text(expected));
        }
        g_chat.clear();
        run("language", 0, "a b");                                                               // two arguments: the usage
        CHECK(g_chat.size() == 1 && g_chat[0] == localized("game_language", "usage"));

        CuiStringVariablesManager::setHost(nullptr);
        CommandHandlers::resetServices();
        CommandCppFuncs::resetServices();
        bindChat();
        GameDataLocalization::setLocalizer(nullptr);
    }

    // =========================================================================================================================================================== 7
    bool g_admin = false;

    void testAdminCommands(TestManagers &managers)
    {
        std::printf("-- the CSR commands behind the administrator switch (ConfigClientGame): the \"/remote ...\" lines\n");
        RemoteReceiver receiver;
        MessageDispatch::Callback callback;
        callback.connect(receiver, &RemoteReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        CommandHandlers::services().isAdminEnabled = []() { return g_admin; };

        // the switch is off (the config default): nothing at all
        g_admin = false;
        g_remote.clear();
        g_queue->sent.clear();
        run("setScale", 7001, "2.5");
        run("setYaw", 7001, "90");
        run("hideMe", 0, "1");
        run("reloadAdminTable", 0, "");
        run("skills", 7001, "");
        run("spawn", 0, "object/tangible/x.iff");
        run("destroy", 7001, "");
        run("examineObjVars", 7001, "");
        run("renamePlayer", 7001, "Neo");
        run("shownetworkids", 0, "1");
        run("debugexamine", 0, "1");
        run("unload", 7001, "");
        CHECK(g_remote.empty());
        CuiPreferences::setDrawNetworkIds(0);
        run("shownetworkids", 0, "5");
        CHECK_EQ(CuiPreferences::getDrawNetworkIds(), 0);

        g_admin = true;
        // the target commands: a missing target does nothing, with one the line is "<command> <target id> <params>"
        run("setScale", 0, "2.5");
        CHECK(g_remote.empty());
        run("setScale", 7001, "2.5");
        run("setYaw", 7001, "90");
        run("skills", 7001, "ignored");
        run("destroy", 7001, "ignored");
        run("unload", 7001, "");
        CHECK_EQ(g_remote.size(), static_cast<size_t>(5));
        if (g_remote.size() == 5)
        {
            CHECK(g_remote[0] == "/remote object scalesize 7001 2.5");
            CHECK(g_remote[1] == "/remote object rotate 7001 90 0 0");
            CHECK(g_remote[2] == "/remote skill getSkillList 7001");
            CHECK(g_remote[3] == "/remote object destroy 7001");
            CHECK(g_remote[4] == "/remote object unload 7001");
        }
        // no target needed
        g_remote.clear();
        run("spawn", 0, "object/tangible/loot/shared_x.iff");
        run("reloadAdminTable", 0, "");
        run("examineObjVars", 0, "list_all");                                                  // an invalid target is the id "0"
        run("examineObjVars", 7001, "list_all");
        run("debugexamine", 0, "1");
        CHECK_EQ(g_remote.size(), static_cast<size_t>(5));
        if (g_remote.size() == 5)
        {
            CHECK(g_remote[0] == "/remote object spawn object/tangible/loot/shared_x.iff");
            CHECK(g_remote[1] == "/remote server reloadAdminTable");
            CHECK(g_remote[2] == "/remote objvar list 0 list_all");
            CHECK(g_remote[3] == "/remote objvar list 7001 list_all");
            CHECK(g_remote[4] == "/ui debugexamine 1");
        }
        // '+' in the parameters becomes a blank (executeCommandByString with convertPlus)
        // the line reaches the parser with the plus signs already replaced: CuiMessageQueueManager
        g_remote.clear();
        run("spawn", 0, "a+b");
        CHECK(g_remote.size() == 1 && g_remote[0] == "/remote object spawn a b");

        // renamePlayer: the target must be a creature
        ClientCreatureObjectTemplate *const ct = new ClientCreatureObjectTemplate("object/creature/test/shared_w18_02a.iff");
        CreatureObject *const npc = dynamic_cast<CreatureObject *>(ct->createObject());
        CHECK(npc != nullptr);
        TangibleObject *const prop = makeItem();
        g_remote.clear();
        if (npc)
        {
            npc->setNetworkId(NetworkId(g_nextId++));
            run("renamePlayer", npc->getNetworkId().getValue(), "New Name");
            CHECK(g_remote.size() == 1 && g_remote[0] == "/remote object renamePlayer " + std::to_string(npc->getNetworkId().getValue()) + " New Name");
        }
        g_remote.clear();
        run("renamePlayer", prop->getNetworkId().getValue(), "x");
        run("renamePlayer", 0, "x");
        CHECK(g_remote.empty());

        // hideMe: only true / 1 / false / 0 are accepted; the actor is the piloted ship, else the player
        const Object *const previousPlayer = g_player;
        g_player = prop;
        g_remote.clear();
        run("hideMe", 0, "maybe");
        run("hideMe", 0, "TRUE");
        CHECK(g_remote.empty());
        run("hideMe", 0, "true");
        run("hideMe", 0, "0");
        CHECK_EQ(g_remote.size(), static_cast<size_t>(2));
        if (g_remote.size() == 2)
        {
            CHECK(g_remote[0] == "/remote object hide " + std::to_string(prop->getNetworkId().getValue()) + " true");
            CHECK(g_remote[1] == "/remote object hide " + std::to_string(prop->getNetworkId().getValue()) + " 0");
        }
        g_player = const_cast<Object *>(previousPlayer);

        // shownetworkids: the integer parameter (nextIntParm: -1 without one)
        run("shownetworkids", 0, "2");
        CHECK_EQ(CuiPreferences::getDrawNetworkIds(), 2);
        run("shownetworkids", 0, "");
        CHECK_EQ(CuiPreferences::getDrawNetworkIds(), -1);
        CuiPreferences::setDrawNetworkIds(0);

        // editBank / editInventory / editDatapad: the container of the creature (or of the pilot of a ship) is opened with openContainer
        if (npc)
        {
            addSlots(*npc, std::vector<const char *>{ "inventory", "datapad", "bank" });
            ClientObject *const inv = makeHolder();
            ClientObject *const pad = makeHolder();
            ClientObject *const bank = makeHolder();
            setArrangements(*inv, std::vector<const char *>{ "inventory" });
            setArrangements(*pad, std::vector<const char *>{ "datapad" });
            setArrangements(*bank, std::vector<const char *>{ "bank" });
            g_offline = true;
            CHECK(ContainerInterface::transferItemToSlottedContainer(*npc, *inv, 0));
            CHECK(ContainerInterface::transferItemToSlottedContainer(*npc, *pad, 0));
            CHECK(ContainerInterface::transferItemToSlottedContainer(*npc, *bank, 0));
            g_offline = false;
            CHECK(npc->getBank() == bank && npc->getInventory() == inv && npc->getDatapad() == pad);
            registerCommand("openContainer");
            g_queue->sent.clear();
            run("editBank", npc->getNetworkId().getValue());
            run("editInventory", npc->getNetworkId().getValue());
            run("editDatapad", npc->getNetworkId().getValue());
            CHECK(g_queue->hasCommand("openContainer", bank->getNetworkId().getValue(), ""));
            CHECK(g_queue->hasCommand("openContainer", inv->getNetworkId().getValue(), ""));
            CHECK(g_queue->hasCommand("openContainer", pad->getNetworkId().getValue(), ""));
            g_queue->sent.clear();
            run("editBank", 0);                                                                 // no target
            run("editBank", prop->getNetworkId().getValue());                                   // not a creature
            CHECK(g_queue->find("openContainer") == nullptr);
            g_admin = false;
            run("editBank", npc->getNetworkId().getValue());
            CHECK(g_queue->find("openContainer") == nullptr);
            g_admin = true;
            delete bank;
            delete pad;
            delete inv;
        }

        // editBiography: no target and no id in the parameters -> the message; a creature without a PlayerObject -> the other message; the action carries the id as text
        RecordingAction biography;
        CuiActionManager::install();
        CuiActionManager::addAction("editBiography", &biography, false);
        g_chat.clear();
        run("editBiography", 0, "");
        CHECK(g_chat.size() == 1 && g_chat[0] == "A valid target was not passed to editBiography.");
        g_chat.clear();
        if (npc)
        {
            run("editBiography", npc->getNetworkId().getValue(), "");
            CHECK(g_chat.size() == 1 && g_chat[0] == "A the target passed to editBiography is invalid.");
            g_chat.clear();
            run("editBiography", 0, std::to_string(npc->getNetworkId().getValue()));           // the id as the parameter
            CHECK(g_chat.size() == 1 && g_chat[0] == "A the target passed to editBiography is invalid.");
        }
        CHECK(biography.calls.empty());
        CuiActionManager::removeAction(&biography);
        CuiActionManager::remove();

        delete prop;
        delete npc;
        callback.disconnect(receiver, &RemoteReceiver::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        CommandHandlers::resetServices();
        (void)managers;
    }

    // =========================================================================================================================================================== 8
    void testWaypointLess()
    {
        std::printf("-- activate / deactivate on targets that are neither a waypoint nor a mission: nothing happens\n");
        TangibleObject *const prop = makeItem();
        SystemMessages messages;
        CuiSystemMessageManager::install();
        MessageDispatch::Callback callback;
        callback.connect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        run("activate", prop->getNetworkId().getValue());
        run("deactivate", prop->getNetworkId().getValue());
        run("activate", 424242);
        run("deactivate", 0);
        CHECK(messages.texts.empty());
        callback.disconnect(messages, &SystemMessages::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        CuiSystemMessageManager::remove();
        delete prop;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Random::install(1);
    ConfigSharedObject::installDefaults();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    installLocalization();

    // slot definitions (SlotIdManager reads them from the file the original names)
    MapProvider provider;
    addSlotDefinitions(provider);
    IffSource::setProvider(&provider);
    DataTableManager::install(false);
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    bindObjectHooks();
    CreatureBuildingInstall::installCreatureBuilding();

    CommandTable::clear();
    CommandCppFuncs::install();
    for (int i = 0; i < CommandHandlers::bindingCount(); ++i)
        registerCommand(CommandHandlers::bindings()[i].name, CommandHandlers::bindings()[i].name);
    // the server commands the handlers (and the managers behind them) send: unknown rows would not be queued
    const char *const serverCommands[] = { "openContainer", "closeContainer", "serverDestroyObject", "transferItemMisc", "transferItemArmor", "transferItemWeapon",
                                           "npcConversationStart", "npcConversationStop", "npcConversationSelect", "serversysgroup", "spatialChatInternal" };
    for (size_t i = 0; i < sizeof(serverCommands) / sizeof(serverCommands[0]); ++i)
        registerCommand(serverCommands[i]);

    RecordingQueueHost queue(9999);
    g_queue = &queue;
    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&queue);
    ClientCommandQueue::install();
    TestManagers managers;
    CuiManagersHost::setHost(&managers);

    // the player object: any object the lookups know (the tests that need a creature swap it)
    ClientObject *const player = makeHolder();
    g_player = player;
    managers.creature = player;

    bindChat();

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
    guarded("bindings", []() { testBindings(); });
    guarded("actions", []() { testActions(); });
    guarded("containers", [&]() { testContainerCommands(managers); });
    guarded("transfers", [&]() { testItemTransfers(managers); });
    guarded("map locations", [&]() { testMapLocations(provider); });
    guarded("consider", [&]() { testConsider(managers); });
    guarded("sysgroup / chatter", []() { testSysgroupAndChatter(); });
    guarded("friends", []() { testFriends(); });
    guarded("language", [&]() { testLanguage(provider); });
    guarded("admin", [&]() { testAdminCommands(managers); });
    guarded("waypoint-less targets", []() { testWaypointLess(); });

    CommandHandlers::remove();
    CuiManagersHost::setHost(nullptr);
    ClientCommandQueue::setHost(nullptr);
    ClientCommandQueue::resetForTest();
    IffSource::setProvider(nullptr);
    delete player;
    std::printf("\nw18_02_handlers_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
