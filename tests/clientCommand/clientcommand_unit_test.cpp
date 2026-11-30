// clientcommand_unit_test.cpp -- behaviour of the clientGame command layer (ClientCommandQueue, ClientMacroManager, AwayFromKeyBoardManager, ChatLogManager,
// AlarmManager) with expectations that follow the behaviour of the original.  The service seams (Host classes) are replaced by
// recording fakes.
#include "TestHarness.h"
#include "Crc.h"

#include "AlarmManager.h"
#include "AwayFromKeyBoardManager.h"
#include "ChatLogManager.h"
#include "ClientCommandQueue.h"
#include "ClientMacroManager.h"
#include "ClientStringIds.h"
#include "Fatal.h"
#include "IffWriter.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "LocalMachineOptionManager.h"
#include "MemoryBlockManager.h"
#include "MessageQueue.h"
#include "PerThreadData.h"
#include "Tag.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <direct.h>
#include <map>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef Unicode::String US;

namespace
{
    US W(const char *s) { return Unicode::narrowToWide(s); }
    std::string N(const US &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i]));
        return r;
    }

    std::vector<std::string> g_warnings;
    void sink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            g_warnings.push_back(text);
    }

    std::string tempDir()
    {
        char path[MAX_PATH];
        GetTempPathA(MAX_PATH, path);
        // the pid alone was reused by later runs, which then found the files of an earlier run (intermittent macro-load / chat-log failures under ctest -j)
        // the start tick of this process makes the directory unique per run (both calls of one run still share it)
        static const unsigned long long s_runTick = GetTickCount64();
        std::string d = std::string(path) + "swg_a14_test_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(s_runTick);
        CreateDirectoryA(d.c_str(), nullptr);
        return d;
    }

    std::string readFile(const std::string &path)
    {
        std::string out;
        FILE *f = std::fopen(path.c_str(), "rb");
        if (!f)
            return "<missing>";
        char b[512];
        size_t n;
        while ((n = std::fread(b, 1, sizeof(b), f)) > 0)
            out.append(b, n);
        std::fclose(f);
        return out;
    }

    void writeFile(const std::string &path, const std::string &data)
    {
        FILE *f = std::fopen(path.c_str(), "wb");
        std::fwrite(data.data(), 1, data.size(), f);
        std::fclose(f);
    }
}

// ======================================================================================================================================
// ClientCommandQueue

namespace
{
    struct QueueHost : ClientCommandQueue::Host
    {
        struct Sent { uint32_t seq, hash; int64_t target; std::string params; };
        bool player = true, playerCreature = true, testMode = false;
        NetworkId playerId = NetworkId(77), intended = NetworkId(555);
        std::map<std::string, int64_t> objects;
        std::vector<Sent> sent;
        std::vector<uint32_t> removes;
        std::vector<std::string> messages;
        std::vector<std::string> proseCalls;

        bool hasPlayer() const override { return player; }
        bool hasPlayerCreature() const override { return playerCreature; }
        NetworkId getPlayerNetworkId() const override { return playerId; }
        NetworkId getPlayerIntendedTarget() const override { return intended; }
        NetworkId findObjectByName(const US &name) const override
        {
            std::map<std::string, int64_t>::const_iterator it = objects.find(N(name));
            return NetworkId(it == objects.end() ? 0 : it->second);
        }
        bool isTestIoWinMode() const override { return testMode; }
        void sendCommandToServer(uint32_t seq, uint32_t hash, const NetworkId &target, const US &params) override
        {
            Sent s = {seq, hash, target.getValue(), N(params)};
            sent.push_back(s);
        }
        void sendRemoveToServer(uint32_t seq) override { removes.push_back(seq); }
        void sendSystemMessage(const US &text) override { messages.push_back(N(text)); }
        US localizeProse(const StringId &id, const US &a, const US &t, const US &o) override
        {
            proseCalls.push_back(id.getTable() + ":" + id.getText() + "|" + N(a) + "|" + N(t) + "|" + N(o));
            return W("prose");
        }
        US localizeProseTargetStringId(const StringId &id, const StringId &target) override
        {
            return W(("full:" + id.getText() + ":" + target.getTable() + ":" + target.getText()).c_str());
        }
        US localize(const StringId &id) override { return W(("loc:" + id.getText()).c_str()); }
        bool tryLocalize(const StringId &id, US &result) override
        {
            if (id.getTable() != "cmd_n" || id.getText() != "beta")
                return false;
            result = W("Beta!");
            return true;
        }
        US getLocomotionText(int v) override { return W(("locomotion" + std::to_string(v)).c_str()); }
        US getStateText(int v) override { return W(("state" + std::to_string(v)).c_str()); }
    };

    struct QueueListener
    {
        std::vector<std::pair<uint32_t, const ClientCommandQueueEntry *> > added;
        std::vector<uint32_t> removing;
        std::vector<int> removingStatus;
        std::vector<bool> entryStillThere;
        void onAdded(const ClientCommandQueue::Messages::Added::Payload &p) { added.push_back(p); }
        void onRemoving(const ClientCommandQueue::Messages::Removing::Payload &p)
        {
            removing.push_back(p.sequenceId);
            removingStatus.push_back(p.status);
            entryStillThere.push_back(ClientCommandQueue::findEntry(p.sequenceId) == p.commandEntry && p.commandEntry != nullptr);
        }
    };

    int g_hookCalls = 0;
    std::string g_hookLog;
    void __cdecl testHook(const Command &c, const NetworkId &actor, const NetworkId &target, const US &params)
    {
        ++g_hookCalls;
        g_hookLog += c.m_commandName + "(" + std::to_string(actor.getValue()) + "," + std::to_string(target.getValue()) + "," + N(params) + ");";
    }

