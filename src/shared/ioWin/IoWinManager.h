// IoWinManager.h -- the input/output window stack and its per-frame event pump.
#ifndef SWG_SHARED_IOWIN_IOWINMANAGER_H
#define SWG_SHARED_IOWIN_IOWINMANAGER_H

#include "IoEvent.h"

class IoWin;
class MemoryBlockManager;

class IoWinManager
{
public:
    typedef bool (*IMEFunctionPointer)(int key);
    typedef bool (*InactivityCallback)(bool inactive);

    static bool               installed;
    static bool               discardInput;
    static IoWin             *top;
    static IoWin             *captured;
    static IoEvent           *firstEvent;
    static IoEvent           *lastEvent;
    static MemoryBlockManager *eventBlockManager;
    static IMEFunctionPointer imeFunction;

    static void install();
    static void remove();
    static void processEvents(float elapsedTime);
    static void draw();
    static bool isPass(IoResult result) { return (static_cast<unsigned>(result) & 1u) != 0; }
    static bool isBlock(IoResult result) { return ((static_cast<unsigned>(result) >> 1) & 1u) != 0; }
    static bool isKill(IoResult result) { return ((static_cast<unsigned>(result) >> 2) & 1u) != 0; }
    static bool haveWindow() { return top != nullptr; }
    static void open(IoWin *window);
    static void close(IoWin *window);
    static void discardUserInputUntilNextProcessEvents() { discardInput = true; }
    static void setDiscardIdenticalJoystickMotionEvents(bool b);
    static bool isDiscardIdenticalJoystickMotionEvents();
    static void registerIMEFunction(IMEFunctionPointer function);   // the retail build simply stores it
    static void registerInactivityCallback(InactivityCallback callback, float timeInSeconds = 1.0f);
    static bool isInactive();

    // enqueue helpers (inlined in the original)
    static void queueInputReset() { enqueueEvent(IOET_InputReset, 0, 0, 0.0f); }
    static void queueCharacter(int keyboard, int character) { enqueueEvent(IOET_Character, keyboard, character, 0.0f); }          // Os hook
    static void queueKeyDown(int keyboard, int key) { enqueueEvent(IOET_KeyDown, keyboard, key, 0.0f); }
    static void queueKeyUp(int keyboard, int key) { enqueueEvent(IOET_KeyUp, keyboard, key, 0.0f); }
    static void queueMouseButtonDown(int mouse, int button) { enqueueEvent(IOET_MouseButtonDown, mouse, button, 0.0f); }
    static void queueMouseButtonUp(int mouse, int button) { enqueueEvent(IOET_MouseButtonUp, mouse, button, 0.0f); }
    static void queueMouseTranslateX(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_TranslateX, v); }
    static void queueMouseTranslateY(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_TranslateY, v); }
    static void queueMouseTranslateZ(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_TranslateZ, v); }
    static void queueMouseRotateX(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_RotateX, v); }
    static void queueMouseRotateY(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_RotateY, v); }
    static void queueMouseRotateZ(int mouse, float v) { enqueueEvent(IOET_MouseMove, mouse, IOMT_RotateZ, v); }
    static void queueJoystickTranslateX(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_TranslateX, v); }
    static void queueJoystickTranslateY(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_TranslateY, v); }
    static void queueJoystickTranslateZ(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_TranslateZ, v); }
    static void queueJoystickRotateX(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_RotateX, v); }
    static void queueJoystickRotateY(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_RotateY, v); }
    static void queueJoystickRotateZ(int joystick, float v) { enqueueEvent(IOET_JoystickMove, joystick, IOMT_RotateZ, v); }
    static void queueJoystickPOVHatCentered(int joystick, int hat) { enqueueEvent(IOET_JoystickPovHat, joystick, hat, -1.0f); }
    static void queueJoystickPOVHatOffset(int joystick, int hat, float v) { enqueueEvent(IOET_JoystickPovHat, joystick, hat, v); }
    static void queueJoystickButtonDown(int joystick, int button) { enqueueEvent(IOET_JoystickButtonDown, joystick, button, 0.0f); }
    static void queueJoystickButtonUp(int joystick, int button) { enqueueEvent(IOET_JoystickButtonUp, joystick, button, 0.0f); }
    static void queueJoystickSlider(int joystick, int slider, float v) { enqueueEvent(IOET_JoystickSlider, joystick, slider, v); }
    static void queueSetSystemMouseCursorPosition(int x, int y) { enqueueEvent(IOET_SetSystemMouseCursorPosition, x, y, 0.0f); }  // Os hook
    static void queueIMEComposition() { enqueueEvent(IOET_IMEComposition, 0, 0, 0.0f); }
    static void queueIMEChangeCandidate() { enqueueEvent(IOET_IMEChangeCandidate, 0, 0, 0.0f); }
    static void queueIMECloseCandidate() { enqueueEvent(IOET_IMECloseCandidate, 0, 0, 0.0f); }
    static void queueIMEEndComposition() { enqueueEvent(IOET_IMEEndComposition, 0, 0, 0.0f); }

    // exposed for tests: the raw entry points
    static IoEvent *newEvent(IoEventType eventType, int arg1, int arg2, float arg3);
    static void     deleteEvent(IoEvent *event);
    static void     enqueueEvent(IoEventType eventType, int arg1, int arg2, float arg3);
    static void     close(IoWin *window, bool allowDelete);
    static bool     isActivityEvent(IoEventType eventType);

private:
    IoWinManager();
    IoWinManager(const IoWinManager &);
    IoWinManager &operator=(const IoWinManager &);
};

#endif
