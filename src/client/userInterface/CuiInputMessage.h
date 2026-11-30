// CuiInputMessage.h -- the messages of input/ui_inputmap.iff (CuiM_*) and the shift state bits of the CuiIoWin's input map.
#ifndef SWG_CLIENT_USERINTERFACE_CUIINPUTMESSAGE_H
#define SWG_CLIENT_USERINTERFACE_CUIINPUTMESSAGE_H

enum
{
    CuiM_BITS_MENU = 0x0001,
    CuiM_BITS_CTRL = 0x0002,
    CuiM_BITS_SHIFT = 0x0004,
    CuiM_BITS_MOUSE_L = 0x0010,
    CuiM_BITS_MOUSE_M = 0x0020,
    CuiM_BITS_MOUSE_R = 0x0040
};

enum
{
    CuiM_None = 0,
    CuiM_BackSpace,        // 1
    CuiM_Insert,
    CuiM_Delete,
    CuiM_LeftArrow,
    CuiM_RightArrow,
    CuiM_UpArrow,
    CuiM_DownArrow,
    CuiM_Home,
    CuiM_End,
    CuiM_PageUp,           // 10
    CuiM_PageDown,
    CuiM_Tab,
    CuiM_Space,
    CuiM_Enter,
    CuiM_Escape,           // 15
    CuiM_MouseLeft,        // 16
    CuiM_MouseMiddle,
    CuiM_MouseRight,
    CuiM_Mouse4,
    CuiM_Mouse5,
    CuiM_Mouse6,
    CuiM_Mouse7,
    CuiM_Mouse8,
    CuiM_MouseWheelUp,
    CuiM_MouseWheelDown,   // 25
    CuiM_JoyAxisX,         // 26
    CuiM_JoyAxisY,
    CuiM_Console,          // 28
    CuiM_InputToggleDown,
    CuiM_InputToggleUp,
    CuiM_Copy,             // 31
    CuiM_Cut,
    CuiM_Paste,
    CuiM_Undo,
    CuiM_Help              // 35
};

#endif