    Command makeCommand(const char *name, uint32_t hash, int priority, int visible, int targetType = 0)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = hash;
        c.m_defaultPriority = priority;
        c.m_visibleToClients = visible;
        c.m_targetType = targetType;
        return c;
    }
}

static void testClientCommandQueue()
{
    QueueHost host;
    QueueListener listener;
    MessageDispatch::Callback cb;
    cb.connect(listener, &QueueListener::onAdded, static_cast<ClientCommandQueue::Messages::Added *>(nullptr));
    cb.connect(listener, &QueueListener::onRemoving, static_cast<ClientCommandQueue::Messages::Removing *>(nullptr));

    ClientCommandQueue::resetForTest();
    ClientCommandQueue::setHost(&host);
    CHECK_EQ(ClientCommandQueue::enqueueCommand(makeCommand("a", 1, 3, 1), NetworkId(9), W("p")), 0u);   // not installed
    ClientCommandQueue::install();
    CHECK(ClientCommandQueue::isInstalled());
    CHECK(!ClientCommandQueue::isFull());

    // ids: 0x20 steps, the normal priority sets bit 30
    const Command cmdDefault = makeCommand("Alpha", 0xA1, Command::CP_Default, 1);
    const Command cmdNormal = makeCommand("Beta", 0xB2, Command::CP_Normal, 1);
    const Command cmdHidden = makeCommand("Gamma", 0xC3, Command::CP_Default, 0);
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdDefault, NetworkId(9), W("x y")), 0x20u);
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdNormal, NetworkId(10), W("")), 0x40000040u);
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdHidden, NetworkId(11), W("h")), 0u);
    CHECK_EQ(host.sent.size(), 3u);
    CHECK_EQ(host.sent[0].seq, 0x20u);
    CHECK_EQ(host.sent[0].hash, 0xA1u);
    CHECK_EQ(host.sent[0].target, 9);
    CHECK(host.sent[0].params == "x y");
    CHECK_EQ(host.sent[1].seq, 0x40000040u);
    CHECK_EQ(host.sent[2].seq, 0u);                        // not stored, but still sent with the id it was given
    CHECK_EQ(ClientCommandQueue::get().size(), 2u);
    CHECK_EQ(listener.added.size(), 2u);
    CHECK_EQ(listener.added[0].first, 0x20u);
    CHECK(listener.added[0].second == ClientCommandQueue::findEntry(0x20));
    CHECK(ClientCommandQueue::findEntry(0x20)->m_command == &cmdDefault);
    CHECK(N(ClientCommandQueue::findEntry(0x20)->m_params) == "x y");
    CHECK(ClientCommandQueue::findEntry(0x1234) == nullptr);
    // an explicit sequence id is kept; suppressServerMessage skips the server
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdDefault, NetworkId(9), W("q"), true, 0x77), 0x77u);
    CHECK_EQ(host.sent.size(), 3u);
    CHECK_EQ(ClientCommandQueue::get().size(), 3u);

    // queue pressure: immediate commands add 1/16, update drains and clamps
    const Command cmdFast = makeCommand("Fast", 0xF1, Command::CP_Immediate, 1);
    for (int i = 0; i < 15; ++i)
        ClientCommandQueue::enqueueCommand(cmdFast, NetworkId(9), W(""));
    CHECK(!ClientCommandQueue::isFull());
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 15.0f / 16.0f);
    ClientCommandQueue::enqueueCommand(cmdFast, NetworkId(9), W(""));
    CHECK(ClientCommandQueue::isFull());
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 1.0f);
    const size_t sentBefore = host.sent.size();
    host.messages.clear();
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdFast, NetworkId(9), W("")), 0u);       // full: prose message naming the command
    CHECK_EQ(host.messages.size(), 1u);
    CHECK(host.messages[0] == "full:too_many_commands_queued:cmd_n:fast");
    CHECK_EQ(ClientCommandQueue::enqueueCommand(cmdHidden, NetworkId(9), W("")), 0u);     // invisible command: generic text
    CHECK(host.messages[1] == "loc:too_many_commands_queued_generic");
    CHECK_EQ(host.sent.size(), sentBefore);
    ClientCommandQueue::update(0.5f);
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 0.5f);
    CHECK(!ClientCommandQueue::isFull());
    ClientCommandQueue::update(2.0f);
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 0.0f);
    ClientCommandQueue::update(-5.0f);                    // time cannot run backwards past the clamp
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 1.0f);
    ClientCommandQueue::update(5.0f);

    // the test io-win mode queues locally but sends nothing and does not fill the queue
    host.testMode = true;
    const size_t sent2 = host.sent.size();
    const uint32_t id = ClientCommandQueue::enqueueCommand(cmdFast, NetworkId(9), W(""));
    CHECK(id != 0);
    CHECK_EQ(host.sent.size(), sent2);
    CHECK_EQ(ClientCommandQueue::getQueuePressure(), 1.0f / 16.0f);               // immediate commands still count
    host.testMode = false;

    // removal: the Removing message sees the entry, a non-zero status writes a system message
    host.messages.clear();
    ClientCommandQueue::handleCommandRemoved(0x20, 1.5f);
    CHECK(ClientCommandQueue::findEntry(0x20) == nullptr);
    CHECK_EQ(listener.removing.size(), 1u);
    CHECK(listener.entryStillThere[0]);
    CHECK(host.messages.empty());
    host.proseCalls.clear();
    ClientCommandQueue::handleCommandRemoved(0x40000040u, 0.0f, Command::CEC_Locomotion, 7);
    CHECK_EQ(host.messages.size(), 1u);
    CHECK_EQ(host.proseCalls.size(), 1u);
    CHECK(host.proseCalls[0] == "cmd_err:" + std::string(Command::getErrorCodeStringIdName(Command::CEC_Locomotion)) + "|locomotion7||Beta!");
    CHECK_EQ(listener.removingStatus[1], static_cast<int>(Command::CEC_Locomotion));
    ClientCommandQueue::handleCommandRemoved(0xDEAD, 0.0f);       // unknown id: nothing happens
    CHECK_EQ(listener.removing.size(), 2u);
    host.proseCalls.clear();
    ClientCommandQueue::enqueueCommand(cmdDefault, NetworkId(9), W("s"), true, 0x500);
    ClientCommandQueue::handleCommandRemoved(0x500, 0.0f, Command::CEC_State, 3);
    CHECK(host.proseCalls[0] == "cmd_err:" + std::string(Command::getErrorCodeStringIdName(Command::CEC_State)) + "|state3||");

    // removeCommand: server + local; clear(): server (sequence 0), silent
    host.removes.clear();
    ClientCommandQueue::removeCommand(0x77);
    CHECK_EQ(host.removes.size(), 1u);
    CHECK_EQ(host.removes[0], 0x77u);
    CHECK(ClientCommandQueue::findEntry(0x77) == nullptr);
    const size_t removingBefore = listener.removing.size();
    CHECK(!ClientCommandQueue::get().empty());
    ClientCommandQueue::clear();
    CHECK(ClientCommandQueue::get().empty());
    CHECK_EQ(host.removes.back(), 0u);
    CHECK_EQ(listener.removing.size(), removingBefore);

    // determineTarget
    {
        NetworkId t;
        US p;
        ClientCommandQueue::determineTarget(W("self rest of it"), t, p);
        CHECK_EQ(t.getValue(), 77);
        CHECK(N(p) == "rest of it");
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("ME"), t, p);
        CHECK_EQ(t.getValue(), 77);
        CHECK(N(p).empty());
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("This\tx"), t, p);
        CHECK_EQ(t.getValue(), 77);
        CHECK(N(p) == "x");
        host.objects["bob"] = 900;
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("bob  and more"), t, p);
        CHECK_EQ(t.getValue(), 900);
        CHECK(N(p) == "and more");
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("nobody around"), t, p);          // nothing found: intended target, parameters untouched
        CHECK_EQ(t.getValue(), 555);
        CHECK(N(p) == "nobody around");
        t = NetworkId(5);
        ClientCommandQueue::determineTarget(W(""), t, p);                      // an existing target is kept
        CHECK_EQ(t.getValue(), 5);
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("   "), t, p);
        CHECK_EQ(t.getValue(), 555);
        host.playerCreature = false;
        t = NetworkId();
        ClientCommandQueue::determineTarget(W("self x"), t, p);
        CHECK_EQ(t.getValue(), 0);
        CHECK(N(p) == "self x");
        host.playerCreature = true;
    }
    // a command that needs a target and gets none resolves it from the parameters
    {
        const Command withTarget = makeCommand("Zap", 0x99, Command::CP_Default, 1, 2);
        host.sent.clear();
        const uint32_t seq = ClientCommandQueue::enqueueCommand(withTarget, NetworkId(), W("bob hit"));
        CHECK(seq != 0);
        CHECK_EQ(host.sent.back().target, 900);
        CHECK(host.sent.back().params == "hit");
        CHECK_EQ(ClientCommandQueue::findEntry(seq)->m_targetId.getValue(), 900);
        ClientCommandQueue::enqueueCommand(withTarget, NetworkId(33), W("bob hit"));          // given target: no resolution
        CHECK_EQ(host.sent.back().target, 33);
        CHECK(host.sent.back().params == "bob hit");
    }

    // client-side commands: queued for executeClientCommands, a client_only group is never sent
    {
        Command local = makeCommand("Local", 0x1000, Command::CP_Default, 1);
        local.m_cppHook = reinterpret_cast<Command::CppFunc>(&testHook);
        Command only = makeCommand("Only", 0x2000, Command::CP_Default, 1);
        only.m_cppHook = reinterpret_cast<Command::CppFunc>(&testHook);
        only.m_commandGroup = Crc::normalizeAndCalculate("client_only");
        CHECK(ClientCommandQueue::isClientOnlyCommand(only));
        CHECK(!ClientCommandQueue::isClientOnlyCommand(local));
        host.sent.clear();
        CHECK(ClientCommandQueue::enqueueCommand(local, NetworkId(1), W("l")) != 0);
        CHECK_EQ(host.sent.size(), 1u);
        CHECK_EQ(ClientCommandQueue::enqueueCommand(only, NetworkId(2), W("o")), 0u);
        CHECK_EQ(host.sent.size(), 1u);
        g_hookCalls = 0;
        g_hookLog.clear();
        host.player = false;
        ClientCommandQueue::executeClientCommands();                           // no player object: nothing runs
        CHECK_EQ(g_hookCalls, 0);
        host.player = true;
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(g_hookCalls, 2);
        CHECK(g_hookLog == "Local(77,1,l);Only(77,2,o);");
        ClientCommandQueue::executeClientCommands();
        CHECK_EQ(g_hookCalls, 2);
    }

    // sequence ids wrap below 2^30
    {
        uint32_t last = 0;
        for (int i = 0; i < 40; ++i)
            last = ClientCommandQueue::nextSequenceId();
        CHECK((last & 0xC0000000u) == 0u);
        CHECK_EQ(last % 0x20u, 0u);
    }
    ClientCommandQueue::resetForTest();
}

