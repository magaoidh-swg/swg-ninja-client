// CuiControlsMenuBindEntry.cpp -- see CuiControlsMenuBindEntry.h.
#include "CuiControlsMenuBindEntry.h"

#include "CuiDialogsUtil.h"
#include "CuiIoWin.h"
#include "CuiKeymap.h"
#include "CuiManager.h"
#include "CuiMessageBox.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "IoWinManager.h"
#include "Message.h"
#include "StringId.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIText.h"
#include "Unicode.h"

#include <cmath>

namespace
{
    const char *const cs_boxCompleted = "CuiMessageBox::Messages::COMPLETED";

    Unicode::String uiOptText(const char *text) { return StringId("ui_opt", text).localize(); }
    StringId uiText(const char *text) { return StringId("ui", text); }

    // the input types a command accepts (InputMap::Command::types, +0x18) for the type of the recorded control
    unsigned acceptedTypesFor(int bindType)
    {
        switch (bindType)
        {
            case InputMap::IT_Key:
            case InputMap::IT_MouseButton:
            case InputMap::IT_JoyButton:    return InputMap::Command::T_BUTTON;       // 1
            case InputMap::IT_JoyPovHat:    return InputMap::Command::T_POVHAT;       // 2
            case InputMap::IT_JoyAxis:      return InputMap::Command::T_AXIS;         // 4
            case InputMap::IT_JoySlider:    return InputMap::Command::T_SLIDER;       // 8
            default:                        return 0;
        }
    }
}

const char *const CuiControlsMenuBindEntry::Messages::UPDATE_BINDING = "CuiControlsMenuBindEntry::Messages::UPDATE_BINDING";
const char *const CuiControlsMenuBindEntry::PointerToggleCommand = "CMD_uiPointerToggle";

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
CuiControlsMenuBindWin::CuiControlsMenuBindWin(const char *debugName, CuiControlsMenuBindEntry *owner)
: IoWin(debugName), m_owner(owner), m_killMe(false), m_unused11(false), m_paused(false)
{
}

CuiControlsMenuBindWin::~CuiControlsMenuBindWin() {}

