// CuiCommandTableParser.h -- the "commands" command parser of the chat window's command line (CuiChatParserStrategy's third parser): one sub parser per command of the
// command table, built again whenever the player's creature is set up or its jedi state changes; a sub parser queues its command (ClientCommandQueue) with the rest of the
// typed line as the parameters.  Commands of the display groups "hidden" (unless the debug flag ClientUserInterface/showHiddenCommands is set), "jedi" (unless the player is
// a jedi) and "csr" (unless the CSR config flag is set) are left out.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICOMMANDTABLEPARSER_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICOMMANDTABLEPARSER_H

#include "CommandParser.h"
#include "Transceiver.h"

#include <functional>

class Command;
class CreatureObject;
class Object;
class PlayerObject;

class CuiCommandTableParser : public CommandParser
{
public:
    // the services outside this library (bound by SwgCuiChatWindowBindings; unset: the player is unknown, the CSR flag is false)
    struct Host
    {
        std::function<const Object *()> getPlayer;                         // Game::getPlayer
        std::function<const PlayerObject *()> getPlayerObject;             // Game::getPlayerObject
        std::function<bool()> getCsrCommandsEnabled;                       // ConfigClientGame ("ClientGame" / "0fd345d9")
    };
    static Host &host();
    static void resetHost();

    // the debug flag (ClientUserInterface / showHiddenCommands; DebugFlags::registerFlag on the first rebuild)
    static void setShowHiddenCommands(bool b);
    static bool getShowHiddenCommands();

    CuiCommandTableParser();
    virtual ~CuiCommandTableParser();

    void rebuild();
    void onPlayerSetup(const CreatureObject &creature);
    void onJediStateChanged(const PlayerObject &player);

    // the first token of `originalCommand` (the command's name) is dropped, the rest (trimmed) are the parameters; the command is queued without a target
    static void enqueueCommand(const Command &command, const Unicode::String &originalCommand);

    // vtable slot 1: every command node has this parser as its delegate; `node` is the leaf that was typed, its command is queued; always true
    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result, const CommandParser *node);

private:
    CuiCommandTableParser(const CuiCommandTableParser &);
    CuiCommandTableParser &operator=(const CuiCommandTableParser &);

    MessageDispatch::Callback *m_callback;                                 // +0x3c
};

#endif
