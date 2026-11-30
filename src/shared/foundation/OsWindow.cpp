// OsWindow.cpp -- the window part of Os: window creation, message pump, window procedure and the callback hook slots.
#include "Os.h"
#include "AutomatedDesktop.h"
#include "Clock.h"
#include "Fatal.h"
#include "FloatingPointUnit.h"

#include <cstdlib>
#include <cstring>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

SWG_PORTABLE_LAYOUT(sizeof(Os::Rect) == sizeof(RECT), "Os::Rect is a RECT");

namespace
{
    HWND   s_window = nullptr;
    bool   s_createdByOs = false;
    HCURSOR s_cursor = nullptr;
    bool   s_active = false;
    bool   s_mouseInside = false;
    bool   s_captionClicked = false;
    bool   s_quitRequested = false;
    bool   s_suppressAbort = false;
    bool   s_pumpMessages = true;
    std::vector<Os::Rect> s_otherAdapterRects;

    Os::MessageFilterHook s_filterHook = nullptr;
    Os::VoidHook          s_inputLanguageHook = nullptr;
    Os::VoidHook          s_displayModeHook = nullptr;
    Os::VoidHook          s_windowRestoredHook = nullptr;
    Os::RectListHook      s_otherAdapterRectsHook = nullptr;
    Os::BoolHook          s_hardwareCursorHook = nullptr;
    Os::TwoIntHook        s_mouseMoveHook = nullptr;
    Os::TwoIntHook        s_setCursorPositionHook = nullptr;
    Os::TwoIntHook        s_queueCharacterHook = nullptr;
    Os::VoidHook          s_activated2Hook = nullptr;
    Os::VoidHook          s_activateHook = nullptr;
    Os::VoidHook          s_deactivateHook = nullptr;
    Os::VoidHook          s_unusedHook = nullptr;
    Os::DpiMessageHook    s_dpiMessageHook = nullptr;       // new code: no original counterpart

    void __stdcall realPostQuitMessage(int code) { PostQuitMessage(code); }
    void *__stdcall realSetCursor(void *cursor)
    {
        void *previous = nullptr;
        AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), [&]() { previous = SetCursor(static_cast<HCURSOR>(cursor)); });
        return previous;
    }
    int16_t __stdcall realGetKeyState(int key) { return GetKeyState(key); }
    intptr_t __stdcall realDefWindowProc(void *w, unsigned m, uintptr_t wp, intptr_t lp)
    {
        return DefWindowProcA(static_cast<HWND>(w), m, wp, lp);
    }
    int __stdcall realClipCursor(const void *rect)
    {
        int result = TRUE;
        AutomatedDesktop::runIfInteractive(AutomatedDesktop::isHeadless(), [&]() { result = ClipCursor(static_cast<const RECT *>(rect)); });
        return result;
    }
    int __stdcall realMultiByteToWideChar(unsigned cp, unsigned long flags, const char *multi, int multiLength, wchar_t *wide, int wideLength)
    {
        return MultiByteToWideChar(cp, flags, multi, multiLength, wide, wideLength);
    }
    int __stdcall realPeekMessage(void *msg, void *w, unsigned lo, unsigned hi, unsigned remove)
    {
        return PeekMessageA(static_cast<MSG *>(msg), static_cast<HWND>(w), lo, hi, remove);
    }
    int __stdcall realGetMessage(void *msg, void *w, unsigned lo, unsigned hi)
    {
        return static_cast<int>(GetMessageA(static_cast<MSG *>(msg), static_cast<HWND>(w), lo, hi));
    }
    int __stdcall realGetKeyboardState(unsigned char *state) { return GetKeyboardState(state); }
    int __stdcall realTranslateMessage(const void *msg) { return TranslateMessage(static_cast<const MSG *>(msg)); }
    intptr_t __stdcall realDispatchMessage(const void *msg) { return DispatchMessageA(static_cast<const MSG *>(msg)); }

    const Os::WindowApi s_defaultApi = { &realPostQuitMessage, &realSetCursor, &realGetKeyState, &realDefWindowProc, &realClipCursor,
                                         &realMultiByteToWideChar, &realPeekMessage, &realGetMessage, &realTranslateMessage,
                                         &realDispatchMessage, &realGetKeyboardState };
    const Os::WindowApi *s_api = &s_defaultApi;

    // ---- [ClientImprovements] fastMessagePump (new code; Os.h setFastMessagePump) ---------------------------------------------------------------------------------
    bool s_fastPump = false;
}

