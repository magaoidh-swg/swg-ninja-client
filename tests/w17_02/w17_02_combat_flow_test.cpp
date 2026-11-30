// w17_02_combat_flow_test -- the combat flow from the server's bytes to the client's state, through the real receivers.
//
// Every server message below is written byte for byte the way the Core3 server writes it (its packets/object/*.h,
// packets/tangible/UpdatePVPStatusMessage.h, packets/creature/CreatureObjectDeltaMessage3.h): the small "Core3 writer" mirrors Message::insertShort / insertInt /
// insertLong / insertFloat / insertByte / insertAscii / insertUnicode and the ObjectControllerMessage header (short 5, int 0x80CE5E46, int header1, int header2,
// long object id, int 0).  The bytes go to MessageDispatch the way the game connection hands them on (a GameMessageEnvelope emitted by an Emitter):
// GameNetwork's Listener unpacks the ObjControllerMessage, appends it to the controller of the object (created by createDefaultController when the
// object has none) with the flags (flags & ~1) | 4, and the next Controller::alter runs ClientController::realAlter -> handleMessage (PlayerCreatureController /
// CreatureController / ClientController) -> the production bindings: PlayerMessageBindings, FlyTextHost, CombatFlowBindings,
// CuiCombatBindings' text hosts and the chat window's message callbacks of GroundHudBindings.
//
// Expectations are derived by hand from the behaviour of the original client and from the texts of the
// shipped string tables (string/en/cmd_err.stf, cmd_n.stf, locomotion_n.stf, state_n.stf, shared.stf, combat_effects.stf of the installed client, copied into the
// in-memory tables below); never from the code under test.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>

#include "TestHarness.h"

#include "AbstractFile.h"
#include "Archive.h"
#include "ByteStream.h"
#include "CachedNetworkId.h"
#include "Callback.h"
#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientController.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientWeaponObjectTemplate.h"
#include "Clock.h"
#include "CombatFlowBindings.h"
#include "CombatHudHost.h"
#include "CombatPlaybackExternals.h"
#include "Command.h"
#include "CommandTable.h"
#include "ConfigFile.h"
#include "ConfigSharedNetwork.h"
#include "ConnectionServerConnection.h"
#include "ControllerWireBridge.h"
#include "Crc.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "CuiCombatBindings.h"
#include "CuiCombatManager.h"
#include "CuiSystemMessageManager.h"
#include "FadingTextAppearance.h"
#include "Fatal.h"
#include "FlyTextHost.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameNetwork.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "GroundHudBindings.h"
#include "GroundSceneReceiver.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkHandler.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "NetworkSetupData.h"
#include "ObjControllerMessages.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "PlayerCommandQueueHost.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageBindings.h"
#include "SlotIdManager.h"
#include "StubGraphicsApi.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiIncap.h"
#include "TimerObject.h"
#include "Transceiver.h"
#include "Transform.h"
#include "TreeFileFactory.h"
#include "UIData.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"
#include "WeaponObject.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

// friend of CreatureController (tests/creatureVisuals declares the same access struct): the look-at override watcher (+0x28) and its flag (+0x2c)
struct CreatureControllerTestAccess
{
    static Object *lookAtOverride(const CreatureController &c) { return c.m_lookAtOverrideWatcher ? c.m_lookAtOverrideWatcher->getPointer() : nullptr; }
    static bool lookAtOverrideFlag(const CreatureController &c) { return c.m_targetFlag; }
};

