// UIMessage.h -- the input message the UI library routes to its widgets (key, character, mouse, drag, IME).
#ifndef SWG_CLIENT_UI_UIMESSAGE_H
#define SWG_CLIENT_UI_UIMESSAGE_H

#include "UITypes.h"

#include <cstddef>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class UIWidget;

struct UIMessageModifierData
{
    UIMessageModifierData()
        : LeftShift(false), RightShift(false), LeftControl(false), RightControl(false), LeftAlt(false), RightAlt(false), LeftMouseDown(false),
          MiddleMouseDown(false), RightMouseDown(false)
    {
    }

    bool isShiftDown() const { return LeftShift || RightShift; }
    bool isControlDown() const { return LeftControl || RightControl; }
    bool isAltDown() const { return LeftAlt || RightAlt; }

    bool LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt, LeftMouseDown, MiddleMouseDown, RightMouseDown;
};

struct UIMessage
{
    // special keystrokes (0x1000 | virtual key) and the characters the UI treats specially; initialised data in the exe
    static unsigned short BackSpace, Insert, Delete, LeftArrow, RightArrow, UpArrow, DownArrow, Home, End, PageUp, PageDown, Tab, Space, Enter, Escape, Copy,
        Paste, Cut, Undo, SelectAll;

    enum MessageType
    {
        KeyFirst = 0,
        KeyDown,                 // 1
        KeyUp,                   // 2
        KeyRepeat,               // 3
        Character,               // 4
        KeyLast,                 // 5
        MouseFirst,              // 6
        LeftMouseDown,           // 7
        MiddleMouseDown,         // 8
        RightMouseDown,          // 9
        MouseLastFocusChanger,   // 10
        LeftMouseDoubleClick,    // 11
        MiddleMouseDoubleClick,  // 12
        RightMouseDoubleClick,   // 13
        LeftMouseUp,             // 14
        MiddleMouseUp,           // 15
        RightMouseUp,            // 16
        MouseLastButton,         // 17
        MouseMove,               // 18
        MouseEnter,              // 19
        MouseExit,               // 20
        MouseWheel,              // 21
        ContextRequest,          // 22
        MouseLast,               // 23
        DragFirst,               // 24
        DragStart,
        DragEnd,
        DragCancel,
        DragOver,
        DragLast,                // 29
        IMEFirst,                // 30
        IMEComposition,
        IMEChangeCandidate,
        IMECloseCandidate,
        IMEEndComposition,
        IMELast,                 // 35
        NumMessages
    };

    typedef UIMessageModifierData ModifierData;

    UIMessage();

    bool IsKeyMessage() const { return Type >= KeyFirst && Type <= KeyLast; }
    bool IsMouseMessage() const { return Type >= MouseFirst && Type <= MouseLast; }
    bool IsMouseButtonMessage() const { return Type >= MouseFirst && Type <= MouseLastButton; }
    bool IsDragMessage() const { return Type >= DragFirst && Type <= DragLast; }
    bool IsCharacterMessage() const { return Type == Character; }
    bool IsMouseDownCommand() const { return Type == LeftMouseDown || Type == MiddleMouseDown || Type == RightMouseDown; }
    bool IsMouseUpCommand() const { return Type == LeftMouseUp || Type == MiddleMouseUp || Type == RightMouseUp; }
    bool MovesFocus() const { return Type >= MouseFirst && Type <= MouseLastFocusChanger && Type != LeftMouseUp && Type != MiddleMouseUp && Type != RightMouseUp; }

    bool IsCutCommand() const;
    bool IsCopyCommand() const;
    bool IsPasteCommand() const;
    bool IsUndoCommand() const;
    bool IsSelectAllCommand() const;
    bool IsIMEMessage() const;

    // fills the message from a Windows message (modifier state, mouse position, key / character); false for a message the UI ignores
    bool CreateFromWindowsMessage(unsigned int uMsg, long wParam, long lParam);

    MessageType Type;
    ModifierData Modifiers;
    unsigned short Keystroke;
    short Data;
    UIPoint MouseCoords;
    UIWidget *DragSource;
    UIWidget *DragObject;
    UIWidget *DragTarget;

private:
    bool IsKeyCommand(unsigned short lowerCode) const;
};

SWG_ORIGINAL_LAYOUT(sizeof(UIMessage) == 0x28 && offsetof(UIMessage, Modifiers) == 0x04 && offsetof(UIMessage, Keystroke) == 0x0e && offsetof(UIMessage, Data) == 0x10 &&
                  offsetof(UIMessage, MouseCoords) == 0x14,
                    "UIMessage layout (binary: type +0, modifier bytes +4, keystroke +0xe, data +0x10, mouse +0x14)");

#endif