const Os::WindowApi &Os::getDefaultWindowApi() { return s_defaultApi; }
void Os::setWindowApi(const WindowApi *api) { s_api = api ? api : &s_defaultApi; }

void Os::installWindow(void *instance, const char *windowName, void *icon, void *smallIcon)
{
    install();

    WNDCLASSEXA wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);                                  // 0x30
    wc.style = 0x1000;
    wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&Os::windowProc);
    wc.hInstance = static_cast<HINSTANCE>(instance);
    wc.hIcon = static_cast<HICON>(icon);
    wc.hCursor = nullptr;
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));   // GetStockObject(4)
    wc.lpszClassName = windowName;
    wc.hIconSm = static_cast<HICON>(smallIcon);
    if (RegisterClassExA(&wc) == 0)
        Fatal("RegisterClassEx failed");

    const DWORD exStyle = AutomatedDesktop::isHeadless() ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0;
    s_window = CreateWindowExA(exStyle, windowName, windowName, WS_POPUP, 0, 0, 640, 480, nullptr, nullptr, static_cast<HINSTANCE>(instance), nullptr);
    if (!s_window)
        Fatal("CreateWindow failed");
    s_createdByOs = true;
    s_cursor = LoadCursorA(nullptr, IDC_ARROW);   // 0x7f00
    if (!s_cursor)
        Fatal("LoadCursor failed");
}

void Os::installWithWindowHandle(void *window, bool processMessagePump)
{
    install();
    s_window = static_cast<HWND>(window);
    s_pumpMessages = processMessagePump;
}

void *Os::getWindowHandle() { return s_window; }
bool Os::isWindowCreatedByOs() { return s_createdByOs; }
bool Os::wasQuitRequested() { return s_quitRequested; }
bool Os::isApplicationActive() { return s_active; }
void Os::setSuppressAbort() { s_suppressAbort = true; }

// a child thread records its death and exits; the main thread aborts through the CRT unless suppressed
void Os::abort()
{
    if (!isMainThread())
    {
        setChildThreadDied(true);
        ExitThread(1);
    }
    if (!s_suppressAbort)
        std::abort();
}

void Os::setDeactivateHookFunction(VoidHook hook) { s_deactivateHook = hook; }
void Os::setUnusedWindowHook1Function(VoidHook hook) { s_unusedHook = hook; }
void Os::setQueueCharacterHookFunction(TwoIntHook hook) { s_queueCharacterHook = hook; }
void Os::setSetSystemMouseCursorPositionHookFunction(TwoIntHook hook) { s_setCursorPositionHook = hook; }
void Os::setMouseMoveHookFunction(TwoIntHook hook) { s_mouseMoveHook = hook; }
void Os::setActivateHookFunction(VoidHook hook) { s_activateHook = hook; }
void Os::setActivated2HookFunction(VoidHook hook) { s_activated2Hook = hook; }
void Os::setIsHardwareMouseCursorEnabledHookFunction(BoolHook hook) { s_hardwareCursorHook = hook; }
void Os::setGetOtherAdapterRectsHookFunction(RectListHook hook) { s_otherAdapterRectsHook = hook; }
void Os::setWindowRestoredHookFunction(VoidHook hook) { s_windowRestoredHook = hook; }
void Os::setDisplayModeChangedHookFunction(VoidHook hook) { s_displayModeHook = hook; }
void Os::setInputLanguageChangedHookFunction(VoidHook hook) { s_inputLanguageHook = hook; }
void Os::setMessageFilterHookFunction(MessageFilterHook hook) { s_filterHook = hook; }
void Os::setDpiMessageHookFunction(DpiMessageHook hook) { s_dpiMessageHook = hook; }                 // new code: no original counterpart
Os::DpiMessageHook Os::getDpiMessageHookFunction() { return s_dpiMessageHook; }
Os::TwoIntHook Os::getQueueCharacterHookFunction() { return s_queueCharacterHook; }
Os::TwoIntHook Os::getSetSystemMouseCursorPositionHookFunction() { return s_setCursorPositionHook; }

void Os::callHooks(int x, int y)
{
    if (s_setCursorPositionHook)
        s_setCursorPositionHook(x, y);
    if (s_mouseMoveHook)
        s_mouseMoveHook(x, y);
}

bool Os::isNumericKey(unsigned char key)
{
    return (key >= 0x30 && key <= 0x39) || key == 0x2f || key == 0x2a || key == 0x2d || key == 0x2b || key == 0x2e;
}

