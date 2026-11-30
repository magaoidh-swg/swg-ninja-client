// SetupClientDirectInput.cpp -- see SetupClientDirectInput.h.
#include "SetupClientDirectInput.h"

#include "ConfigClientDirectInput.h"
#include "ForceFeedbackEffectTemplateList.h"
#include "Os.h"

void SetupClientDirectInput::inputLanguageChangedHook()
{
    DirectInput::inputLanguageChanged();
}

void SetupClientDirectInput::install(const ConfigFile &config, HINSTANCE instanceHandle, HWND window, DWORD menuKey,
                                     DirectInput::IsWindowedFunction isWindowedFunction,
                                     void (*registerInputLanguageChangedHook)(InputLanguageChangedHook hook))
{
    ConfigClientDirectInput::install(config);
    DirectInput::install(instanceHandle, window, menuKey, isWindowedFunction);
    if (registerInputLanguageChangedHook)
        registerInputLanguageChangedHook(&SetupClientDirectInput::inputLanguageChangedHook);   // test seam
    else
        Os::setInputLanguageChangedHookFunction(&SetupClientDirectInput::inputLanguageChangedHook);
    ForceFeedbackEffectTemplateList::install();
}
