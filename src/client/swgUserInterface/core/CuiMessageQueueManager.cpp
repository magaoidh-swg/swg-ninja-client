// CuiMessageQueueManager.cpp -- see CuiMessageQueueManager.h.
#include "CuiMessageQueueManager.h"

#include "Object.h"
#include "CuiDragInfo.h"
#include "Fatal.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "StringId.h"
#include "SwgCuiCoreHost.h"
#include "UIActionListener.h"
#include "UIBaseObject.h"
#include "UIManager.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

namespace
{
    // the listener class of the original: "<CuiMessageQueueManager.cpp>::ActionListener"
    class ActionListener : public UIActionListener
    {
    public:
        virtual bool performActionForObject(const UIBaseObject &object) { return CuiMessageQueueManager::performActionForObject(object); }
        virtual bool constructTooltipForObject(const UIBaseObject &object, UIString &tooltip) { return CuiMessageQueueManager::constructTooltipForObject(object, tooltip); }
    };

    ActionListener s_actionListener;

    InputMap *gameInputMap()
    {
        const SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
        if (!services.getGameInputMap)
        {
            SwgCuiCoreHost::reportUnimplemented("CuiMessageQueueManager: Game::getGameInputMap (hook not installed)");
            return nullptr;
        }
        return services.getGameInputMap();
    }
}

CuiMessageQueueManager::CommandParserRequestTransceiver &CuiMessageQueueManager::getCommandParserRequestTransceiver()
{
    static CommandParserRequestTransceiver s_transceiver;
    return s_transceiver;
}

bool CuiMessageQueueManager::executeCommandByName(const std::string &commandName)
{
    InputMap *const inputMap = gameInputMap();
    if (!inputMap)
        return false;
    if (inputMap->executeCommandByName(commandName.c_str()))
        return true;
    Warning("CuiMessageQueueManager failed to execute command by name: '%s'", commandName.c_str());
    return false;
}

bool CuiMessageQueueManager::executeCommandByString(const std::string &commands, bool convertPlus)
{
    static std::string s_command;                                           // a function static, guarded by bit 0
    s_command = commands;
    if (convertPlus)
    {
        // while (!empty && (pos = find('+')) != end && pos != -1) s_command[pos] = ' '
        for (std::string::size_type pos = s_command.find('+'); pos != std::string::npos; pos = s_command.find('+', pos))
            s_command[pos] = ' ';
    }
    std::pair<const std::string, bool> request(s_command, false);          // local_24 (the copy) + local_18 = 0
    getCommandParserRequestTransceiver().emitMessage(request);
    return true;
}

bool CuiMessageQueueManager::performActionForObject(const UIBaseObject &object)
{
    std::string text;
    if (object.GetPropertyNarrow(CuiDragInfo::Properties::CommandName, text))      // "CmdName"
        return executeCommandByName(text);
    if (object.GetPropertyNarrow(CuiDragInfo::Properties::CommandString, text))    // "CmdStr"
        return executeCommandByString(text, true);
    return false;
}

bool CuiMessageQueueManager::constructTooltipForObject(const UIBaseObject &object, UIString &tooltip)
{
    if (!object.HasProperty(UIWidget::PropertyName::DragType))
        return false;
    const CuiDragInfo dragInfo(object);
    if (dragInfo.type != CuiDragInfoTypes::CDIT_command && dragInfo.type != CuiDragInfoTypes::CDIT_macro)
        return false;

    if (!dragInfo.cmd.empty())
    {
        if (dragInfo.type == CuiDragInfoTypes::CDIT_command)
        {
            // CuiKeymap::getCommandName: StringId("cmd_ui_n", lower(command)).localize; the table keys are lower case
            // the swgUserInterface core library cannot link controls, so the lower-casing is applied here
            const StringId commandName("cmd_ui_n", Unicode::toLower(dragInfo.cmd));
            tooltip += commandName.localize();
        }
        else
        {
            static const UIString s_macroPrefix = Unicode::narrowToWide("Macro: ");
            tooltip += s_macroPrefix + dragInfo.name;
        }
        if (InputMap *const inputMap = gameInputMap())
        {
            Unicode::String binding;
            bool bound = false;
            const SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
            if (services.getInputMapKeyBinding)
                bound = services.getInputMapKeyBinding(*inputMap, dragInfo.cmd, binding);
            else
                SwgCuiCoreHost::reportUnimplemented("CuiMessageQueueManager::constructTooltipForObject: the key binding query (hook not installed)");
            if (!bound)
                Warning("No such input map command: '%s'", dragInfo.cmd.c_str());
            else if (!binding.empty())
            {
                tooltip += static_cast<UIChar>(' ');
                tooltip += static_cast<UIChar>('(');
                tooltip += binding;
                tooltip += static_cast<UIChar>(')');
            }
        }
        return true;
    }

    if (!dragInfo.str.empty())
    {
        static std::string s_text;
        s_text = dragInfo.str;
        for (std::string::size_type pos = s_text.find('+'); pos != std::string::npos; pos = s_text.find('+', pos))
            s_text[pos] = ' ';
        tooltip += Unicode::narrowToWide(s_text);
        return true;
    }
    return false;
}

bool CuiMessageQueueManager::findInputMapCommandText(const std::string &commandName, std::string &text, bool warn)
{
    InputMap *const inputMap = gameInputMap();
    if (!inputMap)
        return false;
    const InputMap::Command *const command = inputMap->findCommandByName(commandName.c_str());
    if (!command)
        return false;
    if (!command->pressEvent.str.empty())                                  // Command +0x24 / +0x28
    {
        text = command->pressEvent.str;
        return true;
    }
    if (warn)
        Warning("SwgCuiCommandBrowser imap command [%s] has no string", commandName.c_str());
    return false;
}

void CuiMessageQueueManager::processMessageQueue(MessageQueue &queue)
{
    for (int index = 0; index < queue.getNumberOfMessages(); ++index)
    {
        int message = 0;
        float value = 0.0f;
        MessageQueue::Data *data = nullptr;
        queue.getMessage(index, &message, &value, &data);
        if (message != cs_clientCommandParser)
            continue;
        const MessageQueueDataTemplateString *const command = dynamic_cast<const MessageQueueDataTemplateString *>(data);
        if (!data || !command)
        {
            Warning("Bad string");
            continue;
        }
        if (!executeCommandByString(command->value, true))
            Warning("CM_clientCommandParser failed for command '%s'", command->value.c_str());
        queue.clearMessageData(index);
        queue.clearMessage(index);
        delete data;                                                        // vtable slot 0 (deleting destructor)
    }
}

void CuiMessageQueueManager::install()
{
    UIManager::gUIManager().SetActionListener(&s_actionListener);
}

void CuiMessageQueueManager::remove()
{
    UIManager::gUIManager().SetActionListener(nullptr);
}

void CuiMessageQueueManager::update()
{
    const SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
    MessageQueue *const queue = services.getGameMessageQueue ? services.getGameMessageQueue() : nullptr;
    if (!services.getGameMessageQueue)
        SwgCuiCoreHost::reportUnimplemented("CuiMessageQueueManager::update: Game (the ground scene's message queue, hook not installed)");
    if (queue)
        processMessageQueue(*queue);
}

UIActionListener *CuiMessageQueueManager::getActionListener() { return &s_actionListener; }
