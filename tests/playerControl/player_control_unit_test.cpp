// player_control_unit_test.cpp -- behaviour tests of the player control code (PlayerCreatureController, CommandCppFuncs, the ClientCommandQueue network link, the
// controller wire bridge, the camera binding and the audio adapter) that need no client assets.  The expectations follow the observed behaviour of the original
// client and are written independently of the code under test.
#include "TestHarness.h"

#include "AudioObject.h"
#include "CameraExternals.h"
#include "CameraPlayerBinding.h"
#include "CellProperty.h"
#include "ChatLogManager.h"
#include "ClientMacroManager.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "Command.h"
#include "CommandCppFuncs.h"
#include "CommandTable.h"
#include "ControllerWireBridge.h"
#include "GroundSceneInput.h"
#include "Crc.h"
#include "CreatureBuildingExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MessageQueueDataTransform.h"
#include "ObjControllerMessages.h"
#include "ObjectAudioAdapter.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerCommandQueueHost.h"
#include "PlayerControlExternals.h"
#include "PlayerCreatureController.h"
#include "PlayerMessageData.h"
#include "SlotIdManager.h"
#include "Transform.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// CreatureObject befriends this name for tests: the chair check below needs the server posture of the baseline without the player's posture request
// setServerPosture sends the player's own posture to the server instead of setting it
struct CreatureObjectTestAccess
{
    static void setServerPosture(CreatureObject &c, uint8_t posture) { c.m_serverPosture.Archive::AutoDeltaVariable<uint8_t>::set(posture); }
};

namespace
{
    // ---- environment (the same set up as creature_building_unit_test) -------------------------------------------------------------------------------------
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

    std::map<int64_t, Object *> &idMap()
    {
        static std::map<int64_t, Object *> m;
        return m;
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        IffSource::setProvider(&s_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
    }

    Archive::ByteStream makeCreo4(float runSpeed, float walkSpeed)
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
        Archive::put(s, runSpeed);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, walkSpeed);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    struct Player
    {
        ClientCreatureObjectTemplate *tmpl;
        CreatureObject *creature;
        PlayerCreatureController *controller;
        Player() : tmpl(0), creature(0), controller(0) {}
    };

    // a player creature of the test template with a PlayerCreatureController (run 5.376 / walk 1.549 like the capture)
    Player makePlayer(int64_t id)
    {
        Player p;
        p.tmpl = new ClientCreatureObjectTemplate("object/creature/test/shared_player_c.iff");
        p.creature = dynamic_cast<CreatureObject *>(p.tmpl->createObject());
        p.creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4(5.376f, 1.549f);
        Archive::ReadIterator ri = np.begin();
        p.creature->beginBaselines();
        p.creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        p.creature->endBaselines();
        p.controller = new PlayerCreatureController(p.creature);
        p.creature->setController(p.controller);
        p.controller->setAuthoritative(true);
        p.creature->addToWorld();
        idMap()[id] = p.creature;
        return p;
    }
    void destroy(Player &p)
    {
        idMap().erase(p.creature->getNetworkId().getValue());
        delete p.creature;
        delete p.tmpl;
        p = Player();
    }

    // ---- the messages that leave the controller ----------------------------------------------------------------------------------------------------------------
    struct Sent
    {
        int message;
        uint32_t flags;
        uint32_t valueBits;
        int64_t actor;
        // DataTransform
        uint32_t counter;
        float speed;
        float x, y, z;
        // CommandQueue
        uint32_t sequence;
        uint32_t hash;
        int64_t target;
        std::string params;
        std::unique_ptr<ObjControllerMessage> wire;
    };
    std::vector<Sent> g_sent;
    uint32_t g_clock = 0;

    void capture(const ControllerSendRequest &request, bool)
    {
        Sent s;
        s.message = request.message;
        s.flags = request.flags;
        std::memcpy(&s.valueBits, &request.value, sizeof(float));
        s.actor = request.networkId.getValue();
        s.counter = 0;
        s.speed = 0;
        s.x = s.y = s.z = 0;
        s.sequence = 0;
        s.hash = 0;
        s.target = 0;
        if (const MessageQueueDataTransform *t = dynamic_cast<const MessageQueueDataTransform *>(request.data))
        {
            s.counter = t->getSyncStamp();
            const uint32_t speedBits = t->getSequenceNumber();
            std::memcpy(&s.speed, &speedBits, sizeof(float));
            s.x = t->getTransform().matrix[0][3];
            s.y = t->getTransform().matrix[1][3];
            s.z = t->getTransform().matrix[2][3];
        }
        if (const MessageQueueCommandQueueEnqueue *e = dynamic_cast<const MessageQueueCommandQueueEnqueue *>(request.data))
        {
            s.sequence = e->getSequenceId();
            s.hash = e->getCommandHash();
            s.target = e->getTargetId().getValue();
            for (size_t i = 0; i < e->getParams().size(); ++i)
                s.params.push_back(static_cast<char>(e->getParams()[i]));
        }
        if (const MessageQueueCommandQueueRemove *r = dynamic_cast<const MessageQueueCommandQueueRemove *>(request.data))
            s.sequence = r->getSequenceId();
        s.wire = ControllerWireBridge::build(request);
        g_sent.push_back(std::move(s));
    }
    uint32_t clock() { return g_clock; }

    void bindCapture()
    {
        g_sent.clear();
        CreatureBuildingExternals::hooks().sendControllerMessage = &capture;
        CreatureBuildingExternals::hooks().getSyncStamp = &clock;
    }

    // one frame of the local player: Controller::alter (queue swap + realAlter) then conclude
    void frame(Player &p, float dt)
    {
        g_clock += static_cast<uint32_t>(dt * 1000.0f + 0.5f);
        p.controller->alter(dt);
        p.controller->conclude();
    }

    // messages appended by the game between the frames wait in the write list; the next Controller::alter swaps the queue and NetworkController::conclude sends them
    void flush(Player &p)
    {
        p.controller->alter(0.0f);
        p.controller->conclude();
    }

    Unicode::String wide(const char *s)
    {
        Unicode::String r;
        while (*s)
            r.push_back(static_cast<Unicode::unicode_char_t>(*s++));
        return r;
    }

