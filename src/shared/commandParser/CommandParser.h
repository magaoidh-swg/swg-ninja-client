// CommandParser.h -- sharedCommandParser: a node in a tree of commands / sub-commands that parses and tab-completes command lines.
//
#ifndef SWG_SHARED_COMMANDPARSER_COMMANDPARSER_H
#define SWG_SHARED_COMMANDPARSER_COMMANDPARSER_H

#include "Unicode.h"

#include <cstddef>
#include <map>
#include <set>
#include <vector>

class CommandPermissionManager;
class NetworkId;

class CommandParser
{
public:
    typedef Unicode::String String_t;
    typedef std::vector<String_t> StringVector_t;

    // Pre-CU numbering: NUM_ERRS = 0x32, and ERR_NO_USER_OBJECT (32) has no entry in the message table.  Values the original uses as literals: ERR_NOT_ENOUGH_ARGUMENTS 0xC,
    // ERR_NO_NODES 0xE, ERR_NO_SUBCOMMAND_SPECIFIED 0xF, ERR_PERMISSION_DENIED 0x1C.
    enum ErrorType
    {
        ERR_NONE,                       // 0
        ERR_SUCCESS,                    // 1
        ERR_FAIL,                       // 2
        ERR_NO_ERROR_MSG,               // 3
        ERR_CMD_NOT_FOUND,              // 4
        ERR_SUBCMD_NOT_FOUND,           // 5
        ERR_NO_HANDLER,                 // 6
        ERR_NO_SCENE,                   // 7
        ERR_SCENE_INVALID_OPERATION,    // 8
        ERR_NO_AVATAR,                  // 9
        ERR_NO_CONTROLLER,              // 10
        ERR_INVALID_ARGUMENTS,          // 11
        ERR_NOT_ENOUGH_ARGUMENTS,       // 12
        ERR_SENDING_COMMAND_TO_SERVER,  // 13
        ERR_NO_NODES,                   // 14
        ERR_NO_SUBCOMMAND_SPECIFIED,    // 15
        ERR_NO_PARSER_IMPLEMENTED,      // 16
        ERR_INVALID_OBJECT,             // 17
        ERR_INVALID_SCRIPT,             // 18
        ERR_INVALID_TRIGGER,            // 19
        ERR_SCRIPT_CONTINUE,            // 20
        ERR_SCRIPT_OVERRIDE,            // 21
        ERR_UNSUPPORTED_TRIGGER,        // 22
        ERR_INVALID_PARAMETER_COUNT,    // 23
        ERR_INVALID_OBJVAR,             // 24
        ERR_LIST_OBJVAR_NOT_SUPPORTED,  // 25
        ERR_INVALID_INT_OBJVAR,         // 26
        ERR_INVALID_REAL_OBJVAR,        // 27
        ERR_PERMISSION_DENIED,          // 28
        ERR_NO_TERRAIN,                 // 29
        ERR_TERRAIN_GENERATION,         // 30
        ERR_INVALID_USER,               // 31
        ERR_NO_USER_OBJECT,             // 32
        ERR_NO_TARGET_OBJECT,           // 33
        ERR_BAD_ATTACKER,               // 34
        ERR_BAD_DEFENDER,               // 35
        ERR_QUEUE_COMMAND_FAIL,         // 36
        ERR_CANNOT_XFER_AUTH,           // 37
        ERR_INVALID_TEMPLATE,           // 38
        ERR_INVALID_CONTAINER_TRANSFER, // 39
        ERR_FILE_NOT_FOUND,             // 40
        ERR_INVALID_INGREDIENT,         // 41
        ERR_INVALID_STATION,            // 42
        ERR_STATION_IN_USE,             // 43
        ERR_FILLSLOT_FAIL,              // 44
        ERR_CUSTOMIZE_FAIL,             // 45
        ERR_TEMPLATE_NOT_LOADED,        // 46
        ERR_ACTIVE_MANF_STATION,        // 47
        ERR_SCRIPTING_ENABLED,          // 48
        ERR_SCRIPTING_DISABLED,         // 49
        ERR_NUM_ERRS                    // 50 (0x32)
    };

    struct ErrorInfoData
    {
        ErrorType    m_type;
        const char * m_msg;
    };

    // A table row for createDelegateCommands: the table ends with a row whose m_cmd is "" (stride 0x10 in the image).
    struct CmdInfo
    {
        const char * m_cmd;
        size_t       m_minArgs;
        const char * m_args;
        const char * m_help;
    };

