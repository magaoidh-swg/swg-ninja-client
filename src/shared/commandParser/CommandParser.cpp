// CommandParser.cpp -- sharedCommandParser's CommandParser (see CommandParser.h).  What is specific to this (pre-CU) version of the class:
//   * the ErrorType enum / message table (50 entries, no NOT_SKUFREE_TEMPLATE / NO_USER_OBJECT text),
//   * showHelp() prints the pre-CU table layout ("Commands:  | Options | Info" with the \@03 / \@06 column codes).
#include "CommandParser.h"

#include "CommandPermissionManager.h"
#include "NetworkId.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace
{
    // The message table (pairs {type, const char*}, terminated by type == 0x32).  Order and text VERIFIED from the image.
    const CommandParser::ErrorInfoData s_errors[] = {
        {CommandParser::ERR_NONE,                       "None - error!"},
        {CommandParser::ERR_SUCCESS,                    "Command completed succesfully."},
        {CommandParser::ERR_FAIL,                       "Command failed!"},
        {CommandParser::ERR_NO_ERROR_MSG,               "No error message available!"},
        {CommandParser::ERR_CMD_NOT_FOUND,              "Command not found."},
        {CommandParser::ERR_SUBCMD_NOT_FOUND,           "Subcommand not found."},
        {CommandParser::ERR_NO_HANDLER,                 "No handler for this command."},
        {CommandParser::ERR_NO_SCENE,                   "No scene available."},
        {CommandParser::ERR_SCENE_INVALID_OPERATION,    "Scene does not support this operation."},
        {CommandParser::ERR_INVALID_ARGUMENTS,          "Invalid arguments."},
        {CommandParser::ERR_NOT_ENOUGH_ARGUMENTS,       "Not enough arguments."},
        {CommandParser::ERR_NO_AVATAR,                  "No avatar found!"},
        {CommandParser::ERR_SENDING_COMMAND_TO_SERVER,  "Sending command to server."},
        {CommandParser::ERR_NO_CONTROLLER,              "No controller found!"},
        {CommandParser::ERR_NO_NODES,                   "No CommandParser nodes attached."},
        {CommandParser::ERR_NO_SUBCOMMAND_SPECIFIED,    "No subcommand specified.  Subcommands:\n"},
        {CommandParser::ERR_NO_PARSER_IMPLEMENTED,      "No parser implemented!"},
        {CommandParser::ERR_INVALID_OBJECT,             "Invalid object."},
        {CommandParser::ERR_INVALID_SCRIPT,             "Invalid script name or other error."},
        {CommandParser::ERR_INVALID_TRIGGER,            "Invalid trigger id."},
        {CommandParser::ERR_SCRIPT_CONTINUE,            "Trigger returns SCRIPT_CONTINUE"},
        {CommandParser::ERR_SCRIPT_OVERRIDE,            "Trigger returns SCRIPT_OVERRIDE"},
        {CommandParser::ERR_UNSUPPORTED_TRIGGER,        "Cannot invoke trigger from the command line."},
        {CommandParser::ERR_INVALID_PARAMETER_COUNT,    "Wrong number of parameters for trigger, needed "},
        {CommandParser::ERR_INVALID_OBJVAR,             "Cannot find objvar."},
        {CommandParser::ERR_LIST_OBJVAR_NOT_SUPPORTED,  "Objvar type = list, function not supported."},
        {CommandParser::ERR_INVALID_INT_OBJVAR,         "Invalid data for int objvar."},
        {CommandParser::ERR_INVALID_REAL_OBJVAR,        "Invalid data for real objvar."},
        {CommandParser::ERR_PERMISSION_DENIED,          "Permission denied."},
        {CommandParser::ERR_NO_TERRAIN,                 "Scene does not have a terrain."},
        {CommandParser::ERR_TERRAIN_GENERATION,         "Could not generate terrain at these coords."},
        {CommandParser::ERR_INVALID_USER,               "The user issuing the command was not found."},
        {CommandParser::ERR_NO_TARGET_OBJECT,           "The target given was not found."},
        {CommandParser::ERR_BAD_ATTACKER,               "The attacker is not a tangible object."},
        {CommandParser::ERR_BAD_DEFENDER,               "The target is not a tangible object."},
        {CommandParser::ERR_QUEUE_COMMAND_FAIL,         "Failed to queue command."},
        {CommandParser::ERR_CANNOT_XFER_AUTH,           "Request to transfer authority denied."},
        {CommandParser::ERR_INVALID_TEMPLATE,           "Invalid Object template specified."},
        {CommandParser::ERR_INVALID_CONTAINER_TRANSFER, "Invalid Container Transfer."},
        {CommandParser::ERR_FILE_NOT_FOUND,             "File not found."},
        {CommandParser::ERR_INVALID_INGREDIENT,         "Invalid ingredient."},
        {CommandParser::ERR_INVALID_STATION,            "Object not a crafting station."},
        {CommandParser::ERR_STATION_IN_USE,             "Crafting station in use."},
        {CommandParser::ERR_FILLSLOT_FAIL,              "Error filling the schematic slot."},
        {CommandParser::ERR_CUSTOMIZE_FAIL,             "Error setting customization property."},
        {CommandParser::ERR_TEMPLATE_NOT_LOADED,        "Template Not Loaded"},
        {CommandParser::ERR_ACTIVE_MANF_STATION,        "Manufacturing station active, please turn off."},
        {CommandParser::ERR_SCRIPTING_ENABLED,          "Scripting is enabled."},
        {CommandParser::ERR_SCRIPTING_DISABLED,         "Scripting is disabled."},
        {CommandParser::ERR_NUM_ERRS,                   ""}   // terminator row (the image's last row points at a non-message string)
    };

    // function-local statics of the translation unit, built at startup
    const Unicode::String s_alias_cmd       = Unicode::narrowToWide("alias");
    const Unicode::String s_alias_cmd_slash = Unicode::narrowToWide("/") + s_alias_cmd;

    const char *const s_colsCommands = "Commands:         | Options                 | Info\n-------------------------------------------------------\n";

    // compares with the CRT tolower on the zero-extended 16-bit code unit; in the C locale that is ASCII A-Z only
    // (the retail client never calls setlocale).
    inline Unicode::unicode_char_t lowerChar(Unicode::unicode_char_t c)
    {
        return (c >= 'A' && c <= 'Z') ? static_cast<Unicode::unicode_char_t>(c + 0x20) : c;
    }

    // the three predicates the image instantiates for std::find_if over the sub-command set
    struct EqualsAbbrevNoCase
    {
        const CommandParser::String_t &m_str;
        explicit EqualsAbbrevNoCase(const CommandParser::String_t &s) : m_str(s) {}
        template <class P> bool operator()(const P *t) const { return t->isAbbrev(m_str); }
    };
}

