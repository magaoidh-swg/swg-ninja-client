// Direct3d9Renderer.cpp -- [ClientImprovements] renderer = d3d9 | vulkan (x64 only; new code, no counterpart in the original).
//
// The plugin talks Direct3D 9.  "vulkan" keeps every line of the plugin as it is and swaps only the library that implements Direct3D 9: instead of the
// system's d3d9.dll the plugin's one device factory (Direct3d9Factory.h) hands out an object made by DXVK, the open-source Direct3D 9 implementation on
// Vulkan (https://github.com/doitsujin/dxvk, zlib licence).  "dxvk" is accepted as another word for "vulkan".
//
// Which renderer:
//   * [ClientImprovements] enabled=0 (the original's path, no improvement at all): Direct3D 9, nothing logged;
//   * renderer=d3d9: Direct3D 9;  renderer=vulkan or renderer=dxvk: DXVK;
//   * the key absent: DXVK in the client itself (SwgClient_r.exe / SWGEmu.exe), Direct3D 9 in any other process that loads the plugin (the plugin hosts of
//     the tests) unless SWG_RECON_PLUGIN_RENDERER=vulkan asks for it.
//
// Where DXVK comes from.  It is not part of the client's code: its x64 d3d9.dll sits in the folder `dxvk` beside the exe (<client>\dxvk\d3d9.dll), or
// SWG_DXVK_DLL names the file.  It is loaded by its full path, so the system's d3d9.dll stays loaded and is what renderer=d3d9 and every fallback use.
// The library's Direct3DCreate9 / Direct3DCreate9Ex exports make the object.
//
// Fallback.  A missing file, a library that does not load (a 32-bit build, no Vulkan driver), missing exports, a failed create call, an object without
// an adapter, or a device search that finds no device gives the system's Direct3D 9 object for the rest of the run, with the reason in the log.  Up to the
// first frame only: a device that fails later has no automatic way back (renderer=d3d9 is).
// The lines go into the client log as "Direct3d9 [ClientImprovements] renderer: ..." (improvementReport).
//
// DPI awareness.  DXVK makes the process DPI aware itself; with [ClientImprovements] dpiAware=0 its option is turned off through DXVK_CONFIG before it is
// loaded (keepDxvkDpiUnaware, DxvkConfig.h), so the window is stretched by Windows as the original's is.
//
// Reading the key.  The exe hands the plugin ConfigFile::getKeyBool / getKeyInt only (DllExportNames.h: the original's export list), and both read a word as 0,
// so "vulkan" and "d3d9" look the same through them.  So:
//   1. through the exports: [ClientImprovements] enabled, and whether `renderer` is set at all (getKeyBool(renderer, true) == getKeyBool(renderer, false)
//      == false: set, to a word or 0; true / false with the two defaults: not set);
//   2. the word itself from the same configuration the exe read: swgemu.cfg of the working directory with its .include files (the same ConfigFile class,
//      src/shared/config) and then the command line's  -s <Section> <key=value>  overrides in their order (the exe appends each after swgemu.cfg, so the
//      last one wins).
#include "Direct3d9Internal.h"
#include "Direct3d9Factory.h"
#include "DxvkConfig.h"

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace Direct3d9
{
    namespace
    {
        enum class Choice { Unread, Direct3D9, Dxvk };
        Choice s_choice = Choice::Unread;

        bool s_loadTried = false;                // the one attempt to load DXVK's library was made
        bool s_givenUp = false;                  // DXVK is given up for this process: every later request gets the system's Direct3D 9 object
        bool s_handedDxvk = false;               // the plugin holds a DXVK object
        HMODULE s_dxvkModule = nullptr;
        std::string s_dxvkPath;                  // the DXVK d3d9.dll that was loaded (for the log lines)
        IDirect3D9 *s_lastDxvkObject = nullptr;  // the last DXVK object handed out (compared only, never used)
        std::string s_fallbackReason;            // why a request for DXVK was answered with Direct3D 9

        void report(const char *format, ...)
        {
            va_list ap;
            va_start(ap, format);
            improvementReportV("renderer", format, ap);
            va_end(ap);
        }

        // lower case, without the blanks around it
        std::string lower(std::string s)
        {
            for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            const size_t first = s.find_first_not_of(" \t"), last = s.find_last_not_of(" \t");
            return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
        }

        std::string toUtf8(const wchar_t *wide)
        {
            const int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
            if (n <= 1) return std::string();
            std::string s(static_cast<size_t>(n - 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, &s[0], n, nullptr, nullptr);
            return s;
        }

        // The word of [ClientImprovements] renderer in the configuration the exe read (see the head of the file); empty: not found.
        // `source` says where the configuration came from, for the log line.  The plugin's one word reader (Direct3d9Support.cpp).
        std::string rendererWord(std::string &source)
        {
            return improvementWord("renderer", source);
        }

        // SWG_RECON_PLUGIN_RENDERER=vulkan | d3d9 -- for the plugin hosts of the tests (the plugin driven through the Gl_api with a configuration text of
        // their own, which rendererWord cannot see).  Read only when [ClientImprovements] renderer is not set at all: a client's own word always wins.
        // Empty: not set.
        std::string environmentWord()
        {
            char value[32] = {};
            const DWORD n = GetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", value, sizeof value);
            return (n > 0 && n < sizeof value) ? lower(value) : std::string();
        }

        // True when the process that loaded the plugin is the client itself (SwgClient_r.exe, or the install's SWGEmu.exe), the one program the Vulkan
        // default is for.  The wide name with a long path buffer, so an install in a directory deeper than MAX_PATH is still the client.
        bool hostIsClient()
        {
            std::wstring path(32768, L'\0');
            const DWORD n = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
            if (n == 0 || n >= path.size()) return false;
            path.resize(n);
            const size_t slash = path.find_last_of(L"\\/");
            std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
            for (wchar_t &c : name) c = (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c - L'A' + L'a') : c;
            return (name.compare(0, 9, L"swgclient") == 0 && name.compare(0, 14, L"swgclientsetup") != 0) || name.compare(0, 6, L"swgemu") == 0;
        }

        bool isVulkanWord(const std::string &word) { return word == "vulkan" || word == "dxvk"; }

        Choice readChoice()
        {
            if (!svc.getKeyBool) return Choice::Direct3D9;
            if (!svc.getKeyBool("ClientImprovements", "enabled", true)) return Choice::Direct3D9;   // the original's path: no improvement at all, nothing logged
            const bool withTrue = svc.getKeyBool("ClientImprovements", "renderer", true), withFalse = svc.getKeyBool("ClientImprovements", "renderer", false);
            if (withTrue && !withFalse)   // not set: the default ...
            {
                const std::string env = environmentWord();   // ... unless a test's plugin host asks
                if (isVulkanWord(env)) return Choice::Dxvk;
                if (env == "d3d9") return Choice::Direct3D9;
                if (!env.empty()) report("SWG_RECON_PLUGIN_RENDERER '%s' is not d3d9 / vulkan: the default applies", env.c_str());
                // The client's default is Vulkan, with the fallback to Direct3D 9 below.  A plugin host of a test (a process that is not the client and
                // gives the plugin a configuration text of its own) keeps Direct3D 9 unless it asks for Vulkan.
                if (!hostIsClient()) return Choice::Direct3D9;
                report("vulkan (the default: [ClientImprovements] renderer is not set)");
                return Choice::Dxvk;
            }
            if (withTrue && withFalse)
            {
                report("the value is a number or true, not d3d9 / vulkan: Direct3D 9");
                return Choice::Direct3D9;
            }
            std::string source;
            const std::string word = lower(rendererWord(source));
            if (isVulkanWord(word))
            {
                report("vulkan (%s)", source.c_str());
                return Choice::Dxvk;
            }
            if (word == "d3d9")
            {
                report("d3d9 (%s)", source.c_str());
                return Choice::Direct3D9;
            }
            report("'%s' (%s) is not d3d9 / vulkan: Direct3D 9", word.c_str(), source.c_str());
            return Choice::Direct3D9;
        }

        // DXVK is given up for the process.  The reason goes into the log once and into the "in use" line.
        void giveUpDxvk(const std::string &reason)
        {
            s_givenUp = true;
            s_handedDxvk = false;
            s_lastDxvkObject = nullptr;
            s_fallbackReason = reason;
            report("vulkan: %s: Direct3D 9", reason.c_str());
        }

        // The full path of DXVK's d3d9.dll: SWG_DXVK_DLL when it is set, otherwise <the exe's folder>\dxvk\d3d9.dll.  Always a full path, never the bare
        // name: LoadLibrary would answer the bare name "d3d9.dll" with the system's library, which the plugin has loaded already.
        std::wstring dxvkLibraryPath()
        {
            std::wstring path(32768, L'\0');
            DWORD n = GetEnvironmentVariableW(L"SWG_DXVK_DLL", &path[0], static_cast<DWORD>(path.size()));
            if (n > 0 && n < path.size())
            {
                path.resize(n);
                std::wstring full(32768, L'\0');
                n = GetFullPathNameW(path.c_str(), static_cast<DWORD>(full.size()), &full[0], nullptr);
                if (n == 0 || n >= full.size()) return path;
                full.resize(n);
                return full;
            }
            n = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
            if (n == 0 || n >= path.size()) return std::wstring();
            path.resize(n);
            const size_t slash = path.find_last_of(L"\\/");
            if (slash == std::wstring::npos) return std::wstring();
            return path.substr(0, slash + 1) + L"dxvk\\d3d9.dll";
        }

        // [ClientImprovements] dpiAware=0: DXVK would make the process DPI aware itself when it makes its Direct3D 9 object (its option d3d9.dpiAware), and
        // Windows would then no longer stretch the window as it does the original's.  The option is turned off through DXVK_CONFIG before DXVK is loaded
        // (DxvkConfig.h); a DXVK_CONFIG that sets it already is left as it is.
        void keepDxvkDpiUnaware()
        {
            std::string current;
            const DWORD n = GetEnvironmentVariableA("DXVK_CONFIG", nullptr, 0);
            if (n > 1)
            {
                current.resize(n);
                const DWORD written = GetEnvironmentVariableA("DXVK_CONFIG", &current[0], n);
                current.resize(written < n ? written : 0);
            }
            if (DxvkConfig::setsDpiAware(current))
            {
                improvementReport("dpiAware", "off; DXVK_CONFIG sets d3d9.dpiAware itself and is left as it is");
                return;
            }
            const std::string value = DxvkConfig::withDpiUnaware(current);
            if (SetEnvironmentVariableA("DXVK_CONFIG", value.c_str()))
                improvementReport("dpiAware", "off: DXVK's own DPI awareness is turned off too (DXVK_CONFIG \"%s\"), so Windows stretches the window as it does the original's",
                                  value.c_str());
            else
                improvementReport("dpiAware", "off, but DXVK_CONFIG could not be set (error %lu): DXVK makes the process DPI aware", GetLastError());
        }

        // Loads DXVK's library once.  False (after giveUpDxvk) when there is no such file or it does not load.
        bool loadDxvk()
        {
            if (s_loadTried) return s_dxvkModule != nullptr;
            s_loadTried = true;
            const std::wstring path = dxvkLibraryPath();
            s_dxvkPath = toUtf8(path.c_str());
            if (path.empty())
            {
                giveUpDxvk("the client's folder could not be determined");
                return false;
            }
            if (!improvementOn("dpiAware")) keepDxvkDpiUnaware();
            // LOAD_WITH_ALTERED_SEARCH_PATH: the library's own imports are looked for in its folder first
            s_dxvkModule = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!s_dxvkModule)
            {
                const unsigned long error = GetLastError();
                char reason[700];
                std::snprintf(reason, sizeof reason, "%s could not be loaded (error %lu; DXVK's x64 d3d9.dll belongs there)", s_dxvkPath.c_str(), error);
                giveUpDxvk(reason);
                return false;
            }
            report("vulkan: DXVK loaded from %s", s_dxvkPath.c_str());
            Hdr::libraryLoaded(s_dxvkModule);    // the HDR output (Direct3d9Hdr.h): its engine name, before the first Direct3DCreate9(Ex); request off: nothing
            return true;
        }

        // The factory's hook: a Direct3D 9 object made by DXVK, or NULL for the system's Direct3D 9 one.
        IDirect3D9 *rendererObject(bool ex)
        {
            if (s_choice == Choice::Unread) s_choice = readChoice();
            if (s_choice != Choice::Dxvk || s_givenUp || !loadDxvk()) return nullptr;
            IDirect3D9 *object = nullptr;
            if (ex)
            {
                typedef HRESULT (WINAPI *CreateEx)(UINT sdkVersion, IDirect3D9Ex **object);
                const CreateEx createEx = reinterpret_cast<CreateEx>(GetProcAddress(s_dxvkModule, "Direct3DCreate9Ex"));
                if (!createEx)
                {
                    giveUpDxvk(s_dxvkPath + " has no Direct3DCreate9Ex export (not a Direct3D 9 library)");
                    return nullptr;
                }
                IDirect3D9Ex *objectEx = nullptr;
                const HRESULT hr = createEx(D3D_SDK_VERSION, &objectEx);
                if (FAILED(hr) || !objectEx)
                {
                    char reason[120];
                    std::snprintf(reason, sizeof reason, "DXVK's Direct3DCreate9Ex failed (0x%08x)", static_cast<unsigned>(hr));
                    giveUpDxvk(reason);
                    return nullptr;
                }
                object = objectEx;
            }
            else
            {
                typedef IDirect3D9 *(WINAPI *Create)(UINT sdkVersion);
                const Create create = reinterpret_cast<Create>(GetProcAddress(s_dxvkModule, "Direct3DCreate9"));
                if (!create)
                {
                    giveUpDxvk(s_dxvkPath + " has no Direct3DCreate9 export (not a Direct3D 9 library)");
                    return nullptr;
                }
                object = create(D3D_SDK_VERSION);
                if (!object)
                {
                    giveUpDxvk("DXVK's Direct3DCreate9 returned no object");
                    return nullptr;
                }
            }
            if (object->GetAdapterCount() == 0)
            {
                object->Release();
                giveUpDxvk("DXVK found no Vulkan device it can use");
                return nullptr;
            }
            s_handedDxvk = true;
            s_lastDxvkObject = object;
            // the HDR output (Direct3d9Hdr.h): with the request on, the formats DXVK unlocks for the scRGB back buffer -- before CreateDevice(Ex), on
            // every DXVK object handed out (the 9Ex retries included).  The request off: no call
            Hdr::objectMade(object);
            return object;
        }

        // The device code's search found no device on `object`.  A DXVK object: DXVK is given up for the process and true is returned, so the device code
        // searches again on the system's Direct3D 9 object the factory hands out from then on.  Any other object: false.
        bool searchFailed(IDirect3D9 *object)
        {
            if (!object || object != s_lastDxvkObject || s_givenUp) return false;
            giveUpDxvk("the device search found no device on DXVK for any format");
            return true;
        }

        // The renderer line at device creation, called by the plugin's device code once its device search has found a device (so a renderer that fell
        // back is named as Direct3D 9).  The crash report carries the same text ("Renderer: ...").
        void noteRenderer(const char *d3dDescription, unsigned driverA, unsigned driverB, unsigned driverC, unsigned driverD)
        {
            if (!svc.getKeyBool || !svc.getKeyBool("ClientImprovements", "enabled", true)) return;   // enabled=0: no improvement line, no extra crash report text
            if (s_choice == Choice::Unread) s_choice = readChoice();
            const char *const description = d3dDescription ? d3dDescription : "?";
            char line[1400];
            if (s_handedDxvk)
            {
                // DXVK answers the adapter questions itself, so the description and the driver version are the Vulkan device's as DXVK reports them
                std::snprintf(line, sizeof line, "Vulkan (DXVK, %s) on %s (driver %u.%u.%04u.%04u)", s_dxvkPath.c_str(), description, driverA, driverB, driverC, driverD);
            }
            else
            {
                char fallback[800] = {};
                if (s_choice == Choice::Dxvk)
                    std::snprintf(fallback, sizeof fallback, "; fell back from Vulkan: %s", s_fallbackReason.empty() ? "no reason recorded" : s_fallbackReason.c_str());
                std::snprintf(line, sizeof line, "Direct3D 9 on %s (driver %u.%u.%04u.%04u%s)", description, driverA, driverB, driverC, driverD, fallback);
            }
            report("in use: %s", line);
            if (svc.addStaticText) svc.addStaticText("Renderer: %s\n", line);
        }

        // HDR output (Direct3d9Hdr.h): whether `object` is the DXVK object handed out last, and why a request for DXVK fell back.  No call on the object.
        bool objectIsDxvk(IDirect3D9 *object, const char **fallbackReason)
        {
            if (fallbackReason) *fallbackReason = (s_choice == Choice::Dxvk && s_givenUp) ? s_fallbackReason.c_str() : "";
            return object && s_handedDxvk && object == s_lastDxvkObject;
        }

        // installed when the plugin is loaded (before install can ask the factory for anything)
        struct InstallHooks
        {
            InstallHooks()
            {
                Direct3d9Factory::setRendererHook(&rendererObject);
                setRendererNoteHook(&noteRenderer);
                setRendererSearchFailedHook(&searchFailed);
                setRendererObjectIsDxvkHook(&objectIsDxvk);
            }
        } s_installHooks;
    }
}
