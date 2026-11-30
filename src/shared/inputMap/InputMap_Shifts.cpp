// InputMap_Shifts.cpp -- see InputMap_Shifts.h for the layout.
#include "InputMap_Shifts.h"

#include "IffWriter.h"
#include "InputMap_Command.h"
#include "Iff.h"

#include <cstring>

namespace
{
    const Tag TAG_KEY  = TAG_STR("KEY ");
    const Tag TAG_MOSB = TAG_STR("MOSB");
    const Tag TAG_JOYB = TAG_STR("JOYB");
    const Tag TAG_DATA = TAG_STR("DATA");

    typedef InputMap::Shifts::Button ShiftButton;

    // reads `button`, `bits`, then the command name; an unknown name leaves a null command (no warning in the retail build)
    void loadButtons(const InputMap &imap, Iff &iff, uint32_t &num, ShiftButton *&buttons)
    {
        num = static_cast<uint32_t>(iff.getNumberOfBlocksLeft());
        if (num)
        {
            buttons = new ShiftButton[num];
            for (uint32_t i = 0; i < num; ++i)
            {
                iff.enterChunk(TAG_DATA);
                buttons[i].button = iff.read_int32();
                buttons[i].bits = iff.read_uint32();
                const std::string name = iff.read_string();
                buttons[i].cmd = imap.findCommandByName(name.c_str(), true);
                iff.exitChunk();
            }
        }
    }

    // three copies of this loop
    void writeButtons(IffWriter &iff, uint32_t num, const ShiftButton *buttons)
    {
        if (buttons)
        {
            for (uint32_t i = 0; i < num; ++i)
            {
                iff.insertChunk(TAG_DATA);
                iff.insertChunkData<int32_t>(buttons[i].button);
                iff.insertChunkData<uint32_t>(buttons[i].bits);
                iff.insertChunkString(buttons[i].cmd ? buttons[i].cmd->name.c_str() : "");
                iff.exitChunk();
            }
        }
    }

    void getArrayCommandBindings(std::vector<InputMap::BindInfo> &biv, const InputMap::Command *cmd, InputMap::InputType type, uint32_t num,
                                 const ShiftButton *buttons)
    {
        for (uint32_t j = 0; j < num; ++j)
            if (cmd == buttons[j].cmd)
                biv.push_back(InputMap::BindInfo(0, type, buttons[j].button));
    }
}

InputMap::Shifts::Shifts() : numberOfKeys(0), key(nullptr), numberOfMouseButtons(0), mouseButton(nullptr) {}

InputMap::Shifts::~Shifts()
{
    delete[] key;
    key = nullptr;
    delete[] mouseButton;
    mouseButton = nullptr;
}

void InputMap::Shifts::load_0006(const InputMap &imap, Iff &iff)
{
    if (iff.enterForm(TAG_KEY))
    {
        loadButtons(imap, iff, numberOfKeys, key);
        iff.exitForm();
    }
    if (iff.enterForm(TAG_MOSB))
    {
        loadButtons(imap, iff, numberOfMouseButtons, mouseButton);
        iff.exitForm();
    }
    if (iff.enterForm(TAG_JOYB))
    {
        loadButtons(imap, iff, joystick[0].numberOfJoystickButtons, joystick[0].joystickButton);
        iff.exitForm();
    }
}

void InputMap::Shifts::write_0006(IffWriter &iff) const
{
    iff.insertForm(TAG_KEY);
    writeButtons(iff, numberOfKeys, key);
    iff.exitForm();
    iff.insertForm(TAG_MOSB);
    writeButtons(iff, numberOfMouseButtons, mouseButton);
    iff.exitForm();
    iff.insertForm(TAG_JOYB);
    writeButtons(iff, joystick[0].numberOfJoystickButtons, joystick[0].joystickButton);
    iff.exitForm();
}

// the destination is a fresh Shifts; the rhs arrays are duplicated
void InputMap::Shifts::copy(const Shifts &rhs)
{
    numberOfKeys = rhs.numberOfKeys;
    numberOfMouseButtons = rhs.numberOfMouseButtons;
    key = nullptr;
    mouseButton = nullptr;
    if (rhs.numberOfKeys)
    {
        key = new Button[rhs.numberOfKeys];
        std::memcpy(key, rhs.key, rhs.numberOfKeys * sizeof(Button));
    }
    if (rhs.numberOfMouseButtons)
    {
        mouseButton = new Button[rhs.numberOfMouseButtons];
        std::memcpy(mouseButton, rhs.mouseButton, rhs.numberOfMouseButtons * sizeof(Button));
    }
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
    {
        const Joystick &joy = rhs.joystick[j];
        Joystick &dst = joystick[j];
        dst.numberOfJoystickButtons = joy.numberOfJoystickButtons;
        dst.joystickButton = nullptr;
        if (joy.numberOfJoystickButtons)
        {
            dst.joystickButton = new Button[joy.numberOfJoystickButtons];
            std::memcpy(dst.joystickButton, joy.joystickButton, joy.numberOfJoystickButtons * sizeof(Button));
        }
    }
}

void InputMap::Shifts::getCommandBindings(std::vector<BindInfo> &biv, const Command *cmd) const
{
    getArrayCommandBindings(biv, cmd, IT_Key, numberOfKeys, key);
    getArrayCommandBindings(biv, cmd, IT_MouseButton, numberOfMouseButtons, mouseButton);
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
        getArrayCommandBindings(biv, cmd, IT_JoyButton, joystick[j].numberOfJoystickButtons, joystick[j].joystickButton);
}

// keys and mouse buttons only -- joystick shift buttons keep their command, as in the original
void InputMap::Shifts::removeBindings(const Command &cmd)
{
    for (uint32 i = 0; i < numberOfKeys; ++i)
        if (key[i].cmd == &cmd)
            key[i].cmd = nullptr;
    for (uint32 i = 0; i < numberOfMouseButtons; ++i)
        if (mouseButton[i].cmd == &cmd)
            mouseButton[i].cmd = nullptr;
}
