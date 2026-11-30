// CuiChatFormatter.h -- turns a received spatial chat record into the line shown in the chat window: "username [verb,mood]>target: text" (brief),
// Diku ("Jake says happily, 'Hello.'") and prose ("'Hello.', Jake says happily, 'My name is Jake.'") styles, and the ship communications line.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATFORMATTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATFORMATTER_H

#include "CuiChatTypes.h"
#include "Unicode.h"

#include <cstddef>

class CuiChatFormatter
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void formatDiku(const MessageQueueSpatialChat &spatialChat, Unicode::String &str);
    static void formatRaw(const MessageQueueSpatialChat &spatialChat, Unicode::String &str);
    static void formatProse(const MessageQueueSpatialChat &spatialChat, Unicode::String &str);
    static void formatSpaceComm(const MessageQueueSpatialChat &spatialChat, Unicode::String &str);

    enum TextPosition
    {
        TP_First = 0,
        TP_Last = 1
    };
    static void formatStandard(const MessageQueueSpatialChat &spatialChat, Unicode::String &str, TextPosition position, bool randomMoodPhrase);   // private in the original

    // file-local helpers of formatProse, exposed for the tests
    static size_t countOccurances(const Unicode::String &str, Unicode::unicode_char_t c);
    static unsigned int countNestedDepth(const Unicode::String &str, Unicode::unicode_char_t open, Unicode::unicode_char_t close);

    // test support: the colour constants and the default preposition
    static const Unicode::String &getGreen();
    static const Unicode::String &getWhite();
    static const Unicode::String &getYellow();
    static const Unicode::String &getMessageSeparator();
    static const Unicode::String &getDefaultPreposition();
};

#endif