// ======================================================================================================================================
// ClientMacroManager

namespace
{
    struct MacroHost : ClientMacroManager::Host
    {
        bool havePath = true;
        InputMap *inputMap = nullptr;
        std::vector<std::string> executed;
        bool getPlayerPath(std::string &loginId, std::string &cluster, US &playerName, NetworkId &id) override
        {
            loginId = "loginA";
            cluster = "cluster";
            playerName = W("Name");
            id = NetworkId(1);
            return havePath;
        }
        InputMap *getGameInputMap() override { return inputMap; }
        bool executeCommandByString(const std::string &commands, bool echo) override
        {
            executed.push_back(commands + (echo ? "|echo" : "|quiet"));
            return true;
        }
    };

    struct MacroListener
    {
        std::vector<std::string> log;
        void onChanged(const bool &) { log.push_back("changed"); }
        void onReset(const bool &) { log.push_back("reset"); }
        void onAdded(const std::string &n) { log.push_back("added:" + n); }
        void onRemoved(const std::string &n) { log.push_back("removed:" + n); }
        void onModified(const std::string &n) { log.push_back("modified:" + n); }
    };

    // minimal input map: one command file with one category and a map file referring to it
    std::map<std::string, std::vector<uint8_t> > g_inputFiles;

    std::vector<uint8_t> miniCommandFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("CMDS"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CATE"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("character");
        w.exitChunk();
        w.insertChunk(TAG_STR("CMD "));
        w.insertChunkString("CMD_x");
        w.insertChunkData<uint32_t>(1);
        w.insertChunkData<uint8_t>(0);
        w.insertChunkData<uint8_t>(0);
        for (int e = 0; e < 4; ++e)
        {
            w.insertChunkData<int32_t>(0);
            w.insertChunkData<float>(0.0f);
            w.insertChunkString("");
        }
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }

