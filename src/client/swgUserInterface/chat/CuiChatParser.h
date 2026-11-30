// CuiChatParser.h -- interprets a line typed into the chat box: an optional language ("/wookiee ..."), a chat type or mood ("/shout", "/angry"), a target
// (">name"), and sends the text as spatial chat (or to the current chat room).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATPARSER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATPARSER_H

#include "Unicode.h"

#include <cstdint>

class CuiChatParser
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    // false: the line was rejected and `result` holds the message; true: the line was handled.
    static bool parse(const Unicode::String &cmd, Unicode::String &result, uint32_t chatRoomId, bool useChatRoom);

    static Unicode::unicode_char_t getCmdChar() { return '/'; }
    static uint32_t getEmoteChatType();

    // file local in the original, exposed for the tests: the social id of the emoticon found in the text, 0 for none
    static uint32_t findEmoticonInfo(const Unicode::String &text);
    static size_t getEmoticonCount();
};

#endif
