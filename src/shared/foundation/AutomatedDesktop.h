// The executable sets SWG_RECON_TEST_HEADLESS only for automated runs and clears
// an inherited value for interactive ones (ClientMain), so this process-local
// policy never alters interactive game behavior. Tests toggle the variable at
// run time, which is why isHeadless() reads it on every call.
#ifndef SWG_AUTOMATED_DESKTOP_H
#define SWG_AUTOMATED_DESKTOP_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace AutomatedDesktop
{
    inline bool isHeadlessValue(const char *value)
    {
        return value && value[0] == '1' && value[1] == '\0';
    }

    inline bool isHeadless()
    {
        char value[2] = {};
        return GetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", value, sizeof(value)) == 1 && isHeadlessValue(value);
    }

    template <typename Callback> inline bool runIfInteractive(bool headless, Callback callback)
    {
        if (headless) return false;
        callback();
        return true;
    }

    template <typename Dialog, typename Log> inline void reportOrShow(bool headless, Dialog show, Log log)
    {
        if (headless) log();
        else show();
    }

    inline unsigned windowPositionFlags(unsigned flags, bool headless)
    {
        return headless ? (flags & ~static_cast<unsigned>(SWP_SHOWWINDOW)) | SWP_NOACTIVATE | SWP_NOZORDER : flags;
    }

    inline unsigned windowStyle(unsigned style, bool headless)
    {
        return headless ? style & ~static_cast<unsigned>(WS_VISIBLE) : style;
    }
}
#endif