    CommandParser(const CmdInfo &info, CommandParser *delegate);
    CommandParser(const String_t &cmd, size_t minArgs, const String_t &args, const String_t &help, CommandParser *delegate);
    CommandParser(const char *cmd, size_t minArgs, const char *args, const char *help, CommandParser *delegate);
    virtual ~CommandParser();

    const String_t &getCmd() const { return m_cmd; }
    const String_t &getArgs() const { return m_args; }
    const String_t &getHelp() const { return m_help; }
    size_t          getMinArgs() const { return m_minArgs; }

    // Splits `str` on ';' (the rest of an "alias" command is kept whole), tokenizes each part and runs it through the tree.
    // Returns the error type of the last part (ERR_NONE if there was no part).
    ErrorType parse(const NetworkId &userId, const String_t &str, String_t &result);
    ErrorType parse(const NetworkId &userId, const StringVector_t &argv, size_t tokenNum, const String_t &originalCommand, String_t &result);

    bool tabCompleteToken(const String_t &str, size_t tokenPos, StringVector_t &results, size_t &tokenStart, size_t &tokenEnd);
    bool tabCompleteToken(const StringVector_t &argv, size_t tokenNum, size_t whichToken, StringVector_t &results);

    // vtable slot 1 (for the base class): the base node has no handler and reports ERR_NO_PARSER_IMPLEMENTED
    virtual bool performParsing(const NetworkId &userId, const StringVector_t &argv, const String_t &originalCommand, String_t &result,
                                const CommandParser *node);

    void            showHelp(String_t &result) const;
    CommandParser * addSubCommand(CommandParser *node);
    bool            isAbbrev(const String_t &str) const { return isAbbrev(str, m_cmd); }

    const String_t &getErrorMessage(ErrorType code) const;
    String_t        getErrorMessage(const String_t &prefix, ErrorType code) const;
    String_t        getFullErrorMessage(ErrorType code) const;
    String_t        getNotEnoughArgumentsMessage() const;
    bool            isDefault() const { return m_default; }
    void            setDefault(bool b) { m_default = b; }

    // case-insensitive (ASCII) prefix test: true when `str` is empty or a prefix of `wholeWord`
    static bool isAbbrev(const String_t &str, const String_t &wholeWord);
    static bool isAbbrev(const String_t &str, const char *wholeWord);
    static bool isCommand(const String_t &str, const char *cmd);
    static void setPermissionManager(const CommandPermissionManager *permissionManager) { ms_permissionManager = permissionManager; }
    static void reconstructString(const StringVector_t &args, size_t startToken, size_t endToken, bool quote, Unicode::String &result);
    static void chopInputStrings(const String_t &str, StringVector_t &sv);

    String_t constructFullPath() const;
    String_t constructFullPath(const String_t &subCmd) const;
    CommandParser *getDelegate() const { return m_delegate; }
    const CommandParser *getParent() const { return m_parent; }
    CommandParser *findParser(const StringVector_t &argv, size_t tokenNum);

    size_t getSubCommandCount() const { return m_subCommands->size(); }
    static size_t getInstanceCount() { return ms_instanceCount; }

protected:
    void createDelegateCommands(const CmdInfo cmds[]);
    bool removeParser(CommandParser *parser);                               // looks the node up by name, does not delete it
    void deleteSubCommands();

private:
    CommandParser();
    CommandParser(const CommandParser &rhs);
    CommandParser &operator=(const CommandParser &rhs);
    static void initStatics();

    struct Comparator
    {
        bool operator()(const CommandParser *a, const CommandParser *b) const { return a->getCmd() < b->getCmd(); }
    };
    typedef std::set<CommandParser *, Comparator> CommandParserSet_t;
    typedef std::map<int, String_t> ErrorMsgMap_t;

    String_t              m_cmd;            // +0x04
    size_t                m_minArgs;        // +0x10
    String_t              m_args;           // +0x14
    String_t              m_help;           // +0x20
    bool                  m_default;        // +0x2C
    const CommandParser * m_parent;         // +0x30
    CommandParser *       m_delegate;       // +0x34
    CommandParserSet_t *  m_subCommands;    // +0x38

    static size_t                           ms_instanceCount;
    static String_t *                       ms_ERR_NO_ERROR_MSG_MSG;
    static ErrorMsgMap_t *                  ms_errorMsgMap;
    static const CommandPermissionManager * ms_permissionManager;
};

#endif
