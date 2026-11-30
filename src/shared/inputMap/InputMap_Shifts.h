// InputMap_Shifts.h -- the shift-key table of an InputMap (which keys/mouse/joystick buttons act as shifts and which shift bits they set).
#ifndef SWG_SHARED_INPUTMAP_INPUTMAP_SHIFTS_H
#define SWG_SHARED_INPUTMAP_INPUTMAP_SHIFTS_H

#include "InputMap.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct InputMap::Shifts
{
    struct Button
    {
        int             button;
        const Command  *cmd;
        uint32          bits;
    };

    struct Joystick
    {
        uint32  numberOfJoystickButtons;
        Button *joystickButton;
        Joystick() : numberOfJoystickButtons(0), joystickButton(nullptr) {}
        ~Joystick()
        {
            delete[] joystickButton;
            joystickButton = nullptr;
        }
    };

    uint32   numberOfKeys;
    Button  *key;
    uint32   numberOfMouseButtons;
    Button  *mouseButton;
    Joystick joystick[MAX_JOYSTICKS];

    Shifts();
    ~Shifts();

    void load_0006(const InputMap &imap, Iff &iff);
    void write_0006(class IffWriter &iff) const;
    void copy(const Shifts &rhs);
    void getCommandBindings(std::vector<BindInfo> &biv, const Command *cmd) const;
    void removeBindings(const Command &cmd);

private:
    Shifts(const Shifts &);
    Shifts &operator=(const Shifts &);
};

SWG_ORIGINAL_LAYOUT(sizeof(InputMap::Shifts) == 0x18, "Shifts is 0x18 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(InputMap::Shifts::Button) == 0x0c, "Shifts::Button is 0x0c bytes");

#endif
