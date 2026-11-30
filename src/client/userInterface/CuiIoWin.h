// CuiIoWin.h -- the IoWin that sits on top of the window stack and feeds every input event to the UI; owns the "pointer / keyboard / toggle input" state the
// mediators claim, the dead zone and the screen center used by mouse look.
//
// Implemented: construction (the mouse cursor, the 10 message input queue and the InputMap "input/ui_inputmap.iff", the CuiM_Enter / CuiM_Escape key
// lookup), the pointer / keyboard / toggle claims, requestPointer / requestKeyboard, the dead zone and screen center, the static dead-zone size and mouse look state, the
// message names and the key classification, draw, parseMessage, processEvent, the mouse look state update and
// resetInputMaps.  The collaborators in other libraries (the ground scene and its input map, CuiPreferences, the conversation manager, the away-from-keyboard
// timer, the chat console) are reached through CuiIoWin::Services; a missing hook behaves as the neutral value and is logged once as UNIMPLEMENTED.
//
// Layout:  +0c bool pointerInputActive  +0d bool keyboardInputActive  +0e bool inputToggleActive  +10 MouseCursor *  +14 MessageQueue *  +18 InputMap *  +1c Timer *
//   +20 bool discardCurrentMessage  +21 bool ignoreNextNumPad  +24 KeyRepeatTimer * (map message -> time the key went down)  +28 bool processChatInput
//   +2c int pointerToggledCount  +30 int keyboardRequestCount  +34 bool radialMenuActiveHack  +38 Emitter *  +3c UIRect deadZone  +4c UIPoint screenCenter
//   +54 ModeCallback  +58 void *context  +5c bool currentMode  +60 Callback * (console)  +64 uint previousShiftState
#ifndef SWG_CLIENT_USERINTERFACE_CUIIOWIN_H
#define SWG_CLIENT_USERINTERFACE_CUIIOWIN_H

#include "IoWin.h"
#include "UIMessage.h"
#include "UITypes.h"

#include <functional>
#include <map>

class InputMap;
class MessageQueue;
class MouseCursor;
class UIWidget;
namespace MessageDispatch
{
    class Emitter;
}

class CuiIoWin : public IoWin
{
public:
    struct Messages
    {
        static const char *const MOUSE_HIT_EDGE;
        static const char *const POINTER_INPUT_TOGGLED;
        static const char *const KEYBOARD_INPUT_TOGGLED;
        static const char *const CONTROL_KEY_DOWN;
        static const char *const CONTROL_KEY_UP;
    };

    enum MouseLookState { MouseLookState_Disabled, MouseLookState_Camera, MouseLookState_Avatar, MouseLookState_Move };

    // The collaborators the original reaches through globals.  Every hook is optional; a missing one is a no-op and logged once as UNIMPLEMENTED.
    struct Services
    {
        std::function<UISize()> getRenderTargetSize;                       // height, width of the current render target
        std::function<UISize()> getUiRootSize;                             // UIManager root page size
        std::function<UIPoint()> getUiMouseLocation;                       // the UIManager's mouse location
        std::function<void(const UIPoint &)> uiReleaseMouseLock;           // UIPage mouse lock helper
        std::function<void()> uiClearMouseCapture;
        std::function<void(int, int)> mouseCursorSetPosition;
        std::function<UIPoint()> mouseCursorGetPosition;                   // the mouse cursor's x / y
        std::function<void(int, int)> uiSendMouseMove;                     // UIManager::ProcessMessage of a type 0x12 message
        std::function<bool()> isGameSceneActive;
        std::function<bool()> isHudSceneTypeSpace;
        std::function<bool()> getUseModelessInterface;                     // CuiPreferences
        std::function<bool()> getMouseModeDefault;                         // CuiPreferences
        std::function<void(bool)> uiSetDrawCursor;                         // UIManager::SetDrawCursor
        std::function<bool()> isScreenCenterFixed;                         // the scene wants the fixed center
        std::function<void()> preSceneRender;                              // Bloom::preSceneRender before the windows below draw
        std::function<void()> postSceneRender;                             // Bloom::postSceneRender after them

