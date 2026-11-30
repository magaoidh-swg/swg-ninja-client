// dxv_hd_display_test.cpp -- what Windows says about the monitor of a window (src/client/graphics/Direct3d9/HdrDisplay.h displayHdrInfo),
// recorded for this machine.  A hidden window (never shown, WS_EX_NOACTIVATE) at the origin, as the plugin hosts make it, then one hidden window on every
// monitor of the desktop.  Nothing is changed: DisplayConfigGetDeviceInfo and IDXGIOutput6::GetDesc1 only read.
//
// Asserted: every monitor of the desktop is found in the display configuration under its GDI name; DXGI finds an output of the same name; Windows HDR on
// implies HDR supported; an SDR white level, when Windows gives one, lies in Windows' range (80 .. 480 nits); with Windows HDR on, DXGI's MaxLuminance is
// above 0.  The answers are printed as "record ..." lines.  Exit 0 pass, 1 fail, 77 skip (no desktop monitor).
#include "HdrDisplay.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace Direct3d9Hdr;

namespace
{
    int g_checks = 0, g_failures = 0;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    // the Windows build number (RtlGetVersion: GetVersionEx answers the manifest's version)
    unsigned windowsBuild()
    {
        typedef LONG(WINAPI * RtlGetVersionFunction)(OSVERSIONINFOW *);
        static unsigned build = 0;
        if (build) return build;
        const RtlGetVersionFunction get =
            reinterpret_cast<RtlGetVersionFunction>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion")));
        OSVERSIONINFOW v = {};
        v.dwOSVersionInfoSize = sizeof v;
        if (get && get(&v) == 0) build = v.dwBuildNumber;
        return build;
    }

    struct Monitor { HMONITOR handle; RECT rect; std::string name; };
    BOOL CALLBACK collect(HMONITOR m, HDC, LPRECT, LPARAM p)
    {
        MONITORINFOEXA mi = {};
        mi.cbSize = sizeof mi;
        if (GetMonitorInfoA(m, &mi)) reinterpret_cast<std::vector<Monitor> *>(p)->push_back({ m, mi.rcMonitor, mi.szDevice });
        return TRUE;
    }

    HWND hiddenWindow(int x, int y)
    {
        return CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, "DxvHdDisplayTestWindow", "dxv_hd_display_test", WS_OVERLAPPEDWINDOW, x, y, 320, 240, nullptr, nullptr,
                               GetModuleHandleA(nullptr), nullptr);   // never shown
    }

    void checkInfo(const DisplayHdrInfo &d, const std::string &expectedName, const char *what)
    {
        std::printf("record %s: %s\n", what, describeDisplay(d).c_str());
        check(d.device == expectedName, std::string(what) + ": the monitor " + d.device + " is " + expectedName);
        check(d.valid, std::string(what) + ": found in the display configuration");
        check(d.dxgiValid, std::string(what) + ": DXGI has an output of that name");
        check(!d.advancedColorEnabled || d.advancedColorSupported, std::string(what) + ": HDR on implies HDR supported");
        check(!d.sdrWhiteValid || (d.sdrWhiteNits >= 80.0 && d.sdrWhiteNits <= 480.0), std::string(what) + ": SDR white level in 80 .. 480 nits");
        check(!d.advancedColorEnabled || !d.dxgiValid || d.maxNits > 0.0, std::string(what) + ": HDR on, DXGI MaxLuminance above 0");
        check(!d.overridden, std::string(what) + ": read from Windows");
        // Windows HDR is told from wide colour (automatic colour management), through type 15 on Windows 11 24H2 and later
        check(d.hdrKnown, std::string(what) + ": Windows answered an advanced colour query");
        check(!(d.advancedColorEnabled && d.wideColor), std::string(what) + ": HDR and wide colour only are exclusive");
        check(d.colorMode < 0 || (d.advancedColorEnabled == (d.colorMode == 2) && d.wideColor == (d.colorMode == 1)), std::string(what) + ": HDR on = colour mode HDR");
        check(windowsBuild() < 26100 || d.colorMode >= 0, std::string(what) + ": Windows 11 24H2 or later answers type 15 (build " + std::to_string(windowsBuild()) + ")");
        std::printf("record %s: hdrKnown %d, colour mode %d, wide colour only %d, HDR on %d\n", what, d.hdrKnown ? 1 : 0, d.colorMode, d.wideColor ? 1 : 0,
                    d.advancedColorEnabled ? 1 : 0);
    }
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::vector<Monitor> monitors;
    EnumDisplayMonitors(nullptr, nullptr, &collect, reinterpret_cast<LPARAM>(&monitors));
    if (monitors.empty())
    {
        std::printf("SKIP: no monitor on this desktop\n");
        return 77;
    }
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "DxvHdDisplayTestWindow";
    RegisterClassA(&wc);

    // the window at the origin (where the test hosts make theirs)
    HWND origin = hiddenWindow(0, 0);
    check(origin != nullptr && !IsWindowVisible(origin), "a hidden window");
    if (origin)
    {
        MONITORINFOEXA mi = {};
        mi.cbSize = sizeof mi;
        GetMonitorInfoA(MonitorFromWindow(origin, MONITOR_DEFAULTTONEAREST), &mi);
        checkInfo(displayHdrInfo(origin), mi.szDevice, "the window at (0, 0)");
        DestroyWindow(origin);
    }
    // a hidden window on every monitor
    int hdrOn = 0;
    for (const Monitor &m : monitors)
    {
        HWND w = hiddenWindow(m.rect.left + 10, m.rect.top + 10);
        if (!w) { check(false, "a hidden window on " + m.name); continue; }
        const DisplayHdrInfo d = displayHdrInfo(w);
        checkInfo(d, m.name, ("monitor " + m.name).c_str());
        if (d.advancedColorEnabled) ++hdrOn;
        DestroyWindow(w);
    }
    std::printf("record %u monitor(s), %d with Windows HDR on\n", static_cast<unsigned>(monitors.size()), hdrOn);
    // NULL window: MonitorFromWindow gives the nearest (the primary) monitor, not a failure
    const DisplayHdrInfo none = displayHdrInfo(nullptr);
    check(!none.device.empty(), "a NULL window gives the primary monitor's state");
    std::printf("dxv_hd_display_test: %d checks, %d failures -> %s\n", g_checks, g_failures, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
