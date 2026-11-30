// InputMap_SparseMap.cpp -- see InputMap_SparseMap.h for the layout.
#include "InputMap_SparseMap.h"

#include "Fatal.h"
#include "IffWriter.h"
#include "InputMap_Command.h"
#include "Iff.h"

#include <cstring>

namespace
{
    const Tag TAG_POV  = TAG_STR("POV ");
    const Tag TAG_MOSB = TAG_STR("MOSB");
    const Tag TAG_JOYB = TAG_STR("JOYB");
    const Tag TAG_KEYS = TAG_STR("KEYS");
    const Tag TAG_JOYX = TAG_STR("JOYX");
    const Tag TAG_JOYS = TAG_STR("JOYS");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_DATA = TAG_STR("DATA");

    typedef InputMap::SparseMap::Entry Entry;

    // Loads keys/mouse/joystick buttons (`type` 1), axes (4), sliders (8) and POV hats (2):
    // the four are the same code in the original. Returns the number of bindings whose command name was not found.
    int loadShiftStuff(const InputMap &imap, Iff &iff, uint32_t shiftState, uint32_t type, uint32_t &num, Entry *&buttons)
    {
        int failCount = 0;
        num = static_cast<uint32_t>(iff.getNumberOfBlocksLeft());
        if (num)
        {
            buttons = new Entry[num];
            for (uint32_t i = 0; i < num; ++i)
            {
                iff.enterChunk(TAG_DATA);
                Entry &btn = buttons[i];
                btn.id = iff.read_int32();
                const std::string command = iff.read_string();
                btn.cmd = imap.findCommandByName(command.c_str(), true);
                if (!command.empty() && !btn.cmd)
                {
                    ++failCount;
                    Warning("InputMap::SparseMap attempted to load binding [%d] of type [%d] for command [%s] in shiftState [%d] but command not found.",
                            static_cast<int>(i), static_cast<int>(type), command.c_str(), static_cast<int>(shiftState));
                }
                if (btn.cmd && (btn.cmd->types & type) == 0)
                    Warning("Attempt to assign command %s to key %d in shiftstate %d, allowed bits: %d\n", command.c_str(), btn.id,
                            static_cast<int>(shiftState), static_cast<int>(btn.cmd->types));
                iff.exitChunk();
            }
        }
        return failCount;
    }

    void writeShiftStuff(IffWriter &iff, uint32_t num, const Entry *buttons)
    {
        if (buttons)
        {
            for (uint32_t i = 0; i < num; ++i)
            {
                iff.insertChunk(TAG_DATA);
                iff.insertChunkData<int32_t>(buttons[i].id);
                iff.insertChunkString(buttons[i].cmd ? buttons[i].cmd->name.c_str() : "");
                iff.exitChunk();
            }
        }
    }

    // replace the command of an existing id, else append (array re-allocated by one)
    void insertInfo(const InputMap::BindInfo &binfo, const InputMap::Command *cmd, Entry *&array, uint32_t &num)
    {
        if (array)
        {
            for (uint32_t i = 0; i < num; ++i)
            {
                if (array[i].id == binfo.value)
                {
                    array[i].cmd = cmd;
                    return;
                }
            }
        }
        Entry *newBtns = new Entry[num + 1];
        if (array)
            for (uint32_t i = 0; i < num; ++i)
                newBtns[i] = array[i];
        newBtns[num].cmd = cmd;
        newBtns[num].id = binfo.value;
        delete[] array;
        array = newBtns;
        ++num;
    }

    void removeFrom(Entry *array, uint32_t num, const InputMap::Command *cmd)
    {
        if (array)
            for (uint32_t i = 0; i < num; ++i)
                if (array[i].cmd == cmd)
                    array[i].cmd = nullptr;
    }

    const InputMap::Command *find(const Entry *array, uint32_t num, int id)
    {
        for (uint32_t i = 0; i < num; ++i)
            if (array[i].id == id)
                return array[i].cmd;
        return nullptr;
    }

    void collect(std::vector<InputMap::BindInfo> &biv, const InputMap::Command *cmd, uint32_t shiftState, InputMap::InputType type, const Entry *array, uint32_t num)
    {
        if (array)
            for (uint32_t j = 0; j < num; ++j)
                if (array[j].cmd == cmd)
                    biv.push_back(InputMap::BindInfo(shiftState, type, array[j].id));
    }

    Entry *cloneArray(const Entry *src, uint32_t num)
    {
        Entry *copy = new Entry[num];
        if (num)
            std::memcpy(copy, src, num * sizeof(Entry));
        return copy;
    }
}

InputMap::SparseMap::Joystick::Joystick()
: numberOfJoystickButtons(0), joystickButton(nullptr), numberOfJoystickAxis(0), joystickAxis(nullptr),
  numberOfJoystickSliders(0), joystickSlider(nullptr), numberOfJoystickPovHats(0), joystickPovHat(nullptr)
{
}

