// CuiSystemMessageManager.h -- receives the server's ChatSystemMessage, expands its prose packages and broadcasts the result.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUISYSTEMMESSAGEMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUISYSTEMMESSAGEMANAGER_H

#include "Unicode.h"

#include <cstdint>

namespace MessageDispatch { class Receiver; }
class ChatSystemMessage;

// CuiSystemMessageManagerData
class CuiSystemMessageManagerData
{
public:
    // kept in sync with ChatSystemMessage::Flags
    enum Flags
    {
        F_personal = 0x00,
        F_broadcast = 0x01,
        F_chatBoxOnly = 0x02,
        F_quest = 0x04
    };

    uint32_t flags;
    Unicode::String msg;
    Unicode::String oob;
    Unicode::String translated;

    CuiSystemMessageManagerData(uint32_t flags_, const Unicode::String &msg_, const Unicode::String &oob_);
};

class CuiSystemMessageManager
{
public:
    typedef CuiSystemMessageManagerData Data;

    struct Messages
    {
        struct Received
        {
            typedef Data Payload;
        };
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver *getReceiver();                                        // the Listener, for tests

    static void receiveSystemMessage(const ChatSystemMessage &msg);
    static void sendFakeSystemMessage(const Unicode::String &msg, bool chatBoxOnly = false);
};

#endif
