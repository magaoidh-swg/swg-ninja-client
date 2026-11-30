// UIMessage.cpp -- see UIMessage.h.
#include "UIMessage.h"

#include <cctype>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// the initialised statics at (the order of that block is BackSpace, Insert, Delete, LeftArrow, RightArrow, UpArrow, DownArrow, Home
// End, PageUp, PageDown, Tab, Space, Enter, Escape, Copy, Paste, Cut, Undo, SelectAll)
unsigned short UIMessage::BackSpace = 0x1000 | VK_BACK;      // 0x1008
unsigned short UIMessage::Insert = 0x1000 | VK_INSERT;       // 0x102d
unsigned short UIMessage::Delete = 0x1000 | VK_DELETE;       // 0x102e
unsigned short UIMessage::LeftArrow = 0x1000 | VK_LEFT;      // 0x1025
unsigned short UIMessage::RightArrow = 0x1000 | VK_RIGHT;    // 0x1027
unsigned short UIMessage::UpArrow = 0x1000 | VK_UP;          // 0x1026
unsigned short UIMessage::DownArrow = 0x1000 | VK_DOWN;      // 0x1028
unsigned short UIMessage::Home = 0x1000 | VK_HOME;           // 0x1024
unsigned short UIMessage::End = 0x1000 | VK_END;             // 0x1023
unsigned short UIMessage::PageUp = 0x1000 | VK_PRIOR;        // 0x1021
unsigned short UIMessage::PageDown = 0x1000 | VK_NEXT;       // 0x1022
unsigned short UIMessage::Tab = 0x1000 | VK_TAB;             // 0x1009
unsigned short UIMessage::Space = ' ';                       // 0x20
unsigned short UIMessage::Enter = '\r';                      // 0x0d
unsigned short UIMessage::Escape = 27;                       // 0x1b
unsigned short UIMessage::Copy = 0x1000 | 'c';               // 0x1063
unsigned short UIMessage::Paste = 0x1000 | 'v';              // 0x1076
unsigned short UIMessage::Cut = 0x1000 | 'x';                // 0x1078
unsigned short UIMessage::Undo = 0x1000 | 'z';               // 0x107a
unsigned short UIMessage::SelectAll = 0x1000 | 'a';          // 0x1061

UIMessage::UIMessage() : Type(KeyFirst), Modifiers(), Keystroke(0), Data(0), MouseCoords(), DragSource(nullptr), DragObject(nullptr), DragTarget(nullptr) {}

// control held and the (lower-cased) keystroke is the given letter
bool UIMessage::IsKeyCommand(unsigned short lowerCode) const
{
    if (Modifiers.LeftControl || Modifiers.RightControl)
        return (Keystroke < 128 ? std::tolower(static_cast<int>(Keystroke)) : static_cast<int>(Keystroke)) == static_cast<int>(lowerCode);   // C-locale tolower
    return false;
}

bool UIMessage::IsCutCommand() const { return Keystroke == Cut || IsKeyCommand('x'); }
bool UIMessage::IsCopyCommand() const { return Keystroke == Copy || IsKeyCommand('c'); }
bool UIMessage::IsPasteCommand() const { return Keystroke == Paste || IsKeyCommand('v'); }
bool UIMessage::IsUndoCommand() const { return Keystroke == Undo || IsKeyCommand('z'); }
bool UIMessage::IsSelectAllCommand() const { return Keystroke == SelectAll || IsKeyCommand('a'); }
bool UIMessage::IsIMEMessage() const { return Type > IMEFirst && Type < IMELast; }

bool UIMessage::CreateFromWindowsMessage(unsigned int uMsg, long wParam, long lParam)
{
    Modifiers.LeftAlt = (GetAsyncKeyState(VK_LMENU) & 0x8000) != 0;
    Modifiers.LeftControl = (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0;
    Modifiers.LeftMouseDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    Modifiers.LeftShift = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
    Modifiers.MiddleMouseDown = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
    Modifiers.RightAlt = (GetAsyncKeyState(VK_RMENU) & 0x8000) != 0;
    Modifiers.RightControl = (GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0;
    Modifiers.RightMouseDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    Modifiers.RightShift = (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
    if (GetSystemMetrics(SM_SWAPBUTTON))
    {
        const bool temp = Modifiers.LeftMouseDown;
        Modifiers.LeftMouseDown = Modifiers.RightMouseDown;
        Modifiers.RightMouseDown = temp;
    }

    MouseCoords.x = static_cast<UIScalar>(static_cast<unsigned short>(lParam & 0xffff));
    MouseCoords.y = static_cast<UIScalar>(static_cast<unsigned short>((static_cast<unsigned long>(lParam) >> 16) & 0xffff));

    switch (uMsg)
    {
    case WM_LBUTTONDBLCLK: Type = LeftMouseDoubleClick; return true;
    case WM_MBUTTONDBLCLK: Type = MiddleMouseDoubleClick; return true;
    case WM_RBUTTONDBLCLK: Type = RightMouseDoubleClick; return true;
    case WM_LBUTTONDOWN: Type = LeftMouseDown; return true;
    case WM_LBUTTONUP: Type = LeftMouseUp; return true;
    case WM_MBUTTONDOWN: Type = MiddleMouseDown; return true;
    case WM_MBUTTONUP: Type = MiddleMouseUp; return true;
    case WM_RBUTTONDOWN: Type = RightMouseDown; return true;
    case WM_RBUTTONUP: Type = RightMouseUp; return true;
    case WM_MOUSEMOVE: Type = MouseMove; return true;

    case WM_CHAR:
        Type = Character;
        Keystroke = static_cast<unsigned short>(wParam);
        return true;

    case WM_IME_CHAR:
    {
        Type = Character;
        const char ansiChars[2] = { static_cast<char>((wParam >> 8) & 0xff), static_cast<char>(wParam & 0xff) };
        wchar_t u = 0;
        if (MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, ansiChars, 2, &u, 1))
        {
            Keystroke = static_cast<unsigned short>(u);
            return true;
        }
        return false;
    }

    case WM_KEYUP:
    case WM_KEYDOWN:
    {
        switch (wParam)
        {
        case VK_BACK: Keystroke = BackSpace; break;
        case VK_INSERT: Keystroke = Insert; break;
        case VK_DELETE: Keystroke = Delete; break;
        case VK_LEFT: Keystroke = LeftArrow; break;
        case VK_RIGHT: Keystroke = RightArrow; break;
        case VK_UP: Keystroke = UpArrow; break;
        case VK_DOWN: Keystroke = DownArrow; break;
        case VK_HOME: Keystroke = Home; break;
        case VK_END: Keystroke = End; break;
        case VK_PRIOR: Keystroke = PageUp; break;
        case VK_NEXT: Keystroke = PageDown; break;
        case VK_TAB: Keystroke = Tab; break;
        default:
        {
            BYTE keyboardState[256];
            WORD outChars = 0;
            GetKeyboardState(keyboardState);
            if (ToAscii(static_cast<UINT>(wParam), (static_cast<UINT>(lParam) >> 15) & 0xff, keyboardState, &outChars, 0) != 1)
                return false;
            Keystroke = static_cast<unsigned short>(outChars & 0xff);
            break;
        }
        }
        if (uMsg == WM_KEYDOWN)
            Type = (lParam & 0xffff) != 0 ? KeyRepeat : KeyDown;
        else
            Type = KeyUp;
        return true;
    }
    default:
        return false;
    }
}