        // ---- input ---------------------------------------------------------------------------------------------------------------------------------------
        std::function<InputMap *()> getGameInputMap;                       // the GroundScene's input map; null without a ground scene
        std::function<bool()> getModalChat;                                // CuiPreferences
        std::function<bool()> getUseSwgMouseMap;                           // CuiPreferences (picks the mouse button -> look state table)
        std::function<bool()> getPointerModeMouseCameraEnabled;            // CuiPreferences
        std::function<void()> touchAwayFromKeyboard;
        std::function<bool()> conversationStop;
        std::function<bool()> hasGroundScene;                              // dynamic_cast<GroundScene *>(Game::getScene()) != null
        std::function<bool()> isFirstPerson;                               // on that scene
        std::function<bool()> getInvertMouseLook;
        std::function<void()> drawGroundSceneOverlays;                     // the scene's screen effects / overlays
        std::function<float()> getElapsedTime;                             // Game::getElapsedTime; the CuiMediatorHost one when missing
        std::function<bool(unsigned char)> isNumPadChar;
        std::function<bool(unsigned char)> isNumPadValue;
        std::function<UIWidget *()> getFocusedLeafWidget;                  // UIManager::GetFocusedLeafWidget; default: the UIManager
        std::function<bool()> getJoystickMovesPointer;
        // CuiActionManager::performAction(CuiActions::onPointerToggled "onPointerToggled", L""), the last statement of setPointerInputActive (the
        // action manager lives above this library)
        std::function<void()> performPointerToggledAction;
    };

    static Services &services();

    CuiIoWin();
    virtual ~CuiIoWin();

    // ---- claims (CuiMediator / CuiMessageBox set them through CuiManager::InputManager) ------------------------------------------------------------
    void setPointerInputActive(bool b);
    void setKeyboardInputActive(bool b);
    void setInputToggleActive(bool b) { m_inputToggleActive = b; }        // inline (CuiManager writes +0xe)
    bool getPointerInputActive() const { return m_pointerInputActive; }
    bool getKeyboardInputActive() const { return m_keyboardInputActive; }
    bool getInputToggleActive() const { return m_inputToggleActive; }

    void setPointerToggledOn(bool b);                                     // the argument 0 clears the count
    bool getPointerToggledOn() const { return m_pointerToggledCount > 0; }
    void requestPointer(bool b);
    void requestKeyboard(bool b);
    int getPointerToggledCount() const { return m_pointerToggledCount; }
    int getKeyboardRequestCount() const { return m_keyboardRequestCount; }

    // ---- dead zone / screen center ----------------------------------------------------------------------------------------------------------------
    const UIRect &getDeadZone() const { return m_deadZone; }
    void setDeadZone(const UISize &size);
    void resetDeadZone();
    void getScreenCenter(UIPoint &screenCenter) const;
    void setScreenCenter(const UIPoint &center, bool keepMouseOffset);
    void resetScreenCenter();
    void getScreenCenterDefault(UIPoint &screenCenter) const;
    void getScreenCenterOffset(UIPoint &screenCenter) const;
    void getCursorLocation(UIPoint &pt) const;
    void warpCursor(int x, int y);

    typedef void (*ModeCallback)(void *context);
    void setModeCallback(ModeCallback modeCallback, void *context);
    MessageDispatch::Emitter &getEmitter() const { return *m_emitter; }
    bool getProcessChatInput() const { return m_processChatInput; }
    void setProcessChatInput(bool b) { m_processChatInput = b; }
    bool getRadialMenuActiveHack() const { return m_radialMenuActiveHack; }
    void setRadialMenuActiveHack(bool b) { m_radialMenuActiveHack = b; }

