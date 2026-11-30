// ConfigClientDirectInput.h -- the [ClientDirectInput] config section.
#ifndef SWG_CLIENT_DIRECTINPUT_CONFIGCLIENTDIRECTINPUT_H
#define SWG_CLIENT_DIRECTINPUT_CONFIGCLIENTDIRECTINPUT_H

class ConfigFile;

class ConfigClientDirectInput
{
public:
    static void install(const ConfigFile &config);
    static bool getUseJoysticks();
    static int  getUseJoystick();
    static bool getUseMouse();
    static bool getWindowsKeyEnabledWhenFullscreen();
    static bool getWindowsKeyEnabledWhenWindowed();
    static const char *getKeyboardTranslationTable();// null when the key is absent
    static bool getEnableForceFeedback();
};

#endif
