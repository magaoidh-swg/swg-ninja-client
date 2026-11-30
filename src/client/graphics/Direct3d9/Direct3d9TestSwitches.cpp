// Direct3d9TestSwitches.cpp -- see Direct3d9TestSwitches.h (improvement, no counterpart in the original).
#include "Direct3d9TestSwitches.h"
#include "Direct3d9SceneSettings.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace Direct3d9
{
    namespace TestSwitches
    {
        bool allowed()
        {
            return sceneSettings().enabled;
        }

        bool read(const char *name, std::string &value)
        {
            if (!name || !allowed())
                return false;
            char text[512] = {};
            const DWORD n = GetEnvironmentVariableA(name, text, sizeof text);
            if (n == 0 || n >= sizeof text)
                return false;
            value.assign(text, n);
            return true;
        }

        bool flag(const char *name)
        {
            std::string value;
            return read(name, value) && value == "1";
        }

        namespace
        {
            std::string s_applied;
        }

        void noteApplied(const std::string &text)
        {
            s_applied = text;
        }

        void noteAlso(const char *name, const std::string &value)
        {
            const std::string item = std::string(name) + "=" + value;
            if (s_applied.find(item) == std::string::npos)
                s_applied += (s_applied.empty() ? "" : ", ") + item;
        }

        const std::string &applied()
        {
            return s_applied;
        }
    }
}