    std::vector<uint8_t> miniMapFile()
    {
        IffWriter w;
        w.insertForm(TAG_STR("IMAP"));
        w.insertForm(TAG_STR("0006"));
        w.insertForm(TAG_STR("CMDS"));
        w.insertChunk(TAG_STR("NAME"));
        w.insertChunkString("input/mini_cmds.iff");
        w.exitChunk();
        w.exitForm();
        w.insertForm(TAG_STR("SHFT"));
        w.insertForm(TAG_STR("KEY "));
        w.exitForm();
        w.insertForm(TAG_STR("MOSB"));
        w.exitForm();
        w.insertForm(TAG_STR("JOYB"));
        w.exitForm();
        w.exitForm();
        w.insertForm(TAG_STR("MAP "));
        w.insertChunk(TAG_STR("INFO"));
        w.insertChunkData<uint32_t>(0);
        w.insertChunkData<uint8_t>(0);
        w.exitChunk();
        w.exitForm();
        w.exitForm();
        w.exitForm();
        return w.data();
    }
}

static void testClientMacroManager()
{
    const std::string dir = tempDir();
    _chdir(dir.c_str());
    ClientMacroManager::resetForTest();
    MacroHost host;
    ClientMacroManager::setHost(&host);
    MacroListener listener;
    MessageDispatch::Callback cb;
    cb.connect(listener, &MacroListener::onChanged, static_cast<ClientMacroManager::Messages::Changed *>(nullptr));
    cb.connect(listener, &MacroListener::onReset, static_cast<ClientMacroManager::Messages::Reset *>(nullptr));
    cb.connect(listener, &MacroListener::onAdded, static_cast<ClientMacroManager::Messages::Added *>(nullptr));
    cb.connect(listener, &MacroListener::onRemoved, static_cast<ClientMacroManager::Messages::Removed *>(nullptr));
    cb.connect(listener, &MacroListener::onModified, static_cast<ClientMacroManager::Messages::Modified *>(nullptr));

    CHECK(ClientMacroManager::getForcePauseCommand() == "/pause 0.25;");
    CHECK(ClientMacroManager::getMacroDataVector().empty());

    // create: numbered, forced pause in front, white, notified
    const ClientMacroManager::Data *a = ClientMacroManager::createNewMacroData("heal", "/heal me", "icon_heal");
    CHECK(a != nullptr);
    CHECK(a->name == "custom_macro_0001");
    CHECK_EQ(a->number, 1);
    CHECK(a->commandString == "/pause 0.25;/heal me");
    CHECK(a->color == "#ffffff");
    CHECK(a->icon == "icon_heal");
    const ClientMacroManager::Data *b = ClientMacroManager::createNewMacroData("buff", "/pause 0.25;/buff\n/buff2", "");
    CHECK(b->name == "custom_macro_0002");
    CHECK(b->commandString == "/pause 0.25;/buff\n/buff2");      // already starts with the pause: not doubled
    CHECK(listener.log.size() == 4 && listener.log[0] == "added:custom_macro_0001" && listener.log[1] == "changed");
    listener.log.clear();
    CHECK(ClientMacroManager::modifyMacroData("custom_macro_0001", "heal2", "/heal you", "i2"));
    CHECK(ClientMacroManager::findMacroData("custom_macro_0001")->commandString == "/pause 0.25;/heal you");
    CHECK(listener.log.size() == 2 && listener.log[0] == "modified:custom_macro_0001");
    g_warnings.clear();
    CHECK(!ClientMacroManager::modifyMacroData("custom_macro_0009", "x", "y", "z"));
    CHECK_EQ(g_warnings.size(), 1u);
    CHECK(g_warnings[0].find("Attempt to modify macro data [custom_macro_0009] which does not exist") != std::string::npos);

    // save: empty fields become ".", newlines are packed
    ClientMacroManager::createNewMacroData("", "x\ny;\nz", "", false);
    CHECK(ClientMacroManager::save());
    const std::string text = readFile(dir + "\\profiles\\loginA\\macros.txt");
    CHECK(text ==
          "version: 0000\n"
          "1 heal2 i2 #ffffff /pause 0.25;/heal you\n"
          "2 buff . #ffffff /pause 0.25;/buff;/buff2\n"
          "3 . . #ffffff /pause 0.25;x;y;z\n");

    // load: the commands are split at every ';', old data is dropped, Reset is sent
    listener.log.clear();
    CHECK(ClientMacroManager::load());
    CHECK_EQ(ClientMacroManager::getMacroDataVector().size(), 3u);
    const ClientMacroManager::Data *l1 = ClientMacroManager::findMacroData("custom_macro_0001");
    CHECK(l1 != nullptr && l1->userDefinedName == "heal2" && l1->icon == "i2" && l1->color == "#ffffff");
    CHECK(l1->commandString == "/pause 0.25;\n/heal you");
    CHECK(ClientMacroManager::findMacroData("custom_macro_0003")->userDefinedName == ".");
    CHECK(listener.log.size() == 1 && listener.log[0] == "reset");
    // the next created macro continues after the highest loaded number
    CHECK(ClientMacroManager::createNewMacroData("n", "/n", "", false)->name == "custom_macro_0004");
    // save/load round trip is stable
    CHECK(ClientMacroManager::save());
    const std::string text2 = readFile(dir + "\\profiles\\loginA\\macros.txt");
    CHECK(text2 ==
          "version: 0000\n"
          "1 heal2 i2 #ffffff /pause 0.25;/heal you\n"
          "2 buff . #ffffff /pause 0.25;/buff;/buff2\n"
          "3 . . #ffffff /pause 0.25;x;y;z\n"
          "4 n . #ffffff /pause 0.25;/n\n");

    // a bad line is skipped with a warning, a bad version fails (and the missing IFF fallback fails too)
    writeFile(dir + "\\profiles\\loginA\\macros.txt", "version: 0000\n5 only three tokens\n6 ok ico col /c1;/c2\n");
    g_warnings.clear();
    CHECK(ClientMacroManager::load());
    CHECK_EQ(ClientMacroManager::getMacroDataVector().size(), 1u);
    CHECK(g_warnings.size() == 1 && g_warnings[0].find("Bad line in macro file") != std::string::npos);
    CHECK(ClientMacroManager::findMacroData("custom_macro_0006")->commandString == "/pause 0.25;/c1;\n/c2");
    writeFile(dir + "\\profiles\\loginA\\macros.txt", "version: 0007\n6 ok ico col /c\n");
    g_warnings.clear();
    CHECK(!ClientMacroManager::load());
    CHECK(g_warnings.size() == 1 && g_warnings[0].find("Bad macro file version?") != std::string::npos);
    CHECK(ClientMacroManager::getMacroDataVector().empty());

    // IFF flavour: saveIff output is accepted by loadIff, disallowed commands are cut out, long macros are dropped
    ClientMacroManager::resetForTest();
    ClientMacroManager::setHost(&host);
    ClientMacroManager::createNewMacroData("one", "/one", "ic1", false);
    ClientMacroManager::createNewMacroData("two", "/two /BadCmd extra", "ic2", false);
    ClientMacroManager::createNewMacroData("three", std::string(2000, 'x'), "ic3", false);
    CHECK(ClientMacroManager::saveIff());
    DeleteFileA((dir + "\\profiles\\loginA\\macros.txt").c_str());
    ClientMacroManager::getDisallowedCommands().push_back("/badcmd");
    // load() clears the disallowed list, loadIff alone keeps it
    {
        ClientMacroManager::getDisallowedCommands().clear();
        ClientMacroManager::getDisallowedCommands().push_back("/badcmd");
        // emulate load(): everything cleared except the list we want
        const std::vector<std::string> disallowed = ClientMacroManager::getDisallowedCommands();
        (void)disallowed;
    }
    ClientMacroManager::resetForTest();
    ClientMacroManager::setHost(&host);
    ClientMacroManager::getDisallowedCommands().push_back("/badcmd");
    CHECK(ClientMacroManager::loadIff());
    CHECK_EQ(ClientMacroManager::getMacroDataVector().size(), 2u);             // the 2000 character macro is ignored quietly
    CHECK(ClientMacroManager::findMacroData("custom_macro_0001")->userDefinedName == "one");
    // erase(pos, pos + size): the length argument is clamped to the rest of the string
    CHECK(ClientMacroManager::findMacroData("custom_macro_0002")->commandString == "/pause 0.25;/two ");
    // load() takes the IFF when the text file is gone
    ClientMacroManager::resetForTest();
    ClientMacroManager::setHost(&host);
    CHECK(ClientMacroManager::load());
    CHECK_EQ(ClientMacroManager::getMacroDataVector().size(), 2u);            // the long macro is not loaded; load() cleared the disallowed list

    // erase + execute
    listener.log.clear();
    CHECK(ClientMacroManager::eraseMacro("custom_macro_0001"));
    CHECK(!ClientMacroManager::eraseMacro("custom_macro_0001"));
    CHECK(listener.log.size() == 2 && listener.log[0] == "removed:custom_macro_0001");
    host.executed.clear();
    CHECK(ClientMacroManager::executeMacroByUserDefinedName("TWO"));
    CHECK(host.executed.size() == 1 && host.executed[0] == "/pause 0.1;/pause 0.25;/two /BadCmd extra|echo");
    CHECK(ClientMacroManager::executeMacroByUserDefinedName("two", false));
    CHECK(host.executed[1] == "/pause 0.25;/two /BadCmd extra|echo");
    CHECK(!ClientMacroManager::executeMacroByUserDefinedName("nobody"));

    // no player path: save and load fail with a warning
    host.havePath = false;
    g_warnings.clear();
    CHECK(!ClientMacroManager::save());
    CHECK(!ClientMacroManager::loadIff());
    CHECK_EQ(g_warnings.size(), 2u);
    host.havePath = true;

    // input map synchronisation
    g_inputFiles["input/mini_cmds.iff"] = miniCommandFile();
    g_inputFiles["input/mini.iff"] = miniMapFile();
    InputMap::setFileReader([](const char *path, std::vector<uint8_t> &out) -> bool {
        std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_inputFiles.find(path);
        if (it == g_inputFiles.end())
            return false;
        out = it->second;
        return true;
    });
    InputMap::setFileWriter([](const char *, const std::vector<uint8_t> &) -> bool { return true; });
    {
        MessageQueue mq;
        InputMap im("input/mini.iff", nullptr, &mq);
        host.inputMap = &im;
        im.addCustomCommand("custom_macro_0099", 0x144, "/stale", true);        // no macro of that name any more
        ClientMacroManager::synchronizeWithInputMap(nullptr);
        InputMap::CommandVector cv;
        im.getCommandsByCategory("custom", cv);
        CHECK_EQ(cv.size(), 1u);                                                // only custom_macro_0002 is left
        bool stale = false;
        for (size_t i = 0; i < cv.size(); ++i)
            if (cv[i]->name == "custom_macro_0099")
                stale = true;
        CHECK(!stale);
        // modify/erase keep the map up to date
        ClientMacroManager::modifyMacroData("custom_macro_0002", "two", "/changed", "ic2");
        const InputMap::Command *c = im.findCommandByName("custom_macro_0002", true);
        CHECK(c != nullptr && c->pressEvent.str == "/pause 0.25;/changed" && c->pressEvent.message == 0x144);
        ClientMacroManager::eraseMacro("custom_macro_0002");
        CHECK(im.findCommandByName("custom_macro_0002", true) == nullptr);
        host.inputMap = nullptr;
    }
    ClientMacroManager::resetForTest();
}

