#include "AutomatedDesktop.h"

#include <cstdio>

int main()
{
    int calls = 0;
    const auto touchDesktop = [&calls]() { ++calls; };
    // Both cursor confinement and release, cursor movement, and the Win32
    // SetCursor operation must leave the user's desktop alone in test mode.
    for (int operation = 0; operation < 4; ++operation)
        AutomatedDesktop::runIfInteractive(true, touchDesktop);
    if (calls != 0) return 1;
    for (int operation = 0; operation < 4; ++operation)
        AutomatedDesktop::runIfInteractive(false, touchDesktop);
    if (calls != 4) return 2;
    // Retain all original flags for real gameplay. For tests: do not show,
    // activate, or change z-order, even if original flags ask to show.
    if (AutomatedDesktop::windowPositionFlags(0x140u, false) != 0x140u) return 3;
    const unsigned flags = AutomatedDesktop::windowPositionFlags(0x140u, true);
    if ((flags & 0x40u) || !(flags & 0x10u) || !(flags & 0x4u)) return 4;
    if ((AutomatedDesktop::windowStyle(0x7f380000u, true) & WS_VISIBLE) ||
        AutomatedDesktop::windowStyle(0x7f380000u, false) != 0x7f380000u) return 6;
    int dialogs = 0, logs = 0;
    const auto showDialog = [&dialogs]() { ++dialogs; };
    const auto writeLog = [&logs]() { ++logs; };
    AutomatedDesktop::reportOrShow(true, showDialog, writeLog);
    if (dialogs != 0 || logs != 1) return 7;
    AutomatedDesktop::reportOrShow(false, showDialog, writeLog);
    if (dialogs != 1 || logs != 1) return 8;
    if (!AutomatedDesktop::isHeadlessValue("1") || AutomatedDesktop::isHeadlessValue("0") ||
        AutomatedDesktop::isHeadlessValue(nullptr) || AutomatedDesktop::isHeadlessValue("10")) return 5;
    std::puts("automated desktop policy: pass");
    return 0;
}