size_t CommandParser::ms_instanceCount = 0;
CommandParser::String_t *CommandParser::ms_ERR_NO_ERROR_MSG_MSG = nullptr;
CommandParser::ErrorMsgMap_t *CommandParser::ms_errorMsgMap = nullptr;
const CommandPermissionManager *CommandParser::ms_permissionManager = nullptr;

// ----------------------------------------------------------------------------------------------------------------------------
CommandParser::CommandParser(const String_t &cmd, size_t minArgs, const String_t &args, const String_t &help, CommandParser *delegate)
    : m_cmd(cmd), m_minArgs(minArgs), m_args(args), m_help(help), m_default(false), m_parent(nullptr), m_delegate(delegate),
      m_subCommands(new CommandParserSet_t)
{
    ++ms_instanceCount;
    initStatics();
}

CommandParser::CommandParser(const char *cmd, size_t minArgs, const char *args, const char *help, CommandParser *delegate)
    : m_cmd(), m_minArgs(minArgs), m_args(), m_help(), m_default(false), m_parent(nullptr), m_delegate(delegate), m_subCommands(new CommandParserSet_t)
{
    ++ms_instanceCount;
    initStatics();
    m_cmd = Unicode::narrowToWide(cmd);
    m_args = Unicode::narrowToWide(args);
    m_help = Unicode::narrowToWide(help);
}

CommandParser::CommandParser(const CmdInfo &info, CommandParser *delegate)
    : m_cmd(Unicode::narrowToWide(info.m_cmd)), m_minArgs(info.m_minArgs), m_args(Unicode::narrowToWide(info.m_args)),
      m_help(Unicode::narrowToWide(info.m_help)), m_default(false), m_parent(nullptr), m_delegate(delegate), m_subCommands(new CommandParserSet_t)
{
    ++ms_instanceCount;
    initStatics();
}

// builds the shared message map on first use
void CommandParser::initStatics()
{
    if (ms_errorMsgMap == nullptr)
    {
        ms_errorMsgMap = new ErrorMsgMap_t;
        for (int i = 0;; ++i)
        {
            const ErrorInfoData &infoData = s_errors[i];
            if (infoData.m_type == ERR_NUM_ERRS)
                break;
            ms_errorMsgMap->insert(std::make_pair(static_cast<int>(infoData.m_type), Unicode::narrowToWide(infoData.m_msg)));
        }
        ms_ERR_NO_ERROR_MSG_MSG = new String_t((*ms_errorMsgMap)[static_cast<int>(ERR_NO_ERROR_MSG)]);
    }
}

