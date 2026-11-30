// IoWinOsHooks.cpp -- see IoWinOsHooks.h. The hook slots live in Os (OsWindow.cpp) since package input-camera-os.
#include "IoWinOsHooks.h"

#include "Os.h"

void IoWinOsHooks::setQueueCharacterHookFunction(TwoIntHook hook) { Os::setQueueCharacterHookFunction(hook); }
void IoWinOsHooks::setSetSystemMouseCursorPositionHookFunction(TwoIntHook hook) { Os::setSetSystemMouseCursorPositionHookFunction(hook); }
IoWinOsHooks::TwoIntHook IoWinOsHooks::getQueueCharacterHookFunction() { return Os::getQueueCharacterHookFunction(); }
IoWinOsHooks::TwoIntHook IoWinOsHooks::getSetSystemMouseCursorPositionHookFunction() { return Os::getSetSystemMouseCursorPositionHookFunction(); }
