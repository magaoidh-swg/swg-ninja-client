// CuiKeymap.cpp -- see CuiKeymap.h.
#include "CuiKeymap.h"

#include "DirectInput.h"
#include "Iff.h"
#include "InputMap_Shifts.h"
#include "LocalizationManager.h"
#include "LocalizedString.h"
#include "LocalizedStringTable.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <map>

namespace
{
    const int kNameTableCount = 6;

    // the six code tables of one set: keys, mouse buttons, joystick buttons, joystick axes, sliders, POV hats (the maps at +0, +0xc, +0x18, +0x24, +0x30, +0x3c of 0x48 bytes)
    struct NameSet
    {
        std::map<int, std::string> table[kNameTableCount];
        void clear()
        {
            for (int i = 0; i < kNameTableCount; ++i)
                table[i].clear();
        }
    };

    NameSet s_primary;
    NameSet s_equivalent;
    std::map<uint32_t, Unicode::String> s_shiftNames;
    bool s_installed = false;
    LocalizedStringTable *s_stringTable = nullptr;
    CuiKeymap::FileReader s_reader;

    const char *const kInputNamesFile = "input/inputnames.iff";
    const char *const kStringTable = "inputnames";
    const char *const kUnknown = "UNKNOWN";

    // one CODE chunk: uint code, string name
    void loadEntry(Iff &iff, std::map<int, std::string> &table)
    {
        iff.enterChunk(TAG(C, O, D, E));
        const uint32_t code = iff.read_uint32();
        const std::string name = iff.read_string();
        iff.exitChunk();
        table.insert(std::make_pair(static_cast<int>(code), name));         // an existing code keeps its first name
    }

    // the sub form tags of a set in table order
    const Tag kSetForms[kNameTableCount] = { TAG(K, E, Y, S), TAG(M, B, T, S), TAG(J, O, Y, B), TAG(J, O, Y, A), TAG(J, O, Y, S), TAG(J, O, Y, H) };

    // loads one name set: every child form is one of the six tables
    void loadSet(Iff &iff, NameSet &set)
    {
        while (iff.getNumberOfBlocksLeft() != 0)
        {
            bool entered = false;
            for (int i = 0; i < kNameTableCount && !entered; ++i)
            {
                if (iff.enterForm(kSetForms[i]))
                {
                    entered = true;
                    while (iff.getNumberOfBlocksLeft() != 0)
                        loadEntry(iff, set.table[i]);
                    iff.exitForm();
                }
            }
            if (!entered)
                return;                                                     // the original leaves the loop when no known table follows
        }
    }

    bool getName(int code, const std::map<int, std::string> &table, Unicode::String &out)
    {
        const std::map<int, std::string>::const_iterator found = table.find(code);
        if (found == table.end())
            return false;
        const std::string &name = found->second;
        if (!s_stringTable)
        {
            out = Unicode::narrowToWide(name);
            return true;
        }
        const LocalizedStringTable::NameMap_t::const_iterator id = s_stringTable->getNameMap().find(name);
        if (id != s_stringTable->getNameMap().end())
        {
            if (const LocalizedString *const text = s_stringTable->getLocalizedString(id->second))
            {
                out = text->getString();
                return true;
            }
        }
        out = Unicode::narrowToWide(name);
        return true;
    }

    bool getValueName(const NameSet &set, const InputMap::BindInfo &bind, Unicode::String &out)
    {
        switch (bind.type)
        {
            case InputMap::IT_Key:
            {
                if (bind.value < 0x100)
                {
                    std::string keyName;
                    if (DirectInput::getScanCodeKeyName(static_cast<uint8_t>(bind.value), keyName))
                    {
                        out = Unicode::narrowToWide(keyName);
                        return true;
                    }
                }
                return getName(bind.value, set.table[0], out);
            }
            case InputMap::IT_MouseButton:  return getName(bind.value, set.table[1], out);
            case InputMap::IT_JoyButton:    return getName(bind.value, set.table[2], out);
            case InputMap::IT_JoyAxis:      return getName(bind.value, set.table[3], out);
            case InputMap::IT_JoySlider:    return getName(bind.value, set.table[4], out);
            case InputMap::IT_JoyPovHat:    return getName(bind.value, set.table[5], out);
            case InputMap::IT_None:
                out.clear();
                return true;
            default:
                return false;
        }
    }
}

void CuiKeymap::setFileReader(const FileReader &reader) { s_reader = reader; }

bool CuiKeymap::isInstalled() { return s_installed; }

// the part after the allocation of the two sets
bool CuiKeymap::loadInputNames(const std::vector<uint8_t> &fileBytes)
{
    s_primary.clear();
    s_equivalent.clear();
    Iff iff(fileBytes);
    if (!iff.enterForm(TAG(I, N, M, S)))
        return false;
    if (iff.getCurrentName() != TAG(0, 0, 0, 0))
    {
        iff.exitForm();
        return false;                                                       // the original calls Iff::formatLocation and loads no tables
    }
    iff.enterForm(TAG(0, 0, 0, 0));
    // the children of the 0000 form: the six tables of the primary set (KEYS, MBTS, JOYB, JOYA, JOYS, JOYH); the original also walks into a possible direct list of CODE
    // chunks (the KEYS branch of the loop reads its entries into the keys table, the others into theirs)
    while (iff.getNumberOfBlocksLeft() != 0)
    {
        bool entered = false;
        for (int i = 0; i < kNameTableCount && !entered; ++i)
        {
            if (iff.enterForm(kSetForms[i]))
            {
                entered = true;
                while (iff.getNumberOfBlocksLeft() != 0)
                    loadEntry(iff, s_primary.table[i]);
                iff.exitForm();
            }
        }
        if (!entered)
            break;
    }
    iff.exitForm();                                                         // 0000
    if (iff.enterForm(TAG(E, Q, I, V)))                                     // the alternative names
    {
        loadSet(iff, s_equivalent);
        iff.exitForm();
    }
    iff.exitForm();                                                         // INMS
    return true;
}

