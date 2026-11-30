// CuiInstantMessageManager.h -- tells: /tell, /reply, /retell, /ttell, the answers of the chat server and the "away from keyboard" auto response.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUIINSTANTMESSAGEMANAGER_H
#define SWG_CLIENT_CUIGAME_CHAT_CUIINSTANTMESSAGEMANAGER_H

#include "GameMessageTypes.h"
#include "Unicode.h"

#include <cstddef>
#include <string>
#include <vector>

namespace MessageDispatch { class Receiver; }

// one tell as remembered by LastMessage::incoming / outgoing (0x30 bytes in the original: a ChatAvatarId of three STLport strings and the message);
// implicit constructor, implicit destructor
class CuiInstantMessageManagerElement
{
public:
    ChatAvatarId avatarId;
    Unicode::String message;
};

class CuiInstantMessageManager
{
public:
    typedef CuiInstantMessageManagerElement MessageElement;

    struct Messages
    {
        struct MessageReceived { typedef MessageElement Payload; };       // Transceiver, emitted
        struct MessageFailed { typedef Unicode::String Payload; };        // Transceiver, emitted
    };

    // the result codes of ChatOnSendInstantMessage the Listener tells apart
    enum ChatResult
    {
        CR_success = 0,
        CR_destAvatarDoesntExist = 4,       // im_recipient_offline_prose
        CR_ignored = 9,                     // im_recipient_ignored_prose
        CR_noPrivileges = 0x10              // im_failed_insufficient_privs_prose
    };

    static const float cs_expireTimeLimit;  // MessageInfo expire offset 60000.0

    // the command names (wide strings built by the static initialisers; no function of the 2005 build reads them: the chat parser and the
    // command table use the literals "tell" / "ttell" / "send" / "retell" / "reply" themselves)
    static const Unicode::String ms_cmdTell;
    static const Unicode::String ms_cmdTargetedTell;
    static const Unicode::String ms_cmdSend;
    static const Unicode::String ms_cmdRetell;
    static const Unicode::String ms_cmdReply;

    static void install();
    static void remove();
    static bool isInstalled();

    static bool sendMessageToCharacter(const std::string &targetName, const Unicode::String &message, const Unicode::String &outOfBand, bool isReply = false);
    static void sendMessageToCharacter(const ChatAvatarId &avatarId, const Unicode::String &message, const Unicode::String &outOfBand, bool isReply = false);

    static void receiveMessage(const ChatAvatarId &avatarId, const Unicode::String &message);

    static bool tell(const Unicode::String &str, Unicode::String &result);
    static bool reply(const Unicode::String &str, Unicode::String &result);
    static bool retell(const Unicode::String &str, Unicode::String &result);
    static bool targetedTell(const Unicode::String &str, Unicode::String &result);

    static const ChatAvatarId &getLastChatId();

    // ---- test support -------------------------------------------------------------------------------------------------------------------------------
    static MessageDispatch::Receiver *getReceiver();                      // the Listener
    static size_t getMessageInfoCountForTest();                           // size of the map
    static bool hasMessageInfoForTest(unsigned int sequenceId);
    static unsigned int getLastSequenceIdForTest();
    static const MessageElement &getIncomingForTest();                    // LastMessage::incoming
    static const MessageElement &getOutgoingForTest();                    // LastMessage::outgoing
    struct MessageInfoForTest { unsigned int sequenceId; ChatAvatarId avatarId; float expireTime; Unicode::String message; bool wasReply; };
    static std::vector<MessageInfoForTest> getMessageInfosForTest();      // the map at in key order
    static void resetForTest();                                           // the state of the image at startup (static initialisers run, nothing installed)
};

#endif
