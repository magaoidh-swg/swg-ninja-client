// SwgCuiCommandParserDefault.h -- the root of the console / chat command tree ("all commands"): the built-in client commands (help, history, alias, mood, alarms,
// afk, ...), the user alias table with its aliases.txt file, and the execution of an alias.
//
//
// Original layout (0x58 bytes): CommandParser 0x3c | +3c history source (CuiConsoleHelper *, only its history deque is read) | +40 byte alias execution depth |
//   +44 std::set<Unicode::String> * (the aliases being executed: the recursion guard) | +48 std::string alias file name ("aliases.txt") | +54 strategy (a
//   CuiChatParserStrategy / CuiConsoleHelperParserStrategy through which an expanded alias is parsed; null: the parser parses the text itself).
//
// Everything the commands reach outside this library (Game, the graphics layer, the matchmaking and mail managers, the CuiSocials parser ...) goes through
// SwgCuiCommandParserDefault::Host; a hook that is not installed logs UNIMPLEMENTED once and the command does nothing.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICOMMANDPARSERDEFAULT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICOMMANDPARSERDEFAULT_H

#include "CommandParser.h"
#include "StringId.h"
#include "Unicode.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class SwgCuiCommandParserDefault : public CommandParser
{
public:
    // The command history the "history" command prints (CuiConsoleHelper +4, a deque of the typed lines, oldest first).
    class HistorySource
    {
    public:
        virtual ~HistorySource() {}
        virtual void getHistory(std::vector<Unicode::String> &lines) const = 0;
    };

    // The object through which an expanded alias is parsed (vtable slot 0 of the object at +0x54, CuiChatParserStrategy::parse).
    class Strategy
    {
    public:
        virtual ~Strategy() {}
        virtual bool parse(const Unicode::String &line, Unicode::String &result) = 0;
    };

    struct Host
    {
        // the three sub parsers added below the root in the constructor (SwgCuiCommandParserUI).  The parser takes
        // ownership (addSubCommand).
        std::function<std::vector<CommandParser *>()> createSubParsers;
        std::function<void(const std::string &text)> sendConGenericMessage;                    // serverhelp: ConGenericMessage(text, 0) sent reliably
        std::function<void()> memoryReport;                                                     // MemoryManager::report
        std::function<void()> garbageCollect;
        std::function<void(float, float, float)> setBrightnessContrastGamma;
        std::function<void(int, int)> resizeWindow;
        // createMail: the local name of the player creature (ClientObject::getLocalizedName) and the mail send (CuiPersistentMessageManager)
        std::function<std::string()> getPlayerCreatureName;
        std::function<void(const std::string &recipient, const Unicode::String &subject, const Unicode::String &body)> sendMail;
        std::function<bool()> quitBlocked;
        std::function<void()> quitGame;
        std::function<void(const std::vector<Unicode::String> &)> who;                          // MatchMaking who query built from the filters
        std::function<void(const std::string &)> performAction;                                 // CuiActionManager::performAction ("bug")
        std::function<void(const Unicode::String &)> quickMatch;
        std::function<void(bool fullReset)> flushGraphicsResources;
        std::function<void()> reloadTextures;
        std::function<bool()> isProfanityFiltered;                                              // Game::isProfanityFiltered
        std::function<void(bool)> setProfanityFiltered;
        std::function<void()> gameOptionChanged;                                                // Game::gameOptionChanged
        std::function<uint32_t()> getSystemSeconds;                                             // CuiUtils::GetSystemSeconds
        std::function<Unicode::String(uint32_t)> formatDate;                                    // CuiUtils::FormatDate
        std::function<Unicode::String(const StringId &)> localize;                              // StringId::localize
        std::function<void(const std::string &)> copyToClipboard;                               // Os::copyTextToClipboard
        std::function<bool(const std::string &templateName)> reloadClientTemplate;              // false: the template could not be (re)loaded
        // the creature mood (CreatureObject::getMood / clientSetMood) of the player creature; hasPlayerCreature false: the command does nothing
        std::function<bool()> hasPlayerCreature;                                                // Game::getPlayerCreature (the RTTI cast)
        std::function<uint32_t()> getPlayerMood;
        std::function<void(uint32_t)> setPlayerMood;
    };
    static Host &host();
    static void resetHost();

    explicit SwgCuiCommandParserDefault(const HistorySource *history);
    virtual ~SwgCuiCommandParserDefault();

    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result,
                                const CommandParser *node);

    void setStrategy(Strategy *strategy) { m_strategy = strategy; }          // +0x54
    Strategy *getStrategy() const { return m_strategy; }
    const std::string &getAliasFileName() const { return m_aliasFileName; }

    // ---- the alias table and its file -------------------------------------------------------------------------------------------------------------
    typedef std::map<Unicode::String, Unicode::String> AliasMap;
    static const AliasMap &getAliases();
    static bool setAlias(const std::string &key, const std::string &value);
    static bool setAlias(const Unicode::String &key, const Unicode::String &value);
    static bool removeAlias(const Unicode::String &key);
    static bool loadAliases(const char *fileName);
    static bool saveAliases(const char *fileName);
    static const Unicode::String &getAliasHelpPrefix();                      // "\#aaffaaalias\#ffffff: "
    static size_t getInstanceCount();
    static void resetAliasesForTests();                                      // empties the alias table (keeps the instances)
    static const CmdInfo *getCommandTable();                                 // 33 rows + the terminator

private:
    SwgCuiCommandParserDefault(const SwgCuiCommandParserDefault &);
    SwgCuiCommandParserDefault &operator=(const SwgCuiCommandParserDefault &);

    bool addAliasCommand(const Unicode::String &key, const Unicode::String &value);
    bool removeAliasCommand(const Unicode::String &key);

    const HistorySource *m_history;                                          // +3c
    signed char m_aliasDepth;                                                // +40
    std::set<Unicode::String> *m_activeAliases;                              // +44
    std::string m_aliasFileName;                                             // +48
    Strategy *m_strategy;                                                    // +54
};

#endif
