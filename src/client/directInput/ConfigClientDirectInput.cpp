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

void ConfigClientDirectInput::install(const ConfigFile &config)
{
    s_useJoysticks = config.getKeyBool(kSection, "useJoysticks", 0, true);
    s_useJoystick = config.getKeyInt(kSection, "useJoystick", 0, 0);
    s_useMouse = config.getKeyBool(kSection, "useMouse", 0, true);
    s_windowsKeyEnabledWhenFullscreen = config.getKeyBool(kSection, "windowsKeyEnabledWhenFullscreen", 0, false);
    s_windowsKeyEnabledWhenWindowed = config.getKeyBool(kSection, "windowsKeyEnabledWhenWindowed", 0, true);
    s_hasKeyboardTranslationTable = config.getKeyCount(kSection, "keyboardTranslationTable") > 0;
    s_keyboardTranslationTable = s_hasKeyboardTranslationTable ? config.getKeyString(kSection, "keyboardTranslationTable", 0, std::string()) : std::string();
    s_enableForceFeedback = config.getKeyBool(kSection, "enableForceFeedback", 0, true);
}

bool ConfigClientDirectInput::getUseJoysticks() { return s_useJoysticks; }
int ConfigClientDirectInput::getUseJoystick() { return s_useJoystick; }
bool ConfigClientDirectInput::getUseMouse() { return s_useMouse; }
bool ConfigClientDirectInput::getWindowsKeyEnabledWhenFullscreen() { return s_windowsKeyEnabledWhenFullscreen; }
bool ConfigClientDirectInput::getWindowsKeyEnabledWhenWindowed() { return s_windowsKeyEnabledWhenWindowed; }
const char *ConfigClientDirectInput::getKeyboardTranslationTable() { return s_hasKeyboardTranslationTable ? s_keyboardTranslationTable.c_str() : nullptr; }
bool ConfigClientDirectInput::getEnableForceFeedback() { return s_enableForceFeedback; }