void CommandParser::deleteSubCommands()
{
    for (CommandParserSet_t::iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
        delete *it;
    m_subCommands->clear();
}

CommandParser::~CommandParser()
{
    m_delegate = nullptr;
    m_parent = nullptr;
    for (CommandParserSet_t::iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
        delete *it;
    m_subCommands->clear();
    delete m_subCommands;
    m_subCommands = nullptr;

    --ms_instanceCount;
    if (ms_instanceCount == 0)
    {
        delete ms_errorMsgMap;
        ms_errorMsgMap = nullptr;
        delete ms_ERR_NO_ERROR_MSG_MSG;
        ms_ERR_NO_ERROR_MSG_MSG = nullptr;
    }
}

// ----------------------------------------------------------------------------------------------------------------------------
// splits at ';' unless the part begins with "alias" or "/alias" (case-insensitive abbreviation test), in which case the whole
// remaining text is one part.
void CommandParser::chopInputStrings(const String_t &str, StringVector_t &sv)
{
    size_t pos = 0;
    size_t endpos = 0;
    String_t commandPart;
    static const Unicode::unicode_char_t sep[2] = {';', 0};

    while (Unicode::getFirstToken(str, pos, endpos, commandPart, sep))
    {
        commandPart = Unicode::getTrim(commandPart, Unicode::whitespace);
        if (!commandPart.empty())
        {
            if (isAbbrev(s_alias_cmd, commandPart) || isAbbrev(s_alias_cmd_slash, commandPart))
            {
                commandPart = str.substr(pos);
                commandPart = Unicode::getTrim(commandPart, Unicode::whitespace);
                endpos = static_cast<size_t>(String_t::npos);
            }
            sv.push_back(commandPart);
        }
        if (endpos == String_t::npos)
            break;
        pos = endpos + 1;
    }
}

CommandParser::ErrorType CommandParser::parse(const NetworkId &userId, const String_t &str, String_t &result)
{
    ErrorType last_retval = ERR_NONE;
    StringVector_t sv;
    chopInputStrings(str, sv);

    for (StringVector_t::const_iterator it = sv.begin(); it != sv.end(); ++it)
    {
        const String_t &commandPart = *it;
        if (!result.empty() && result[result.size() - 1] != '\n')
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));

        size_t dummy;
        StringVector_t v;
        Unicode::tokenize(commandPart, v, 0, dummy, dummy, dummy);
        last_retval = parse(userId, v, 0, str, result);
    }
    return last_retval;
}

CommandParser *CommandParser::findParser(const StringVector_t &argv, size_t tokenNum)
{
    CommandParser *node = this;
    for (; tokenNum < argv.size(); ++tokenNum)
    {
        const String_t &cur = argv[tokenNum];
        CommandParserSet_t::iterator it = std::find_if(node->m_subCommands->begin(), node->m_subCommands->end(), EqualsAbbrevNoCase(cur));
        if (it == node->m_subCommands->end())
            return nullptr;
        node = *it;
    }
    return node;
}

