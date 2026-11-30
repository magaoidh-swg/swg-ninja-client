// CuiCommandTableParser.cpp -- see CuiCommandTableParser.h.
#include "CuiCommandTableParser.h"

#include "ClientCommandQueue.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "DebugFlags.h"
#include "NetworkId.h"
#include "PlayerObject.h"
#include "SwgCuiCharacterMessages.h"
#include "UnicodeUtils.h"

namespace
{
    CuiCommandTableParser::Host s_host;
    bool s_showHiddenCommands = false;
    bool s_showHiddenCommandsRegistered = false;

    // L" \n\r\t": the separators of the typed line
    const Unicode::unicode_char_t kSeparators[] = { ' ', '\n', '\r', '\t', 0 };

    // the sub parser of one command, a CommandParser constructed with (name, 0, "", "", root) -- the
    // root parser is the node's DELEGATE (CommandParser +0x30), so the leaf's parse hands the node to the root's performParsing -- and the Command at +0x3c
    class CommandNode : public CommandParser
    {
    public:
        CommandNode(const Command &command, CommandParser *root)
        : CommandParser(Unicode::narrowToWide(command.m_commandName), 0, Unicode::String(), Unicode::String(), root),    // the wide form of the name, delegate = root
          m_command(command)
        {
        }

        const Command &getCommand() const { return m_command; }

    private:
        const Command &m_command;                                                      // +0x3c (the command table's map node value, node + 0x14)
    };
}

// the node the leaf hands over (dynamic_cast to the node class) queues its command; the answer is always true
bool CuiCommandTableParser::performParsing(const NetworkId &, const StringVector_t &, const String_t &originalCommand, String_t &, const CommandParser *node)
{
    const CommandNode *const commandNode = dynamic_cast<const CommandNode *>(node);
    if (commandNode)                                                                   // (the original reads +0x3c of the cast result unchecked: every caller passes a node)
        enqueueCommand(commandNode->getCommand(), originalCommand);
    return true;
}

CuiCommandTableParser::Host &CuiCommandTableParser::host() { return s_host; }
void CuiCommandTableParser::resetHost() { s_host = Host(); }
void CuiCommandTableParser::setShowHiddenCommands(bool b) { s_showHiddenCommands = b; }
bool CuiCommandTableParser::getShowHiddenCommands() { return s_showHiddenCommands; }

CuiCommandTableParser::CuiCommandTableParser()
: CommandParser("commands", 0, "...", "all commands", nullptr),
  m_callback(new MessageDispatch::Callback)
{
    rebuild();
    m_callback->connect(*this, &CuiCommandTableParser::onPlayerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));           // type
    m_callback->connect(*this, &CuiCommandTableParser::onJediStateChanged, static_cast<SwgCuiCharacterMessages::JediStateChanged *>(nullptr));
}

CuiCommandTableParser::~CuiCommandTableParser()
{
    delete m_callback;                                                                 // both OwnedTransceivers leave the list, the list is deleted
    m_callback = nullptr;
}

void CuiCommandTableParser::onPlayerSetup(const CreatureObject &creature)
{
    const Object *const player = s_host.getPlayer ? s_host.getPlayer() : nullptr;
    if (reinterpret_cast<const void *>(&creature) == reinterpret_cast<const void *>(player))
        rebuild();
}

void CuiCommandTableParser::onJediStateChanged(const PlayerObject &player)
{
    const PlayerObject *const own = s_host.getPlayerObject ? s_host.getPlayerObject() : nullptr;
    if (&player == own)
        rebuild();
}

void CuiCommandTableParser::rebuild()
{
    deleteSubCommands();
    const PlayerObject *const playerObject = s_host.getPlayerObject ? s_host.getPlayerObject() : nullptr;
    const bool csrEnabled = s_host.getCsrCommandsEnabled ? s_host.getCsrCommandsEnabled() : false;
    const bool isJedi = playerObject && playerObject->getJediState() != 0;            // PlayerObject +0x6b0 (the jedi state's value)
    if (!s_showHiddenCommandsRegistered)
    {
        DebugFlags::registerFlag(s_showHiddenCommands, "ClientUserInterface", "showHiddenCommands");
        s_showHiddenCommandsRegistered = true;
    }
    static const uint32_t s_jediHash = Crc::normalizeAndCalculate("jedi");
    static const uint32_t s_hiddenHash = Crc::normalizeAndCalculate("hidden");
    static const uint32_t s_csrHash = Crc::normalizeAndCalculate("csr");

    const CommandTable::CommandMap &commands = CommandTable::getCommandMap();
    for (CommandTable::CommandMap::const_iterator it = commands.begin(); it != commands.end(); ++it)
    {
        const Command &command = it->second;                                           // node + 0x14
        const uint32_t group = command.m_displayGroup;                                 // node + 0x94 (+0x80 of the command)
        if (!s_showHiddenCommands && group == s_hiddenHash)
            continue;
        if (!isJedi && group == s_jediHash)
            continue;
        if (!csrEnabled && group == s_csrHash)
            continue;
        addSubCommand(new CommandNode(command, this));                                 // operator new(0x40)
    }
}

void CuiCommandTableParser::enqueueCommand(const Command &command, const Unicode::String &originalCommand)
{
    Unicode::String token;
    size_t endpos = 0;
    if (!Unicode::getFirstToken(originalCommand, 0, endpos, token, kSeparators))
        return;
    const size_t start = originalCommand.find_first_not_of(kSeparators, endpos);
    if (start == Unicode::String::npos)
        ClientCommandQueue::enqueueCommand(command, NetworkId::cms_invalid, Unicode::String(), false, 0);
    else
        ClientCommandQueue::enqueueCommand(command, NetworkId::cms_invalid, Unicode::getTrim(originalCommand.substr(start), kSeparators), false, 0);
}