    // 1. the command function table (CommandCppFuncs::install) -
    void testCommandTable()
    {
        std::printf("-- CommandCppFuncs table\n");
        CHECK_EQ(CommandCppFuncs::entryCount(), 87);
        CHECK_EQ(CommandCppFuncs::distinctFunctionCount(), 80);
        const CommandCppFuncs::Entry *e = CommandCppFuncs::entries();
        CHECK_STR(e[0].name, "activate");
        CHECK_EQ(e[0].originalAddress, 0x489630u);
        CHECK_STR(e[86].name, "logout");
        CHECK_EQ(e[86].originalAddress, 0x48e820u);
        // stand / kneel / prone are one function registered three times (twice each)
        int posture = 0;
        for (int i = 0; i < CommandCppFuncs::entryCount(); ++i)
            if (e[i].originalAddress == 0x4890b0)
                ++posture;
        CHECK_EQ(posture, 6);
        CommandTable::clear();
        CommandCppFuncs::install();
        CommandCppFuncs::install();   // the same function under the same name is accepted again
        CHECK(CommandTable::lookupCppFunc("logout") == reinterpret_cast<Command::CppFunc>(&CommandCppFuncs::logout));
        CHECK(CommandTable::lookupCppFunc("stand") == CommandTable::lookupCppFunc("kneel"));
        CHECK(CommandTable::lookupCppFunc("sitClient") == reinterpret_cast<Command::CppFunc>(&CommandCppFuncs::sitClient));
        CHECK(CommandTable::lookupCppFunc("examine") != 0);
        CHECK(CommandTable::lookupCppFunc("sitServer") == 0);   // a server command: no client function
        // the crcs of the server commands the expansion sends (observed in the capture)
        CHECK_EQ(Crc::normalizeAndCalculate("sitServer"), 0xB719FA26u);
        CHECK_EQ(Crc::normalizeAndCalculate("logoutServer"), 0xCBC43B59u);
        CHECK_EQ(Crc::normalizeAndCalculate("logout"), 0x03B65950u);
        CHECK_EQ(Crc::normalizeAndCalculate("stand"), 0xA8A25C79u);
    }