namespace
{
    typedef Unicode::String UStr;
    UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }
    bool contains(const UStr &haystack, const std::string &needle) { return N(haystack).find(needle) != std::string::npos; }

    // ---- the Core3 writer (engine3 Message / BaseMessage: little endian; ascii = u16 length + bytes; unicode = u32 length + UTF-16LE) ------------------------
    class Core3Message
    {
    public:
        void insertByte(uint8_t v) { m_bytes.push_back(v); }
        void insertShort(uint16_t v) { put(&v, 2); }
        void insertInt(uint32_t v) { put(&v, 4); }
        void insertLong(uint64_t v) { put(&v, 8); }
        void insertFloat(float v) { put(&v, 4); }
        void insertAscii(const std::string &s)
        {
            insertShort(static_cast<uint16_t>(s.size()));
            put(s.data(), s.size());
        }
        void insertUnicode(const std::string &s)
        {
            insertInt(static_cast<uint32_t>(s.size()));
            for (char c : s)
                insertShort(static_cast<uint16_t>(static_cast<unsigned char>(c)));
        }
        const std::vector<uint8_t> &bytes() const { return m_bytes; }

    private:
        void put(const void *p, size_t n)
        {
            const uint8_t *const b = static_cast<const uint8_t *>(p);
            m_bytes.insert(m_bytes.end(), b, b + n);
        }
        std::vector<uint8_t> m_bytes;
    };

    // ObjectControllerMessage(objid, header1, header2) (Core3 packets/object/ObjectControllerMessage.h)
    Core3Message objectController(uint64_t objectId, uint32_t header1, uint32_t header2)
    {
        Core3Message m;
        m.insertShort(0x05);
        m.insertInt(0x80CE5E46);
        m.insertInt(header1);
        m.insertInt(header2);
        m.insertLong(objectId);
        m.insertInt(0x00);
        return m;
    }

    // ---- what reaches the client: the connection's MessageDispatch emission ----------------------------------------------------------------------------------
    void deliver(const Core3Message &m)
    {
        const std::vector<uint8_t> &b = m.bytes();
        uint32_t type = 0;
        std::memcpy(&type, b.data() + 2, 4);                                       // the crc after the member count
        Archive::ByteStream packed(b.data(), b.size());
        const GameMessageEnvelope envelope(type, packed);
        MessageDispatch::Emitter emitter;
        emitter.emitMessage(envelope);
    }

    // the next frame of an object's controller (Controller::alter: the message queue swaps, realAlter handles them; conclude sends what is flagged to send)
    void frame(Object &object, float dt = 0.0f)
    {
        if (Controller *const controller = object.getController())
        {
            controller->alter(dt);
            controller->conclude();
        }
    }

    // ---- the network: a connection server connection that records what GameNetwork::send hands to it ---------------------------------------------------------
    class RecordingConnection : public ConnectionServerConnection
    {
    public:
        explicit RecordingConnection(const NetworkSetupData &setup) : ConnectionServerConnection("127.0.0.1", 9, setup) {}
        virtual void send(const Archive::ByteStream &data, const bool reliable)
        {
            sent.push_back(std::vector<uint8_t>(data.getBuffer(), data.getBuffer() + data.getSize()));
            flags.push_back(reliable);
        }
        using ClientGameNetworkConnection::send;
        std::vector<std::vector<uint8_t> > sent;
        std::vector<bool> flags;
    };

    void sendThroughGameNetwork(const ObjControllerMessage &message, bool reliable) { GameNetwork::send(message, reliable); }   // WalkSeams::bindNetwork's sink

    // a little reader for the bytes the client sent (the order Core3's parsers read them)
    struct Reader
    {
        const std::vector<uint8_t> &b;
        size_t p;
        bool ok;
        explicit Reader(const std::vector<uint8_t> &bytes) : b(bytes), p(0), ok(true) {}
        template <class T> T get()
        {
            T v = T();
            if (p + sizeof(T) > b.size())
            {
                ok = false;
                return v;
            }
            std::memcpy(&v, b.data() + p, sizeof(T));
            p += sizeof(T);
            return v;
        }
    };

    // ---- string tables: the entries of the shipped tables the flow shows (string/en/*.stf of the installed client) ----------------------------------------------
    void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }
    std::vector<uint8_t> makeStf(const std::map<std::string, std::string> &entries)
    {
        std::vector<uint8_t> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, static_cast<uint32_t>(entries.size() + 1));
        put32(v, static_cast<uint32_t>(entries.size()));
        uint32_t id = 1;
        for (std::map<std::string, std::string>::const_iterator i = entries.begin(); i != entries.end(); ++i, ++id)
        {
            put32(v, id);
            put32(v, 0);
            put32(v, static_cast<uint32_t>(i->second.size()));
            for (char c : i->second)
            {
                v.push_back(static_cast<uint8_t>(c));
                v.push_back(0);
            }
        }
        id = 1;
        for (std::map<std::string, std::string>::const_iterator i = entries.begin(); i != entries.end(); ++i, ++id)
        {
            put32(v, id);
            put32(v, static_cast<uint32_t>(i->first.size()));
            for (char c : i->first)
                v.push_back(static_cast<uint8_t>(c));
        }
        return v;
    }
    void installStringTables()
    {
        std::map<std::string, std::map<std::string, std::string> > tables;
        tables["cmd_err"]["target_range_prose"] = "Your target is too far away to %TO.";
        tables["cmd_err"]["locomotion_prose"] = "You cannot %TO while %TU.";
        tables["cmd_err"]["state_prose"] = "You cannot %TO while %TU.";
        tables["cmd_err"]["target_type_prose"] = "Your target for %TO was invalid.";
        tables["cmd_n"]["attack"] = "Attack";
        tables["client"]["too_many_commands_queued"] = "Too many commands queued.  Command \"%TT\" dropped.";
        tables["client"]["too_many_commands_queued_generic"] = "Too many commands queued.  A command was dropped.";
        tables["locomotion_n"]["kneeling"] = "Kneeling";
        tables["locomotion_n"]["standing"] = "Standing";
        tables["state_n"]["combat"] = "Fighting";
        tables["shared"]["player_stand"] = "You stand up.";
        tables["shared"]["player_kneel"] = "You kneel.";
        tables["shared"]["player_prone"] = "You go prone.";
        tables["combat_effects"]["miss"] = "-Miss-";
        tables["combat_effects"]["hit_body"] = "+Body Hit+";
        // the grammar entry (the lines by point of view and genders; "~" = no text for that combination)
        std::string tildes17, tildes8, tildes9;
        for (int i = 0; i < 17; ++i) tildes17 += "~\n";
        for (int i = 0; i < 8; ++i) tildes8 += "~\n";
        for (int i = 0; i < 8; ++i) tildes9 += "~\n";
        tildes9 += "~";
        tables["cbt_spam"]["attack_hit"] = tildes17 + "You attack %TT for %DI points of damage!\n" + tildes8 + "%TU attacks %TT for %DI points of damage!\n" + tildes8 +
                                           "%TU attacks you for %DI points of damage!\n" + tildes9;
        MemoryFileFactory *const files = new MemoryFileFactory;
        for (std::map<std::string, std::map<std::string, std::string> >::const_iterator t = tables.begin(); t != tables.end(); ++t)
            files->add("string/en/" + t->first + ".stf", makeStf(t->second));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(files, locales, false);
    }

    // ---- the slot table and a creature baseline (the player control tests' set-up) --------------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider s_provider;
    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    Archive::ByteStream makeCreo4()
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, 5.376f);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.549f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    CreatureObject *makeCreature(ClientCreatureObjectTemplate &tmpl, int64_t id, const char *name)
    {
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(tmpl.createObject());
        creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4();
        Archive::ReadIterator ri = np.begin();
        creature->beginBaselines();
        creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        creature->endBaselines();
        creature->setObjectName(W(name));
        creature->addToWorld();
        return creature;
    }

    void registerCommand(const char *name, Command::Priority priority = Command::CP_Default)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = priority;
        c.m_visibleToClients = 1;
        c.m_targetType = 1;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    // ---- recorders of the transceivers the flow ends in ------------------------------------------------------------------------------------------------------------
    struct Recorder
    {
        std::vector<std::string> systemMessages;
        std::vector<CuiCombatManager::Messages::CombatSpam::Payload> spam;
        std::vector<ClientCommandQueue::Messages::Removing::Payload> removing;
        std::vector<ClientCommandQueue::Messages::Added::Payload> added;
        MessageDispatch::Callback callback;

        void onSystemMessage(const CuiSystemMessageManager::Messages::Received::Payload &data) { systemMessages.push_back(N(data.translated)); }
        void onSpam(const CuiCombatManager::Messages::CombatSpam::Payload &payload) { spam.push_back(payload); }
        void onRemoving(const ClientCommandQueue::Messages::Removing::Payload &payload) { removing.push_back(payload); }
        void onAdded(const ClientCommandQueue::Messages::Added::Payload &payload) { added.push_back(payload); }

        void connect()
        {
            callback.connect<const CuiSystemMessageManager::Messages::Received::Payload &, Recorder, CuiSystemMessageManager::Messages::Received>(
                *this, &Recorder::onSystemMessage, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
            callback.connect<const CuiCombatManager::Messages::CombatSpam::Payload &, Recorder, CuiCombatManager::Messages::CombatSpam>(
                *this, &Recorder::onSpam, static_cast<CuiCombatManager::Messages::CombatSpam *>(nullptr));
            callback.connect<const ClientCommandQueue::Messages::Removing::Payload &, Recorder, ClientCommandQueue::Messages::Removing>(
                *this, &Recorder::onRemoving, static_cast<ClientCommandQueue::Messages::Removing *>(nullptr));
            callback.connect<const ClientCommandQueue::Messages::Added::Payload &, Recorder, ClientCommandQueue::Messages::Added>(
                *this, &Recorder::onAdded, static_cast<ClientCommandQueue::Messages::Added *>(nullptr));
        }
    };

    // ---- the scene of the tests ----------------------------------------------------------------------------------------------------------------------------------
    struct FlowScene
    {
        CreatureObject *player;
        PlayerCreatureController *playerController;
        CreatureObject *npc;
        WeaponObject *weapon;
        RecordingConnection *connection;
        Recorder recorder;
    };

    const int64_t kPlayerId = 9500;
    const int64_t kNpcId = 9601;
    const int64_t kWeaponId = 9701;

    // ==================================================================================================================================================================
    // 1. the attack command leaves the client: ClientCommandQueue::enqueueCommand -> PlayerCommandQueueHost (appendMessage 0x116, flags 0x23)
    //    NetworkController::conclude -> ClientController::sendControllerMessage -> GameNetwork::send.  The bytes are what Core3's
    //    ObjectControllerMessageCallback::parse (priority, type, object id) and CommandQueueEnqueueCallback::parse (size, action count, action crc, target, unicode) read.
    uint32_t testAttackLeaves(FlowScene &s)
    {
        std::printf("-- the attack command: CommandQueueEnqueue 0x116 on the wire\n");
        s.connection->sent.clear();
        s.recorder.added.clear();
        const uint32_t sequence = ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate("attack"), NetworkId(kNpcId), UStr(), false, 0);
        CHECK(sequence != 0);
        CHECK_EQ(s.recorder.added.size(), static_cast<size_t>(1));                          // the Added transceiver (SwgCuiCombatQueue listens)
        CHECK(ClientCommandQueue::findEntry(sequence) != nullptr);
        frame(*s.player);
        CHECK_EQ(s.connection->sent.size(), static_cast<size_t>(1));
        if (s.connection->sent.size() != 1)
            return sequence;
        CHECK(s.connection->flags[0]);                                                      // 0x23 & 2: reliable
        Reader r(s.connection->sent[0]);
        CHECK_EQ(r.get<uint16_t>(), static_cast<uint16_t>(5));                              // the member count of the ObjControllerMessage
        CHECK_EQ(r.get<uint32_t>(), 0x80CE5E46u);                                           // Core3's opcode of ObjControllerMessage
        CHECK_EQ(r.get<uint32_t>(), 0x23u);                                                 // priority / flags
        CHECK_EQ(r.get<uint32_t>(), 0x116u);                                                // the controller message
        CHECK_EQ(r.get<uint64_t>(), static_cast<uint64_t>(kPlayerId));
        CHECK_EQ(r.get<uint32_t>(), 0u);                                                    // the value (Core3: "size")
        CHECK_EQ(r.get<uint32_t>(), sequence);                                              // actionCount
        CHECK_EQ(r.get<uint32_t>(), Crc::normalizeAndCalculate("attack"));                  // actionCRC
        CHECK_EQ(r.get<uint64_t>(), static_cast<uint64_t>(kNpcId));                         // targetID
        CHECK_EQ(r.get<uint32_t>(), 0u);                                                    // the arguments (an empty unicode string)
        CHECK(r.ok && r.p == s.connection->sent[0].size());
        return sequence;
    }

    // Core3 CommandQueueRemove(creo, actioncnt, timer, tab1, tab2): header 0x1B / 0x117, int actioncnt, float timer, int tab1, int tab2
    Core3Message commandQueueRemove(uint32_t actionCount, float timer, uint32_t tab1, uint32_t tab2)
    {
        Core3Message m = objectController(kPlayerId, 0x1B, 0x117);
        m.insertInt(actionCount);
        m.insertFloat(timer);
        m.insertInt(tab1);
        m.insertInt(tab2);
        return m;
    }

    // ==================================================================================================================================================================
    // 2. the server answers: CommandQueueRemove 0x117 -> PlayerCreatureController -> ClientCommandQueue::handleCommandRemoved: the Removing transceiver
    //    then for an error builds the cmd_err prose (%TU = the locomotion / state name, %TO = the cmd_n name) and shows it
    void testCommandRemoved(FlowScene &s, uint32_t sequence)
    {
        std::printf("-- CommandQueueRemove 0x117: success, target range, locomotion, state\n");
        s.recorder.removing.clear();
        s.recorder.systemMessages.clear();
        deliver(commandQueueRemove(sequence, 0.0f, 0, 0));                                   // Core3 QueueCommand success: clearQueueAction(actioncntr)
        frame(*s.player);
        CHECK(ClientCommandQueue::findEntry(sequence) == nullptr);
        CHECK_EQ(s.recorder.removing.size(), static_cast<size_t>(1));
        if (!s.recorder.removing.empty())
        {
            CHECK_EQ(s.recorder.removing[0].sequenceId, sequence);
            CHECK_EQ(s.recorder.removing[0].status, 0);
            CHECK(s.recorder.removing[0].waitTime == 0.0f);
        }
        CHECK(s.recorder.systemMessages.empty());                                           // status 0: no message

        struct Case { uint32_t tab1, tab2; float timer; const char *expected; };
        const Case cases[] = {
            { 4, 0, 0.0f, "Your target is too far away to Attack." },                         // Core3 onFail: clearQueueAction(actioncntr, 0, 4, 0)
            { 1, 4, 0.0f, "You cannot Attack while Kneeling." },                              // onLocomotionFail: (1, locomotion 4 = kneeling)
            { 5, 1, 0.0f, "You cannot Attack while Fighting." },                              // onStateFail: (5, state 1 = combat)
            { 3, 0, 1.5f, "Your target for Attack was invalid." },                            // target type, with a wait time
        };
        for (const Case &c : cases)
        {
            const uint32_t seq = ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate("attack"), NetworkId(kNpcId), UStr(), false, 0);
            frame(*s.player);
            s.recorder.removing.clear();
            s.recorder.systemMessages.clear();
            deliver(commandQueueRemove(seq, c.timer, c.tab1, c.tab2));
            frame(*s.player);
            CHECK(ClientCommandQueue::findEntry(seq) == nullptr);
            CHECK_EQ(s.recorder.removing.size(), static_cast<size_t>(1));
            if (!s.recorder.removing.empty())
            {
                CHECK_EQ(s.recorder.removing[0].status, static_cast<int>(c.tab1));
                CHECK_EQ(s.recorder.removing[0].statusDetail, static_cast<int>(c.tab2));
                CHECK(s.recorder.removing[0].waitTime == c.timer);
            }
            CHECK_EQ(s.recorder.systemMessages.size(), static_cast<size_t>(1));
            if (!s.recorder.systemMessages.empty())
            {
                CHECK_STR(s.recorder.systemMessages[0].c_str(), c.expected);
                if (s.recorder.systemMessages[0] != c.expected)
                    std::printf("   got [%s]\n", s.recorder.systemMessages[0].c_str());
            }
        }
        // the name tables: out of range gives the empty StringId
        CHECK(CombatFlowBindings::getLocomotionStringId(4).getTable() == "locomotion_n" && CombatFlowBindings::getLocomotionStringId(4).getText() == "kneeling");
        CHECK(CombatFlowBindings::getLocomotionStringId(5).getText() == "crouchsneaking");   // "crouchSneaking" lower cased
        CHECK(CombatFlowBindings::getLocomotionStringId(21).getText() == "blocking");
        CHECK(CombatFlowBindings::getLocomotionStringId(22).isInvalid() && CombatFlowBindings::getLocomotionStringId(-1).isInvalid());
        CHECK(CombatFlowBindings::getStateStringId(0).getTable() == "state_n" && CombatFlowBindings::getStateStringId(0).getText() == "cover");
        CHECK(CombatFlowBindings::getStateStringId(7).getText() == "combatattitudeevasive");
        CHECK(CombatFlowBindings::getStateStringId(34).isInvalid());
    }

    // ==================================================================================================================================================================
    // 3. CommandQueueAdd 0x167 (Core3 header 0x0B: only the authoritative object, (0x0B & ~1) | 4 = 0x0E has bit 8): PlayerCreatureController
    //    enqueueCommand(crc, invalid, "", suppress = true, sequence): the entry is queued with the server's sequence and nothing goes back to the server
    void testCommandQueueAdd(FlowScene &s)
    {
        std::printf("-- CommandQueueAdd 0x167 (the server queued a command)\n");
        s.connection->sent.clear();
        Core3Message m = objectController(kPlayerId, 0x0B, 0x167);
        m.insertInt(0x4321);                                                                 // actioncnt
        m.insertInt(Crc::normalizeAndCalculate("attack"));                                  // actionCRC
        deliver(m);
        frame(*s.player);
        const ClientCommandQueue::Entry *const entry = ClientCommandQueue::findEntry(0x4321);
        CHECK(entry != nullptr && entry->m_command != nullptr && entry->m_command->m_commandHash == Crc::normalizeAndCalculate("attack"));
        CHECK(s.connection->sent.empty());
        deliver(commandQueueRemove(0x4321, 0.0f, 0, 0));
        frame(*s.player);
        CHECK(ClientCommandQueue::findEntry(0x4321) == nullptr);
    }

    // ==================================================================================================================================================================
    // 3b. the full queue: every immediate command sent adds 1/16 to the pressure; at 1.0 drops the next command and tells the player with the prose
    //     ProsePackage{client:too_many_commands_queued, target.stringId = cmd_n:<name>} and; ClientCommandQueue::update drains it
    void testFullQueue(FlowScene &s)
    {
        std::printf("-- the full queue: too many commands queued\n");
        s.recorder.systemMessages.clear();
        for (int i = 0; i < 16; ++i)
            CHECK(ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate("burstrun"), NetworkId::cms_invalid, UStr(), false, 0) != 0);
        CHECK(ClientCommandQueue::isFull());
        CHECK_EQ(ClientCommandQueue::enqueueCommand(Crc::normalizeAndCalculate("attack"), NetworkId(kNpcId), UStr(), false, 0), 0u);
        CHECK_EQ(s.recorder.systemMessages.size(), static_cast<size_t>(1));
        if (!s.recorder.systemMessages.empty())
        {
            CHECK_STR(s.recorder.systemMessages[0].c_str(), "Too many commands queued.  Command \"Attack\" dropped.");
            if (s.recorder.systemMessages[0] != "Too many commands queued.  Command \"Attack\" dropped.")
                std::printf("   got [%s]\n", s.recorder.systemMessages[0].c_str());
        }
        ClientCommandQueue::update(1.0f);
        CHECK(!ClientCommandQueue::isFull());
        ClientCommandQueue::clear();                                                         // the server is told (sequence 0), the entries go silently
        frame(*s.player);
        CHECK(ClientCommandQueue::get().empty());
    }

    // ==================================================================================================================================================================
    // 4. WeaponRanges 0x140 (Core3: objid = the creature, long weapon, float ideal range, float max range, int point blank / ideal / max range accuracy) ->
    //    ClientController::handleMessage case 0x140 -> the weapon's +0x3c8 .. +0x3d8, read by WeaponObject (the accuracy estimate).
    //    the one consumer of the case is ControllerMessageBindings (installed by GroundHudBindings::install above); CombatFlowBindings no longer has a second one
    void testWeaponRanges(FlowScene &s)
    {
        std::printf("-- WeaponRanges 0x140\n");
        int value = 12345;
        CHECK(!s.weapon->getRangeValue(5.0f, value));                                        // the constructor's zeros: first == second == 0 -> only range 0
        Core3Message m = objectController(kPlayerId, 0x1B, 0x140);
        m.insertLong(kWeaponId);
        m.insertFloat(10.0f);                                                                // idealRange
        m.insertFloat(50.0f);                                                                // maxRange
        m.insertInt(0);                                                                      // pointBlankAccuracy
        m.insertInt(20);                                                                     // idealAccuracy
        m.insertInt(static_cast<uint32_t>(-20));                                             // maxRangeAccuracy
        deliver(m);
        frame(*s.player);
        // [0, first] interpolates zero -> first, (first, second] first -> second, beyond: no value
        value = 12345;
        CHECK(s.weapon->getRangeValue(0.0f, value) && value == 0);
        CHECK(s.weapon->getRangeValue(5.0f, value) && value == 10);                          // 0 + trunc(20 / 10 * 5)
        CHECK(s.weapon->getRangeValue(10.0f, value) && value == 20);
        CHECK(s.weapon->getRangeValue(30.0f, value) && value == 0);                          // 20 + trunc(-40 / 40 * 20)
        CHECK(s.weapon->getRangeValue(50.0f, value) && value == -20);
        value = 12345;
        CHECK(!s.weapon->getRangeValue(60.0f, value) && value == 12345);
        // an id that is not a weapon changes nothing (the original would write into the creature's members); an unknown id neither
        Core3Message other = objectController(kPlayerId, 0x1B, 0x140);
        other.insertLong(kNpcId);
        other.insertFloat(1.0f);
        other.insertFloat(2.0f);
        other.insertInt(3);
        other.insertInt(4);
        other.insertInt(5);
        deliver(other);
        frame(*s.player);
        CHECK(s.weapon->getRangeValue(50.0f, value) && value == -20);
        CHECK(!ObjectExternals::wasUnimplementedLogged("ClientController::handleMessage: no consumer of controller message 0x140"));
    }

    // Core3 PostureMessage(creo): header 0x1B / 0x131, byte posture, byte 1
    Core3Message postureMessage(uint64_t id, uint8_t posture)
    {
        Core3Message m = objectController(id, 0x1B, 0x131);
        m.insertByte(posture);
        m.insertByte(0x01);
        return m;
    }

    // ==================================================================================================================================================================
    // 5. postures: PostureMessage 0x131 -> CreatureController::handleMessage -> CreatureObject::setVisualPosture.  For the player the original shows
    //    "shared:player_stand" / "player_kneel" / "player_prone"; a creature that dies stops its sounds
    void testPostures(FlowScene &s)
    {
        std::printf("-- PostureMessage 0x131: the npc's posture, the player's posture messages, death\n");
        // the npc has no controller yet: makes the default one (RemoteCreatureController) and appends the message to it
        CHECK(s.npc->getController() == nullptr);
        deliver(postureMessage(kNpcId, 1));
        CHECK(s.npc->getController() != nullptr && dynamic_cast<CreatureController *>(s.npc->getController()) != nullptr);
        frame(*s.npc);
        CHECK_EQ(static_cast<int>(s.npc->getVisualPosture()), 1);

        s.recorder.systemMessages.clear();
        deliver(postureMessage(kPlayerId, 1));
        frame(*s.player);
        CHECK_EQ(static_cast<int>(s.player->getVisualPosture()), 1);
        deliver(postureMessage(kPlayerId, 2));
        frame(*s.player);
        deliver(postureMessage(kPlayerId, 0));
        frame(*s.player);
        deliver(postureMessage(kPlayerId, 8));                                               // sitting: no message
        frame(*s.player);
        deliver(postureMessage(kPlayerId, 0));
        frame(*s.player);
        CHECK_EQ(s.recorder.systemMessages.size(), static_cast<size_t>(4));
        if (s.recorder.systemMessages.size() == 4)
        {
            CHECK_STR(s.recorder.systemMessages[0].c_str(), "You kneel.");
            CHECK_STR(s.recorder.systemMessages[1].c_str(), "You go prone.");
            CHECK_STR(s.recorder.systemMessages[2].c_str(), "You stand up.");
            CHECK_STR(s.recorder.systemMessages[3].c_str(), "You stand up.");
        }
        // upright coming from skill animating (9) is silent
        s.player->setVisualPosture(9);
        s.recorder.systemMessages.clear();
        deliver(postureMessage(kPlayerId, 0));
        frame(*s.player);
        CHECK(s.recorder.systemMessages.empty());

        // death of the npc: Audio::detachSound(npc, 0) only scans the playing sounds; the npc never had a sound (no AudioObject), so no adapter is made for it:
        // the binding looks the adapter up with ObjectAudio::findAdapter instead of creating one with adapterFor
        CHECK(ObjectAudio::findAdapter(s.npc) == nullptr);
        const size_t adapters = ObjectAudio::adapterCount();
        deliver(postureMessage(kNpcId, 14));
        frame(*s.npc);
        CHECK_EQ(static_cast<int>(s.npc->getVisualPosture()), 14);
        CHECK_EQ(ObjectAudio::adapterCount(), adapters);
        CHECK(ObjectAudio::findAdapter(s.npc) == nullptr);
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::setVisualPosture: Audio::detachSound is not bound; the sounds of the dying creature keep playing"));
        CHECK(!ObjectExternals::wasUnimplementedLogged("CreatureObject::setVisualPosture: CuiSystemMessageManager::sendFakeSystemMessage is not bound; the posture message is not shown"));
        deliver(postureMessage(kNpcId, 0));                                                  // the npc stands again for the next tests
        frame(*s.npc);
        CHECK_EQ(static_cast<int>(s.npc->getVisualPosture()), 0);
    }

    // Core3 CombatAction(attacker, SortedVector<DefenderHitList *>, animcrc, trails, weaponID) with one defender (CombatManager::broadcastCombatAction): int animcrc,
    // long attacker, long weapon, byte attacker posture, byte trails, byte 0, then per defender short (i + 1), long id, byte posture, byte hit, byte 0 (client effect),
    // byte hit location, byte initial damage -- the two last bytes are Core3 extras the 2005 client's unpack leaves unread
    Core3Message combatAction(uint64_t attacker, uint64_t weapon, uint8_t attackerPosture, uint64_t defender, uint8_t defenderPosture, uint8_t hit, uint32_t animationCrc)
    {
        Core3Message m = objectController(attacker, 0x1B, 0xCC);
        m.insertInt(animationCrc);
        m.insertLong(attacker);
        m.insertLong(weapon);
        m.insertByte(attackerPosture);
        m.insertByte(0xFF);                                                                  // trails (DEFAULTTRAIL)
        m.insertByte(0);
        m.insertShort(1);
        m.insertLong(defender);
        m.insertByte(defenderPosture);
        m.insertByte(hit);
        m.insertByte(0);
        m.insertByte(2);                                                                     // hit location
        m.insertByte(25);                                                                    // initial damage
        return m;
    }

    // ==================================================================================================================================================================
    // 6. CombatAction 0xcc -> ClientController::handleMessage -> ClientCombatPlaybackManager::handleCombatAction: a defender that goes down
    //    (end posture 13 / 14) gets the timed flag (6 s); while it runs no posture is forced; a combatant already down only gets its end posture
    void testCombatAction(FlowScene &s)
    {
        std::printf("-- CombatAction 0xcc: the timed flag of the defender, the posture of a downed combatant\n");
        CombatPlaybackExternals::resetUnimplementedLog();
        CHECK(!s.player->getTimedFlag());
        deliver(combatAction(kNpcId, 0, 0, kPlayerId, 13, 1, Crc::normalizeAndCalculate("creature_attack_light")));
        frame(*s.npc);                                                                       // the message is the npc's (the attacker's object id)
        CHECK(s.player->getTimedFlag());
        CHECK(s.player->getTimedFlagDuration() == 6.0f && s.player->getTimedFlagElapsed() == 0.0f);
        CHECK_EQ(static_cast<int>(s.player->getVisualPosture()), 0);                        // no script for the action (no combat_manager.iff): the posture waits
        // the flag is running: a second down action starts nothing new and forces no posture
        s.player->setVisualPosture(13);                                                      // the server's posture arrived (PostureMessage / CREO3)
        CHECK(s.player->getTimedFlag());                                                     // 13 -> 13 keeps the flag (clears it only when leaving 13 / 14)
        deliver(combatAction(kNpcId, 0, 0, kPlayerId, 0, 1, Crc::normalizeAndCalculate("creature_attack_light")));
        frame(*s.npc);
        CHECK_EQ(static_cast<int>(s.player->getVisualPosture()), 13);                       // the timed flag keeps the posture
        // the flag is over: the downed defender takes the action's end posture (its scripts are stopped), which clears the flag again
        s.player->setTimedFlag(false);
        deliver(combatAction(kNpcId, 0, 0, kPlayerId, 0, 1, Crc::normalizeAndCalculate("creature_attack_light")));
        frame(*s.npc);
        CHECK_EQ(static_cast<int>(s.player->getVisualPosture()), 0);
        CHECK(!s.player->getTimedFlag());
        // true only starts a flag that is not running (duration 6, elapsed 0); false clears it
        s.player->setTimedFlag(true);
        CHECK(s.player->getTimedFlag() && s.player->getTimedFlagDuration() == 6.0f);
        s.player->setTimedFlag(false);
        CHECK(!s.player->getTimedFlag());
        // the hooks the playback reaches are bound: nothing of CombatPlaybackExternals logged
        CHECK_EQ(CombatPlaybackExternals::getUnimplementedCount(), 0);

        // the attacker's controller looks at the target of the started script: the watcher at +0x28, the flag at +0x2c
        CreatureController *const npcController = dynamic_cast<CreatureController *>(s.npc->getController());
        CHECK(npcController != nullptr);
        if (npcController)
        {
            CombatPlaybackExternals::hooks().setCreatureControllerTarget(*npcController, *s.player);
            CHECK(CreatureControllerTestAccess::lookAtOverride(*npcController) == s.player);
            CHECK(CreatureControllerTestAccess::lookAtOverrideFlag(*npcController));
            CHECK_EQ(CombatPlaybackExternals::getUnimplementedCount(), 0);
        }
    }

    // Core3 CombatSpam(attacker, defender, receiver, item, damage, file, stringName, color): header 0x1B / 0x134 to the receiver
    Core3Message combatSpam(uint64_t attacker, uint64_t defender, uint64_t receiver, uint64_t item, uint32_t damage, const char *file, const char *name, uint8_t color)
    {
        Core3Message m = objectController(receiver, 0x1B, 0x134);
        m.insertLong(attacker);
        m.insertLong(defender);
        m.insertLong(item);
        m.insertInt(damage);
        m.insertAscii(file);
        m.insertInt(0);
        m.insertAscii(name);
        m.insertByte(color);
        m.insertInt(0);                                                                      // the (empty) unicode string Core3 always appends
        return m;
    }
    // the custom text form: zeros, empty ascii strings, the colour and the unicode text
    Core3Message combatSpamText(uint64_t receiver, const char *text, uint8_t color)
    {
        Core3Message m = objectController(receiver, 0x1B, 0x134);
        m.insertLong(0);
        m.insertLong(0);
        m.insertLong(0);
        m.insertInt(0);
        m.insertAscii("");
        m.insertInt(0);
        m.insertAscii("");
        m.insertByte(color);
        m.insertUnicode(text);
        return m;
    }

    // ==================================================================================================================================================================
    // 7. CombatSpam 0x134 -> PlayerCreatureController -> CuiCombatManager::receiveCombatSpam -> the CombatSpam transceiver; the chat window's callback
    //    onCombatSpamReceived puts the line into the combat channel.  System messages reach the system channel
    void testCombatSpamAndChat(FlowScene &s, SwgCuiChatWindow &chat, SwgCuiChatWindow::Tab &tab)
    {
        std::printf("-- CombatSpam 0x134 and the chat window\n");
        s.recorder.spam.clear();
        deliver(combatSpamText(kPlayerId, "Hello from the server", 0));
        frame(*s.player);
        CHECK_EQ(s.recorder.spam.size(), static_cast<size_t>(1));
        if (!s.recorder.spam.empty())
        {
            CHECK_STR(N(s.recorder.spam[0].first).c_str(), "Hello from the server");
            CHECK_EQ(s.recorder.spam[0].second, 8);                                         // flags 0, nobody is the player -> 8
        }
        CHECK(contains(tab.getText(), "Hello from the server"));

        // a table line: the attack spam the defending player gets (CombatManager::broadcastCombatSpam: "cbt_spam" / "attack_hit", colour 1): the grammar line of the
        // second person (the target is the player) with %TU = the attacker's name and %DI = the damage, the type of a hit on the player (5)
        s.recorder.spam.clear();
        deliver(combatSpam(kNpcId, kPlayerId, kPlayerId, kWeaponId, 25, "cbt_spam", "attack_hit", 1));
        frame(*s.player);
        CHECK_EQ(s.recorder.spam.size(), static_cast<size_t>(1));
        if (!s.recorder.spam.empty())
        {
            CHECK(contains(s.recorder.spam[0].first, "attacks you for 25 points of damage!"));
            CHECK(contains(s.recorder.spam[0].first, "womp rat"));
            CHECK_EQ(s.recorder.spam[0].second, 5);                                         // flags 1 (hit), the defender is the player
            if (!contains(s.recorder.spam[0].first, "attacks you for 25 points of damage!"))
                std::printf("   got [%s]\n", N(s.recorder.spam[0].first).c_str());
        }
        CHECK(contains(tab.getText(), "attacks you for 25 points of damage!"));
        // the attacker's own line: the first person (the player attacks the npc)
        s.recorder.spam.clear();
        deliver(combatSpam(kPlayerId, kNpcId, kPlayerId, kWeaponId, 40, "cbt_spam", "attack_hit", 1));
        frame(*s.player);
        CHECK_EQ(s.recorder.spam.size(), static_cast<size_t>(1));
        if (!s.recorder.spam.empty())
        {
            CHECK(contains(s.recorder.spam[0].first, "You attack ") && contains(s.recorder.spam[0].first, " for 40 points of damage!"));
            CHECK_EQ(s.recorder.spam[0].second, 3);                                         // flags 1, the attacker is the player
        }

        // a system message reaches the system channel (CuiSystemMessageManager::sendFakeSystemMessage -> Received ->)
        CuiSystemMessageManager::sendFakeSystemMessage(W("Your current target was lost."), false);
        CHECK(contains(tab.getText(), "Your current target was lost."));
        (void)chat;
    }

    // ==================================================================================================================================================================
    // 8. ShowFlyText 0x1bd (Core3: objid = the creature, long target, ascii file, int 0, ascii text, float size, byte r, g, b, byte flags 5) -> ClientController
    //    case 0x1bd -> ClientObject::addFlyText: a TimerObject child with the localized text; flag 2 also prints it as a system message
    void testFlyText(FlowScene &s)
    {
        std::printf("-- ShowFlyText 0x1bd\n");
        const int children = s.npc->getNumberOfChildObjects();
        Core3Message m = objectController(kNpcId, 0x1B, 0x1BD);
        m.insertLong(kNpcId);
        m.insertAscii("combat_effects");
        m.insertInt(0);
        m.insertAscii("miss");
        m.insertFloat(1.0f);
        m.insertByte(0xFF);
        m.insertByte(0xFF);
        m.insertByte(0xFF);
        m.insertByte(5);
        s.recorder.systemMessages.clear();
        deliver(m);
        frame(*s.npc);
        CHECK_EQ(s.npc->getNumberOfChildObjects(), children + 1);
        if (s.npc->getNumberOfChildObjects() == children + 1)
        {
            TimerObject *const timer = dynamic_cast<TimerObject *>(s.npc->getChildObject(children));
            FadingTextAppearance *const appearance = timer ? dynamic_cast<FadingTextAppearance *>(timer->getAppearance()) : nullptr;
            CHECK(appearance != nullptr && N(appearance->getText()) == "-Miss-");
            delete timer;
        }
        CHECK(s.recorder.systemMessages.empty());                                           // flags 5: bit 2 is clear
        Core3Message chatToo = objectController(kNpcId, 0x1B, 0x1BD);
        chatToo.insertLong(kNpcId);
        chatToo.insertAscii("combat_effects");
        chatToo.insertInt(0);
        chatToo.insertAscii("hit_body");
        chatToo.insertFloat(1.0f);
        chatToo.insertByte(0xFF);
        chatToo.insertByte(0);
        chatToo.insertByte(0);
        chatToo.insertByte(2);
        deliver(chatToo);
        frame(*s.npc);
        CHECK_EQ(s.recorder.systemMessages.size(), static_cast<size_t>(1));
        CHECK(!s.recorder.systemMessages.empty() && s.recorder.systemMessages[0] == "+Body Hit+");
        while (s.npc->getNumberOfChildObjects() > children)
            delete s.npc->getChildObject(children);
    }

    // ==================================================================================================================================================================
    // 9. UpdatePVPStatusMessage (Core3: short 4, int 0x08A1C126, int bitmask, int faction, long id) -> GroundScene's receiver: +0x3a0 / +0x3a4 of the tangible
    //    bit 0 (ObjectFlag::ATTACKABLE) makes the creature attackable -- what the default action, the target cycling and the con colour ask
    void testPvp(FlowScene &s)
    {
        std::printf("-- UpdatePVPStatusMessage\n");
        GroundSceneReceiver receiver([](int) {});
        CHECK(!s.npc->isAttackable());
        Core3Message m;
        m.insertShort(0x04);
        m.insertInt(0x08A1C126);
        m.insertInt(0x01);
        m.insertInt(0);
        m.insertLong(kNpcId);
        CHECK_EQ(GameNetworkMessage::calculateType("UpdatePvpStatusMessage"), 0x08A1C126u);
        deliver(m);
        CHECK_EQ(s.npc->getPvpFlags(), 1u);
        CHECK(s.npc->isAttackable());
    }

    // ==================================================================================================================================================================
    // 10. incapacitation: PostureMessage 13 and the incapacitation time Core3 sends as CREO3 index 7 (TANO3's count: CreatureObjectDeltaMessage3::
    //     updateIncapacitationRecoveryTime) -> SwgCuiIncap::update over the production combat HUD services (GroundHudServices, the count +0x378)
    void testIncap(FlowScene &s)
    {
        std::printf("-- incapacitation: the posture, the recovery time delta, SwgCuiIncap\n");
        class Loader : public UILoader
        {
        public:
            Loader()
            {
                AddToken("Data", &m_data);
                AddToken("Text", &m_text);
            }
        private:
            UIStandardLoader<UIData> m_data;
            UIStandardLoader<UIText> m_text;
        };
        Loader loader;
        UILoader::UIObjectList tops;
        const char *const doc =
            "<Page Name='top' Size='800,600'><Page Name='incap' Size='200,40'><Data Name='CodeData' valueBar='bar.valueBar'/>"
            "<Text Name='text'/><Page Name='bar' Size='100,10'><Page Name='valueBar' Size='100,10'/></Page></Page></Page>";
        CHECK(loader.LoadFromString(doc, tops) && !tops.empty());
        UIPage *const page = tops.empty() ? nullptr : dynamic_cast<UIPage *>(tops.front()->GetObjectFromPath("incap"));
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiIncap *const incap = new SwgCuiIncap(*page);
        incap->fetch();
        incap->update(0.1f);
        CHECK(!incap->isActive());

        deliver(postureMessage(kPlayerId, 13));
        frame(*s.player);
        CHECK_EQ(static_cast<int>(s.player->getVisualPosture()), 13);
        // CreatureObjectDeltaMessage3 (package 3): short update count 1, short index 7, int 30
        Archive::ByteStream delta;
        Archive::put(delta, static_cast<uint16_t>(1));
        Archive::put(delta, static_cast<uint16_t>(7));
        Archive::put(delta, static_cast<int32_t>(30));
        s.player->applyDeltas(ClientObject::PI_shared, delta);
        CHECK_EQ(s.player->getCount(), 30);
        incap->update(0.5f);
        CHECK(incap->isActive());
        CHECK(incap->getText() != nullptr && N(incap->getText()->GetLocalText()) == "Incapacitation Time: 30");
        incap->update(5.0f);                                                                 // the first update restarted the elapsed time: 30 - trunc(5.0) = 25
        CHECK(incap->getText() != nullptr && N(incap->getText()->GetLocalText()) == "Incapacitation Time: 25");
        deliver(postureMessage(kPlayerId, 0));
        frame(*s.player);
        incap->update(0.1f);
        CHECK(!incap->isActive());
        incap->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    // the UNIMPLEMENTED lines the flow reaches are printed (the evidence of which links are still open); the rest of the log stays quiet
    FoundationDebug::setReportSink([](int, const char *text) {
        if (text && std::strstr(text, "UNIMPLEMENTED"))
            std::printf("   log: %s%s", text, std::strchr(text, '\n') ? "" : "\n");
    });
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    CellProperty::install();                                                                 // the world cell (the parent cell of the creatures)
    ObjectExternals::installContainerHooks();
    StubGraphicsApi::install();
    installStringTables();
    {
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    }
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
    ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
    CreatureBuildingInstall::installCreatureBuilding();
    CreatureController::install();
    Callback::install();
    struct NullNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    TimerObject::install();

    // ---- the objects: the player (PlayerCreatureController), an npc (its controller comes with its first message), the player's weapon --------------------------
    FlowScene s;
    ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w17_02.iff");
    s.player = makeCreature(creatureTemplate, kPlayerId, "Player");
    s.playerController = new PlayerCreatureController(s.player);
    s.player->setController(s.playerController);
    s.playerController->setAuthoritative(true);
    s.npc = makeCreature(creatureTemplate, kNpcId, "a womp rat");
    ClientWeaponObjectTemplate weaponTemplate("object/weapon/test/shared_w17_02_pistol.iff");
    s.weapon = new WeaponObject(&weaponTemplate);
    s.weapon->setNetworkId(NetworkId(kWeaponId));
    NetworkScene scene("w17_02_combat_flow");
    scene.setPlayer(s.player);
    Game::setScene(&scene);
    s.player->setPlayerSpecificCallbacks();

    // ---- the network (GameNetworkBindings::install / WalkSeams::bindNetwork in the client) ------------------------------------------------------------------------
    NetworkHandler::resetForTesting();
    {
        ConfigFile c;
        c.loadString("[SharedNetwork]\nuseTcp=0\nuseNetworkThread=0\n", ".", "<test>");
        ConfigSharedNetwork::install(c, 45000);
    }
    Clock::setPlatform(0);
    Clock::install(false, false);
    NetworkHandler::install();
    GameNetworkExternals::resetHooks();
    GameNetworkExternals::hooks().makeControllerData = &ControllerWireBridge::makeQueueData;
    GameNetwork::install();
    NetworkSetupData setup;
    setup.useTcp = false;
    s.connection = new RecordingConnection(setup);
    GameNetwork::setConnectionServerConnectionForTesting(s.connection);
    ControllerWireBridge::install(&sendThroughGameNetwork);
    CreatureBuildingExternals::hooks().getSyncStamp = []() -> uint32_t { return 1000; };
    CHECK_EQ(GameNetworkMessage::calculateType("ObjControllerMessage"), 0x80CE5E46u);

    // ---- the production bindings, in the client's order -------------------------------------------------------------------------------------------------------------
    CommandTable::clear();
    registerCommand("attack");
    registerCommand("burstrun", Command::CP_Immediate);
    PlayerCommandQueueHost::install();                                                       // Game::install
    ClientCommandQueue::install();
    PlayerMessageBindings::install();                                                        // CuiRuntime::install
    CuiSystemMessageManager::install();                                                      // the CuiManagerManager step
    ConfigFile clientConfig;
    clientConfig.loadString("[ClientGame]\nprofanityFiltered=0\n", ".", "w17_02");
    GroundHudBindings::install(clientConfig);                                                // the chat window hooks (GroundHudToolbar), the combat HUD services
    FlyTextHost::install();                                                                  // CombatHudSeams::install (ClientScreenHosts::installAll)
    CuiCombatBindings::install();                                                            // CuiRuntime::installGameDependents (the manager services, the text hosts ...)
    CombatFlowBindings::install(&clientConfig);
    CHECK(CombatFlowBindings::isInstalled());
    s.recorder.connect();

    // the chat window core of the scene (the routing core of SwgCuiChatWindow) with one tab on the combat and system channels, connected through the production hook
    struct Pane : public SwgCuiChatWindow::TabPane
    {
        int count = 0, active = 0;
        int getTabCount() const override { return count; }
        int getActiveTabIndex() const override { return active; }
        void setActiveTab(int i) override { active = i; }
        void tabAdded(SwgCuiChatWindow::Tab &) override { ++count; }
    } pane;
    SwgCuiChatWindow chat(0, &pane);
    chat.registerWindow();
    SwgCuiChatWindow::Tab *const tab = chat.addTab(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_combat), W("Combat"));
    CHECK(tab != nullptr);
    if (tab)
        tab->addChannel(SwgCuiChatWindow::ChannelId(SwgCuiChatWindow::CT_systemMessage));
    CHECK(static_cast<bool>(SwgCuiChatWindowMediator::hooks().connectMessageCallbacks));
    std::shared_ptr<void> chatCallbacks = SwgCuiChatWindowMediator::hooks().connectMessageCallbacks ? SwgCuiChatWindowMediator::hooks().connectMessageCallbacks(chat) : nullptr;

    const uint32_t sequence = testAttackLeaves(s);
    testCommandRemoved(s, sequence);
    testCommandQueueAdd(s);
    testFullQueue(s);
    testWeaponRanges(s);
    testPostures(s);
    testCombatAction(s);
    if (tab)
        testCombatSpamAndChat(s, chat, *tab);
    testFlyText(s);
    testPvp(s);
    testIncap(s);

    // the connections end with the handle (the window's destructor releases it before the core)
    chatCallbacks.reset();
    if (tab)
    {
        const size_t before = tab->getText().size();
        CuiSystemMessageManager::sendFakeSystemMessage(W("after the window"), false);
        CHECK_EQ(tab->getText().size(), before);
    }
    chat.unregisterWindow();

    CombatFlowBindings::remove();
    CHECK(!CombatFlowBindings::isInstalled());
    GameNetwork::setConnectionServerConnectionForTesting(nullptr);
    s.connection->disconnect();
    NetworkHandler::update();
    GameNetwork::remove();
    Game::setScene(nullptr);
    delete s.weapon;
    delete s.npc;
    delete s.player;
    IffSource::setProvider(nullptr);
    std::printf("\nw17_02_combat_flow_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
