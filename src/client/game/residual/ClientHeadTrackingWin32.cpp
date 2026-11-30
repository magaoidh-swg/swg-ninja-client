// ClientHeadTrackingWin32.cpp -- the Win32 Host of ClientHeadTracking: the registry lookup of the NPClient location and LoadLibrary / GetProcAddress.
// Mirrors RegistryKey::getCurrentUserKey->subKeyExists / openSubkey / getStringValue of SwgClient_r.exe.
#include "ClientHeadTracking.h"
#include "Os.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace
{
    class Win32Host : public ClientHeadTracking::Host
    {
    public:
        bool getNpClientDirectory(char *buffer, int bufferSize) override
        {
            HKEY key = nullptr;
            if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\NaturalPoint\\NATURALPOINT\\NPClient Location", 0, KEY_READ, &key) != ERROR_SUCCESS)
                return false;
            DWORD type = 0;
            DWORD size = static_cast<DWORD>(bufferSize);
            LONG const result = RegQueryValueExA(key, "Path", nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size);
            RegCloseKey(key);
            if (result != ERROR_SUCCESS || type != REG_SZ)
                return false;
            buffer[bufferSize - 1] = '\0';
            return true;
        }
        void *loadLibrary(const char *path) override { return reinterpret_cast<void *>(LoadLibraryA(path)); }
        void *getProcAddress(void *module, const char *name) override { return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(module), name)); }
        void freeLibrary(void *module) override { FreeLibrary(static_cast<HMODULE>(module)); }
        void *getWindowHandle() override { return Os::getWindowHandle(); }      // Os::getWindowHandle
    };

    Win32Host s_win32Host;
}

ClientHeadTracking::Host *ClientHeadTracking::getWin32Host() { return &s_win32Host; }