// ======================================================================================================================================
// AwayFromKeyBoardManager

namespace
{
    struct AfkHost : AwayFromKeyBoardManager::Host
    {
        uint32_t now = 1000;
        bool player = true, playerAfk = false;
        int toggles = 0;
        std::vector<std::string> messages;
        uint32_t getSystemSeconds() override { return now; }
        bool hasPlayerObject() override { return player; }
        bool isPlayerAwayFromKeyBoard() override { return playerAfk; }
        void togglePlayerAwayFromKeyBoard() override { ++toggles; playerAfk = !playerAfk; }
        US localize(const StringId &id) override { return W(("loc:" + id.getText()).c_str()); }
        void sendSystemMessage(const US &text) override { messages.push_back(N(text)); }
    };
}

static void testAwayFromKeyBoard()
{
    AfkHost host;
    AwayFromKeyBoardManager::setHost(&host);
    CurrentUserOptionManager::install();
    AwayFromKeyBoardManager::install();
    CHECK(AwayFromKeyBoardManager::isInstalled());
    CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessage()) == "loc:away_from_keyboard_default_message");
    CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessageDefault()) == "loc:away_from_keyboard_default_message");
    CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessagePrefix()) == "loc:away_from_keyboard_automatic_response_prefix");
    AwayFromKeyBoardManager::setAutomaticResponseMessage(W("brb"));
    CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessage()) == "brb");
    AwayFromKeyBoardManager::setAutomaticResponseMessage(US());
    CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessage()) == "loc:away_from_keyboard_default_message");

    CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 10);
    CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesDefault(), 10);
    AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(0);
    CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 1);
    AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(99);
    CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 30);
    AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(5);
    CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 5);
    CHECK(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled());
    CHECK(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabledDefault());

    // the first alter starts the idle clock; after more than 5 minutes the player is flagged away
    AwayFromKeyBoardManager::alter(0.1f);
    host.now += 300;
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK_EQ(host.toggles, 0);                          // exactly 5 minutes is not "more than"
    host.now += 1;
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK_EQ(host.toggles, 1);
    CHECK(host.messages.size() == 1 && host.messages[0] == "loc:away_from_keyboard_automatic_on");
    CHECK(AwayFromKeyBoardManager::isAwayFromKeyBoard());
    AwayFromKeyBoardManager::alter(0.1f);                // already away: nothing more
    CHECK_EQ(host.toggles, 1);
    // input again: the automatic status is removed
    AwayFromKeyBoardManager::touch();
    CHECK_EQ(host.toggles, 2);
    CHECK(host.messages.size() == 2 && host.messages[1] == "loc:away_from_keyboard_automatic_off");
    CHECK(!AwayFromKeyBoardManager::isAwayFromKeyBoard());
    AwayFromKeyBoardManager::touch();                    // nothing to undo
    CHECK_EQ(host.toggles, 2);

    // disabled automatic mode
    AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(false);
    host.now += 100000;
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK_EQ(host.toggles, 2);
    AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(true);

    // reset request: a player that is away is set back to present once the player object exists
    host.playerAfk = true;
    host.player = false;
    AwayFromKeyBoardManager::resetAwayFromKeyBoard();
    AwayFromKeyBoardManager::touch();
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK(host.playerAfk);
    host.player = true;
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK(!host.playerAfk);
    AwayFromKeyBoardManager::alter(0.1f);
    CHECK(!host.playerAfk);
    AwayFromKeyBoardManager::remove();
    CHECK(!AwayFromKeyBoardManager::isInstalled());
    CurrentUserOptionManager::remove();
}