InputMap::SparseMap::Joystick::~Joystick()
{
    delete[] joystickButton;
    delete[] joystickAxis;
    delete[] joystickSlider;
    delete[] joystickPovHat;
}

InputMap::SparseMap::SparseMap()
: next(nullptr), shiftState(0), absorbDefaultShiftMaps(false), numberOfKeys(0), key(nullptr), numberOfMouseButtons(0), mouseButton(nullptr)
{
}

InputMap::SparseMap::~SparseMap()
{
    next = nullptr;
    delete[] key;
    key = nullptr;
    delete[] mouseButton;
    mouseButton = nullptr;
}

void InputMap::SparseMap::load_0006(const InputMap &imap, Iff &iff)
{
    iff.enterChunk(TAG_INFO);
    shiftState = iff.read_uint32();
    absorbDefaultShiftMaps = iff.read_uint8() != 0;
    iff.exitChunk();

    if (iff.enterForm(TAG_KEYS))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_BUTTON, numberOfKeys, key);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d key bindings for shift state %d", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
    if (iff.enterForm(TAG_MOSB))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_BUTTON, numberOfMouseButtons, mouseButton);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d mouse button bindings", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
    if (iff.enterForm(TAG_JOYB))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_BUTTON, joystick[0].numberOfJoystickButtons, joystick[0].joystickButton);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d joystick button bindings", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
    if (iff.enterForm(TAG_JOYX))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_AXIS, joystick[0].numberOfJoystickAxis, joystick[0].joystickAxis);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d joystick axis bindings", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
    if (iff.enterForm(TAG_JOYS))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_SLIDER, joystick[0].numberOfJoystickSliders, joystick[0].joystickSlider);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d joystick slider bindings", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
    if (iff.enterForm(TAG_POV))
    {
        const int failCount = loadShiftStuff(imap, iff, shiftState, Command::T_POVHAT, joystick[0].numberOfJoystickPovHats, joystick[0].joystickPovHat);
        if (failCount > 0)
            Warning("InputMap::SparseMap failed to load %d joystick pov bindings", failCount, static_cast<int>(shiftState));
        iff.exitForm();
    }
}

void InputMap::SparseMap::write_0006(IffWriter &iff) const
{
    iff.insertChunk(TAG_INFO);
    iff.insertChunkData<uint32_t>(shiftState);
    iff.insertChunkData<uint8_t>(absorbDefaultShiftMaps ? 1 : 0);
    iff.exitChunk();

    if (numberOfKeys)
    {
        iff.insertForm(TAG_KEYS);
        writeShiftStuff(iff, numberOfKeys, key);
        iff.exitForm();
    }
    if (numberOfMouseButtons)
    {
        iff.insertForm(TAG_MOSB);
        writeShiftStuff(iff, numberOfMouseButtons, mouseButton);
        iff.exitForm();
    }
    if (joystick[0].numberOfJoystickButtons)
    {
        iff.insertForm(TAG_JOYB);
        writeShiftStuff(iff, joystick[0].numberOfJoystickButtons, joystick[0].joystickButton);
        iff.exitForm();
    }
    if (joystick[0].numberOfJoystickAxis)
    {
        iff.insertForm(TAG_JOYX);
        writeShiftStuff(iff, joystick[0].numberOfJoystickAxis, joystick[0].joystickAxis);
        iff.exitForm();
    }
    if (joystick[0].numberOfJoystickSliders)
    {
        iff.insertForm(TAG_JOYS);
        writeShiftStuff(iff, joystick[0].numberOfJoystickSliders, joystick[0].joystickSlider);
        iff.exitForm();
    }
    if (joystick[0].numberOfJoystickPovHats)
    {
        iff.insertForm(TAG_POV);
        writeShiftStuff(iff, joystick[0].numberOfJoystickPovHats, joystick[0].joystickPovHat);
        iff.exitForm();
    }
}

void InputMap::SparseMap::removeBindings(const Command *cmd)
{
    removeFrom(key, numberOfKeys, cmd);
    removeFrom(mouseButton, numberOfMouseButtons, cmd);
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
    {
        Joystick &joy = joystick[j];
        removeFrom(joy.joystickButton, joy.numberOfJoystickButtons, cmd);
        removeFrom(joy.joystickAxis, joy.numberOfJoystickAxis, cmd);
        removeFrom(joy.joystickSlider, joy.numberOfJoystickSliders, cmd);
        removeFrom(joy.joystickPovHat, joy.numberOfJoystickPovHats, cmd);
    }
}

