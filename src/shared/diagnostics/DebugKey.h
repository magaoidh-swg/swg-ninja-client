// DebugKey.h -- sharedDebug DebugKey: keyboard-driven debug context ("press key N while context X is active").
#ifndef SWG_DIAGNOSTICS_DEBUGKEY_H
#define SWG_DIAGNOSTICS_DEBUGKEY_H

class DebugKey
{
public:
    static void registerFlag(bool &variable, const char *name);
    static bool isPressed(int index);
    static bool isDown(int index);
};

#endif
