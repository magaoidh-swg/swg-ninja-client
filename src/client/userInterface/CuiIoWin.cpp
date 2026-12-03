// CuiIoWin.cpp -- see CuiIoWin.h.
#include "CuiIoWin.h"

#include "CuiInputMessage.h"
#include "CuiLoadingManager.h"
#include "DebugFlags.h"
#include "LocalMachineOptionManager.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "Emitter.h"
#include "InputMap.h"
#include "InputMap_Command.h"
#include "Message.h"
#include "MessageQueue.h"
#include "MouseCursor.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UITypeID.h"
#include "UIWidget.h"
#include "Colors.h"
#include "clientGraphics/Graphics.h"
#include "SceneLayerApi.h"                // improvement: the marker between the 3D scene and the UI
#include "UiScale.h"                       // [ClientImprovements] uiScale (improvement)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cstdlib>

namespace
{
    int s_deadZoneSize = 101;
    int s_deadZoneMinimum = 101;
    float s_deadZoneFlashTime = 2.0f;
    VectorArgb s_flashColor(1.0f, 0.0f, 1.0f, 0.0f);   // solidGreen after setDeadZoneSize, solidRed after flashDeadZoneInertia
    int s_deadZoneUsable = 0;
    int s_configuredSize = 200;          // ConfigClientUserInterface reticleDeadZoneSizeX, default 0xc8
    bool s_staticsInitialised = false;
    bool s_debugShiftStates = false;     // DebugFlags ClientUserInterface/debugShiftStates
    bool s_discardNextKeyDown = false;
    bool s_joystickMovesPointer = false;
    UIPoint s_lastMousePoint(0, 0);
    float s_lastClickTimes[3] = { 0.0f, 0.0f, 0.0f };   // left, right, middle
    long s_lastClickX = 0;
    long s_lastClickY = 0;
    const long s_doubleClickMoveThreshold = 4;

    void unimplemented(const char *what)
    {
        CuiMediatorHost::reportUnimplemented(what);
    }

    CuiIoWin::Services &ioWinServices() { return CuiIoWin::services(); }

    void touchAwayFromKeyboard()
    {
        if (ioWinServices().touchAwayFromKeyboard)
            ioWinServices().touchAwayFromKeyboard();
    }

    bool modalChat()
    {
        return ioWinServices().getModalChat ? ioWinServices().getModalChat() : false;
    }

    float gameElapsedTime()
    {
        if (ioWinServices().getElapsedTime)
            return ioWinServices().getElapsedTime();
        const CuiMediatorHost::Services &host = CuiMediatorHost::services();
        return host.getElapsedTime ? host.getElapsedTime() : 0.0f;
    }

    UIWidget *focusedLeafWidget()
    {
        return ioWinServices().getFocusedLeafWidget ? ioWinServices().getFocusedLeafWidget() : UIManager::gUIManager().GetFocusedLeafWidget();
    }

    InputMap *gameInputMap()
    {
        return ioWinServices().getGameInputMap ? ioWinServices().getGameInputMap() : nullptr;
    }

    // a keypad character (digits, + - * / .), and one typed with only the keypad held down (nothing but Num Lock style toggles pressed)
    bool numPadValue(unsigned char c)
    {
        if (ioWinServices().isNumPadValue)
            return ioWinServices().isNumPadValue(c);
        return (c >= '0' && c <= '9') || c == '/' || c == '*' || c == '-' || c == '+' || c == '.';
    }

    bool numPadChar(unsigned char c)
    {
        if (ioWinServices().isNumPadChar)
            return ioWinServices().isNumPadChar(c);
        BYTE keys[256];
        GetKeyboardState(keys);
        if (!numPadValue(c))
            return false;
        // the keypad keys VK_NUMPAD0 .. VK_DIVIDE (0x60 .. 0x6f) except VK_SEPARATOR (0x6c, not tested); a state byte of 2 or more is a key that is down
        for (int k = 0x60; k <= 0x6f; ++k)
            if (k != VK_SEPARATOR && keys[k] >= 2)
                return true;
        return false;
    }

    UIMessage::MessageType mouseDownType(int message)
    {
        return message == CuiM_MouseLeft ? UIMessage::LeftMouseDown : (message == CuiM_MouseMiddle ? UIMessage::MiddleMouseDown : UIMessage::RightMouseDown);
    }
}

const char *const CuiIoWin::Messages::MOUSE_HIT_EDGE = "CuiIoWin::Messages::MOUSE_HIT_EDGE";
const char *const CuiIoWin::Messages::POINTER_INPUT_TOGGLED = "CuiIoWin::Messages::POINTER_INPUT_TOGGLED";
const char *const CuiIoWin::Messages::KEYBOARD_INPUT_TOGGLED = "CuiIoWin::Messages::KEYBOARD_INPUT_TOGGLED";
const char *const CuiIoWin::Messages::CONTROL_KEY_DOWN = "CuiIoWin::Messages::CONTROL_KEY_DOWN";
const char *const CuiIoWin::Messages::CONTROL_KEY_UP = "CuiIoWin::Messages::CONTROL_KEY_UP";

int CuiIoWin::ms_escapeKeyCode = 0;
int CuiIoWin::ms_enterKeyCode = 0;
float CuiIoWin::ms_doubleClickTimeoutSecs = 0.3f;
CuiIoWin::MouseLookState CuiIoWin::ms_mouseLookState = CuiIoWin::MouseLookState_Disabled;
CuiIoWin::MouseLookState CuiIoWin::ms_lastMouseLookState = CuiIoWin::MouseLookState_Disabled;

CuiIoWin::Services &CuiIoWin::services()
{
    static Services s_services;
    return s_services;
}

void CuiIoWin::setJoystickMovesPointer(bool b)
{
    s_joystickMovesPointer = b;
}

void CuiIoWin::resetStaticInputState()
{
    s_discardNextKeyDown = false;
    s_lastMousePoint = UIPoint(0, 0);
    s_lastClickTimes[0] = s_lastClickTimes[1] = s_lastClickTimes[2] = 0.0f;
    s_lastClickX = 0;
    s_lastClickY = 0;
}

