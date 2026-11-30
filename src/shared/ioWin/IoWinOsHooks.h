// IoWinOsHooks.h -- the two Os callback hooks IoWinManager::install registers.
#ifndef SWG_SHARED_IOWIN_IOWINOSHOOKS_H
#define SWG_SHARED_IOWIN_IOWINOSHOOKS_H

namespace IoWinOsHooks
{
    typedef void (*TwoIntHook)(int a, int b);

    void       setQueueCharacterHookFunction(TwoIntHook hook);
    void       setSetSystemMouseCursorPositionHookFunction(TwoIntHook hook);
    TwoIntHook getQueueCharacterHookFunction();                                    // reads
    TwoIntHook getSetSystemMouseCursorPositionHookFunction();                      // reads
}

#endif
