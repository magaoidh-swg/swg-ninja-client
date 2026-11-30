// SetupClientDirectInput.h -- clientDirectInput start-up.
#ifndef SWG_CLIENT_DIRECTINPUT_SETUPCLIENTDIRECTINPUT_H
#define SWG_CLIENT_DIRECTINPUT_SETUPCLIENTDIRECTINPUT_H

#include "DirectInput.h"

class ConfigFile;

class SetupClientDirectInput
{
public:
    typedef void (*InputLanguageChangedHook)();
    // `registerInputLanguageChangedHook` is a test seam replacing Os::setInputLanguageChangedHookFunction; when it is null the hook is
    // registered with Os (the original behaviour).
    static void install(const ConfigFile &config, HINSTANCE instanceHandle, HWND window, DWORD menuKey, DirectInput::IsWindowedFunction isWindowedFunction,
                        void (*registerInputLanguageChangedHook)(InputLanguageChangedHook hook) = nullptr);
    static void inputLanguageChangedHook();
};

#endif
