// CuiMessageQueueManager.h -- executes the commands the UI and the controller message queue name: by input map command name, or as a command line handed to the command
// parser; and the UIManager's action listener (a pressed button that carries a "CmdName" / "CmdStr" property runs its command, drag icons get their tooltip).
//
// executeCommandByString does not parse anything itself: it emits the request on the process-wide Transceiver
// MessageDispatch::Transceiver<std::pair<const std::string, bool> &, CuiMessageQueueManager::Messages::CommandParserRequest> (constructed); the
// chat command parser (CuiChatParserStrategy::onCommandParserRequest) is its receiver in the original.  Until the application connects a receiver the request is
// not handled (the function still answers true, as the original does).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_CUIMESSAGEQUEUEMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_CUIMESSAGEQUEUEMANAGER_H

#include "MessageQueue.h"
#include "Transceiver.h"
#include "UIString.h"

#include <string>
#include <utility>

class UIActionListener;
class UIBaseObject;

namespace CuiMessageQueueManager
{
    struct Messages
    {
        // payload: the command line and a "handled" flag the receiver sets (std::pair<const std::string, bool> &, type)
        struct CommandParserRequest { typedef std::pair<const std::string, bool> &Payload; };
    };
    typedef MessageDispatch::Transceiver<Messages::CommandParserRequest::Payload, Messages::CommandParserRequest> CommandParserRequestTransceiver;
    CommandParserRequestTransceiver &getCommandParserRequestTransceiver();

    // the controller message the input map enqueues for a command that carries a string (InputMap::Command::EventData::execute): CM_clientCommandParser (0x144)
    // with a MessageQueueDataTemplateString (vtable; +4 the text, InputMap_Command.h)
    const int cs_clientCommandParser = 0x144;

    // runs the game input map's command `name`; false (with a Warning "CuiMessageQueueManager failed to execute command by name: '%s'") when there is no input
    // map or the command is not in it
    bool executeCommandByName(const std::string &commandName);
    // stores the command line in a function static (the "+" signs become spaces when `convertPlus`), emits CommandParserRequest{command, false}; true
    bool executeCommandByString(const std::string &commands, bool convertPlus);
    // the action listener: the object's "CmdName" runs executeCommandByName, else its "CmdStr" runs executeCommandByString(text, true); false for neither
    bool performActionForObject(const UIBaseObject &object);
    // the action listener: the tooltip text of a dragged command / macro icon: the command's localized name ("cmd_ui_n:<name>") or "Macro: <name>", followed by the
    // key binding " (<binding>)" when the input map binds the command; else the "CmdStr" text with its "+" turned into spaces; false when the object carries no drag type
    bool constructTooltipForObject(const UIBaseObject &object, UIString &tooltip);
    // the press event text of the input map command; false without an input map / such a command / a text (warning "SwgCuiCommandBrowser imap command [%s] has no string" when `warn`)
    bool findInputMapCommandText(const std::string &commandName, std::string &text, bool warn);
    // every CM_clientCommandParser message of the queue runs through executeCommandByString(text, true) (Warning "CM_clientCommandParser failed for command '%s'")
    // its data and slot are cleared and the data deleted; a missing text is Warning "Bad string"
    void processMessageQueue(MessageQueue &queue);

    void install();                     // UIManager::SetActionListener(the listener)
    void remove();                      // UIManager::SetActionListener(null)
    void update();                      // the message queue of the ground scene's current camera (Game) is pumped
    UIActionListener *getActionListener();
}

#endif
