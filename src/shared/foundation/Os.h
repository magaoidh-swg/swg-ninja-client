// Os.h -- operating-system services: the non-window part (Os.cpp) and the window part (OsWindow.cpp).
#ifndef SWG_FOUNDATION_OS_H
#define SWG_FOUNDATION_OS_H

#include <cstdint>
#include <string>
#include <vector>

class Os
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static bool isMainThread();
    static uint32_t getThreadId();
    static uint32_t getProcessId();
    static void sleep(unsigned milliseconds);
    static void setThreadName(uint32_t threadId, const char *name);

    static const char *getProgramName();
    static const char *getShortProgramName();
    static int  getNumberOfProcessors();
    static const std::vector<std::string> &getHardwareInfoLines();    // the four addStaticText lines of install
    static const char *getKeyboardLayoutName();

    static void setProcessPriority(int mode);    // 0 high, 1 normal, 2 idle
    static void checkChildThreadDied();
    static void setChildThreadDied(bool died);

    static bool update();                        // non-window branch
    static int  getNumberOfUpdates();
    static bool isFrameTimeFrozen();
    static void setFrameTimeFrozen(bool frozen);

    static bool writeFile(const char *fileName, const void *data, int length);
    static bool createDirectories(const char *path);
    static bool getAbsolutePath(const char *relative, char *absolute, size_t absoluteSize);
    static bool getUserName(char *buffer, uint32_t *bufferSize);
    static bool openURL(const char *url);

    // ------------------------------------------------------------------------------------------------------------------------------
    // Window part (OsWindow.cpp). HWND/HINSTANCE/HICON are passed as void* so this header stays free of <windows.h>.
    struct Rect { int32_t left, top, right, bottom; };   // == RECT (16 bytes), element of the other-adapter rectangle list
    typedef void (*VoidHook)();
    typedef bool (*BoolHook)();
    typedef void (*TwoIntHook)(int a, int b);
    typedef void (*RectListHook)(std::vector<Rect> *rects);
    // Called first by the window procedure; a zero result swallows the message (the procedure returns 0). stores it.
    typedef int (*MessageFilterHook)(void *window, unsigned message, uintptr_t wParam, intptr_t lParam);

    static void  installWindow(void *instance, const char *windowName, void *icon, void *smallIcon);   // Os::install + RegisterClassEx + CreateWindowEx
    static void  installWithWindowHandle(void *window, bool processMessagePump);
    static void *getWindowHandle();
    static bool  isWindowCreatedByOs();
    static bool  wasQuitRequested();                                                                   // set by update on WM_QUIT
    static bool  isApplicationActive();
    static void  setSuppressAbort();
    static void  abort();                                                                              // non-main thread: flag + ExitThread; main: CRT abort unless suppressed
    static bool  copyTextToClipboard(const char *text);
    static bool  isNumericKey(unsigned char key);
    static bool  isNumericKeyWithoutModifier(unsigned char key);                                       // GetKeyboardState; the retail name is unknown

    static void  setDeactivateHookFunction(VoidHook hook);                 // focus lost / SC_MOVE
    static void  setUnusedWindowHook1Function(VoidHook hook);              // stored, never read in the retail binary
    static void  setQueueCharacterHookFunction(TwoIntHook hook);
    static void  setSetSystemMouseCursorPositionHookFunction(TwoIntHook hook);   // first callee of callHooks
    static void  setMouseMoveHookFunction(TwoIntHook hook);                // second callee of callHooks
    static void  setActivateHookFunction(VoidHook hook);                   // focus gained, called before the second hook
    static void  setActivated2HookFunction(VoidHook hook);                 // focus gained, called second
    static void  setIsHardwareMouseCursorEnabledHookFunction(BoolHook hook);       // WM_SETCURSOR
    static void  setGetOtherAdapterRectsHookFunction(RectListHook hook);   // WM_ENTERSIZEMOVE
    static void  setWindowRestoredHookFunction(VoidHook hook);             // WM_EXITSIZEMOVE, called last
    static void  setDisplayModeChangedHookFunction(VoidHook hook);         // WM_DISPLAYCHANGE
    static void  setInputLanguageChangedHookFunction(VoidHook hook);       // WM_INPUTLANGCHANGE
    static void  setMessageFilterHookFunction(MessageFilterHook hook);
    static TwoIntHook getQueueCharacterHookFunction();
    static TwoIntHook getSetSystemMouseCursorPositionHookFunction();
    // ORIGINAL DESIGN (no slot of the original): WM_DPICHANGED 0x2e0 / WM_GETDPISCALEDSIZE 0x2e4 of the application window, which Windows sends
    // only to a per monitor DPI aware window ([ClientImprovements] dpiAware, DpiAwareness.h).  The hook returns true when it handled the message (*result is then the
    // procedure's result); false, or no hook (the original's path, where the messages never come), passes the message to DefWindowProc.
    typedef bool (*DpiMessageHook)(void *window, unsigned message, uintptr_t wParam, intptr_t lParam, intptr_t *result);
    static void  setDpiMessageHookFunction(DpiMessageHook hook);
    static DpiMessageHook getDpiMessageHookFunction();
    static void  callHooks(int x, int y);                                  // mouse position hooks

    static intptr_t __stdcall windowProc(void *window, unsigned message, uintptr_t wParam, intptr_t lParam);

    // Replaceable operating-system calls of the window code (test seam; the defaults are the real USER32 functions the original imports).
    struct WindowApi
    {
        void     (__stdcall *postQuitMessage)(int exitCode);
        void    *(__stdcall *setCursor)(void *cursor);
        int16_t  (__stdcall *getKeyState)(int virtualKey);
        intptr_t (__stdcall *defWindowProc)(void *window, unsigned message, uintptr_t wParam, intptr_t lParam);
        int      (__stdcall *clipCursor)(const void *rect);
        int      (__stdcall *multiByteToWideChar)(unsigned codePage, unsigned long flags, const char *multi, int multiLength, wchar_t *wide, int wideLength);
        int      (__stdcall *peekMessage)(void *msg, void *window, unsigned min, unsigned max, unsigned remove);
        int      (__stdcall *getMessage)(void *msg, void *window, unsigned min, unsigned max);
        int      (__stdcall *translateMessage)(const void *msg);
        intptr_t (__stdcall *dispatchMessage)(const void *msg);
        int      (__stdcall *getKeyboardState)(unsigned char *state256);
    };
    static const WindowApi &getDefaultWindowApi();
    static void setWindowApi(const WindowApi *api);                        // nullptr restores the default
    // Test seams (no counterpart in the original)
    static void resetWindowStateForTesting();
    static void setWindowHandleForTesting(void *window, void *cursor);
    static void setMessagePumpEnabled(bool enabled);
    static bool getMessagePumpEnabled();
    static void setApplicationActiveForTesting(bool active);
    static bool getMouseInsideClientForTesting();
    static bool getCaptionClickedForTesting();
    static void setMouseInsideClientForTesting(bool inside);
    static void setCaptionClickedForTesting(bool clicked);

    // ---- [ClientImprovements] fastMessagePump (ORIGINAL DESIGN, no counterpart in the original; FrameStartImprovements.h) ------------------------------------
    // Off (the default; the original's path): the pump of -- PeekMessage(PM_NOREMOVE) finds a message, GetMessage takes it, TranslateMessage, DispatchMessage
    // until a PeekMessage finds the queue empty.  On: one PeekMessage(PM_REMOVE) takes the message instead of the two calls; everything else is the same (the
    // same messages in the same order in the same frame; an empty queue costs the same single PeekMessage).
    static void setFastMessagePump(bool fast);
    static bool isFastMessagePump();
};

#endif
