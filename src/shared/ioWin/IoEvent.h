// IoEvent.h -- IoResult / IoEventType / IoMovementType / IoEvent (the "IoWin.def" of the original sharedIoWin library).
#ifndef SWG_SHARED_IOWIN_IOEVENT_H
#define SWG_SHARED_IOWIN_IOEVENT_H

#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

const int IOR_PASS_BIT  = 1;   // 0001
const int IOR_BLOCK_BIT = 2;   // 0010
const int IOR_KILL_BIT  = 4;   // 0100

// What a window tells the IoWinManager after it processed an event (tested as bit flags: result & 1 -> pass on, result >> 2 & 1 -> kill).
enum IoResult
{
    IOR_Pass        = IOR_PASS_BIT,
    IOR_PassKillMe  = IOR_PASS_BIT | IOR_KILL_BIT,
    IOR_Block       = IOR_BLOCK_BIT,
    IOR_BlockKillMe = IOR_BLOCK_BIT | IOR_KILL_BIT
};

enum IoEventType
{
    IOET_WindowOpen,                    //  0 window put on top of the stack
    IOET_WindowClose,                   //  1 window removed from the stack
    IOET_WindowKill,                    //  2 shutdown: sent to every open window
    IOET_Prepare,                       //  3 once per frame, first
    IOET_Update,                        //  4 once per frame, arg3 = elapsed seconds
    IOET_InputReset,                    //  5
    IOET_Character,                     //  6 arg1 = keyboard, arg2 = character
    IOET_KeyDown,                       //  7 arg1 = keyboard, arg2 = key
    IOET_KeyUp,                         //  8
    IOET_JoystickMove,                  //  9 arg1 = joystick, arg2 = IoMovementType, arg3 = offset
    IOET_JoystickButtonDown,            // 10
    IOET_JoystickButtonUp,              // 11
    IOET_JoystickPovHat,                // 12 arg1 = joystick, arg2 = hat, arg3 = angle (-1 centered)
    IOET_JoystickSlider,                // 13 arg1 = joystick, arg2 = slider, arg3 = value
    IOET_MouseMove,                     // 14 arg1 = mouse, arg2 = IoMovementType, arg3 = amount
    IOET_MouseButtonDown,               // 15
    IOET_MouseButtonUp,                 // 16
    IOET_SetSystemMouseCursorPosition,  // 17 arg1 = x, arg2 = y
    IOET_IMEComposition,                // 18
    IOET_IMEChangeCandidate,            // 19
    IOET_IMECloseCandidate,             // 20
    IOET_IMEEndComposition,             // 21
    IOET_Count
};

enum IoMovementType
{
    IOMT_TranslateX,
    IOMT_TranslateY,
    IOMT_TranslateZ,
    IOMT_RotateX,
    IOMT_RotateY,
    IOMT_RotateZ
};

class IoWinManager;

struct IoEvent
{
    friend class IoWinManager;
private:
    IoEvent *next;      // +0x00 only valid while queued inside the IoWinManager
public:
    IoEventType type;   // +0x04
    int         arg1;   // +0x08
    int         arg2;   // +0x0c
    float       arg3;   // +0x10
};

SWG_ORIGINAL_LAYOUT(sizeof(IoEvent) == 0x14, "IoEvent is a 0x14 byte pool element");

#endif