bool CuiKeymap::install()
{
    if (s_installed)
        return true;
    if (LocalizationManager::isInstalled())
        s_stringTable = LocalizationManager::getManager().fetchStringTable(kStringTable);
    std::vector<uint8_t> bytes;
    if (!s_reader || !s_reader(kInputNamesFile, bytes) || !loadInputNames(bytes))
    {
        s_primary.clear();
        s_equivalent.clear();
        return false;
    }
    s_installed = true;
    return true;
}

void CuiKeymap::remove()
{
    s_shiftNames.clear();
    s_primary.clear();
    s_equivalent.clear();
    if (s_stringTable && LocalizationManager::isInstalled())
        LocalizationManager::getManager().releaseStringTable(s_stringTable);
    s_stringTable = nullptr;
    s_installed = false;
}

bool CuiKeymap::getRawName(int bindType, int code, bool equivalence, std::string &name)
{
    if (bindType < 1 || bindType > kNameTableCount)
        return false;
    const NameSet &set = equivalence ? s_equivalent : s_primary;
    const std::map<int, std::string>::const_iterator i = set.table[bindType - 1].find(code);
    if (i == set.table[bindType - 1].end())
        return false;
    name = i->second;
    return true;
}

void CuiKeymap::getBindName(const InputMap::BindInfo &bind, Unicode::String &out)
{
    if (!getValueName(s_equivalent, bind, out) && !getValueName(s_primary, bind, out))
        out = Unicode::narrowToWide(std::string(kUnknown));
}

void CuiKeymap::setupShiftNames(const InputMap::Shifts &shifts)
{
    s_shiftNames.clear();
    // the three loops are the same except for the table the name comes from and the array of the shift buttons
    struct Source
    {
        uint32_t count;
        const InputMap::Shifts::Button *buttons;
        int table;
    };
    const Source sources[3] =
    {
        { shifts.numberOfKeys,         shifts.key,                                    0 },
        { shifts.numberOfMouseButtons, shifts.mouseButton,                            1 },
        { shifts.joystick[0].numberOfJoystickButtons, shifts.joystick[0].joystickButton, 0 }    // quirk: the joystick shift buttons are looked up in the KEYS table
    };
    for (int s = 0; s < 3; ++s)
    {
        for (uint32_t i = 0; i < sources[s].count; ++i)
        {
            const InputMap::Shifts::Button &button = sources[s].buttons[i];
            Unicode::String name;
            if (!getName(button.button, s_primary.table[sources[s].table], name))
                name = Unicode::narrowToWide(std::string(kUnknown));
            const std::pair<std::map<uint32_t, Unicode::String>::iterator, bool> inserted = s_shiftNames.insert(std::make_pair(button.bits, name));
            if (!inserted.second)
            {
                // the shift bits were named by an earlier button: the entry is dropped and an alternative name takes its place.  In every loop the original reads the KEY
                // table entry with the same index (at in the mouse loop): its code for the EQIV lookup and its bits as the key of the
                // new entry, so in the mouse / joystick loops the alternative goes in under that key's bits (and is not inserted when they are named already)
                if (i < shifts.numberOfKeys)                                // (the original reads past the key array otherwise)
                {
                    Unicode::String alternative;
                    if (getName(shifts.key[i].button, s_equivalent.table[0], alternative))
                    {
                        s_shiftNames.erase(inserted.first);
                        s_shiftNames.insert(std::make_pair(shifts.key[i].bits, alternative));
                    }
                }
            }
        }
    }
}

void CuiKeymap::formatBindInfo(const InputMap::BindInfo &bind, Unicode::String &out)
{
    uint32_t remaining = bind.shiftState;
    int count = 0;
    for (std::map<uint32_t, Unicode::String>::const_iterator i = s_shiftNames.begin(); i != s_shiftNames.end(); ++i)
    {
        const uint32_t bits = i->first;
        if ((bits & remaining) == bits)
        {
            if (count != 0)
                out.push_back(u'+');
            out += i->second;
            remaining &= ~bits;
            ++count;
        }
    }
    if (count != 0)
        out.push_back(u'+');
    Unicode::String name;
    getBindName(bind, name);
    out += name;
}

void CuiKeymap::formatCommandBindings(const InputMap::CommandBindInfoSet &set, Unicode::String &out)
{
    for (uint32_t i = 0; i < set.numBinds; ++i)
    {
        if (i != 0)
        {
            out.push_back(u',');
            out.push_back(u' ');
        }
        formatBindInfo(set.binds[i], out);
    }
}

bool CuiKeymap::getInputMapKeyBinding(InputMap &inputMap, const std::string &commandName, Unicode::String &out)
{
    const InputMap::Command *const command = inputMap.findCommandByName(commandName.c_str());
    if (!command)
        return false;
    setupShiftNames(inputMap.getShifts());
    InputMap::CommandBindInfoSet *sets = nullptr;
    const InputMap::uint32 count = inputMap.getCommandBindings(sets, command);
    if (count != 0 && sets && sets[0].numBinds != 0)
        formatCommandBindings(sets[0], out);
    delete[] sets;
    return true;
}

Unicode::String CuiKeymap::getCommandName(const std::string &commandName)
{
    return StringId("cmd_ui_n", Unicode::toLower(commandName)).localize();
}

Unicode::String CuiKeymap::getCommandDescription(const std::string &commandName)
{
    return StringId("cmd_ui_d", Unicode::toLower(commandName)).localize();
}
