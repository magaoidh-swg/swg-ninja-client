// ConfigClientDirectInput.cpp -- see ConfigClientDirectInput.h.
#include "ConfigClientDirectInput.h"

#include "ConfigFile.h"

#include <string>

namespace
{
    bool        s_useJoysticks = true;
    int         s_useJoystick = 0;
    bool        s_useMouse = true;
    bool        s_windowsKeyEnabledWhenFullscreen = false;
    bool        s_windowsKeyEnabledWhenWindowed = true;
    std::string s_keyboardTranslationTable;
    bool        s_hasKeyboardTranslationTable = false;
    bool        s_enableForceFeedback = true;
    const char *const kSection = "ClientDirectInput";
}

void ConfigClientDirectInput::install(const ConfigFile &c)
{
    s_useJoysticks = c.getKeyBool(kSection, "useJoysticks", 0, true);
    s_useJoystick = c.getKeyInt(kSection, "useJoystick", 0, 0);
    s_useMouse = c.getKeyBool(kSection, "useMouse", 0, true);
    s_windowsKeyEnabledWhenFullscreen = c.getKeyBool(kSection, "windowsKeyEnabledWhenFullscreen", 0, false);
    s_windowsKeyEnabledWhenWindowed = c.getKeyBool(kSection, "windowsKeyEnabledWhenWindowed", 0, true);
    s_hasKeyboardTranslationTable = c.getKeyCount(kSection, "keyboardTranslationTable") > 0;
    s_keyboardTranslationTable = s_hasKeyboardTranslationTable ? c.getKeyString(kSection, "keyboardTranslationTable", 0, std::string()) : std::string();
    s_enableForceFeedback = c.getKeyBool(kSection, "enableForceFeedback", 0, true);
}

bool ConfigClientDirectInput::getUseJoysticks() { return s_useJoysticks; }
int ConfigClientDirectInput::getUseJoystick() { return s_useJoystick; }
bool ConfigClientDirectInput::getUseMouse() { return s_useMouse; }
bool ConfigClientDirectInput::getWindowsKeyEnabledWhenFullscreen() { return s_windowsKeyEnabledWhenFullscreen; }
bool ConfigClientDirectInput::getWindowsKeyEnabledWhenWindowed() { return s_windowsKeyEnabledWhenWindowed; }
const char *ConfigClientDirectInput::getKeyboardTranslationTable() { return s_hasKeyboardTranslationTable ? s_keyboardTranslationTable.c_str() : nullptr; }
bool ConfigClientDirectInput::getEnableForceFeedback() { return s_enableForceFeedback; }