// ======================================================================================================================================
// ChatLogManager

namespace
{
    struct ChatHost : ChatLogManager::Host
    {
        bool havePath = true, configured = false;
        uint32_t now = 86400;
        std::vector<std::string> chat;
        bool getPlayerPath(std::string &loginId, std::string &cluster, US &playerName, NetworkId &id) override
        {
            loginId = "lg";
            cluster = "cl";
            playerName = W("P");
            id = NetworkId(4242);
            return havePath;
        }
        bool isChatLoggingConfigured() override { return configured; }
        uint32_t getSystemSeconds() override { return now; }
        US formatDate(uint32_t s) override { return W(("date" + std::to_string(s)).c_str()); }
        US getPrintableText(const US &t) override
        {
            // the colour codes of the chat text are dropped:  \#rrggbb
            US r;
            for (size_t i = 0; i < t.size(); ++i)
            {
                if (t[i] == '\\' && i + 1 < t.size() && t[i + 1] == '#')
                {
                    i += 7;
                    continue;
                }
                r.push_back(t[i]);
            }
            return r;
        }
        US localize(const StringId &id) override { return W(("loc:" + id.getText()).c_str()); }
        US processTargetName(const StringId &id, const US &target) override { return W((id.getText() + "(" + N(target) + ")").c_str()); }
        US colorSystemMessage(const US &t) override { return W(("[sys]" + N(t)).c_str()); }
        void sendPrelocalizedChat(const US &t) override { chat.push_back(N(t)); }
    };
}

