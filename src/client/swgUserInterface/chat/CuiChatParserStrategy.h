// CuiChatParserStrategy.h -- the object a chat box / console line is handed to: "/command ..." goes to the command parsers in turn, everything else (and a
// command nobody knows as a chat room send) to the chat line parser CuiChatParser.
//
// Command resolution (the original calls the parsers at +0xc, +4, +8, in that order):
//   a typed "/word ..." line is handed to the COMMANDS parser (+0xc: every row of the command table, "t" = tell, "sit", "target" ...) first, then to the DEFAULT parser (+4:
//   help, who, alias ... and the user aliases), then to the SOCIALS parser (+8: "tmi", "hug" ...).  Each parser takes the first of its nodes, in the code unit order of the
//   node names, whose name starts with the typed word (ASCII case-insensitive: CommandParser::isAbbrev); the first parser that does not answer "command not found" (error
//   type 4) ends the search with the answer it gave.  Only when all three do not know the word, the chat rooms and then the chat line parser (chat types,
//   moods, languages) get the line.  The tab completion asks the same three parsers in the same order and collects the matches of all of them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATPARSERSTRATEGY_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATPARSERSTRATEGY_H

#include "SwgCuiCommandParserDefault.h"

#include <functional>
#include <string>

class CuiChatParserStrategy : public SwgCuiCommandParserDefault::Strategy
{
public:
    struct Host
    {
        // the first word of the line is an emoticon / social verb ("hug target"): handles it and returns true
        std::function<bool(const Unicode::String &line, Unicode::String &result)> trySocial;
        // "/roomname text": sends text to the chat room the name resolves to; false when there is no such room
        std::function<bool(const Unicode::String &line, Unicode::String &result)> sendToChatRoom;
        // CuiChatRoomManager::sendPrelocalizedChat: a line in the chat window (onCommand prints a non-empty parse result with it)
        std::function<void(const Unicode::String &text)> sendPrelocalizedChat;
    };
    static Host &host();
    static void resetHost();

    // The strategy owns all three parsers (the original creates the socials and the commands parser itself; here the callers hand them in).  The order
    // in which they answer is fixed by parse(): commandsParser, defaultParser, socialsParser (see the top of the file).
    CuiChatParserStrategy(CommandParser *defaultParser, CommandParser *socialsParser, CommandParser *commandsParser);
    virtual ~CuiChatParserStrategy();

    virtual bool parse(const Unicode::String &line, Unicode::String &result);
    // completes the token at `tokenPos` of a "/command" line; false: nobody could complete it
    bool tabCompleteToken(const Unicode::String &line, size_t tokenPos, CommandParser::StringVector_t &results, size_t &tokenStart, size_t &tokenEnd);

    // the console's command request (CuiConsoleHelper::Messages::ParserRequest: +0 the typed text, +0xc the "handled" flag)
    struct CommandRequest
    {
        CommandRequest() : handled(false) {}
        std::string command;
        bool handled;
    };
    void onCommand(CommandRequest &request);

    void setChatRoomId(unsigned int id) { m_chatRoomId = id; }
    void setUseChatRoom(bool b) { m_useChatRoom = b; }
    unsigned int getChatRoomId() const { return m_chatRoomId; }
    bool getUseChatRoom() const { return m_useChatRoom; }

private:
    CuiChatParserStrategy(const CuiChatParserStrategy &);
    CuiChatParserStrategy &operator=(const CuiChatParserStrategy &);

    CommandParser *m_defaultParser;     // +04 (second to answer)
    CommandParser *m_socialsParser;     // +08 (last to answer)
    CommandParser *m_commandsParser;    // +0c (first to answer)
    unsigned int m_chatRoomId;          // +10
    bool m_useChatRoom;                 // +14
};

#endif