    // 2b. the small command functions: logChat, macro, echo, dumpPausedCommands -
    struct FakeChatLogHost : ChatLogManager::Host
    {
        std::vector<std::string> chat;
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) override { return false; }
        bool isChatLoggingConfigured() override { return false; }
        uint32_t getSystemSeconds() override { return 0; }
        Unicode::String formatDate(uint32_t) override { return Unicode::String(); }
        Unicode::String getPrintableText(const Unicode::String &t) override { return t; }
        Unicode::String localize(const StringId &id) override { const std::string x = id.getText(); return Unicode::String(x.begin(), x.end()); }
        Unicode::String processTargetName(const StringId &id, const Unicode::String &) override { const std::string x = id.getText(); return Unicode::String(x.begin(), x.end()); }
        Unicode::String colorSystemMessage(const Unicode::String &t) override { return t; }
        void sendPrelocalizedChat(const Unicode::String &t) override
        {
            std::string x;
            for (size_t i = 0; i < t.size(); ++i)
                x.push_back(static_cast<char>(t[i]));
            chat.push_back(x);
        }
    };
    std::vector<std::string> g_chatLines;
    void captureChat(const Unicode::String &t)
    {
        std::string x;
        for (size_t i = 0; i < t.size(); ++i)
            x.push_back(static_cast<char>(t[i]));
        g_chatLines.push_back(x);
    }
    int g_pausedChains = 0;
    int pausedChains() { return g_pausedChains; }

    void testSmallCommands()
    {
        std::printf("-- logChat / macro / echo / dumpPausedCommands\n");
        CommandCppFuncs::resetServices();
        CommandCppFuncs::services().printToChat = &captureChat;
        CommandCppFuncs::services().dumpPausedCommandChains = &pausedChains;
        const Command &cmd = CommandTable::getCommand(0x1u);
        const NetworkId none;

        FakeChatLogHost host;
        ChatLogManager::setHost(&host);
        CHECK(!ChatLogManager::isEnabled());
        CommandCppFuncs::logChat(cmd, none, none, Unicode::String());
        CHECK(ChatLogManager::isEnabled());
        CHECK_EQ(host.chat.size(), static_cast<size_t>(1));
        CHECK(host.chat.size() == 1 && host.chat[0] == "chat_log_enabled");
        CommandCppFuncs::logChat(cmd, none, none, Unicode::String());
        CHECK(!ChatLogManager::isEnabled());
        CHECK(host.chat.size() == 2 && host.chat[1] == "chat_log_disabled");
        ChatLogManager::setHost(0);

        ClientMacroManager::resetForTest();
        g_chatLines.clear();
        CommandCppFuncs::macro(cmd, none, none, Unicode::String());   // no parameter: nothing happens
        CHECK(g_chatLines.empty());
        CommandCppFuncs::macro(cmd, none, none, wide("nosuchmacro"));
        CHECK_EQ(g_chatLines.size(), static_cast<size_t>(1));
        CHECK(g_chatLines.size() == 1 && g_chatLines[0] == "Unable to execute macro: nosuchmacro");

        g_chatLines.clear();
        CommandCppFuncs::echo(cmd, none, none, Unicode::String());
        CommandCppFuncs::echo(cmd, none, none, wide("hello there"));
        CHECK(g_chatLines.size() == 2 && g_chatLines[0] == "Echo" && g_chatLines[1] == "hello there");

        g_chatLines.clear();
        g_pausedChains = 0;
        CommandCppFuncs::dumpPausedCommands(cmd, none, none, Unicode::String());
        g_pausedChains = 3;
        CommandCppFuncs::dumpPausedCommands(cmd, none, none, Unicode::String());
        CHECK(g_chatLines.size() == 2 && g_chatLines[0] == "No paused commands exist to be dumped." && g_chatLines[1] == "3 paused command chains dumped.");

        // a forwarder without a bound handler logs UNIMPLEMENTED and does nothing; a bound one runs
        static int s_called = 0;
        CommandCppFuncs::Func previous = CommandCppFuncs::setHandler(0x489630, [](const Command &, const NetworkId &, const NetworkId &, const Unicode::String &) { ++s_called; });
        CHECK(previous == 0);
        const CommandCppFuncs::Entry *e = CommandCppFuncs::entries();
        e[0].function(cmd, none, none, Unicode::String());   // activate
        CHECK_EQ(s_called, 1);
        CommandCppFuncs::setHandler(0x489630, 0);
        e[0].function(cmd, none, none, Unicode::String());
        CHECK_EQ(s_called, 1);
        CommandCppFuncs::resetServices();
    }

    // ---- 2. /logout: logout + sitserver + logoutserver through the real network link -----------------------------------------------------------------------
    // the string tables are not installed: the text is "<table>:<key>"
    Unicode::String fakeLocalize(const StringId &id)
    {
        const std::string text = id.getTable() + ":" + id.getText();
        return Unicode::String(text.begin(), text.end());
    }

    Command &seed(uint32_t hash, const char *name, bool cpp)
    {
        Command &c = const_cast<Command &>(CommandTable::getCommand(hash));
        c = Command();
        c.m_commandName = name;
        c.m_commandHash = hash;
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        if (cpp)
            c.m_cppHook = CommandTable::lookupCppFunc(name);
        return c;
    }

    void installPlayerHooks(Player &p)
    {
        static CreatureObject *s_player = 0;
        s_player = p.creature;
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return s_player; };
        ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object *
        {
            std::map<int64_t, Object *>::iterator i = idMap().find(id.getValue());
            return i == idMap().end() ? 0 : i->second;
        };
        CommandCppFuncs::resetServices();
    }

    void testLogout()
    {
        std::printf("-- /logout expansion (observed: logout, sitserver, logoutserver)\n");
        Player p = makePlayer(1001);
        installPlayerHooks(p);
        bindCapture();

        CommandTable::clear();
        CommandCppFuncs::install();
        seed(0x03B65950u, "logout", true);
        seed(0xB719FA26u, "sitserver", false);
        seed(0xCBC43B59u, "logoutserver", false);
        ClientCommandQueue::resetForTest();
        PlayerCommandQueueHost::install();
        ClientCommandQueue::install();

        // the user typed /logout once: the command queue sends `logout`, then the client function expands it
        const uint32_t sequence = ClientCommandQueue::enqueueCommand(0x03B65950u, NetworkId(), Unicode::String());
        CHECK(sequence != 0);
        ClientCommandQueue::executeClientCommands();
        flush(p);   // the next frame: the queue swap and NetworkController::conclude send the queued messages

        std::printf("  sent %zu messages\n", g_sent.size());
        for (size_t i = 0; i < g_sent.size(); ++i)
            std::printf("    message 0x%x flags 0x%x hash 0x%08x\n", g_sent[i].message, g_sent[i].flags, g_sent[i].hash);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(3));
        if (g_sent.size() == 3)
        {
            CHECK_EQ(g_sent[0].message, 0x116);
            CHECK_EQ(g_sent[0].hash, 0x03B65950u);   // logout
            CHECK_EQ(g_sent[1].hash, 0xB719FA26u);   // sitserver
            CHECK_EQ(g_sent[2].hash, 0xCBC43B59u);   // logoutserver
            for (int i = 0; i < 3; ++i)
            {
                CHECK_EQ(g_sent[i].flags, 0x23u);   // reliable
                CHECK_EQ(g_sent[i].actor, 1001LL);
                CHECK_EQ(g_sent[i].target, 0LL);
                CHECK(g_sent[i].wire != 0);
            }
            CHECK(g_sent[1].params.empty());   // no chair: no parameter
            CHECK(g_sent[2].params.empty());
            // the wire form is the CommandQueueEnqueue payload of the capture (46 bytes for an empty parameter string)
            if (g_sent[1].wire)
            {
                const CommandQueueEnqueueData *d = g_sent[1].wire->dataAs<CommandQueueEnqueueData>();
                CHECK(d != 0);
                if (d)
                {
                    CHECK_EQ(d->commandHash, 0xB719FA26u);
                    CHECK_EQ(d->target, 0LL);
                    CHECK(d->params.empty());
                }
                CHECK_EQ(g_sent[1].wire->pack().getSize(), static_cast<size_t>(46));
            }
            // three different queue sequence numbers (the capture: 32-step ids)
            CHECK(g_sent[0].sequence != g_sent[1].sequence && g_sent[1].sequence != g_sent[2].sequence);
        }

        // in combat: the message "you cannot log out in combat", no commands
        g_sent.clear();
        struct Messages
        {
            static std::vector<std::string> &list() { static std::vector<std::string> m; return m; }
            static void send(const Unicode::String &t) { std::string s; for (size_t i = 0; i < t.size(); ++i) s.push_back(static_cast<char>(t[i])); list().push_back(s); }
        };
        PlayerCommandQueueHost::uiHooks().sendSystemMessage = &Messages::send;
        PlayerCommandQueueHost::uiHooks().localize = &fakeLocalize;
        p.creature->setState(CreatureObject::S_combat, true);
        ClientCommandQueue::enqueueCommand(0x03B65950u, NetworkId(), Unicode::String());
        ClientCommandQueue::executeClientCommands();
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));   // only `logout` itself is sent (the server refuses it in combat)
        CHECK_EQ(Messages::list().size(), static_cast<size_t>(1));
        PlayerCommandQueueHost::resetUiHooks();
        p.creature->setState(CreatureObject::S_combat, false);

        // /logout while the creature sits on a chair: no `sitserver`
        g_sent.clear();
        ClientCommandQueue::resetForTest();
        PlayerCommandQueueHost::install();
        ClientCommandQueue::install();
        CommandCppFuncs::Func logoutFunc = &CommandCppFuncs::logout;
        const Command &logoutCommand = CommandTable::getCommand(0x03B65950u);
        // the +0x8d9 byte is set by endBaselines when the baseline posture (the server posture, which copies into the visual posture)
        // is sitting and the sittingOnChair state is on
        p.creature->setState(CreatureObject::S_sittingOnChair, true);
        CreatureObjectTestAccess::setServerPosture(*p.creature, static_cast<uint8_t>(CreatureObject::P_sitting));
        p.creature->endBaselines();   // sitting on a chair at the baselines starts the chair animation (the +0x8d9 flag)
        CHECK(p.creature->isSittingOnChairAnimation());
        logoutFunc(logoutCommand, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));   // only `logoutserver`: the creature already sits on a chair
        if (!g_sent.empty())
            CHECK_EQ(g_sent[0].hash, 0xCBC43B59u);

        ClientCommandQueue::resetForTest();
        CommandTable::clear();
        destroy(p);
    }

    // sitClient with a chair
    struct SitWorld
    {
        static Object *&chair() { static Object *c = 0; return c; }
        static Object *&nearChair() { static Object *c = 0; return c; }
        static Object *getChairAt(CreatureObject *) { return nearChair(); }
        static bool terrain(const Vector &, float &height, float &water)
        {
            height = 10.0f;
            water = waterLevel();
            return true;
        }
        static float &waterLevel() { static float w = 0; return w; }
    };

    void testSit()
    {
        std::printf("-- /sit: ground, water, chair parameter text\n");
        Player p = makePlayer(1002);
        installPlayerHooks(p);
        bindCapture();
        CommandTable::clear();
        CommandCppFuncs::install();
        seed(0xB719FA26u, "sitserver", false);
        ClientCommandQueue::resetForTest();
        PlayerCommandQueueHost::install();
        ClientCommandQueue::install();
        struct Msg
        {
            static std::vector<std::string> &list() { static std::vector<std::string> m; return m; }
            static void send(const Unicode::String &t) { std::string s; for (size_t i = 0; i < t.size(); ++i) s.push_back(static_cast<char>(t[i])); list().push_back(s); }
        };
        PlayerCommandQueueHost::uiHooks().sendSystemMessage = &Msg::send;
        PlayerCommandQueueHost::uiHooks().localize = &fakeLocalize;
        const Command &cmd = CommandTable::getCommand(0xB719FA26u);

        // no chair, no terrain: `sitserver` without parameters
        CommandCppFuncs::sitClient(cmd, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (!g_sent.empty())
        {
            CHECK_EQ(g_sent[0].hash, 0xB719FA26u);
            CHECK(g_sent[0].params.empty());
            CHECK_EQ(g_sent[0].target, 0LL);
        }

        // on water: the message no_sitting_in_water and nothing is sent
        g_sent.clear();
        CommandCppFuncs::services().getTerrainHeightAndWater = &SitWorld::terrain;
        SitWorld::waterLevel() = 12.0f;   // above the ground height 10
        Msg::list().clear();
        CommandCppFuncs::sitClient(cmd, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(0));
        CHECK_EQ(Msg::list().size(), static_cast<size_t>(1));
        // water at or below the ground: allowed
        SitWorld::waterLevel() = 10.0f;
        CommandCppFuncs::sitClient(cmd, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));

        // a position-less chair parameter text: "%g,%g,%g,%s" with the cell id of the world cell ("0")
        Transform t;
        t.setPosition_p(Vector(1.5f, 2.0f, -3.25f));
        p.creature->setTransform_o2p(t);
        const Unicode::String text = CommandCppFuncs::chairParameterText(*p.creature);
        std::string narrow;
        for (size_t i = 0; i < text.size(); ++i)
            narrow.push_back(static_cast<char>(text[i]));
        CHECK(narrow == "1.5,2,-3.25,0");

        ClientCommandQueue::resetForTest();
        PlayerCommandQueueHost::resetUiHooks();
        CommandCppFuncs::resetServices();
        CommandTable::clear();
        destroy(p);
    }

    // ---- 3. PlayerCreatureController ----------------------------------------------------------------------------------------------------------------------
    void testCameraYawAndMessages()
    {
        std::printf("-- PlayerCreatureController setCameraYaw, messages 0x71 / 0x13f / 0x116 / 0x117\n");
        PlayerCreatureController::resetStaticState();
        Player p = makePlayer(1003);
        bindCapture();

        PlayerCreatureController &c = *p.controller;
        CHECK_EQ(c.getCameraYaw(), 0.0f);
        c.setCameraYaw(0.0005f, true);   // within 0.001: ignored (also the flag)
        CHECK_EQ(c.getCameraYaw(), 0.0f);
        CHECK(!c.getMoveRelativeToCamera());
        c.setCameraYaw(0.5f, true);
        CHECK_EQ(c.getCameraYaw(), 0.5f);
        CHECK(c.getMoveRelativeToCamera());
        c.setCameraYaw(0.5009f, false);  // 0.0009 away: ignored, the flag stays
        CHECK_EQ(c.getCameraYaw(), 0.5f);
        CHECK(c.getMoveRelativeToCamera());
        c.setCameraYaw(0.4f, false);     // 0.1 away
        CHECK_EQ(c.getCameraYaw(), 0.4f);
        CHECK(!c.getMoveRelativeToCamera());

        // slot 15 / 12 / 16
        c.slot15(3.5f);
        CHECK_EQ(c.getTransformSendSpeed(), 3.5f);
        CHECK_EQ(c.getTargetSpeed(), 0.0f);
        CHECK(c.isMoving());   // not mounted

        // sendTeleportAck / enqueue / remove: queued reliable (0x23) and sent at the next conclude
        c.sendTeleportAck(77);
        c.sendCommandQueueEnqueue(32, 0xA8A25C79u, NetworkId(), wide("x y"));
        c.sendCommandQueueRemove(32);
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(3));
        if (g_sent.size() == 3)
        {
            CHECK_EQ(g_sent[0].message, 0x13f);
            CHECK_EQ(g_sent[0].flags, 0x23u);
            CHECK(g_sent[0].wire && g_sent[0].wire->dataAs<TeleportAckData>() && g_sent[0].wire->dataAs<TeleportAckData>()->sequence == 77u);
            CHECK_EQ(g_sent[1].message, 0x116);
            CHECK_EQ(g_sent[1].sequence, 32u);
            CHECK_EQ(g_sent[1].hash, 0xA8A25C79u);
            CHECK(g_sent[1].params == "x y");
            CHECK_EQ(g_sent[2].message, 0x117);
            CHECK_EQ(g_sent[2].sequence, 32u);
        }

        // sendDataTransform: flags 0x2b (send + reliable + authoritative + 0x20), the counter is the next movement counter, the speed field is 0
        g_sent.clear();
        Transform moved;
        moved.setPosition_p(Vector(3.0f, 0.0f, 4.0f));
        c.sendDataTransform(moved);
        CHECK(c.getLastSentTransform() == moved);
        flush(p);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(1));
        if (!g_sent.empty())
        {
            CHECK_EQ(g_sent[0].message, 0x71);
            CHECK_EQ(g_sent[0].flags, 0x2bu);
            CHECK_EQ(g_sent[0].speed, 0.0f);
            CHECK_EQ(g_sent[0].z, 4.0f);
        }
        destroy(p);
    }

    // the DataTransform cadence of the capture: unreliable about every 200 ms while the transform changes, reliable at the start and about every 4 s, one more of each
    // after a stop, then silence
    void testCadence()
    {
        std::printf("-- DataTransform cadence (conclude + timers)\n");
        PlayerCreatureController::resetStaticState();
        Player p = makePlayer(1004);
        bindCapture();
        const float dt = 0.03f;   // 33 fps

        // 5 s idle: nothing changes, nothing is sent (the timers run, the reliable one becomes due at 4 s but the transform equals the last reliable one)
        for (int i = 0; i < 170; ++i)
            frame(p, dt);
        CHECK_EQ(g_sent.size(), static_cast<size_t>(0));
        CHECK(p.controller->isReliableDue());

        // 7 s straight movement at the run speed of the capture (5.376 m/s)
        const size_t beforeMove = g_sent.size();
        for (int i = 0; i < 234; ++i)
        {
            p.creature->move_p(Vector(0.0f, 0.0f, 5.376f * dt));
            p.controller->slot15(5.376f);
            frame(p, dt);
        }
        std::vector<Sent *> moving;
        for (size_t i = beforeMove; i < g_sent.size(); ++i)
            moving.push_back(&g_sent[i]);
        CHECK(moving.size() > 20);
        if (moving.size() > 2)
        {
            // the first message is the reliable one (flags 0x23) and the unreliable one (0x21) follows with the next counter
            CHECK_EQ(moving[0]->flags, 0x23u);
            CHECK_EQ(moving[1]->flags, 0x21u);
            CHECK_EQ(moving[1]->counter, moving[0]->counter + 1);
            for (size_t i = 1; i < moving.size(); ++i)
                CHECK_EQ(moving[i]->counter, moving[i - 1]->counter + 1);   // one counter per message
            int reliable = 0;
            std::vector<double> intervals;
            for (size_t i = 0; i < moving.size(); ++i)
            {
                CHECK(moving[i]->message == 0x71);
                CHECK(moving[i]->flags == 0x21u || moving[i]->flags == 0x23u);
                CHECK_EQ(moving[i]->speed, 5.376f);
                if (moving[i]->flags == 0x23u)
                    ++reliable;
                else if (i >= 3 && moving[i - 1]->flags == 0x21u)
                    intervals.push_back((moving[i]->valueBits - moving[i - 1]->valueBits) / 1000.0);   // the value of the message is the sync stamp in ms
            }
            // the reliable one is sent at the start (it became due after 4 s of idle time) and then each time the 4 s timer of the controller (which runs
            // independently of the sends) elapses: after 2.9 s (the timer was 1.1 s old at the start) and 4 s later
            CHECK_EQ(reliable, 3);
            // the unreliable interval is the first multiple of the frame time that reaches 0.2 s: 7 frames of 30 ms = 210 ms (capture median 205 / 209 ms)
            CHECK(!intervals.empty());
            for (size_t i = 0; i < intervals.size(); ++i)
                CHECK(intervals[i] >= 0.2 - 1e-9 && intervals[i] <= 0.2 + dt + 1e-9);
            if (!intervals.empty())
            {
                std::vector<double> sorted(intervals);
                std::sort(sorted.begin(), sorted.end());
                const double median = sorted[sorted.size() / 2];
                CHECK(median >= 0.200 && median <= 0.215);   // the capture: median 205 ms (step 2) / 209 ms (step 3)
            }
            // the position of the messages follows the creature
            CHECK(moving.back()->z > moving[0]->z);
        }

        // stop: one more unreliable correction (speed 0) and one more reliable, then silence
        const size_t beforeStop = g_sent.size();
        p.controller->slot15(0.0f);
        for (int i = 0; i < 250; ++i)
            frame(p, dt);   // 7.5 s
        int unreliableAfterStop = 0, reliableAfterStop = 0;
        for (size_t i = beforeStop; i < g_sent.size(); ++i)
        {
            if (g_sent[i].flags == 0x21u)
                ++unreliableAfterStop;
            else if (g_sent[i].flags == 0x23u)
                ++reliableAfterStop;
            CHECK_EQ(g_sent[i].speed, 0.0f);
        }
        CHECK_EQ(unreliableAfterStop, 1);
        CHECK_EQ(reliableAfterStop, 1);
        const size_t afterAll = g_sent.size();
        for (int i = 0; i < 400; ++i)
            frame(p, dt);   // 12 s of silence
        CHECK_EQ(g_sent.size(), afterAll);

        // the forced resend: the next transform goes out even though it did not change
        PlayerCreatureController::setForceSend(true);
        frame(p, dt);   // reliableDue is false right after the stop; the unreliable one needs the 0.2 s timer
        PlayerCreatureController::setForceSend(false);
        destroy(p);
    }

    void testRealAlterBasics()
    {
        std::printf("-- PlayerCreatureController::realAlter: auto run, mouse control, light, target, world edge\n");
        PlayerCreatureController::resetStaticState();
        PlayerControlExternals::resetHooks();
        Player p = makePlayer(1005);
        bindCapture();
        PlayerCreatureController &c = *p.controller;

        // auto run toggles with 0x1f2, is cancelled by 0x201 and by a posture that cannot walk
        c.appendMessage(PlayerCreatureController::MSG_toggleAutoRun, 0.0f);
        c.alter(0.03f);
        CHECK(c.isAutoRunning());
        c.appendMessage(PlayerCreatureController::MSG_toggleAutoRun, 0.0f);
        c.alter(0.03f);
        CHECK(!c.isAutoRunning());
        c.appendMessage(PlayerCreatureController::MSG_toggleAutoRun, 0.0f);
        c.alter(0.03f);
        CHECK(c.isAutoRunning());
        c.appendMessage(PlayerCreatureController::MSG_stopAutoRun, 0.0f);
        c.alter(0.03f);
        CHECK(!c.isAutoRunning());
        c.appendMessage(PlayerCreatureController::MSG_toggleAutoRun, 0.0f);
        c.alter(0.03f);
        CHECK(c.isAutoRunning());
        p.creature->setVisualPosture(CreatureObject::P_sitting);   // 8: auto run is switched off and the speed zeroed
        c.alter(0.03f);
        CHECK(!c.isAutoRunning());
        CHECK_EQ(c.getCurrentSpeed(), 0.0f);
        p.creature->setVisualPosture(CreatureObject::P_upright);

        // mouse control: 0x1ff selects state 1 (cursor hidden), 0x200 steps forward and leaves state 1 when the cursor shows up
        c.appendMessage(PlayerCreatureController::MSG_mouseControlStart, 0.0f);
        c.alter(0.03f);
        CHECK_EQ(c.getMouseControlState(), 1);
        static bool s_cursor = false;
        PlayerControlExternals::hooks().gameCursorVisible = []() { return s_cursor; };
        s_cursor = true;
        c.appendMessage(PlayerCreatureController::MSG_mouseControlStart, 0.0f);
        c.alter(0.03f);
        CHECK_EQ(c.getMouseControlState(), 2);
        s_cursor = false;
        c.appendMessage(PlayerCreatureController::MSG_moveForwardAlt, 0.0f);   // state 2, cursor gone: back to 1
        c.alter(0.03f);
        CHECK_EQ(c.getMouseControlState(), 1);

        // the player light: message 4 creates it, the next destroys it
        static int s_created = 0, s_destroyed = 0;
        static Object *s_light = 0;
        PlayerControlExternals::hooks().createPlayerLight = []() -> Object * { ++s_created; s_light = new Object(); return s_light; };
        PlayerControlExternals::hooks().destroyPlayerLight = [](Object *light, bool) { ++s_destroyed; delete light; s_light = 0; };
        c.appendMessage(PlayerCreatureController::MSG_toggleLight, 0.0f);
        c.alter(0.03f);
        CHECK_EQ(s_created, 1);
        CHECK(c.getLight() == s_light && s_light != 0);
        c.appendMessage(PlayerCreatureController::MSG_toggleLight, 0.0f);
        c.alter(0.03f);
        CHECK_EQ(s_destroyed, 1);
        CHECK(c.getLight() == 0);

        // the world edge: x beyond (mapWidth / 2 - 512) is put back (width 16384 -> 7680)
        PlayerControlExternals::hooks().getTerrainMapWidth = [](float &w) { w = 16384.0f; return true; };
        Transform far;
        far.setPosition_p(Vector(9000.0f, 5.0f, -9000.0f));
        p.creature->setTransform_o2p(far);
        c.alter(0.03f);
        CHECK_EQ(p.creature->getPosition_w().x, 7680.0f);
        CHECK_EQ(p.creature->getPosition_w().z, -7680.0f);
        CHECK_EQ(p.creature->getPosition_w().y, 5.0f);
        PlayerControlExternals::resetHooks();
        destroy(p);
    }

    void testTarget()
    {
        std::printf("-- PlayerCreatureController target and the target changed callback\n");
        PlayerCreatureController::resetStaticState();
        PlayerControlExternals::resetHooks();
        Player p = makePlayer(1006);
        Player q = makePlayer(1007);
        bindCapture();
        PlayerCreatureController &c = *p.controller;
        struct Msg
        {
            static std::vector<int> &which() { static std::vector<int> w; return w; }
            static void send(int w, const Unicode::String &) { which().push_back(w); }
        };
        PlayerControlExternals::hooks().targetMessage = &Msg::send;
        Transform t;
        t.setPosition_p(Vector(0.0f, 0.0f, 10.0f));
        q.creature->setTransform_o2p(t);

        c.setTarget(q.creature);
        CHECK(c.getTarget() == q.creature);
        CHECK_EQ(Msg::which().size(), static_cast<size_t>(1));   // acquired
        CHECK_EQ(Msg::which()[0], 1);
        // the direction to the target in the owner's frame: straight ahead (y cleared, normalized)
        CHECK_EQ(c.getTargetDirection().y, 0.0f);
        CHECK(std::fabs(c.getTargetDirection().z - 1.0f) < 1e-6f);
        c.setTarget(0);
        CHECK(c.getTarget() == 0);
        CHECK(c.getTargetName().empty());

        // a destroyed target reads as no target (the watcher)
        c.setTarget(q.creature);
        destroy(q);
        CHECK(c.getTarget() == 0);

        // the callback runs once, when the intended target changed to a valid id
        static int s_calls = 0;
        c.setTargetChangedCallback([](void *) { ++s_calls; }, 0);
        c.alter(0.03f);
        CHECK_EQ(s_calls, 0);
        p.creature->setLookAtTarget(CachedNetworkId(NetworkId(555)));
        c.alter(0.03f);
        CHECK_EQ(s_calls, 1);
        c.alter(0.03f);
        CHECK_EQ(s_calls, 1);
        PlayerControlExternals::resetHooks();
        destroy(p);
    }

    // follow, /stopFollow (PlayerCreatureController::setTarget) and the "@<unique id>" parameter
    void testFollowAndAtParameter()
    {
        std::printf("-- /follow, /stopFollow, the @<unique id> parameter\n");
        PlayerCreatureController::resetStaticState();
        PlayerControlExternals::resetHooks();
        Player p = makePlayer(1008);
        Player q = makePlayer(1009);
        installPlayerHooks(p);
        bindCapture();
        const Command command = Command();

        // a creature target: the player controller follows it
        CommandCppFuncs::follow(command, p.creature->getNetworkId(), q.creature->getNetworkId(), Unicode::String());
        CHECK(p.controller->getTarget() == q.creature);
        CommandCppFuncs::stopFollow(command, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        CHECK(p.controller->getTarget() == 0);
        // no target id, an unknown id: nothing happens
        CommandCppFuncs::follow(command, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        CHECK(p.controller->getTarget() == 0);
        CommandCppFuncs::follow(command, p.creature->getNetworkId(), NetworkId(424242), Unicode::String());
        CHECK(p.controller->getTarget() == 0);
        // stopFollow without an actor id does nothing
        CommandCppFuncs::follow(command, p.creature->getNetworkId(), q.creature->getNetworkId(), Unicode::String());
        CommandCppFuncs::stopFollow(command, NetworkId(), NetworkId(), Unicode::String());
        CHECK(p.controller->getTarget() == q.creature);
        CommandCppFuncs::stopFollow(command, p.creature->getNetworkId(), NetworkId(), Unicode::String());
        CHECK(p.controller->getTarget() == 0);

        // "@<n>": n is the client side UNIQUE id (ClientObject +0x280, map), parsed by atol (white space, sign, decimal digits, the first other
        // character ends it); the network id does not name the object
        char text[64];
        const uint32_t unique = q.creature->getUniqueId();
        CHECK(unique != p.creature->getUniqueId());
        std::snprintf(text, sizeof(text), "@%u", unique);
        CHECK(CommandCppFuncs::objectOfAtParameter(wide(text)) == q.creature);
        std::snprintf(text, sizeof(text), "@ \t+%uabc", unique);
        CHECK(CommandCppFuncs::objectOfAtParameter(wide(text)) == q.creature);
        std::snprintf(text, sizeof(text), "@%u", p.creature->getUniqueId());
        CHECK(CommandCppFuncs::objectOfAtParameter(wide(text)) == p.creature);
        std::snprintf(text, sizeof(text), "%u", unique);   // no '@'
        CHECK(CommandCppFuncs::objectOfAtParameter(wide(text)) == 0);
        CHECK(CommandCppFuncs::objectOfAtParameter(Unicode::String()) == 0);
        // the network id of q (1009) is not its unique id
        if (unique != 1009u && ClientObject::findClientObjectByUniqueId(1009u) == 0)
            CHECK(CommandCppFuncs::objectOfAtParameter(wide("@1009")) == 0);
        // atol wraps in 32 bits: 2^32 + unique names the same object
        std::snprintf(text, sizeof(text), "@%llu", 4294967296ULL + unique);
        CHECK(CommandCppFuncs::objectOfAtParameter(wide(text)) == q.creature);

        PlayerControlExternals::resetHooks();
        CommandCppFuncs::resetServices();
        destroy(q);
        destroy(p);
    }

    // ---- 4. the camera binding -------------------------------------------------------------------------------------------------------------------------------
    void testCameraBinding()
    {
        std::printf("-- CameraPlayerBinding (slot 12)\n");
        PlayerCreatureController::resetStaticState();
        Player p = makePlayer(1008);
        CameraPlayerBinding::install();
        CameraExternals::Hooks &h = CameraExternals::hooks();
        CHECK(h.getCreature(p.creature) == p.creature);
        Object plain;
        CHECK(h.getCreature(&plain) == 0);
        void *controller = h.castToPlayerCreatureController(p.creature);
        CHECK(controller == static_cast<void *>(p.controller));
        p.controller->slot15(2.25f);
        CHECK_EQ(h.playerControllerGetSpeed(controller), 2.25f);
        h.playerControllerSetCameraYaw(controller, 1.25f, true);
        CHECK_EQ(p.controller->getCameraYaw(), 1.25f);
        CHECK(p.controller->getMoveRelativeToCamera());
        p.creature->setState(CreatureObject::S_ridingMount, true);
        CHECK(h.creatureHasState(p.creature, CreatureObject::S_ridingMount));
        int low = 0, high = 0;
        h.creatureGetStateKey(p.creature, &low, &high);
        CHECK_EQ(static_cast<uint32_t>(low), 1u << CreatureObject::S_ridingMount);
        CHECK_EQ(high, 0);
        CHECK_EQ(h.creatureGetPosture(p.creature), static_cast<int>(p.creature->getVisualPosture()));
        CHECK_EQ(h.creatureGetScale(p.creature), p.creature->getScaleFactor());
        CHECK(h.creatureGetMount(p.creature) == 0);
        // objectSetAttachmentFlag writes the byte at +0x3bc of the mount (isTargettable answers false while it is set)
        CHECK(h.objectSetAttachmentFlag != 0);
        CHECK(!p.creature->getUntargettableOverride());
        h.objectSetAttachmentFlag(p.creature, true);
        CHECK(p.creature->getUntargettableOverride() && !p.creature->isTargettable());
        h.objectSetAttachmentFlag(p.creature, false);
        CHECK(!p.creature->getUntargettableOverride());
        h.objectSetAttachmentFlag(&plain, true);   // not a creature: nothing to write
        CameraExternals::resetHooks();
        destroy(p);
    }

    // ---- 5. the audio adapter ---------------------------------------------------------------------------------------------------------------------------------
    void testAudioAdapter()
    {
        std::printf("-- ObjectAudioAdapter (Watcher, Audio::getListener)\n");
        Object *a = new Object();
        Transform t;
        t.setPosition_p(Vector(1.0f, 2.0f, 3.0f));
        a->setTransform_o2p(t);
        const AudioObject *adapter = ObjectAudio::adapterFor(a);
        CHECK(adapter != 0);
        CHECK(ObjectAudio::adapterFor(a) == adapter);   // one adapter per Object
        CHECK_EQ(adapter->getTransform_o2w().matrix[0][3], 1.0f);
        CHECK_EQ(adapter->getTransform_o2w().matrix[2][3], 3.0f);
        CHECK(adapter->getParentCell() == &AudioCell::world());
        CHECK(!adapter->hasHardpoints());   // no appearance
        CHECK_EQ(ObjectAudio::adapterCount(), static_cast<size_t>(1));
        // the Object moves: the adapter follows
        t.setPosition_p(Vector(5.0f, 6.0f, 7.0f));
        a->setTransform_o2p(t);
        CHECK_EQ(adapter->getTransform_o2w().matrix[1][3], 6.0f);
        // the Object dies: the adapter reads as the identity and is collected
        delete a;
        CHECK_EQ(adapter->getTransform_o2w().matrix[0][3], 0.0f);
        ObjectAudio::garbageCollect();
        CHECK_EQ(ObjectAudio::adapterCount(), static_cast<size_t>(0));
        CHECK(ObjectAudio::adapterFor(static_cast<Object *>(0)) == 0);

        // cells: Sound2::isObstructed / isOccluded first compare the CellProperty pointers of the sound object and of the listener, so
        // two objects in the same cell must report the same AudioCell, objects in different cells different ones (with the owner at CellProperty +0x20)
        Object::install(false);   // the world transforms of the objects attached to the cell objects
        ObjectExternals::hooks().cellPropertyGetOwner = [](const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); };   // *(cell + 4)
        Object *cellObjectA = new Object();
        CellProperty *cellA = new CellProperty(*cellObjectA);
        cellObjectA->addProperty(*cellA);
        Object *cellObjectB = new Object();
        CellProperty *cellB = new CellProperty(*cellObjectB);
        cellObjectB->addProperty(*cellB);
        Object *inA1 = new Object();
        inA1->setParentCell(cellA);
        Object *inA2 = new Object();
        inA2->setParentCell(cellA);
        Object *inB = new Object();
        inB->setParentCell(cellB);
        const AudioCell *a1 = ObjectAudio::adapterFor(inA1)->getParentCell();
        const AudioCell *a2 = ObjectAudio::adapterFor(inA2)->getParentCell();
        const AudioCell *b1 = ObjectAudio::adapterFor(inB)->getParentCell();
        CHECK(a1 != 0 && a1 != &AudioCell::world());
        CHECK(a1 == a2);   // the same cell: neither obstructed nor occluded
        CHECK(a1 != b1);
        CHECK(a1->ownerBuilding == static_cast<const void *>(cellA->getPortalProperty()));
        delete inA1;
        delete inA2;
        delete inB;
        ObjectAudio::garbageCollect();
        CHECK_EQ(ObjectAudio::adapterCount(), static_cast<size_t>(0));
    }
}


    // GroundSceneInput (mouse look, routing)
    struct FakeTarget : GroundSceneInput::InputTarget
    {
        uint32_t shift; std::vector<std::pair<int, float> > messages; int events; int repeats;
        FakeTarget() : shift(0), events(0), repeats(0) {}
        virtual uint32_t getShiftState() const { return shift; }
        virtual void appendMessage(int m, float v, uint32_t) { messages.push_back(std::make_pair(m, v)); }
        virtual void processEvent(const IoEvent &) { ++events; }
        virtual void handleRepeats(float) { ++repeats; }
    };

    void testGroundSceneInput()
    {
        std::printf("-- GroundSceneInput\n");
        GroundSceneInput::MouseLookInput in;
        in.viewportLeft = 0; in.viewportTop = 0; in.viewportRight = 800; in.viewportBottom = 600;
        in.mouseDeltaX = 10; in.mouseDeltaY = -5; in.smoothing = 0.0; in.cameraMode = 0; in.flagA2 = false;
        in.disableYaw = false; in.disablePitch = false; in.invertPitch = false;
        float prev[2] = { 0.0f, 0.0f };
        GroundSceneInput::MouseLookOutput out[2];
        GroundSceneInput::setMouseSensitivity(1.0f);
        int n = GroundSceneInput::mouseLook(in, prev, out);
        CHECK_EQ(n, 2);
        CHECK_EQ(out[0].message, 0x5a);
        CHECK_EQ(out[1].message, 0x5b);
        CHECK(std::fabs(out[0].value - 3.1415927f * 10.0f / 800.0f) < 1e-6f);
        CHECK(std::fabs(out[1].value - (3.1415927f * -5.0f * 0.4f / 600.0f)) < 1e-6f);
        in.invertPitch = true;
        float prev2[2] = { 0.0f, 0.0f };
        n = GroundSceneInput::mouseLook(in, prev2, out);
        CHECK(out[1].value > 0.0f);
        in.invertPitch = false;
        in.cameraMode = 4;
        float prev3[2] = { 0.0f, 0.0f };
        n = GroundSceneInput::mouseLook(in, prev3, out);
        CHECK_EQ(n, 1);
        CHECK_EQ(out[0].message, 0x57);
        in.cameraMode = 3;
        float prev4[2] = { 0.0f, 0.0f };
        n = GroundSceneInput::mouseLook(in, prev4, out);
        CHECK_EQ(out[0].queueSlot, static_cast<int>(GroundSceneInput::QS_map58));
        in.mouseDeltaX = 0; in.mouseDeltaY = 0;
        float prev5[2] = { 0.0f, 0.0f };
        CHECK_EQ(GroundSceneInput::mouseLook(in, prev5, out), 0);

        FakeTarget ground, m58;
        GroundSceneInput::InputRoutes routes = { &ground, 0, 0, &m58 };
        IoEvent wheel;
        std::memset(&wheel, 0, sizeof(wheel));
        wheel.type = IOET_MouseMove; wheel.arg2 = IOMT_TranslateZ; wheel.arg3 = 2.0f;
        GroundSceneInput::routeInputEvent(wheel, 0, routes, 0);
        CHECK_EQ(ground.messages.size(), static_cast<size_t>(1));
        if (!ground.messages.empty()) CHECK_EQ(ground.messages[0].first, 0xa7);
        ground.shift = 2;
        GroundSceneInput::routeInputEvent(wheel, 0, routes, 0);
        CHECK_EQ(ground.messages.size(), static_cast<size_t>(2));
        if (ground.messages.size() > 1) CHECK_EQ(ground.messages[1].first, 0x1f1);
        GroundSceneInput::routeInputEvent(wheel, 3, routes, 0);
        CHECK_EQ(m58.messages.size(), static_cast<size_t>(0));
        CHECK_EQ(m58.events, 1);
        IoEvent update;
        std::memset(&update, 0, sizeof(update));
        update.type = IOET_Update; update.arg3 = 0.1f;
        GroundSceneInput::routeInputEvent(update, 0, routes, 0);
        CHECK_EQ(ground.repeats, 1);
    }


int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    testCommandTable();
    testLogout();
    testSmallCommands();
    testSit();
    testCameraYawAndMessages();
    testCadence();
    testRealAlterBasics();
    testTarget();
    testFollowAndAtParameter();
    testCameraBinding();
    testAudioAdapter();
    testGroundSceneInput();
    std::printf("player_control_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
