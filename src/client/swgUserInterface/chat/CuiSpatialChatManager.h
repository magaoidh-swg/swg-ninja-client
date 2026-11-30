// CuiSpatialChatManager.h -- spatial chat in the client: loads the localized chat type names (string table "chat_types"), turns a received
// MessageQueueSpatialChat into a chat window line and a chat bubble, and sends typed chat to the server as the "spatialChatInternal" command.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUISPATIALCHATMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUISPATIALCHATMANAGER_H

#include "CuiChatTypes.h"
#include "Message.h"
#include "Unicode.h"

#include <cstdint>
#include <vector>

class CuiSpatialChatManager
{
public:
    struct Messages
    {
        static const char *const CHAT_RECEIVED;                            // "CuiSpatialChatManager::Messages::CHAT_RECEIVED"
        typedef MessageDispatch::Message<Unicode::String> ChatReceived;    // vtable, value at +8
    };

    typedef std::vector<Unicode::String> StringVector;

    static void install();
    static void remove();
    static bool isInstalled();

    static void processMessage(const MessageQueueSpatialChat &spatialChat, bool chatBoxOk = true, bool chatBubbleOk = true);

    // the original takes the target as a CachedNetworkId
    static void sendMessage(int64_t targetId, uint32_t chatType, uint32_t mood, const Unicode::String &str, bool isPrivate, bool skipSource, uint32_t language);

    static Unicode::String getChatVerbPhrase(uint32_t chatType);
    static uint32_t findChatTypeByLocalizedAbbrev(const Unicode::String &abbrev);
    static void getLocalizedChatTypeNames(StringVector &sv);

    static uint32_t getSpatialChatInternalCommandHash();
    static size_t getLocalizedChatTypeCount();
    static size_t getVerbCount();
};

#endif