static void testChatLog()
{
    const std::string dir = tempDir();
    _chdir(dir.c_str());
    CreateDirectoryA("profiles", nullptr);
    CreateDirectoryA("profiles\\lg", nullptr);
    CreateDirectoryA("profiles\\lg\\cl", nullptr);
    ChatHost host;
    ChatLogManager::setHost(&host);
    CHECK(ChatLogManager::getFileName() == "profiles/lg/cl/4242_chatlog.txt");
    ChatLogManager::install();
    CHECK(ChatLogManager::isInstalled());
    CHECK(!ChatLogManager::isEnabled());
    ChatLogManager::appendLine(W("ignored"));
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 0u);
    ChatLogManager::setEnabled(true);
    ChatLogManager::appendLine(US());                     // empty lines are not logged
    ChatLogManager::appendLine(W("hello \\#ff0000world\nsecond line"));
    ChatLogManager::appendLine(W("x"));
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 2u);
    ChatLogManager::gameStart();
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 3u);
    ChatLogManager::flush();
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 0u);
    const std::string file = dir + "\\profiles\\lg\\cl\\4242_chatlog.txt";
    // text mode file: every line ends in CR LF; the newline that gameStart put into its line became a space like in the original
    CHECK(readFile(file) == "\xEF\xBB\xBF" "hello world second line\r\nx\r\nLogging In [date86400] \r\n");
    // a second flush appends without another byte order mark
    ChatLogManager::appendLine(W("again"));
    ChatLogManager::flush();
    CHECK(readFile(file) == "\xEF\xBB\xBF" "hello world second line\r\nx\r\nLogging In [date86400] \r\nagain\r\n");
    // fifty cached lines flush by themselves
    for (int i = 0; i < 49; ++i)
        ChatLogManager::appendLine(W("l"));
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 49u);
    ChatLogManager::appendLine(W("l"));
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 0u);
    // no path: the lines stay cached (and are dropped beyond 1000)
    host.havePath = false;
    for (int i = 0; i < 60; ++i)
        ChatLogManager::appendLine(W("keep"));
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 60u);
    ChatLogManager::flush();
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 60u);
    for (int i = 0; i < 1000; ++i)
        ChatLogManager::appendLine(W("keep"));
    // every append flushes once 50 lines are cached; the flush without a path drops the cache when it holds more than 1000 lines (at the
    // 1001st line), 59 lines are appended after that
    CHECK_EQ(ChatLogManager::getCachedLineCount(), 59u);
    host.havePath = true;

    // the texts of /chatlog
    host.chat.clear();
    ChatLogManager::showDisabledText();
    CHECK(host.chat.size() == 1 && host.chat[0] == "[sys]loc:chat_log_disabled");
    host.chat.clear();
    ChatLogManager::showEnabledText();
    CHECK(host.chat.size() == 2);
    CHECK(host.chat[0] == "[sys]loc:chat_log_enabled");
    CHECK(host.chat[1] == "[sys]chat_log_file_size_kb(0)");               // the file is still small: size / 1024 in KB
    {
        std::string big(3 * 1024 * 1024 + 300000, 'z');
        writeFile(file, big);
        host.chat.clear();
        ChatLogManager::showEnabledText();
        CHECK(host.chat.size() == 2 && host.chat[1] == "[sys]chat_log_file_size_mb(3.3)");
        writeFile(file, std::string(5000, 'z'));
        host.chat.clear();
        ChatLogManager::showEnabledText();
        CHECK(host.chat[1] == "[sys]chat_log_file_size_kb(4)");
    }
    ChatLogManager::remove();
    CHECK(!ChatLogManager::isInstalled());
}

// ======================================================================================================================================
// AlarmManager

namespace
{
    struct AlarmHost : AlarmManager::Host
    {
        uint32_t now = 3 * 86400 + 5 * 3600;         // day 3, 05:00 UTC
        int tz = 3600;                               // local = UTC + 1h
        std::vector<std::string> messages, sounds;
        int optionChanges = 0;
        uint32_t getSystemSeconds() override { return now; }
        int getTimeZoneDifferenceFromUTC() override { return tz; }
        US formatDate(uint32_t s) override { return W(("D" + std::to_string(s)).c_str()); }
        US formatTimeDuration(int s, bool d, bool h, bool m, bool sec, bool sh) override
        {
            return W(("T" + std::to_string(s) + (d ? "d" : "") + (h ? "h" : "") + (m ? "m" : "") + (sec ? "s" : "") + (sh ? "!" : "")).c_str());
        }
        US localize(const StringId &id) override { return W(("loc:" + id.getText()).c_str()); }
        US process(const StringId &id, const AlarmManager::StringVariables &v) override
        {
            return W((id.getText() + "(" + std::to_string(v.digit_i) + "," + N(v.targetName) + ")").c_str());
        }
        void sendSystemMessage(const US &t) override { messages.push_back(N(t)); }
        void playSound(const std::string &p) override { sounds.push_back(p); }
        void gameOptionChanged() override { ++optionChanges; }
    };
}