// GetKeyboardState; for a numeric key the result is true when any numeric-keypad virtual key (VK_NUMPAD0..VK_ADD 0x60..0x6b
// VK_SUBTRACT 0x6d, VK_DECIMAL 0x6e, VK_DIVIDE 0x6f; VK_SEPARATOR 0x6c is not inspected) has a state byte >= 2 (the key-down bit 0x80 set),
// false when all of them are < 2. Non-numeric keys are always false.
bool Os::isNumericKeyWithoutModifier(unsigned char key)
{
    BYTE state[256];
    s_api->getKeyboardState(state);
    if (!isNumericKey(key))
        return false;
    for (int vk = 0x60; vk <= 0x6f; ++vk)
        if (vk != 0x6c && state[vk] >= 2)
            return true;
    return false;
}

// LF becomes CR LF, CF_TEXT, GMEM_MOVEABLE
bool Os::copyTextToClipboard(const char *text)
{
    if (AutomatedDesktop::isHeadless())
        return false;   // Never overwrite the user's real clipboard from a test.
    if (!OpenClipboard(s_window) || !EmptyClipboard())
        return false;
    SIZE_T bytes = 1;
    for (const char *p = text; *p; ++p)
    {
        if (*p == '\n')
            ++bytes;
        ++bytes;
    }
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory)
    {
        CloseClipboard();
        return false;
    }
    char *out = static_cast<char *>(GlobalLock(memory));
    for (const char *p = text; *p; ++p)
    {
        if (*p == '\n')
            *out++ = '\r';
        *out++ = *p;
    }
    if (!GlobalUnlock(memory) && GetLastError() == 0)
    {
        if (SetClipboardData(CF_TEXT, memory))
            return CloseClipboard() != 0;
    }
    else
        GlobalFree(memory);
    return false;
}

