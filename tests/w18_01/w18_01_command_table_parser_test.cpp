// w18_01_command_table_parser_test -- CuiCommandTableParser, the "commands" parser of the chat window's strategy.
//
//   * rebuild: one sub parser per command of the command table, except the display groups crc("hidden") (unless the debug flag ClientUserInterface /
//     showHiddenCommands is set), crc("jedi") (unless the player's PlayerObject has a jedi state) and crc("csr") (unless the CSR configuration is on);
//   * a typed command (the sub parser): the first token (the command's name) is dropped, the rest -- trimmed of " \n\r\t" -- are the parameters;
//     the command is queued without a target (ClientCommandQueue::enqueueCommand, which sends it to the server through the queue's host);
//   * the jedi state callback: only the player's own PlayerObject rebuilds the parser (a jedi player sees the jedi commands);
//   * through the chat window's strategy: "/sit on chair" typed into the window reaches the command queue (Hooks::createAuxParser bound by SwgCuiChatWindowBindings).
#include "TestHarness.h"

#include "CellProperty.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CreatureBuildingInstall.h"
#include "CuiChatParserStrategy.h"
#include "CuiCommandTableParser.h"
#include "Fatal.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "NetworkId.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "SlotIdManager.h"
#include "SwgCuiCharacterMessages.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
    Unicode::String W(const char *s) { return Unicode::narrowToWide(std::string(s)); }

    // ---- the PlayerObject scaffold of tests/w10j_03 (an in-memory slot definition file, the object factories)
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
        data += name; data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }
    Archive::ByteStream deltaInt(unsigned short index, int value)
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(1));
        Archive::put(s, static_cast<uint16_t>(index));
        Archive::put(s, static_cast<int32_t>(value));
        return s;
    }

    // a command row as CommandTable::loadCommandRow leaves it (visible to clients, no C++ hook, no target)
    void registerCommand(const char *name, const char *displayGroup)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 3;
        c.m_targetType = 0;
        c.m_cppHook = nullptr;
        c.m_displayGroup = displayGroup ? Crc::normalizeAndCalculate(displayGroup) : 0;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    struct Sent
    {
        uint32_t hash;
        NetworkId target;
        std::string params;
    };

    class QueueHost : public ClientCommandQueue::Host
    {
    public:
        bool hasPlayer() const override { return true; }
        bool hasPlayerCreature() const override { return true; }
        NetworkId getPlayerNetworkId() const override { return NetworkId(500); }
        NetworkId getPlayerIntendedTarget() const override { return NetworkId(777); }
        NetworkId findObjectByName(const Unicode::String &) const override { return NetworkId::cms_invalid; }
        bool isTestIoWinMode() const override { return false; }
        void sendCommandToServer(uint32_t, uint32_t commandHash, const NetworkId &target, const Unicode::String &params) override
        {
            sent.push_back({ commandHash, target, Unicode::wideToNarrow(params) });
        }
        void sendRemoveToServer(uint32_t) override {}
        void sendSystemMessage(const Unicode::String &) override {}
        Unicode::String localizeProse(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) override { return Unicode::String(); }
        Unicode::String localizeProseTargetStringId(const StringId &, const StringId &) override { return Unicode::String(); }
        Unicode::String localize(const StringId &) override { return Unicode::String(); }
        bool tryLocalize(const StringId &, Unicode::String &) override { return false; }
        Unicode::String getLocomotionText(int) override { return Unicode::String(); }
        Unicode::String getStateText(int) override { return Unicode::String(); }

        std::vector<Sent> sent;
    };

    bool found(CuiCommandTableParser &parser, const char *line)
    {
        Unicode::String result;
        return parser.parse(NetworkId::cms_invalid, W(line), result) != CommandParser::ERR_CMD_NOT_FOUND;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    FoundationDebug::setReportSink([](int, const char *) {});
    std::string slots;
    addSlot(slots, "hold_r", "hold_r");
    s_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
    IffSource::setProvider(&s_provider);
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    ClientObjectExternals::resetHooks();
    CreatureBuildingInstall::installCreatureBuilding();

    QueueHost queueHost;
    ClientCommandQueue::setHost(&queueHost);
    ClientCommandQueue::install();

    CommandTable::clear();
    registerCommand("sit", nullptr);
    registerCommand("forcelightning", "jedi");
    registerCommand("hiddencmd", "hidden");
    registerCommand("csrcmd", "csr");

    ClientPlayerObjectTemplate *const playerTemplate = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
    PlayerObject *const player = dynamic_cast<PlayerObject *>(playerTemplate->createObject());
    PlayerObject *const other = dynamic_cast<PlayerObject *>(playerTemplate->createObject());
    CHECK(player != nullptr && other != nullptr);
    if (!player || !other)
        return 1;

    CuiCommandTableParser::resetHost();
    CuiCommandTableParser::host().getPlayerObject = [player]() -> const PlayerObject * { return player; };
    CuiCommandTableParser::setShowHiddenCommands(false);

    // ---- the filters of rebuild --------------------------------------------------------------------------------------------------------------------------
    {
        CuiCommandTableParser parser;
        CHECK(found(parser, "sit"));
        CHECK(!found(parser, "forcelightning"));                                        // no jedi state
        CHECK(!found(parser, "hiddencmd"));
        CHECK(!found(parser, "csrcmd"));

        // a jedi state on ANOTHER PlayerObject: the callback does not rebuild
        other->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(17, 2));
        SwgCuiCharacterMessages::emitJediStateChanged(*other);
        CHECK(!found(parser, "forcelightning"));
        // the player's own: rebuilt, the jedi commands are there
        player->applyDeltas(ClientObject::PI_firstParentClientServerNp, deltaInt(17, 2));
        CHECK_EQ(player->getJediState(), 2);
        CHECK(!found(parser, "forcelightning"));                                        // nothing rebuilt yet
        SwgCuiCharacterMessages::emitJediStateChanged(*player);
        CHECK(found(parser, "forcelightning"));

        // the debug flag and the CSR configuration take effect on the next rebuild
        CuiCommandTableParser::setShowHiddenCommands(true);
        CuiCommandTableParser::host().getCsrCommandsEnabled = []() { return true; };
        CHECK(!found(parser, "hiddencmd"));
        parser.rebuild();
        CHECK(found(parser, "hiddencmd"));
        CHECK(found(parser, "csrcmd"));
        CuiCommandTableParser::setShowHiddenCommands(false);
        CuiCommandTableParser::host().getCsrCommandsEnabled = nullptr;
        parser.rebuild();
        CHECK(!found(parser, "hiddencmd"));
        CHECK(!found(parser, "csrcmd"));
        CHECK(found(parser, "forcelightning"));
    }

    // ---- the queued command: the name dropped, the rest trimmed, no target ---------------------------------------------------------------------------------------
    {
        ClientCommandQueue::install();                                                 // the found() probes above queued commands: the pressure starts again
        CuiCommandTableParser parser;
        queueHost.sent.clear();
        Unicode::String result;
        CHECK_EQ(static_cast<int>(parser.parse(NetworkId::cms_invalid, W("sit"), result)), static_cast<int>(CommandParser::ERR_SUCCESS));
        CHECK_EQ(static_cast<int>(queueHost.sent.size()), 1);
        if (!queueHost.sent.empty())
        {
            CHECK_EQ(queueHost.sent[0].hash, Crc::normalizeAndCalculate("sit"));
            CHECK(queueHost.sent[0].target == NetworkId::cms_invalid);
            CHECK_STR(queueHost.sent[0].params.c_str(), "");
        }
        result.clear();
        parser.parse(NetworkId::cms_invalid, W("sit   on the  chair \t"), result);
        CHECK_EQ(static_cast<int>(queueHost.sent.size()), 2);
        if (queueHost.sent.size() == 2)
            CHECK_STR(queueHost.sent[1].params.c_str(), "on the  chair");
        // the static entry point directly: a line of separators only gives empty parameters
        CuiCommandTableParser::enqueueCommand(CommandTable::getCommand(Crc::normalizeAndCalculate("sit")), W("sit \t "));
        CHECK(queueHost.sent.size() == 3 && queueHost.sent[2].params.empty());
        CuiCommandTableParser::enqueueCommand(CommandTable::getCommand(Crc::normalizeAndCalculate("sit")), W(""));
        CHECK_EQ(static_cast<int>(queueHost.sent.size()), 3);                          // no first token: nothing is queued
    }

    // through the chat strategy (the "/" line goes to this parser first, then the default parser and the socials parser)
    {
        ClientCommandQueue::install();                                                 // the queue pressure of the commands above goes
        CuiChatParserStrategy strategy(nullptr, nullptr, new CuiCommandTableParser);
        queueHost.sent.clear();
        Unicode::String result;
        CHECK(strategy.parse(W("/sit down"), result));
        CHECK(queueHost.sent.size() == 1 && queueHost.sent[0].params == "down");
    }

    delete other;
    delete player;
    ClientCommandQueue::setHost(nullptr);
    std::printf("w18_01_command_table_parser_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
