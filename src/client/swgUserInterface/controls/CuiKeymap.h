// CuiKeymap.h -- the names of the input controls: "input/inputnames.iff" (key / mouse button / joystick control codes -> a string table name), the shift names of an
// input map ("Shift", "Ctrl", ...) and the texts the controls menu and the toolbar show for a key binding ("Shift+Ctrl+F5, Mouse Button 2").
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_CUIKEYMAP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTROLS_CUIKEYMAP_H

#include "InputMap.h"
#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace CuiKeymap
{
    // the logical file reader of the application (TreeFile); the original goes through Iff::open
    typedef std::function<bool(const char *path, std::vector<uint8_t> &out)> FileReader;
    void setFileReader(const FileReader &reader);

    bool install();                                                    // false when the file cannot be read (the tables stay empty, install is retried by the next call)
    void remove();
    bool isInstalled();
    // on the bytes of an inputnames.iff (the part of install that parses the file); false when the file is not an INMS/0000 form
    bool loadInputNames(const std::vector<uint8_t> &fileBytes);
    // a name of the primary / EQIV tables (test support)
    bool getRawName(int bindType, int code, bool equivalence, std::string &name);

    // the name of one control (the EQIV set is tried first), "UNKNOWN" when neither set knows it
    void getBindName(const InputMap::BindInfo &bind, Unicode::String &out);
    // rebuilds the shift bit -> name table from the shift buttons of an input map
    void setupShiftNames(const InputMap::Shifts &shifts);
    // "<shift names joined by '+'>+<control name>"
    void formatBindInfo(const InputMap::BindInfo &bind, Unicode::String &out);
    // the bindings of one command, separated by ", " (nothing for a command without bindings)
    void formatCommandBindings(const InputMap::CommandBindInfoSet &set, Unicode::String &out);
    // the shift names are set up from `inputMap` and the bindings of the command named `commandName` formatted; false for an unknown command
    bool getInputMapKeyBinding(InputMap &inputMap, const std::string &commandName, Unicode::String &out);

    Unicode::String getCommandName(const std::string &commandName);          // StringId("cmd_ui_n", lower(name)).localize
    Unicode::String getCommandDescription(const std::string &commandName);   // StringId("cmd_ui_d", lower(name)).localize
}

#endif