    // ---- input -------------------------------------------------------------------------------------------------------------------------------------
    // translates one message of the UI input map (CuiM_*) and its value into the UIMessage; false when the message is not for the UI right now
    bool parseMessage(int message, float value, UIMessage &msg);
    // a receiver of the events processEvent emits can call this to drop the message being processed
    void discardCurrentMessage() { m_discardCurrentMessage = true; }
    void resetInputMaps();
    // With the modeless interface off nothing happens; otherwise a mouse button event moves the mouse look state.
    void updateMouseLookState(int eventType, const UIMessage &msg);
    // the callback of CuiM_Console (0x60); the original keeps a Callback object the chat console connects to
    void setConsoleCallback(const std::function<void()> &callback) { m_consoleCallback = callback; }
    const std::function<void()> &getConsoleCallback() const { return m_consoleCallback; }      // +0x60
    MouseCursor &getMouseCursor() const { return *m_mouseCursor; }
    InputMap &getInputMap() const { return *m_inputMap; }
    MessageQueue &getMessageQueue() const { return *m_messageQueue; }
    // ConfigClientUserInterface joystickMovesPointer
    static void setJoystickMovesPointer(bool b);

    // ---- static state ------------------------------------------------------------------------------------------------------------------------------
    static int getDeadZoneSize();
    static int getDeadZoneSizeUsable();
    static void setDeadZoneSize(int xy);
    // ConfigClientUserInterface value read by the constructor (ClientUserInterface/reticleDeadZoneSizeX, default 200;
    // the second value the config getter returns is not used)
    static void setConfiguredDeadZone(int size);
    static void flashDeadZoneInertia();
    static float getDeadZoneFlashTime();
    static MouseLookState getMouseLookState() { return ms_mouseLookState; }
    static MouseLookState getLastMouseLookState() { return ms_lastMouseLookState; }
    static void setMouseLookState(MouseLookState state);
    static bool isChatFodder(int code);
    static bool isAlphaNumeric(int code);
    static int getEscapeKeyCode() { return ms_escapeKeyCode; }
    static int getEnterKeyCode() { return ms_enterKeyCode; }
    static float getDoubleClickTimeoutSecs() { return ms_doubleClickTimeoutSecs; }
    // the click bookkeeping of parseMessage (times, position) and the mouse point processEvent restores
    static void resetStaticInputState();

    virtual IoResult processEvent(IoEvent *event);
    virtual void draw() const;

private:
    CuiIoWin(const CuiIoWin &);
    CuiIoWin &operator=(const CuiIoWin &);

    IoResult processMouseMove(const IoEvent &event, UIMessage &msg);

    bool m_pointerInputActive;                 // +0c
    bool m_keyboardInputActive;                // +0d
    bool m_inputToggleActive;                  // +0e
    MouseCursor *m_mouseCursor;                // +10
    MessageQueue *m_messageQueue;              // +14
    InputMap *m_inputMap;                      // +18
    float m_timerExpiration;                   // +1c Timer: expiration 0 ...
    float m_timerTime;                         // +1c Timer: ... and the time added up by the Update events (the overshoot is time - expiration)
    bool m_discardCurrentMessage;              // +20
    bool m_ignoreNextNumPadValue;              // +21
    std::map<int, float> m_keyRepeatTimer;     // +24 message -> the overshoot when it went down
    bool m_processChatInput;                   // +28
    int m_pointerToggledCount;                 // +2c
    int m_keyboardRequestCount;                // +30
    bool m_radialMenuActiveHack;               // +34
    MessageDispatch::Emitter *m_emitter;       // +38
    UIRect m_deadZone;                         // +3c
    UIPoint m_screenCenter;                    // +4c
    ModeCallback m_modeCallback;               // +54
    void *m_context;                           // +58
    bool m_currentMode;                        // +5c
    std::function<void()> m_consoleCallback;   // +60
    unsigned int m_previousShiftState;         // +64

    static int ms_escapeKeyCode;
    static int ms_enterKeyCode;
    static float ms_doubleClickTimeoutSecs;
    static MouseLookState ms_mouseLookState;
    static MouseLookState ms_lastMouseLookState;
};

#endif