intptr_t __stdcall Os::windowProc(void *window, unsigned message, uintptr_t wParam, intptr_t lParam)
{
    const WindowApi &api = *s_api;

    if (s_filterHook && s_filterHook(window, message, wParam, lParam) == 0)
        return 0;

    // the shared "focus lost" and "focus gained" sequences of the original
    struct Local
    {
        static void deactivate(const WindowApi &a)
        {
            a.clipCursor(nullptr);
            s_active = false;
            if (s_deactivateHook)
                s_deactivateHook();
        }
        static void activate()
        {
            s_active = true;
            if (s_activateHook)
                s_activateHook();
            if (s_activated2Hook)
                s_activated2Hook();
        }
    };

    if (message > 0xa0)
    {
        if (message < 0x217)
        {
            if (message == WM_MOVING)   // 0x216
            {
                RECT *rect = reinterpret_cast<RECT *>(lParam);
                if (!s_otherAdapterRects.empty())
                {
                    const size_t count = s_otherAdapterRects.size();
                    for (size_t i = 0; i < count; ++i)
                    {
                        const Rect &other = s_otherAdapterRects[i];
                        const int overlapLeft = rect->right - other.left;     // how far the window reaches into the other rectangle from its left side
                        if (overlapLeft <= 0)
                            continue;
                        const int overlapRight = other.right - rect->left;
                        if (overlapRight <= 0)
                            continue;
                        const int overlapTop = other.bottom - rect->top;
                        if (overlapTop <= 0)
                            continue;
                        const int overlapBottom = rect->bottom - other.top;
                        if (overlapBottom <= 0)
                            continue;
                        if (overlapLeft > overlapRight || overlapLeft > overlapBottom || overlapLeft > overlapTop)
                        {
                            if (overlapRight > overlapBottom || overlapRight > overlapTop)
                            {
                                if (overlapBottom > overlapTop)
                                {
                                    rect->top += overlapTop;
                                    rect->bottom += overlapTop;
                                }
                                else
                                {
                                    rect->top -= overlapBottom;
                                    rect->bottom -= overlapBottom;
                                }
                            }
                            else
                            {
                                rect->left += overlapRight;
                                rect->right += overlapRight;
                            }
                        }
                        else
                        {
                            rect->left -= overlapLeft;
                            rect->right -= overlapLeft;
                        }
                    }
                }
            }
            else if (message == WM_CHAR)   // 0x102
            {
                if (s_queueCharacterHook && (static_cast<uintptr_t>(lParam) & 0x1000000) == 0)
                {
                    char multi[2] = { static_cast<char>(wParam & 0xff), 0 };
                    wchar_t wide[4] = {};
                    const int converted = api.multiByteToWideChar(0, MB_PRECOMPOSED, multi, 2, wide, 4);
                    if (converted > 0)
                    {
                        s_queueCharacterHook(0, wide[0]);
                        return 0;
                    }
                    s_queueCharacterHook(0, static_cast<int>(wParam));
                }
                return 0;
            }
            else if (message == WM_SYSCOMMAND)   // 0x112
            {
                const unsigned command = static_cast<unsigned>(wParam & 0xfff0);
                if (command < 0xf101)
                {
                    if (command == SC_KEYMENU)   // 0xf100
                        return 0;
                    if (command == SC_MOVE)      // 0xf010
                    {
                        Local::deactivate(api);
                        Os::setFrameTimeFrozen(true);
                    }
                    else if (command == SC_CLOSE)   // 0xf060: swallow Alt+F4 (F4 down and Alt/right-Alt down)
                    {
                        if (api.getKeyState(VK_F4) != 0 && (api.getKeyState(VK_MENU) != 0 || api.getKeyState(VK_RMENU) != 0))
                            return 0;
                    }
                }
                else if (command == SC_SCREENSAVE || command == SC_MONITORPOWER)   // 0xf140, 0xf170
                    return 0;
            }
            else if (message == WM_MOUSEMOVE && s_active && window == s_window)   // 0x200
            {
                s_mouseInside = true;
                callHooks(static_cast<int>(static_cast<uintptr_t>(lParam) & 0xffff), static_cast<int>(static_cast<uintptr_t>(lParam) >> 16));
            }
            return api.defWindowProc(window, message, wParam, lParam);
        }

        if (message == WM_ENTERSIZEMOVE)   // 0x231
        {
            if (s_otherAdapterRectsHook)
            {
                s_otherAdapterRects.clear();
                s_otherAdapterRectsHook(&s_otherAdapterRects);
            }
        }
        else if (message == WM_EXITSIZEMOVE)   // 0x232
        {
            Local::activate();
            Os::setFrameTimeFrozen(true);
            if (s_windowRestoredHook)
                s_windowRestoredHook();
        }
        else if (message == WM_IME_CHAR)   // 0x286
        {
            if (!s_queueCharacterHook)
                return 0;
            char multi[2] = { static_cast<char>((wParam >> 8) & 0xff), static_cast<char>(wParam & 0xff) };
            wchar_t wide[2] = {};
            if (api.multiByteToWideChar(0, MB_PRECOMPOSED, multi, 2, wide, 1) != 0)
                s_queueCharacterHook(0, wide[0]);
            return 0;
        }
        else if (s_dpiMessageHook && window == s_window && (message == 0x2e0 || message == 0x2e4))   // new code: WM_DPICHANGED / WM_GETDPISCALEDSIZE
        {
            intptr_t result = 0;
            if (s_dpiMessageHook(window, message, wParam, lParam, &result))
                return result;
        }
        return api.defWindowProc(window, message, wParam, lParam);
    }

    if (message == WM_NCMOUSEMOVE)   // 0xa0
    {
        s_mouseInside = false;
        return api.defWindowProc(window, message, wParam, lParam);
    }

    switch (message)
    {
    case WM_DESTROY:   // 2
        api.postQuitMessage(0);
        return 0;
    case WM_ACTIVATE:   // 6
        if (window != s_window)
            break;
        if (wParam == 0)
        {
            Local::deactivate(api);
            break;
        }
        s_captionClicked = false;
        s_mouseInside = true;
        Os::setFrameTimeFrozen(true);
        Local::activate();
        break;
    case WM_ERASEBKGND:   // 0x14
        return 0;
    case WM_ACTIVATEAPP:   // 0x1c
        if (wParam != 0)
            break;
        Local::deactivate(api);
        break;
    case WM_SETCURSOR:   // 0x20
        if (s_mouseInside && window == s_window)
        {
            if (s_hardwareCursorHook && s_hardwareCursorHook())
                break;
            api.setCursor(nullptr);
        }
        else
            api.setCursor(s_cursor);
        break;
    case WM_MOUSEACTIVATE:   // 0x21
        if (window != s_window)
            break;
        if (static_cast<int16_t>(lParam) == 2)   // HTCAPTION
        {
            s_captionClicked = true;
            break;
        }
        if (static_cast<int16_t>(lParam) == 1)   // HTCLIENT
            Local::activate();
        break;
    case WM_INPUTLANGCHANGE:   // 0x51
        if (s_inputLanguageHook)
            s_inputLanguageHook();
        return 0;
    case WM_DISPLAYCHANGE:   // 0x7e
        if (s_displayModeHook)
            s_displayModeHook();
        break;
    default:
        break;
    }
    return api.defWindowProc(window, message, wParam, lParam);
}

