// SwgCuiChatMessages.h -- the three text messages every chat window listens to: their tags and their senders.
//
// The SwgCuiChatWindow constructor connects, for EVERY window, an OwnedTransceiver<std::basic_string<unsigned short> const &, Tag> of each of these types (RTTI of the
// transceivers "UChatStartInput@Messages@Game", "UDebugPrintUi@Messages@Game", "UWhoStatusMessage@Messages@PlayerObject").
// The original declares the tags as nested types of Game and PlayerObject; as for the community messages (SwgCuiCommunityMessages) the
// tags here live next to their receiver, because Game and PlayerObject are below the user interface.
//
//   ChatStartInput   Game::Messages::ChatStartInput.  Senders: SwgCuiHudAction::performAction and the routes startChat (""),
//                    startChatCommand ("/"), startChatTell ("/tell "), startChatGroup ("/GroupChat ") and startChatReply ("/tell <last sender> ").
//                    Every window's receiver shows its command line with the text (SwgCuiChatWindowMediator::startChatWithText).
//   DebugPrintUi     Game::Messages::DebugPrintUi, emitted with a wide text or with a narrow text that is widened first.
//                    Senders: the command parser's result line (CuiChatParserStrategy), the CSR / debug
//                    command functions, the chat log manager, the customer service listeners and 15 other callers.  Every window's receiver
//                    appends the text to its current tab (SwgCuiChatWindow::appendTextToCurrentTab).
//   WhoStatusMessage PlayerObject::Messages::WhoStatusMessage, emitted by an out of line function and, inlined, by PlayerObject's
//                    match making bits callback.  Every window's receiver colours the text as a system message and appends it to its current tab.
// Each sender is a Transceiver::emitMessage on a process-wide static transceiver.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SWGCUICHATMESSAGES_H

#include "Transceiver.h"
#include "Unicode.h"

namespace SwgCuiChatMessages
{
    struct ChatStartInput { typedef Unicode::String Payload; };           // Game::Messages::ChatStartInput
    struct DebugPrintUi { typedef Unicode::String Payload; };             // Game::Messages::DebugPrintUi
    struct WhoStatusMessage { typedef Unicode::String Payload; };         // PlayerObject::Messages::WhoStatusMessage

    typedef MessageDispatch::Transceiver<const Unicode::String &, ChatStartInput> ChatStartInputTransceiver;
    typedef MessageDispatch::Transceiver<const Unicode::String &, DebugPrintUi> DebugPrintUiTransceiver;
    typedef MessageDispatch::Transceiver<const Unicode::String &, WhoStatusMessage> WhoStatusMessageTransceiver;

    void emitChatStartInput(const Unicode::String &text);
    void emitDebugPrintUi(const Unicode::String &text);
    void emitDebugPrintUi(const char *narrowText);                        // the text widened first
    void emitWhoStatusMessage(const Unicode::String &text);
}

#endif