namespace
{
    // improvement ([ClientImprovements] uiScale, UiScale.h; no original counterpart): the io window works in window pixels (the cursor, the dead zone, the
    // mouse look, the edges), the UI in interface pixels.  Every message this window hands to the UI goes through here: its mouse position (every message
    // carries the cursor's) is divided by the scale.  100 %, the default: the v1.0 call with the message as it is.
    bool processUiMessage(UIManager &ui, const UIMessage &msg)
    {
        if (!UiScale::isActive())
            return ui.ProcessMessage(msg);
        UIMessage scaled = msg;
        scaled.MouseCoords = UIPoint(UiScale::toInterface(static_cast<int>(msg.MouseCoords.x)), UiScale::toInterface(static_cast<int>(msg.MouseCoords.y)));
        return ui.ProcessMessage(scaled);
    }

    // the key code the first binding of the command uses (0 for a missing command or one without a binding)
    int firstKeycodeForCommand(const InputMap &inputMap, const char *name)
    {
        int result = 0;
        if (const InputMap::Command *const cmd = inputMap.findCommandByName(name, true))
        {
            InputMap::CommandBindInfoSet *sets = nullptr;
            if (inputMap.getCommandBindings(sets, cmd) != 0 && sets)
            {
                result = sets[0].binds[0].value;
                delete[] sets;
            }
        }
        return result;
    }
}

CuiIoWin::CuiIoWin()
    : IoWin("CuiIoWin"),
      m_pointerInputActive(false),
      m_keyboardInputActive(false),
      m_inputToggleActive(false),
      m_mouseCursor(new MouseCursor(0, MouseCursor::S_system)),
      m_messageQueue(new MessageQueue(10)),
      m_inputMap(nullptr),
      m_timerExpiration(0.0f),
      m_timerTime(0.0f),
      m_discardCurrentMessage(false),
      m_ignoreNextNumPadValue(false),
      m_processChatInput(false),
      m_pointerToggledCount(0),
      m_keyboardRequestCount(0),
      m_radialMenuActiveHack(false),
      m_emitter(new MessageDispatch::Emitter),
      m_deadZone(0, 0, 0, 0),
      m_screenCenter(0, 0),
      m_modeCallback(nullptr),
      m_context(nullptr),
      m_currentMode(false),
      m_previousShiftState(0)
{
    if (!s_staticsInitialised)
    {
        // the size is zeroed first, so the configured value always passes the "unchanged" early-out of setDeadZoneSize (an odd value is rounded up)
        s_deadZoneSize = 0;
        setDeadZoneSize(s_configuredSize);
        s_staticsInitialised = true;
        // the original goes on with LocalMachineOptionManager::registerOption("ClientUserInterface", "reticleDeadZoneSize") (a saved machine option
        // replaces the configured size, as the original leaves it -- the derived values of setDeadZoneSize are not recomputed) and the debug flag ClientUserInterface/debugShiftStates.
        // Without a machine option manager (unit tests) the registration is skipped
        if (LocalMachineOptionManager::isInstalled())
            LocalMachineOptionManager::registerOption(s_deadZoneSize, "ClientUserInterface", "reticleDeadZoneSize");
        DebugFlags::registerFlag(s_debugShiftStates, "ClientUserInterface", "debugShiftStates");
    }

    // the base map is fatal when it is missing; without any file reader (unit tests of the claim logic) the window has no input map and ignores events
    if (InputMap::hasFileReader())
    {
        m_inputMap = new InputMap("input/ui_inputmap.iff", nullptr, m_messageQueue);
        ms_enterKeyCode = firstKeycodeForCommand(*m_inputMap, "CuiM_Enter");
        ms_escapeKeyCode = firstKeycodeForCommand(*m_inputMap, "CuiM_Escape");
    }
    else
        unimplemented("CuiIoWin::CuiIoWin: no InputMap file reader installed, input/ui_inputmap.iff not loaded (events are ignored)");

    const UISize rootSize = ioWinServices().getUiRootSize ? ioWinServices().getUiRootSize() : (UIManager::gUIManager().GetRootPage() ? UISize(UIManager::gUIManager().GetRootPage()->GetWidth(), UIManager::gUIManager().GetRootPage()->GetHeight()) : UISize(0, 0));
    // the root page's centre; the cursor lives in window pixels (improvement [ClientImprovements] uiScale: the root page in interface pixels; 100 %: the same)
    warpCursor(UiScale::toPixels(static_cast<int>(rootSize.x / 2)), UiScale::toPixels(static_cast<int>(rootSize.y / 2)));
    resetDeadZone();
    resetScreenCenter();
}

CuiIoWin::~CuiIoWin()
{
    delete m_mouseCursor;
    m_mouseCursor = nullptr;
    delete m_inputMap;
    m_inputMap = nullptr;
    delete m_messageQueue;
    m_messageQueue = nullptr;
    delete m_emitter;
    m_emitter = nullptr;
}