IoResult CuiControlsMenuBindWin::processEvent(IoEvent *event)
{
    if (m_killMe)
        return IOR_PassKillMe;                                                                                  // 5
    if (!m_paused && event->type != IOET_MouseMove && event->type != IOET_WindowOpen && event->type != IOET_WindowClose && event->type != IOET_WindowKill &&
        event->type != IOET_Prepare && event->type != IOET_Update && event->type != IOET_SetSystemMouseCursorPosition)
    {
        if (event->type == IOET_Character)
            return IOR_Block;
        // the Enter / Escape key (while a control is already recorded and no shift is held) is left to the dialog's buttons
        const bool enterOrEscape = event->arg2 == CuiIoWin::getEnterKeyCode() || event->arg2 == CuiIoWin::getEscapeKeyCode();
        if (event->type != IOET_KeyDown || m_owner->m_bindInfo.type == InputMap::IT_None || m_owner->m_inputMap->getShiftState() != 0 || !enterOrEscape)
        {
            m_owner->m_inputMap->processEvent(event);
            const UIPage *const root = UIManager::gUIManager().GetRootPage();
            if (!root || root->GetWidgetWithMouseLock() == nullptr)
            {
                UIPoint cursor(0, 0);
                if (CuiIoWin *const ioWin = CuiManager::getIoWin())
                    ioWin->getCursorLocation(cursor);
                if (!m_owner->isInButtons(cursor))
                {
                    switch (event->type)
                    {
                        case IOET_KeyUp:
                        case IOET_MouseButtonUp:
                        case IOET_JoystickButtonUp:
                            return IOR_Block;
                        case IOET_JoystickMove:
                            if (std::fabs(event->arg3) < 0.2f)
                                return IOR_Block;
                            break;
                        case IOET_JoystickPovHat:
                            if (event->arg3 < 0.0f)
                                return IOR_Block;
                            break;
                        default:
                            break;
                    }
                    m_owner->m_bindInfo = m_owner->m_inputMap->getBindInfo();
                    if (m_owner->m_bindInfo.type == InputMap::IT_None)
                    {
                        if (event->type == IOET_JoystickMove)
                        {
                            m_owner->m_bindInfo.type = InputMap::IT_JoyAxis;
                            m_owner->m_bindInfo.value = event->arg2;
                        }
                        else if (event->type == IOET_JoystickSlider)
                        {
                            m_owner->m_bindInfo.type = InputMap::IT_JoySlider;
                            m_owner->m_bindInfo.value = event->arg2;
                        }
                    }
                    m_owner->updateBindText();
                    return event->type != IOET_InputReset ? IOR_Block : IOR_Pass;
                }
            }
        }
    }
    return IOR_Pass;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
CuiControlsMenuBindEntry::CuiControlsMenuBindEntry(UIPage &page)
: CuiMediator("CuiControlsMenuBindEntry", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  MessageDispatch::Emitter(),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_textBind(nullptr),
  m_textBindResult(nullptr),
  m_command(nullptr),
  m_inputMap(nullptr),
  m_bindInfo(),
  m_bindWin(nullptr),
  m_box(nullptr),
  m_tryBindStarted(false),
  m_conflictConfirmed(false),
  m_boxPending(false),
  m_savedDiscardIdenticalJoystick(false)
{
    getCodeDataObject(TUIButton, m_buttonOk, "OkButton", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "CancelButton", false);
    getCodeDataObject(TUIText, m_textBind, "bindText", false);
    getCodeDataObject(TUIText, m_textBindResult, "bindResultText", false);       // IsA(0x23); FATAL "Unable to find CodeData object" otherwise
    m_textBind->SetPreLocalized(true);
    m_bindInfo = InputMap::BindInfo();
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(getPage(), true);
}

CuiControlsMenuBindEntry::~CuiControlsMenuBindEntry()
{
    m_buttonCancel = nullptr;
    m_buttonOk = nullptr;
    m_textBind = nullptr;
    m_textBindResult = nullptr;
    m_command = nullptr;
    delete m_bindWin;
    m_bindWin = nullptr;
    m_inputMap = nullptr;
    m_box = nullptr;
}

void CuiControlsMenuBindEntry::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    m_bindInfo = InputMap::BindInfo();
    UIRect rect;
    m_textBindResult->GetWorldRect(rect);
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->warpCursor((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);       // the centre of the result text
    m_savedDiscardIdenticalJoystick = IoWinManager::isDiscardIdenticalJoystickMotionEvents();
    IoWinManager::setDiscardIdenticalJoystickMotionEvents(true);
    m_bindWin = new CuiControlsMenuBindWin("BindWin", this);
    m_bindWin->open();
    m_buttonOk->SetFocus();
}

void CuiControlsMenuBindEntry::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(false);
    setInputToggleActive(true);
    if (m_bindWin)
    {
        m_bindWin->setKillMe();                                                  // the IoWinManager removes it on its next event (IOR_PassKillMe)
        m_bindWin = nullptr;
    }
    IoWinManager::setDiscardIdenticalJoystickMotionEvents(m_savedDiscardIdenticalJoystick);
}

void CuiControlsMenuBindEntry::setup(InputMap *inputMap, const InputMap::Command *command)
{
    m_inputMap = inputMap;
    m_command = command;
    if (inputMap && command)
    {
        m_bindInfo = InputMap::BindInfo();
        const Unicode::String commandName = CuiKeymap::getCommandName(command->name);
        Unicode::String text;
        CuiStringVariablesManager::process(uiText("bind_key_prose"), commandName, Unicode::String(), Unicode::String(), text);
        m_textBind->SetLocalText(text);
        CuiDialogsUtil::clearText(*m_textBindResult);
    }
}

bool CuiControlsMenuBindEntry::isInButtons(const UIPoint &point) const
{
    UIRect rect;
    m_buttonCancel->GetWorldRect(rect);
    if (point.x < rect.left || rect.right < point.x || point.y < rect.top || rect.bottom < point.y)
    {
        m_buttonOk->GetWorldRect(rect);
        if (point.x < rect.left || rect.right < point.x || point.y < rect.top || rect.bottom < point.y)
            return false;
    }
    return true;
}

void CuiControlsMenuBindEntry::updateBindText()
{
    Unicode::String text;
    CuiKeymap::formatBindInfo(m_bindInfo, text);
    m_textBindResult->SetLocalText(text);
    m_buttonOk->SetEnabled(!text.empty());
}

void CuiControlsMenuBindEntry::showBox(CuiMessageBox *box)
{
    m_box = box;
    if (box)
        box->connectToMessages(*this);
}

bool CuiControlsMenuBindEntry::tryBind()
{
    if ((m_command->types & acceptedTypesFor(m_bindInfo.type)) == 0)
    {
        showBox(CuiMessageBox::createInfoBox(uiOptText("invalid_command_type"), nullptr, true));
        return false;
    }

    if (!m_tryBindStarted)
    {
        m_tryBindStarted = true;
        if (!CuiPreferences::getModalChat() && m_bindInfo.type == InputMap::IT_Key && m_bindInfo.shiftState == 0 && CuiIoWin::isAlphaNumeric(m_bindInfo.value))
        {
            m_boxPending = true;
            showBox(CuiMessageBox::createYesNoBox(uiOptText("confirm_keymap_chat_clash"), nullptr, true));
            return true;
        }
    }

    const InputMap::Command *const other = m_conflictConfirmed ? nullptr : m_inputMap->getCommandByBinding(m_bindInfo);
    if (!m_conflictConfirmed && other && other != m_command)
    {
        const Unicode::String otherName = CuiKeymap::getCommandName(other->name);
        Unicode::String text;
        if (other->name == PointerToggleCommand)
        {
            CuiStringVariablesManager::process(uiText("bind_conflict_cannot_overwrite_prose"), m_textBindResult->GetLocalText(), otherName, Unicode::String(), text);
            CuiMessageBox::createInfoBox(text, nullptr, true);
            return false;
        }
        m_conflictConfirmed = true;
        m_boxPending = true;
        CuiStringVariablesManager::process(uiText("bind_conflict_prose"), m_textBindResult->GetLocalText(), otherName, Unicode::String(), text);
        showBox(CuiMessageBox::createYesNoBox(text, nullptr, true));
        return true;
    }

    // the binding: a command that has several bindings keeps only its first one when it is rebound, then the new control is added
    InputMap::CommandBindInfoSet *sets = nullptr;
    m_inputMap->getCommandBindings(sets, m_command);
    if (sets)
    {
        if (sets[0].numBinds > 1)
        {
            const InputMap::BindInfo first = sets[0].binds[0];
            m_inputMap->removeBindings(m_command);
            if (!m_inputMap->addBinding(first, m_command))
                Warning("CuiControlsMenuBindEntry failed to bind command for rebind");
        }
        delete[] sets;
    }
    if (!m_inputMap->addBinding(m_bindInfo, m_command))
        Warning("CuiControlsMenuBindEntry failed to bind command");
    emitMessage(MessageDispatch::MessageBase(Messages::UPDATE_BINDING));
    return true;
}

void CuiControlsMenuBindEntry::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        m_tryBindStarted = false;
        m_conflictConfirmed = false;
        if (tryBind())
            deactivate();
        else if (m_bindWin)
            m_bindWin->setPaused(true);                                            // +0x12: the capture window ignores events while the box is up
    }
    else if (context == m_buttonCancel)
        deactivate();
}

void CuiControlsMenuBindEntry::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
    if (!boxMessage)
        return;
    CuiMessageBox *const box = const_cast<CuiMessageBox *>(boxMessage->getMessageBox());
    if (box != m_box)
        return;
    box->disconnectFromMessages(*this);
    m_box = nullptr;
    if (message.isType(cs_boxCompleted))
    {
        if (m_bindWin && m_bindWin->isPaused())
            m_bindWin->setPaused(false);
        if (m_boxPending)
        {
            m_boxPending = false;
            const CuiMessageBox::GenericButtonType result = box->getCompletedButtonType();   // box +0x2c
            if (result == CuiMessageBox::GBT_Yes || result == CuiMessageBox::GBT_Ok)
            {
                if (tryBind())
                    deactivate();
            }
        }
    }
}
