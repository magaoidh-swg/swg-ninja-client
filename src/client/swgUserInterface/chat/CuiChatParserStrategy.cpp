// CuiChatParserStrategy.cpp -- see CuiChatParserStrategy.h.
#include "CuiChatParserStrategy.h"

#include "CuiChatExternals.h"
#include "CuiChatParser.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "UnicodeUtils.h"

namespace
{
    CuiChatParserStrategy::Host s_host;
}

CuiChatParserStrategy::Host &CuiChatParserStrategy::host() { return s_host; }
void CuiChatParserStrategy::resetHost() { s_host = Host(); }

CuiChatParserStrategy::CuiChatParserStrategy(CommandParser *defaultParser, CommandParser *socialsParser, CommandParser *commandsParser)
: m_defaultParser(defaultParser), m_socialsParser(socialsParser), m_commandsParser(commandsParser), m_chatRoomId(0), m_useChatRoom(false)
{
}

CuiChatParserStrategy::~CuiChatParserStrategy()
{
    delete m_commandsParser;
    m_commandsParser = nullptr;
    delete m_socialsParser;
    m_socialsParser = nullptr;
    delete m_defaultParser;
    m_defaultParser = nullptr;
}

bool CuiChatParserStrategy::parse(const Unicode::String &line, Unicode::String &result)
{
    if (line.empty())
    {
        result = Unicode::narrowToWide("Empty command string.");
        return false;
    }

    if (host().trySocial)
    {
        if (host().trySocial(line, result))
            return true;
    }
    else
        CuiChatExternals::unimplemented("CuiChatParserStrategy::parse: the socials / emoticon verb parser is not bound");

    if (line[0] == CuiChatParser::getCmdChar())
    {
        const Unicode::String command = line.substr(1);
        // the three parse calls load their parser from +0xc, +4 and +8 of the strategy in this order -- the commands from the
        // command table first, then the default parser (built-ins, aliases), the socials last.  (With the socials ahead of the commands, "/t" would run the social
        // "tmi" instead of the table's "t" = tell.)
        CommandParser *const parsers[3] = { m_commandsParser, m_defaultParser, m_socialsParser };
        for (int i = 0; i < 3; ++i)
        {
            if (!parsers[i])
                continue;
            if (parsers[i]->parse(NetworkId::cms_invalid, command, result) != CommandParser::ERR_CMD_NOT_FOUND)
                return true;
            result.clear();
        }
        if (host().sendToChatRoom)
        {
            if (host().sendToChatRoom(command, result))
                return true;
        }
        else
            CuiChatExternals::unimplemented("CuiChatParserStrategy::parse: chat room send");
    }

    result.clear();
    CuiChatParser::parse(line, result, m_chatRoomId, m_useChatRoom);            // its answer is not used
    return true;                                                                // true on every path but the empty line
}

bool CuiChatParserStrategy::tabCompleteToken(const Unicode::String &line, size_t tokenPos, CommandParser::StringVector_t &results, size_t &tokenStart, size_t &tokenEnd)
{
    if (line.empty())
        return false;
    if (line[0] != CuiChatParser::getCmdChar())
        return true;
    const Unicode::String command = line.substr(1);
    const size_t pos = tokenPos + 1;
    bool completed[3] = { false, false, false };
    // the parsers at +0xc, +4, +8 of the strategy -- the same order as parse(); all three are asked, their matches are appended in this order
    CommandParser *const parsers[3] = { m_commandsParser, m_defaultParser, m_socialsParser };
    for (int i = 0; i < 3; ++i)
        completed[i] = parsers[i] && parsers[i]->tabCompleteToken(command, pos, results, tokenStart, tokenEnd);
    if (!completed[0] && !completed[1] && !completed[2])
    {
        results.clear();
        return false;
    }
    ++tokenStart;
    ++tokenEnd;
    return true;
}

void CuiChatParserStrategy::onCommand(CommandRequest &request)
{
    Unicode::String result;
    if (!parse(Unicode::narrowToWide(request.command), result))
        Warning("CuiChatParserStrategy::onCommandParserRequest failed for '%s'. Result: '%s'", request.command.c_str(), Unicode::wideToNarrow(result).c_str());
    else
        request.handled = true;
    // on both paths a non-empty result goes to the chat window
    if (!result.empty())
    {
        if (host().sendPrelocalizedChat)
            host().sendPrelocalizedChat(result);
        else
            CuiChatExternals::unimplemented("CuiChatParserStrategy::onCommand: CuiChatRoomManager::sendPrelocalizedChat: the parse result is not shown");
    }
}