static void testAlarmManager()
{
    AlarmHost host;
    AlarmManager::setHost(&host);
    AlarmManager::install();
    CHECK(AlarmManager::isInstalled());
    CHECK_EQ(AlarmManager::getSoundCount(), 5);
    CHECK(AlarmManager::getAlarmSounds()[0] == "sound/ui_alarm_clock1.snd" && AlarmManager::getAlarmSounds()[4] == "sound/ui_alarm_clock5.snd");
    CHECK_EQ(AlarmManager::getMaxAlarmCount(), 32);
    CHECK_EQ(AlarmManager::getSecondsPerMinute(), 60);
    CHECK_EQ(AlarmManager::getSecondsPerHour(), 3600);
    CHECK_EQ(AlarmManager::getSecondsPerDay(), 86400);

    // addAlarmIn: expires after hours/minutes, recurs with the same interval
    const int in1 = AlarmManager::addAlarmIn(1, 30, W("tea"), 2, false);
    CHECK_EQ(in1, 0);
    CHECK_EQ(AlarmManager::getAlarmCount(), 1);
    US text;
    AlarmManager::getAlarmExpireTimeString(in1, text);
    CHECK(N(text) == "loc:alarm_id_expires D" + std::to_string(host.now + 5400) + " alarm_remaining(0,T5400hm!) tea");
    AlarmManager::getAlarmMessage(in1, text);
    CHECK(N(text) == "tea");
    CHECK(AlarmManager::isAlarmIdValid(in1));
    CHECK(!AlarmManager::isAlarmIdValid(9));

    // range checks and messages
    host.messages.clear();
    CHECK_EQ(AlarmManager::addAlarmIn(-1, 0, W("x"), 0, false), -1);
    CHECK(host.messages.back() == "loc:alarm_in_invalid");
    CHECK_EQ(AlarmManager::addAlarmIn(8761, 0, W("x"), 0, false), -1);
    CHECK_EQ(AlarmManager::addAlarmIn(0, 61, W("x"), 0, false), -1);
    CHECK(AlarmManager::addAlarmIn(0, 60, W("x"), 0, false) >= 0);        // 60 minutes are accepted
    CHECK_EQ(AlarmManager::addAlarmIn(1, 1, W("x"), 6, false), -1);       // sound id above the count: refused silently
    CHECK(AlarmManager::addAlarmIn(1, 1, W("x"), 5, false) >= 0);         // == count is accepted (but never played)
    CHECK_EQ(AlarmManager::addAlarmAt(24, 0, W("x"), 0, false), -1);
    CHECK(host.messages.back() == "loc:alarm_at_invalid");
    CHECK_EQ(AlarmManager::addAlarmAt(0, 60, W("x"), 0, false), -1);
    CHECK_EQ(AlarmManager::addAlarmAt(0, 0, W("x"), -1, false), -1);

    // addAlarmAt: the time of day uses "hour - 1" like the original; past times move to tomorrow
    {
        const uint32_t startOfDay = ((host.now - 3600) / 86400) * 86400 + 3600;        // local midnight of day 3
        const int at = AlarmManager::addAlarmAt(9, 15, W("later"), 1, true);
        AlarmManager::getAlarmExpireTimeString(at, text);
        CHECK(N(text).find("D" + std::to_string(startOfDay + 8 * 3600 + 15 * 60)) != std::string::npos);
        CHECK(N(text).find("loc:alarm_recurring") != std::string::npos);
        const int past = AlarmManager::addAlarmAt(2, 0, W("earlier"), 1, false);
        AlarmManager::getAlarmExpireTimeString(past, text);
        CHECK(N(text).find("D" + std::to_string(startOfDay + 86400 + 3600)) != std::string::npos);
    }

    // alter: the first expired alarm only, message + sound, one-shot alarms disappear, option change notice
    host.messages.clear();
    host.now += 5400 + 1;
    AlarmManager::alter(0.016f);
    CHECK(host.messages.size() == 1 && host.messages[0] == "alarm_expired(0,) tea");
    CHECK(host.sounds.size() == 1 && host.sounds[0] == "sound/ui_alarm_clock3.snd");
    CHECK(!AlarmManager::isAlarmIdValid(in1));
    CHECK_EQ(host.optionChanges, 1);
    // snooze + recurring
    std::vector<int> ids;
    AlarmManager::getAlarms(ids);
    CHECK(ids.size() >= 3 && ids[0] < ids[1]);
    CHECK(AlarmManager::snoozeAlarm(ids[0], 0, 10));
    host.messages.clear();
    CHECK(!AlarmManager::snoozeAlarm(4711, 0, 10));
    CHECK(host.messages.back() == "alarm_id_invalid(4711,)");
    CHECK(AlarmManager::removeAlarm(ids[0]));
    CHECK(!AlarmManager::removeAlarm(ids[0]));

    // fill up: 32 alarms
    while (!AlarmManager::isFull())
        CHECK(AlarmManager::addAlarmIn(5, 0, W("fill"), 0, false) >= 0);
    CHECK_EQ(AlarmManager::getAlarmCount(), 32);
    host.messages.clear();
    CHECK_EQ(AlarmManager::addAlarmIn(1, 1, W("x"), 0, false), -1);
    CHECK(host.messages.back() == "alarm_maximum_reached(32,)");
    CHECK_EQ(AlarmManager::addAlarmAt(1, 1, W("x"), 0, false), -1);
    // ids are reused from the counter: the lowest unused one at or after it
    AlarmManager::remove();
    CHECK(!AlarmManager::isInstalled());
}

// ======================================================================================================================================

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the foundation services the libraries use
    PerThreadData::threadInstall();
    MemoryBlockManager::install(false);
    FoundationDebug::setReportSink(&sink);

    testClientCommandQueue();
    testClientMacroManager();
    testAwayFromKeyBoard();
    testChatLog();
    testAlarmManager();

    std::printf("clientcommand_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