// switch on binfo.type - 1
bool InputMap::SparseMap::addBinding(const BindInfo &binfo, const Command *cmd)
{
    switch (binfo.type)
    {
    case IT_Key:
        insertInfo(binfo, cmd, key, numberOfKeys);
        break;
    case IT_MouseButton:
        insertInfo(binfo, cmd, mouseButton, numberOfMouseButtons);
        break;
    case IT_JoyButton:
        for (uint32 i = 0; i < MAX_JOYSTICKS; ++i)
            insertInfo(binfo, cmd, joystick[i].joystickButton, joystick[i].numberOfJoystickButtons);
        break;
    case IT_JoyAxis:
        for (uint32 i = 0; i < MAX_JOYSTICKS; ++i)
            insertInfo(binfo, cmd, joystick[i].joystickAxis, joystick[i].numberOfJoystickAxis);
        break;
    case IT_JoySlider:
        for (uint32 i = 0; i < MAX_JOYSTICKS; ++i)
            insertInfo(binfo, cmd, joystick[i].joystickSlider, joystick[i].numberOfJoystickSliders);
        break;
    case IT_JoyPovHat:
        for (uint32 i = 0; i < MAX_JOYSTICKS; ++i)
            insertInfo(binfo, cmd, joystick[i].joystickPovHat, joystick[i].numberOfJoystickPovHats);
        break;
    case IT_None:
    default:
        return false;
    }
    return true;
}

const InputMap::Command *InputMap::SparseMap::getCommandByBinding(const BindInfo &binfo) const
{
    switch (binfo.type)
    {
    case IT_Key:
        if (numberOfKeys)
            return find(key, numberOfKeys, binfo.value);
        break;
    case IT_MouseButton:
        if (numberOfMouseButtons)
            return find(mouseButton, numberOfMouseButtons, binfo.value);
        break;
    case IT_JoyButton:
        // the original loops over MAX_JOYSTICKS (== 1) joysticks and leaves at the first one
        if (joystick[0].numberOfJoystickButtons)
            return find(joystick[0].joystickButton, joystick[0].numberOfJoystickButtons, binfo.value);
        break;
    case IT_JoyAxis:
        // the original loops over MAX_JOYSTICKS (== 1) joysticks and leaves at the first one
        if (joystick[0].numberOfJoystickAxis)
            return find(joystick[0].joystickAxis, joystick[0].numberOfJoystickAxis, binfo.value);
        break;
    case IT_JoySlider:
        // the original loops over MAX_JOYSTICKS (== 1) joysticks and leaves at the first one
        if (joystick[0].numberOfJoystickSliders)
            return find(joystick[0].joystickSlider, joystick[0].numberOfJoystickSliders, binfo.value);
        break;
    case IT_JoyPovHat:
        // the original loops over MAX_JOYSTICKS (== 1) joysticks and leaves at the first one
        if (joystick[0].numberOfJoystickPovHats)
            return find(joystick[0].joystickPovHat, joystick[0].numberOfJoystickPovHats, binfo.value);
        break;
    case IT_None:
    default:
        break;
    }
    return nullptr;
}

void InputMap::SparseMap::getCommandBindings(std::vector<BindInfo> &biv, const Command *cmd) const
{
    collect(biv, cmd, shiftState, IT_Key, key, numberOfKeys);
    collect(biv, cmd, shiftState, IT_MouseButton, mouseButton, numberOfMouseButtons);
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
    {
        const Joystick &joy = joystick[j];
        collect(biv, cmd, shiftState, IT_JoyButton, joy.joystickButton, joy.numberOfJoystickButtons);
        collect(biv, cmd, shiftState, IT_JoyAxis, joy.joystickAxis, joy.numberOfJoystickAxis);
        collect(biv, cmd, shiftState, IT_JoySlider, joy.joystickSlider, joy.numberOfJoystickSliders);
        collect(biv, cmd, shiftState, IT_JoyPovHat, joy.joystickPovHat, joy.numberOfJoystickPovHats);
    }
}

// part of applyRebindingMapChanges: per-sparse-map deep copy
void InputMap::SparseMap::copyFrom(const SparseMap &rhs)
{
    shiftState = rhs.shiftState;
    absorbDefaultShiftMaps = rhs.absorbDefaultShiftMaps;
    next = nullptr;
    numberOfKeys = rhs.numberOfKeys;
    key = cloneArray(rhs.key, numberOfKeys);
    numberOfMouseButtons = rhs.numberOfMouseButtons;
    mouseButton = cloneArray(rhs.mouseButton, numberOfMouseButtons);
    for (uint32 j = 0; j < MAX_JOYSTICKS; ++j)
    {
        const Joystick &joy = rhs.joystick[j];
        Joystick &njoy = joystick[j];
        njoy.numberOfJoystickButtons = joy.numberOfJoystickButtons;
        njoy.joystickButton = cloneArray(joy.joystickButton, joy.numberOfJoystickButtons);
        njoy.numberOfJoystickAxis = joy.numberOfJoystickAxis;
        njoy.joystickAxis = cloneArray(joy.joystickAxis, joy.numberOfJoystickAxis);
        njoy.numberOfJoystickSliders = joy.numberOfJoystickSliders;
        njoy.joystickSlider = cloneArray(joy.joystickSlider, joy.numberOfJoystickSliders);
        njoy.numberOfJoystickPovHats = joy.numberOfJoystickPovHats;
        njoy.joystickPovHat = cloneArray(joy.joystickPovHat, joy.numberOfJoystickPovHats);
    }
}