void CuiIoWin::setConfiguredDeadZone(int size)
{
    s_configuredSize = size;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiIoWin::setKeyboardInputActive(bool b)
{
    if (m_keyboardInputActive == b)
        return;
    m_keyboardInputActive = b;
    m_emitter->emitMessage(MessageDispatch::MessageBase(Messages::KEYBOARD_INPUT_TOGGLED));
}

void CuiIoWin::setPointerInputActive(bool b)
{
    if (m_pointerInputActive == b || (!b && m_pointerToggledCount >= 1))
        return;
    m_pointerInputActive = b;

    UIPoint pointer = ioWinServices().getUiMouseLocation ? ioWinServices().getUiMouseLocation() : UIManager::gUIManager().GetMouseLocation();
    if (ioWinServices().uiReleaseMouseLock)
        ioWinServices().uiReleaseMouseLock(pointer);                                    // root page, point
    else if (UIPage *const root = UIManager::gUIManager().GetRootPage())
        root->ReleaseMouseLock(pointer);
    if (ioWinServices().uiClearMouseCapture)
        ioWinServices().uiClearMouseCapture();
    else
        UIManager::gUIManager().AbortDragAndDrop(nullptr);

    if (ioWinServices().isGameSceneActive && ioWinServices().isGameSceneActive() && !b)
    {
        // the pointer is put back into the dead zone rectangle
        // the pointer is put back into the dead zone rectangle (window pixels: the UI's mouse location is in interface pixels, improvement uiScale; 100 %: the same)
        const UIPoint windowPointer(UiScale::toPixels(static_cast<int>(pointer.x)), UiScale::toPixels(static_cast<int>(pointer.y)));
        int y = m_deadZone.top < windowPointer.y ? windowPointer.y : m_deadZone.top;
        y = y <= m_deadZone.bottom ? y : m_deadZone.bottom;
        int x = m_deadZone.left < windowPointer.x ? windowPointer.x : m_deadZone.left;
        x = x < m_deadZone.right ? x : m_deadZone.right;
        warpCursor(x, y);
    }

    m_emitter->emitMessage(MessageDispatch::MessageBase(Messages::POINTER_INPUT_TOGGLED));
    // the original ends with CuiActionManager::performAction("onPointerToggled", an empty string)
    if (ioWinServices().performPointerToggledAction)
        ioWinServices().performPointerToggledAction();
    else
        unimplemented("CuiIoWin::setPointerInputActive: CuiActionManager::performAction(onPointerToggled) (performPointerToggledAction hook not installed)");
}

void CuiIoWin::setPointerToggledOn(bool b)
{
    if (!b)
    {
        m_pointerToggledCount = 0;
        if (ioWinServices().getMouseModeDefault)
            ioWinServices().getMouseModeDefault();                                      // result unused by either path
    }
    else
        m_pointerToggledCount = m_pointerToggledCount < 2 ? 1 : m_pointerToggledCount;
    CuiManager::InputManager::updatePointerInputActive();
}

void CuiIoWin::requestKeyboard(bool b)
{
    if (b)
    {
        const int next = m_keyboardRequestCount + 1;
        m_keyboardRequestCount = next < 2 ? 1 : next;
        setKeyboardInputActive(true);
        return;
    }
    if (--m_keyboardRequestCount < 1)
        setKeyboardInputActive(false);
}

void CuiIoWin::requestPointer(bool b)
{
    if (b)
    {
        ++m_pointerToggledCount;
        setPointerToggledOn(true);
        return;
    }
    if (--m_pointerToggledCount < 1)
        setPointerToggledOn(false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiIoWin::getCursorLocation(UIPoint &pt) const
{
    if (ioWinServices().mouseCursorGetPosition)
        pt = ioWinServices().mouseCursorGetPosition();
    else
        pt = UIPoint(m_mouseCursor->getX(), m_mouseCursor->getY());
}

void CuiIoWin::warpCursor(int x, int y)
{
    if (ioWinServices().mouseCursorSetPosition)
        ioWinServices().mouseCursorSetPosition(x, y);
    else
        m_mouseCursor->gotoXY(x, y);
    UIPoint position;
    getCursorLocation(position);
    if (ioWinServices().uiSendMouseMove)
    {
        ioWinServices().uiSendMouseMove(UiScale::toInterface(static_cast<int>(position.x)), UiScale::toInterface(static_cast<int>(position.y)));   // UIManager::ProcessMessage(type 0x12, location)
        return;
    }
    UIMessage move;
    move.Type = UIMessage::MouseMove;
    move.MouseCoords = position;
    processUiMessage(UIManager::gUIManager(), move);
}

void CuiIoWin::resetDeadZone()
{
    const bool space = ioWinServices().isHudSceneTypeSpace ? ioWinServices().isHudSceneTypeSpace() : false;
    s_deadZoneUsable = s_deadZoneSize;
    if (space)
        s_deadZoneUsable = s_deadZoneSize <= s_deadZoneMinimum ? s_deadZoneMinimum : s_deadZoneSize;
    setDeadZone(UISize(s_deadZoneUsable, s_deadZoneUsable));
}

void CuiIoWin::setDeadZone(const UISize &size)
{
    UIPoint center(0, 0);
    getScreenCenter(center);
    const int top = center.y - size.y / 2;
    const int left = center.x - size.x / 2;
    m_deadZone.right = size.x + left;
    m_deadZone.left = left;
    m_deadZone.top = top;
    m_deadZone.bottom = size.y + top;
}

void CuiIoWin::getScreenCenter(UIPoint &screenCenter) const
{
    bool useStored = false;
    if (!m_pointerInputActive && ioWinServices().isScreenCenterFixed && ioWinServices().isScreenCenterFixed())
        useStored = true;
    if (!useStored)
    {
        const bool space = ioWinServices().isHudSceneTypeSpace ? ioWinServices().isHudSceneTypeSpace() : false;
        if (!space)
        {
            const UISize target = ioWinServices().getRenderTargetSize ? ioWinServices().getRenderTargetSize() : UISize(Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight());
            screenCenter.y = target.y / 2;
            screenCenter.x = target.x / 2;
            return;
        }
    }
    screenCenter.x = m_screenCenter.x;
    screenCenter.y = m_screenCenter.y;
}

void CuiIoWin::setScreenCenter(const UIPoint &p, bool keepMouseOffset)
{
    if (m_screenCenter.x == p.x && m_screenCenter.y == p.y)
        return;

    const int half = (m_deadZone.right - m_deadZone.left) / 2;
    m_deadZone.left = p.x - half;
    m_deadZone.top = p.y - half;
    m_deadZone.right = p.x + half;
    m_deadZone.bottom = p.y + half;

    if (!m_pointerInputActive)
    {
        const bool space = ioWinServices().isHudSceneTypeSpace ? ioWinServices().isHudSceneTypeSpace() : false;
        if (space)
        {
            int x = p.x;
            int y = p.y;
            if (keepMouseOffset)
            {
                UIPoint cursor(0, 0);
                getCursorLocation(cursor);
                y = p.y + (cursor.y - m_screenCenter.y);
                x = p.x + (cursor.x - m_screenCenter.x);
            }
            warpCursor(x, y);
        }
    }
    m_screenCenter = p;
}

void CuiIoWin::resetScreenCenter()
{
    const UISize target = ioWinServices().getRenderTargetSize ? ioWinServices().getRenderTargetSize() : UISize(Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight());
    setScreenCenter(UIPoint(target.x / 2, target.y / 2), false);
}

void CuiIoWin::getScreenCenterDefault(UIPoint &screenCenter) const
{
    const UISize target = ioWinServices().getRenderTargetSize ? ioWinServices().getRenderTargetSize() : UISize(Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight());
    screenCenter.y = target.y / 2;
    screenCenter.x = target.x / 2;
}

void CuiIoWin::getScreenCenterOffset(UIPoint &screenCenter) const
{
    UIPoint center(0, 0);
    getScreenCenter(center);
    UIPoint def(0, 0);
    getScreenCenterDefault(def);
    screenCenter.x = center.x - def.x;
    screenCenter.y = center.y - def.y;
}

void CuiIoWin::setModeCallback(ModeCallback modeCallback, void *context)
{
    m_modeCallback = modeCallback;
    m_context = context;
    m_currentMode = m_pointerToggledCount > 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
int CuiIoWin::getDeadZoneSize()
{
    return s_deadZoneSize;
}

int CuiIoWin::getDeadZoneSizeUsable()
{
    return s_deadZoneUsable;
}

void CuiIoWin::setDeadZoneSize(int xy)
{
    if (s_deadZoneSize == xy)
        return;
    s_deadZoneSize = xy;
    if ((xy % 2) != 0)                    // odd sizes are rounded up to the next even value
        s_deadZoneSize = xy + 1;
    s_deadZoneFlashTime = 2.0f;           // the flash time restarts at 2.0 and the flash colour becomes solid green
    s_flashColor = VectorArgb(1.0f, 0.0f, 1.0f, 0.0f);

    const bool space = ioWinServices().isHudSceneTypeSpace ? ioWinServices().isHudSceneTypeSpace() : false;
    s_deadZoneUsable = space ? (s_deadZoneSize <= s_deadZoneMinimum ? s_deadZoneMinimum : s_deadZoneSize) : s_deadZoneSize;

    if (CuiManager::isInstalled())
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->resetDeadZone();
}

void CuiIoWin::flashDeadZoneInertia()
{
    s_deadZoneFlashTime = 2.0f;
    s_flashColor = VectorArgb(1.0f, 1.0f, 0.0f, 0.0f);                        // solidRed
}

float CuiIoWin::getDeadZoneFlashTime()
{
    return s_deadZoneFlashTime;
}

void CuiIoWin::setMouseLookState(MouseLookState state)
{
    UIManager::gUIManager().SetDrawCursor(state == MouseLookState_Disabled);
    ms_lastMouseLookState = ms_mouseLookState;
    ms_mouseLookState = state;
}

bool CuiIoWin::isChatFodder(int code)
{
    return code > 1 && code < 0x3b && code != 0xf && code != 0x29 && code != 0x2a && code != 0x36 && code != 0x1d && code != 0x9d && code != 0x38 && code != 0xb8;
}

bool CuiIoWin::isAlphaNumeric(int code)
{
    return isChatFodder(code);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the input maps of the UI and of the ground scene forget their held keys / buttons, and the control a button went down on is let go
void CuiIoWin::resetInputMaps()
{
    if (m_inputMap)
        m_inputMap->handleInputReset();
    if (InputMap *const ground = gameInputMap())
        ground->handleInputReset();
    UIManager::gUIManager().ClearMouseDownControl();
}

void CuiIoWin::updateMouseLookState(int eventType, const UIMessage &msg)
{
    const bool modeless = ioWinServices().getUseModelessInterface ? ioWinServices().getUseModelessInterface() : false;
    if (!modeless)
        return;
    if (eventType == IOET_MouseButtonDown || eventType == IOET_MouseButtonUp)
    {
        const UIWidget *const mouseDown = UIManager::gUIManager().GetMouseDownControl();
        const bool stateChange = (eventType == IOET_MouseButtonUp && ms_mouseLookState != MouseLookState_Disabled) ||
                                 (mouseDown && mouseDown->GetName() == "GroundHUD");
        MouseLookState newState = MouseLookState_Disabled;
        if (stateChange)
        {
            const bool left = msg.Modifiers.LeftMouseDown;
            const bool right = msg.Modifiers.RightMouseDown;
            if (!(ioWinServices().getUseSwgMouseMap ? ioWinServices().getUseSwgMouseMap() : false))
            {
                if (!left)
                {
                    if (right)
                        newState = MouseLookState_Avatar;
                }
                else
                    newState = right ? MouseLookState_Move : MouseLookState_Camera;
            }
            else
            {
                if (left && right)
                    newState = MouseLookState_Avatar;
                else if (left)
                    newState = MouseLookState_Camera;
                else if (right)
                    newState = MouseLookState_Move;
            }
        }
        setMouseLookState(newState);
    }
    if (ms_mouseLookState == MouseLookState_Move)
        if (InputMap *const ground = gameInputMap())
            ground->executeCommandByName("CMD_walk");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiIoWin::parseMessage(int message, float value, UIMessage &msg)
{
    touchAwayFromKeyboard();

    // value < 0: key down, value > 0: key up, value == 0: key repeat
    msg.Type = value < 0.0f ? UIMessage::KeyDown : (value > 0.0f ? UIMessage::KeyUp : UIMessage::KeyRepeat);
    if (msg.Type == UIMessage::KeyDown)
        m_keyRepeatTimer[message] = m_timerTime - m_timerExpiration;
    else if (msg.Type == UIMessage::KeyRepeat)
    {
        // both sides stay on the x87 stack (fadd / fsub, fcompp); in double the float operands add and subtract exactly, as there
        if (static_cast<double>(m_keyRepeatTimer[message]) + 0.5 > static_cast<double>(m_timerTime) - static_cast<double>(m_timerExpiration))
            return false;
    }

    const float curTime = gameElapsedTime();
    float *clickTime = nullptr;
    switch (message)
    {
    case CuiM_BackSpace: msg.Keystroke = UIMessage::BackSpace; break;
    case CuiM_Insert: msg.Keystroke = UIMessage::Insert; break;
    case CuiM_Delete: msg.Keystroke = UIMessage::Delete; break;
    case CuiM_LeftArrow: msg.Keystroke = UIMessage::LeftArrow; break;
    case CuiM_RightArrow: msg.Keystroke = UIMessage::RightArrow; break;
    case CuiM_UpArrow: msg.Keystroke = UIMessage::UpArrow; break;
    case CuiM_DownArrow: msg.Keystroke = UIMessage::DownArrow; break;
    case CuiM_Home: msg.Keystroke = UIMessage::Home; break;
    case CuiM_End: msg.Keystroke = UIMessage::End; break;
    case CuiM_PageUp: msg.Keystroke = UIMessage::PageUp; break;
    case CuiM_PageDown: msg.Keystroke = UIMessage::PageDown; break;
    case CuiM_Tab: msg.Keystroke = UIMessage::Tab; break;
    case CuiM_Space: msg.Keystroke = UIMessage::Space; break;
    case CuiM_Enter: msg.Keystroke = UIMessage::Enter; break;
    case CuiM_Escape: msg.Keystroke = UIMessage::Escape; break;
    case CuiM_Copy: msg.Keystroke = UIMessage::Copy; break;
    case CuiM_Cut: msg.Keystroke = UIMessage::Cut; break;
    case CuiM_Paste: msg.Keystroke = UIMessage::Paste; break;
    case CuiM_Undo: msg.Keystroke = UIMessage::Undo; break;
    case CuiM_Help: break;

    case CuiM_MouseLeft:
    case CuiM_MouseRight:
    case CuiM_MouseMiddle:
        clickTime = &s_lastClickTimes[message == CuiM_MouseLeft ? 0 : (message == CuiM_MouseRight ? 1 : 2)];
        if (msg.Type == UIMessage::KeyUp)
        {
            msg.Type = message == CuiM_MouseLeft ? UIMessage::LeftMouseUp : (message == CuiM_MouseMiddle ? UIMessage::MiddleMouseUp : UIMessage::RightMouseUp);
        }
        else if (msg.Type == UIMessage::KeyDown)
        {
            msg.Type = mouseDownType(message);
            // a nonzero Data on the mouse button down message marks a double click: soon enough after the last click and within a few pixels of it
            if (curTime - *clickTime <= ms_doubleClickTimeoutSecs && std::labs(s_lastClickX - msg.MouseCoords.x) <= s_doubleClickMoveThreshold &&
                std::labs(s_lastClickY - msg.MouseCoords.y) <= s_doubleClickMoveThreshold)
                msg.Data = 1;
            *clickTime = msg.Data ? 0.0f : curTime;
            s_lastClickX = msg.MouseCoords.x;
            s_lastClickY = msg.MouseCoords.y;
        }
        else if (message == CuiM_MouseLeft)
            msg.Type = UIMessage::KeyFirst;                                   // a repeat of the left button is ignored by the loop of processEvent
        else
            return false;
        break;

    case CuiM_Mouse4:
    case CuiM_Mouse5:
    case CuiM_Mouse6:
    case CuiM_Mouse7:
    case CuiM_Mouse8:
    case CuiM_MouseWheelUp:
    case CuiM_MouseWheelDown:
        msg.Type = UIMessage::KeyFirst;
        break;

    case CuiM_Console:
        if (m_consoleCallback)
            m_consoleCallback();
        return false;

    case CuiM_JoyAxisX:
    case CuiM_JoyAxisY:
    {
        if (!m_pointerInputActive)
            return false;
        const bool moves = ioWinServices().getJoystickMovesPointer ? ioWinServices().getJoystickMovesPointer() : s_joystickMovesPointer;
        if (!moves)
            return false;
        // fld value; fmul 10.0f; __ftol. The product is truncated from the x87 register, not rounded to float first (0.9f * 10 -> 8, not 9)
        // a float times 10 is exact in double
        const long delta = static_cast<long>(static_cast<double>(value) * 10.0);
        if (message == CuiM_JoyAxisX)
            msg.MouseCoords.x += delta;
        else
            msg.MouseCoords.y += delta;
        m_mouseCursor->gotoXY(msg.MouseCoords.x, msg.MouseCoords.y);
        msg.Type = UIMessage::MouseMove;
        break;
    }

    default:
        return false;
    }

    if (!m_keyboardInputActive && msg.IsKeyMessage())
    {
        // the keys that edit text and move around lists belong to the UI when a text widget has the focus
        bool isTextMessage = msg.Type == UIMessage::Character;
        if (!isTextMessage && (msg.Type == UIMessage::KeyUp || msg.Type == UIMessage::KeyDown))
        {
            const unsigned short k = msg.Keystroke;
            if (k == UIMessage::DownArrow || k == UIMessage::UpArrow || k == UIMessage::LeftArrow || k == UIMessage::RightArrow || k == UIMessage::Home ||
                k == UIMessage::End || k == UIMessage::Enter || k == UIMessage::Tab || k == UIMessage::BackSpace || k == UIMessage::Delete)
                isTextMessage = true;
        }
        if (isTextMessage)
        {
            UIWidget *const focused = focusedLeafWidget();
            if (focused && (focused->IsA(TUITextbox) || focused->IsA(TUIText) || focused->IsA(TUIComboBox) || focused->IsA(TUIList) || focused->IsA(TUITable)))
            {
                UIString dummy;
                if (modalChat() || !focused->GetProperty(UILowerString("CuiIoWinNoArrow"), dummy))
                    return true;
            }
        }
        if (message == CuiM_Escape || message == CuiM_PageUp || message == CuiM_PageDown)       // always processed by the UI
            return true;
        const UIMessageModifierData &m = msg.Modifiers;
        const bool noModifiers = !m.LeftShift && !m.RightShift && !m.LeftControl && !m.RightControl && !m.LeftAlt && !m.RightAlt;
        if (m_processChatInput && (message == CuiM_BackSpace || message == CuiM_Delete) && noModifiers)
            return true;
        if (!modalChat() && message == CuiM_Enter && noModifiers)
            return true;
        if (m_radialMenuActiveHack)                                           // radial menus want character input
            return true;
        if (!m_processChatInput || !(message == CuiM_Escape || message == CuiM_PageUp || message == CuiM_PageDown))
            return false;
    }
    if (!m_pointerInputActive && msg.IsMouseMessage() && !msg.IsMouseButtonMessage())
        return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the MouseMove case of processEvent (event type 0xe): every path returns
IoResult CuiIoWin::processMouseMove(const IoEvent &event, UIMessage &msg)
{
    touchAwayFromKeyboard();
    UIManager &ui = UIManager::gUIManager();
    if (ms_mouseLookState != MouseLookState_Disabled)
    {
        // the context widget on top of the UI manager's stack (popup menus; the stack is not reconstructed, so there is none)
        CuiManager::InputManager::setPointerMotionCapturedByUiX(false);
        CuiManager::InputManager::setPointerMotionCapturedByUiY(false);
        m_mouseCursor->gotoXY(s_lastMousePoint.x, s_lastMousePoint.y);
        return IOR_Pass;
    }
    // the context request timers (UIManager +0xa8): not reconstructed, no context request is ever pending

    if (event.arg2 == IOMT_TranslateZ)                                        // the mouse wheel
    {
        if (!m_pointerInputActive)
            return IOR_Pass;
        msg.Type = UIMessage::MouseWheel;
        // fld 1/120 (float 0x3c088889); fmul arg3; __ftol. The product of two floats is exact in double, as on the x87 stack
        msg.Data = static_cast<short>(static_cast<long>(static_cast<double>(1.0f / 120.0f) * static_cast<double>(event.arg3)));
        msg.MouseCoords = UIPoint(m_mouseCursor->getX(), m_mouseCursor->getY());
        return processUiMessage(ui, msg) ? IOR_Block : IOR_Pass;
    }

    const bool groundScene = ioWinServices().hasGroundScene ? ioWinServices().hasGroundScene() : false;
    const bool firstPerson = groundScene && ioWinServices().isFirstPerson ? ioWinServices().isFirstPerson() : false;
    const int width = ioWinServices().getRenderTargetSize ? ioWinServices().getRenderTargetSize().x : Graphics::getCurrentRenderTargetWidth();
    const int height = ioWinServices().getRenderTargetSize ? ioWinServices().getRenderTargetSize().y : Graphics::getCurrentRenderTargetHeight();
    long left = 0, top = 0, right = 0, bottom = 0;
    long x = msg.MouseCoords.x, y = msg.MouseCoords.y;
    if (!m_pointerInputActive)
    {
        left = m_deadZone.left;
        top = m_deadZone.top;
        right = m_deadZone.right;
        bottom = m_deadZone.bottom;
        if (!firstPerson)
        {
            if ((ioWinServices().getInvertMouseLook ? ioWinServices().getInvertMouseLook() : false) && event.arg2 == IOMT_TranslateY)
            {
                y += static_cast<long>(event.arg3) * -2;
                m_mouseCursor->gotoXY(static_cast<int>(x), static_cast<int>(y));
            }
        }
        else
        {
            left = right = width / 2;
            top = bottom = height / 2;
        }
    }
    else
    {
        bottom = height - 2;
        right = width - 2;
    }
    bottom = std::min<long>(bottom, height - 2);
    right = std::min<long>(right, width - 2);
    top = std::max<long>(top, 0);
    left = std::max<long>(left, 0);

    msg.Type = UIMessage::MouseMove;
    if (groundScene && !m_pointerInputActive)
    {
        if (!firstPerson)
        {
            y = std::min(std::max(top, y), bottom);
            x = std::min(std::max(left, x), right);
        }
        else
        {
            y = height / 2;
            x = width / 2;
        }
        m_mouseCursor->gotoXY(static_cast<int>(x), static_cast<int>(y));
    }
    msg.MouseCoords = UIPoint(x, y);
    processUiMessage(ui, msg);

    CuiManager::InputManager::setPointerMotionCapturedByUiX(true);
    CuiManager::InputManager::setPointerMotionCapturedByUiY(true);
    const bool modeless = ioWinServices().getUseModelessInterface ? ioWinServices().getUseModelessInterface() : false;
    if (groundScene && !modeless)
    {
        const bool mouseCameraEnabled = ioWinServices().getPointerModeMouseCameraEnabled ? ioWinServices().getPointerModeMouseCameraEnabled() : false;
        if (!CuiManager::getPointerInputActive() || (mouseCameraEnabled && CuiMediator::getCountPointerInputActive() < 1))
        {
            const UIPage *const root = ui.GetRootPage();
            if (!root || !root->GetWidgetWithMouseLock())
            {
                if (x <= left || right <= x)
                    CuiManager::InputManager::setPointerMotionCapturedByUiX(false);
                if (y <= top || bottom <= y)
                    CuiManager::InputManager::setPointerMotionCapturedByUiY(false);
            }
        }
    }
    s_lastMousePoint = UIPoint(x, y);
    if (!CuiManager::getPointerMotionCapturedByUiX() || !CuiManager::getPointerMotionCapturedByUiY())
        return IOR_Pass;
    if (x < 1 || width - 2 <= x || y < 1 || height - 2 <= y)
        m_emitter->emitMessage(MessageDispatch::MessageBase(Messages::MOUSE_HIT_EDGE));
    return IOR_Block;
}

IoResult CuiIoWin::processEvent(IoEvent *event)
{
    m_mouseCursor->processEvent(event);
    if (!m_inputMap)
        return IOR_Pass;

    bool retval = false;
    UIManager &ui = UIManager::gUIManager();
    UIMessage msg;
    msg.Data = 0;
    msg.MouseCoords = UIPoint(m_mouseCursor->getX(), m_mouseCursor->getY());

    m_inputMap->processEvent(event);
    m_inputMap->beginFrame();
    const uint32_t shiftState = m_inputMap->getShiftState();
    msg.Modifiers.LeftAlt = msg.Modifiers.RightAlt = (shiftState & CuiM_BITS_MENU) != 0;
    msg.Modifiers.LeftControl = msg.Modifiers.RightControl = (shiftState & CuiM_BITS_CTRL) != 0;
    msg.Modifiers.LeftShift = msg.Modifiers.RightShift = (shiftState & CuiM_BITS_SHIFT) != 0;
    msg.Modifiers.LeftMouseDown = (shiftState & CuiM_BITS_MOUSE_L) != 0;
    msg.Modifiers.MiddleMouseDown = (shiftState & CuiM_BITS_MOUSE_M) != 0;
    msg.Modifiers.RightMouseDown = (shiftState & CuiM_BITS_MOUSE_R) != 0;

    if (shiftState != m_previousShiftState && (shiftState & CuiM_BITS_CTRL) != (m_previousShiftState & CuiM_BITS_CTRL))
        m_emitter->emitMessage(MessageDispatch::MessageBase((shiftState & CuiM_BITS_CTRL) ? Messages::CONTROL_KEY_DOWN : Messages::CONTROL_KEY_UP));
    if (s_debugShiftStates && event->type == IOET_Update)
        unimplemented("CuiIoWin::processEvent: the debugShiftStates overlay text (CuiTextManager)");
    m_previousShiftState = shiftState;

    bool textIsFocused = false;
    bool navigationIsFocused = false;
    if (UIWidget *const focused = focusedLeafWidget())
    {
        textIsFocused = focused->IsA(TUITextbox) || focused->IsA(TUIText);
        navigationIsFocused = textIsFocused || focused->IsA(TUIComboBox) || focused->IsA(TUIList) || focused->IsA(TUITable);
        UIString dummy;
        if (!modalChat() && focused->GetProperty(UILowerString("CuiIoWinNoArrow"), dummy))
            textIsFocused = navigationIsFocused = false;
    }

    switch (event->type)
    {
    case IOET_WindowOpen:
    case IOET_WindowClose:
    case IOET_WindowKill:
    case IOET_Prepare:
    case IOET_InputReset:
    case IOET_Count:
        return IOR_Pass;

    case IOET_Update:
        if (s_deadZoneFlashTime > 0.0f)
            s_deadZoneFlashTime -= event->arg3;
        m_timerTime += event->arg3;                                           // Timer::updateNoReset
        m_inputMap->handleRepeats(event->arg3);
        m_inputMap->beginFrame();
        if (m_modeCallback && m_currentMode != getPointerToggledOn())
        {
            m_modeCallback(m_context);
            m_modeCallback = nullptr;
            m_context = nullptr;
        }
        break;

    case IOET_MouseMove:
        return processMouseMove(*event, msg);

    case IOET_Character:
    {
        touchAwayFromKeyboard();
        if (modalChat() && !m_keyboardInputActive && !textIsFocused && !m_radialMenuActiveHack)
            return IOR_Pass;
        if (!modalChat())
        {
            if (numPadChar(static_cast<unsigned char>(event->arg2)))
            {
                m_ignoreNextNumPadValue = true;
                return IOR_Pass;
            }
            if (numPadValue(static_cast<unsigned char>(event->arg2)) && m_ignoreNextNumPadValue)
            {
                m_ignoreNextNumPadValue = false;
                return IOR_Pass;
            }
        }
        m_ignoreNextNumPadValue = false;
        if (m_radialMenuActiveHack && event->arg2 >= '0' && event->arg2 <= '9')
            s_discardNextKeyDown = true;
        const int c = event->arg2;
        if (c != '\b' && c != '\t' && c != '\n' && c != '~' && c != '`')
        {
            msg.Keystroke = static_cast<unsigned short>(c);
            msg.Type = UIMessage::Character;
            if (msg.Keystroke >= ' ')                                         // control characters do not go this way
            {
                if (!processUiMessage(ui, msg))
                {
                    // nothing took the character: it goes to chat; the focus is cleared so that the chat window (the GroundHud page) catches it
                    UIPage *const root = ui.GetRootPage();
                    if (root)
                    {
                        UIWidget *selected = root->GetFocusedLeafWidget();
                        if (!selected)
                            root->SelectChild(root->GetChild("GroundHud"));
                        else
                        {
                            while (selected && selected != root)
                            {
                                selected->SelectChild(nullptr);
                                selected = dynamic_cast<UIWidget *>(selected->GetParent());
                            }
                        }
                        processUiMessage(ui, msg);
                    }
                }
            }
        }
        return IOR_Block;
    }

    case IOET_KeyDown:
        touchAwayFromKeyboard();
        if (m_keyboardInputActive)
        {
            if (InputMap *const ground = gameInputMap())
            {
                ground->handleInputReset();
                InputMap::BindInfo binding;
                binding.shiftState = shiftState;
                binding.type = InputMap::IT_Key;
                binding.value = event->arg2;
                if (const InputMap::Command *const cmd = ground->getCommandByBinding(binding))
                    // these two commands always work, whatever the input mode
                    if (cmd->name == "CMD_console" || cmd->name == "CMD_uiPointerToggle")
                        ground->executeCommandByName(cmd->name.c_str());
            }
            retval = true;
        }
        if ((textIsFocused && isChatFodder(event->arg2) && !msg.Modifiers.LeftControl && !msg.Modifiers.RightControl) ||
            (navigationIsFocused && (event->arg2 == 0xc7 || event->arg2 == 0xc8 || event->arg2 == 0xc9 || event->arg2 == 0xcb || event->arg2 == 0xcd ||
                                     event->arg2 == 0xcf || event->arg2 == 0xd0 || event->arg2 == 0xd1)) ||
            s_discardNextKeyDown)
            retval = true;
        s_discardNextKeyDown = false;
        break;

    case IOET_KeyUp:
        m_ignoreNextNumPadValue = false;
        if (m_keyboardInputActive)
            retval = true;
        if ((textIsFocused && isChatFodder(event->arg2) && !msg.Modifiers.LeftControl && !msg.Modifiers.RightControl) ||
            (navigationIsFocused && (event->arg2 == 0xc7 || event->arg2 == 0xc8 || event->arg2 == 0xc9 || event->arg2 == 0xcb || event->arg2 == 0xcd ||
                                     event->arg2 == 0xcf || event->arg2 == 0xd0 || event->arg2 == 0xd1)))
            retval = true;
        break;

    case IOET_IMEComposition:
        msg.Type = UIMessage::IMEComposition;
        retval = processUiMessage(ui, msg);
        break;
    case IOET_IMEChangeCandidate:
        CuiMediatorFactory::activate("IMEInput", nullptr, true);
        msg.Type = UIMessage::IMEChangeCandidate;
        retval = processUiMessage(ui, msg);
        break;
    case IOET_IMECloseCandidate:
        CuiMediatorFactory::deactivate("IMEInput", true);
        msg.Type = UIMessage::IMECloseCandidate;
        retval = processUiMessage(ui, msg);
        break;
    case IOET_IMEEndComposition:
        msg.Type = UIMessage::IMEEndComposition;
        retval = processUiMessage(ui, msg);
        break;

    default:                                                                  // joystick events, mouse buttons, SetSystemMouseCursorPosition
        break;
    }

    // the UI input map turned the event (and the held keys) into messages.
    // the loop bound is (getNumberOfMessages > 0) -- `test eax, eax; setg cl` -- so only the first queued message of an event
    // is processed (the source reads `if (const int num = m_messageQueue->getNumberOfMessages () > 0)`). Kept as in the original.
    bool shouldResetInput = false;
    const int count = m_messageQueue->getNumberOfMessages() > 0 ? 1 : 0;
    for (int i = 0; i < count; ++i)
    {
        int message = 0;
        float value = 0.0f;
        m_messageQueue->getMessage(i, &message, &value);
        m_discardCurrentMessage = false;
        if (!parseMessage(message, value, msg))
            continue;
        if (m_discardCurrentMessage)
        {
            m_discardCurrentMessage = false;
            continue;
        }
        if (msg.Type == UIMessage::KeyFirst)
            continue;
        // alt-enter and alt-tab are for the window system
        if ((msg.Type == UIMessage::KeyUp || msg.Type == UIMessage::KeyDown) && (msg.Keystroke == UIMessage::Enter || msg.Keystroke == UIMessage::Tab) &&
            (msg.Modifiers.LeftAlt || msg.Modifiers.RightAlt))
        {
            shouldResetInput = true;
            continue;
        }
        retval = processUiMessage(ui, msg) || retval;
        if (msg.Data != 0)
        {
            // a double click: the down message goes out a second time as a double click message
            if (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::MiddleMouseDown || msg.Type == UIMessage::RightMouseDown)
            {
                msg.Type = msg.Type == UIMessage::LeftMouseDown ? UIMessage::LeftMouseDoubleClick
                                                                 : (msg.Type == UIMessage::MiddleMouseDown ? UIMessage::MiddleMouseDoubleClick : UIMessage::RightMouseDoubleClick);
                retval = processUiMessage(ui, msg) || retval;
            }
        }
        if (!retval && msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Escape)
            retval = (ioWinServices().conversationStop ? ioWinServices().conversationStop() : false) || retval;
        if (msg.Type > UIMessage::IMEFirst && msg.Type < UIMessage::IMELast)
            retval = processUiMessage(ui, msg) || retval;
    }
    if (shouldResetInput)
        resetInputMaps();

    updateMouseLookState(event->type, msg);
    if (event->type == IOET_Update || event->type == IOET_MouseButtonUp)
        return IOR_Pass;                                                      // the button up may be for a window below that saw the button down
    return retval ? IOR_Block : IOR_Pass;
}

void CuiIoWin::draw() const
{
    // the scene below this window is drawn between Bloom::preSceneRender and Bloom::postSceneRender
    if (ioWinServices().preSceneRender)
        ioWinServices().preSceneRender();
    IoWin::draw();
    if (ioWinServices().postSceneRender)
        ioWinServices().postSceneRender();
    // new code, no counterpart in the original: the 3D scene ends here, the overlays and the UI follow (SceneLayerApi.h; the plugin does nothing with
    // every [ClientImprovements] key of its visual upgrades at the default, another plugin is not called)
    Graphics::sceneLayer(SceneLayerApi::E_uiBegins);
    if (ioWinServices().drawGroundSceneOverlays)
        ioWinServices().drawGroundSceneOverlays();                                      // only with a GroundScene
    CuiManager::render();
    if (s_deadZoneFlashTime > 0.0f)
    {
        if ((ioWinServices().isGameSceneActive ? ioWinServices().isGameSceneActive() : false) && !CuiLoadingManager::getFullscreenLoadingEnabled())
        {
            s_flashColor.a = s_deadZoneFlashTime < 1.0f ? s_deadZoneFlashTime : 1.0f;
            Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader().prepareToView(), 0);
            Graphics::drawRectangle(static_cast<int>(m_deadZone.left), static_cast<int>(m_deadZone.top), static_cast<int>(m_deadZone.right), static_cast<int>(m_deadZone.bottom),
                                    s_flashColor);
        }
        else
            s_deadZoneFlashTime = 0.0f;
    }
}