// [ClientImprovements] fastMessagePump (see Os.h setFastMessagePump).  ORIGINAL DESIGN.  The original's loop below with one call per message:
// PeekMessage(PM_REMOVE) takes the message GetMessage would take after PeekMessage(PM_NOREMOVE) found it -- sent messages are handled inside the call as in both of
// those, WM_QUIT is the message GetMessage reports with 0 -- so the same messages are handled in the same order in the same frame, and an empty queue costs the
// same one PeekMessage as in the original's loop.
static bool pumpMessagesFast()
{
    const Os::WindowApi &api = *s_api;
    MSG msg;
    Os::checkChildThreadDied();
    while (api.peekMessage(&msg, nullptr, 0, 0, PM_REMOVE) != 0)
    {
        if (msg.message == WM_QUIT)   // GetMessage's 0
        {
            s_quitRequested = true;
            return false;
        }
        api.translateMessage(&msg);
        api.dispatchMessage(&msg);
    }
    return true;
}

void Os::setFastMessagePump(bool fast) { s_fastPump = fast; }
bool Os::isFastMessagePump() { return s_fastPump; }

// the message-pump branch of Os::update, entered when the pump flag is set. Returns false when WM_QUIT was read.
// With [ClientImprovements] fastMessagePump on, pumpMessagesFast above runs instead; off: this loop, the original's.
bool Os_pumpMessages();   // declared here for Os.cpp (internal)
bool Os_pumpMessages()
{
    if (s_fastPump)
        return pumpMessagesFast();
    const Os::WindowApi &api = *s_api;
    MSG msg;
    Os::checkChildThreadDied();
    int pending = api.peekMessage(&msg, nullptr, 0, 0, 0);
    while (pending != 0)
    {
        const int result = api.getMessage(&msg, nullptr, 0, 0);
        if (result > -1)
        {
            if (result < 1)
            {
                s_quitRequested = true;
                return false;
            }
            api.translateMessage(&msg);
            api.dispatchMessage(&msg);
        }
        pending = api.peekMessage(&msg, nullptr, 0, 0, 0);
    }
    return true;   // always reports "nothing more to do"
}

bool Os_isMessagePumpEnabled();
bool Os_isMessagePumpEnabled() { return s_pumpMessages; }

void Os::setMessagePumpEnabled(bool enabled) { s_pumpMessages = enabled; }
bool Os::getMessagePumpEnabled() { return s_pumpMessages; }
void Os::setApplicationActiveForTesting(bool active) { s_active = active; }
bool Os::getMouseInsideClientForTesting() { return s_mouseInside; }
bool Os::getCaptionClickedForTesting() { return s_captionClicked; }
void Os::setMouseInsideClientForTesting(bool inside) { s_mouseInside = inside; }
void Os::setCaptionClickedForTesting(bool clicked) { s_captionClicked = clicked; }
void Os::setWindowHandleForTesting(void *window, void *cursor)
{
    s_window = static_cast<HWND>(window);
    s_cursor = static_cast<HCURSOR>(cursor);
}

void Os::resetWindowStateForTesting()
{
    s_window = nullptr;
    s_createdByOs = false;
    s_cursor = nullptr;
    s_active = false;
    s_mouseInside = false;
    s_captionClicked = false;
    s_quitRequested = false;
    s_suppressAbort = false;
    s_pumpMessages = true;
    s_otherAdapterRects.clear();
    s_filterHook = nullptr;
    s_inputLanguageHook = nullptr;
    s_displayModeHook = nullptr;
    s_windowRestoredHook = nullptr;
    s_otherAdapterRectsHook = nullptr;
    s_hardwareCursorHook = nullptr;
    s_mouseMoveHook = nullptr;
    s_setCursorPositionHook = nullptr;
    s_queueCharacterHook = nullptr;
    s_activated2Hook = nullptr;
    s_activateHook = nullptr;
    s_deactivateHook = nullptr;
    s_unusedHook = nullptr;
    s_dpiMessageHook = nullptr;
    s_api = &s_defaultApi;
    s_fastPump = false;            // the original's pump
}