CommandParser::ErrorType CommandParser::parse(const NetworkId &userId, const StringVector_t &argv, size_t tokenNum,
                                              const String_t &originalCommand, String_t &result)
{
    // leaf node: perform the command
    if (m_subCommands->empty())
    {
        if (m_parent == nullptr)
        {
            result += getErrorMessage(ERR_NO_NODES);
            return ERR_NO_NODES;
        }
        if (argv.size() - tokenNum < m_minArgs)
        {
            result += getNotEnoughArgumentsMessage();
            return ERR_NOT_ENOUGH_ARGUMENTS;
        }

        if (ms_permissionManager)
        {
            // period separated path from the outermost command to this node
            String_t path;
            const CommandParser *cmd = this;
            while (cmd && cmd->m_parent)
            {
                if (path.empty())
                    path = cmd->getCmd();
                else
                    path = cmd->getCmd() + static_cast<Unicode::unicode_char_t>('.') + path;
                cmd = cmd->m_parent;
            }
            if (!ms_permissionManager->isCommandAllowed(userId, path))
            {
                result += getErrorMessage(getCmd(), ERR_PERMISSION_DENIED);
                return ERR_PERMISSION_DENIED;
            }
        }

        StringVector_t passArgv;
        passArgv.reserve(argv.size() - tokenNum + 1);
        passArgv.push_back(m_cmd);
        for (size_t i = tokenNum; i < argv.size(); ++i)
            passArgv.push_back(argv[i]);

        CommandParser *handler = m_delegate ? m_delegate : this;
        if (handler->performParsing(userId, passArgv, originalCommand, result, this))
            return ERR_SUCCESS;
        return ERR_NO_HANDLER;
    }

    // no more tokens: use the default sub-command, or list the sub-commands
    if (tokenNum >= argv.size())
    {
        for (CommandParserSet_t::iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
        {
            if ((*it)->isDefault())
            {
                CommandParser &cmd = **it;
                StringVector_t vect = argv;
                vect.push_back(cmd.m_cmd);
                return cmd.parse(userId, vect, tokenNum + 1, originalCommand, result);
            }
        }
        result += getErrorMessage(constructFullPath(), ERR_NO_SUBCOMMAND_SPECIFIED);
        showHelp(result);
        return ERR_SUCCESS;
    }

    // descend by abbreviation
    const String_t &cur_cmd = argv[tokenNum];
    CommandParserSet_t::iterator find_iter = std::find_if(m_subCommands->begin(), m_subCommands->end(), EqualsAbbrevNoCase(cur_cmd));
    if (find_iter == m_subCommands->end())
    {
        const ErrorType etype = m_parent ? ERR_SUBCMD_NOT_FOUND : ERR_CMD_NOT_FOUND;
        result += getErrorMessage(constructFullPath(argv[tokenNum]), etype);
        return etype;
    }
    CommandParser &cmd = **find_iter;
    return cmd.parse(userId, argv, tokenNum + 1, originalCommand, result);
}

bool CommandParser::tabCompleteToken(const String_t &str, size_t tokenPos, StringVector_t &results, size_t &tokenStart, size_t &tokenEnd)
{
    StringVector_t v;
    size_t whichToken;
    Unicode::tokenize(str, v, tokenPos, whichToken, tokenStart, tokenEnd);

    // the cursor is behind a space: complete an empty token.  The chat strategy passes (caret + 1) for the line without its '/', so the index can be past the end of the string
    // (the image then reads the stale bytes behind the string's terminator; a read past the end is a failed bounds check in the Debug library): such a cursor is not behind a space
    if (whichToken == (v.size() - 1) && tokenPos > 0 && tokenPos - 1 < str.size() && str[tokenPos - 1] == ' ')
    {
        v.push_back(String_t());
        ++whichToken;
        tokenStart = tokenPos;
        tokenEnd = tokenPos;
    }
    return tabCompleteToken(v, 0, whichToken, results);
}

bool CommandParser::tabCompleteToken(const StringVector_t &argv, size_t tokenNum, size_t whichToken, StringVector_t &results)
{
    if (tokenNum > whichToken)
        return true;

    const String_t empty;
    const String_t &cur_cmd = argv.empty() ? empty : argv[tokenNum];

    if (whichToken == tokenNum)
    {
        for (CommandParserSet_t::const_iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
        {
            const CommandParser &sub_cmd = **it;
            if (sub_cmd.isAbbrev(cur_cmd))
                results.push_back(sub_cmd.m_cmd);
        }
        return true;
    }

    CommandParserSet_t::iterator find_iter = std::find_if(m_subCommands->begin(), m_subCommands->end(), EqualsAbbrevNoCase(cur_cmd));
    if (find_iter == m_subCommands->end())
        return true;
    CommandParser &cmd = **find_iter;
    return cmd.tabCompleteToken(argv, tokenNum + 1, whichToken, results);
}

void CommandParser::showHelp(String_t &result) const
{
    if (m_subCommands->empty())
    {
        result += Unicode::narrowToWide("Usage: ");
        result += m_cmd;
        result.append(1, static_cast<Unicode::unicode_char_t>(' '));
        result += m_args;
        result += Unicode::narrowToWide("   : ");
        result += m_help;
        result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
    }
    else
    {
        result += Unicode::narrowToWide(s_colsCommands);
        if (m_parent)
        {
            result += m_cmd;
            result += Unicode::narrowToWide("\\@03");
            result += m_args;
            result += Unicode::narrowToWide("\\@06");
            result += m_help;
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
        }
        for (CommandParserSet_t::const_iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
        {
            const CommandParser &sub_cmd = **it;
            result.append(2, static_cast<Unicode::unicode_char_t>(' '));
            result += sub_cmd.m_cmd;
            result += Unicode::narrowToWide("\\@03");
            result += sub_cmd.m_args;
            result += Unicode::narrowToWide("\\@06");
            result += sub_cmd.m_help;
            result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
        }
    }
}

bool CommandParser::performParsing(const NetworkId &, const StringVector_t &, const String_t &, String_t &result, const CommandParser *)
{
    if (!result.empty() && result[result.size() - 1] != '\n')
        result.append(1, static_cast<Unicode::unicode_char_t>('\n'));
    result += getErrorMessage(constructFullPath(), ERR_NO_PARSER_IMPLEMENTED);
    return true;
}

// an existing node of the same name is deleted and replaced
CommandParser *CommandParser::addSubCommand(CommandParser *node)
{
    for (CommandParserSet_t::iterator it = m_subCommands->begin(); it != m_subCommands->end(); ++it)
    {
        if ((*it)->getCmd() == node->m_cmd)
        {
            delete *it;
            m_subCommands->erase(it);
            break;
        }
    }
    m_subCommands->insert(node);
    node->m_parent = this;
    return node;
}

// the set is searched with its comparator, so the node is found by name; it is erased but not deleted
bool CommandParser::removeParser(CommandParser *parser)
{
    CommandParserSet_t::iterator it = m_subCommands->find(parser);
    if (it == m_subCommands->end())
        return false;
    m_subCommands->erase(it);
    return true;
}

const CommandParser::String_t &CommandParser::getErrorMessage(ErrorType code) const
{
    ErrorMsgMap_t::const_iterator it = ms_errorMsgMap->find(static_cast<int>(code));
    if (it == ms_errorMsgMap->end())
        return *ms_ERR_NO_ERROR_MSG_MSG;
    return it->second;
}

CommandParser::String_t CommandParser::getErrorMessage(const String_t &prefix, ErrorType code) const
{
    return prefix + Unicode::narrowToWide(": ") + getErrorMessage(code);
}

CommandParser::String_t CommandParser::getFullErrorMessage(ErrorType code) const
{
    return getErrorMessage(constructFullPath(), code);
}

CommandParser::String_t CommandParser::getNotEnoughArgumentsMessage() const
{
    return (constructFullPath() + Unicode::narrowToWide(": ") + getErrorMessage(ERR_NOT_ENOUGH_ARGUMENTS) + Unicode::narrowToWide("\nUsage:  ") + m_cmd)
               .append(1, static_cast<Unicode::unicode_char_t>(' ')) + m_args;
}

// the table ends with an empty command string
void CommandParser::createDelegateCommands(const CmdInfo cmds[])
{
    for (int i = 0;; ++i)
    {
        const CmdInfo &info = cmds[i];
        if (*info.m_cmd == 0)
            break;
        addSubCommand(new CommandParser(info, this));
    }
}

bool CommandParser::isAbbrev(const String_t &str, const String_t &wholeWord)
{
    const size_t lenStr = str.size();
    const size_t lenWhole = wholeWord.size();
    if (lenStr > lenWhole)
        return false;
    if (str.empty())
        return true;
    for (size_t i = 0; i < lenStr; ++i)
        if (lowerChar(str[i]) != lowerChar(wholeWord[i]))
            return false;
    return true;
}

bool CommandParser::isAbbrev(const String_t &str, const char *wholeWord)
{
    return isAbbrev(str, Unicode::narrowToWide(wholeWord));
}

bool CommandParser::isCommand(const String_t &str, const char *cmd)
{
    return str == Unicode::narrowToWide(cmd);
}

void CommandParser::reconstructString(const StringVector_t &args, size_t startToken, size_t endToken, bool quote, Unicode::String &result)
{
    endToken = std::min(endToken, args.size());
    result.clear();
    for (size_t i = startToken; i < endToken; ++i)
    {
        if (i != startToken)
            result.append(1, static_cast<Unicode::unicode_char_t>(' '));
        const Unicode::String &str = args[i];
        if (quote && str.find(static_cast<Unicode::unicode_char_t>('"')) != Unicode::String::npos)
        {
            result.append(1, static_cast<Unicode::unicode_char_t>('"'));
            result += str;
            result.append(1, static_cast<Unicode::unicode_char_t>('"'));
        }
        else
            result += str;
    }
}

CommandParser::String_t CommandParser::constructFullPath(const String_t &subCmd) const
{
    String_t p(constructFullPath());
    if (!subCmd.empty())
    {
        if (!p.empty())
            p.append(1, static_cast<Unicode::unicode_char_t>(' '));
        p += subCmd;
    }
    return p;
}

CommandParser::String_t CommandParser::constructFullPath() const
{
    String_t p;
    if (m_parent)
        p = m_parent->constructFullPath();
    if (!p.empty())
        p.append(1, static_cast<Unicode::unicode_char_t>(' '));
    p += m_cmd;
    return p;
}
