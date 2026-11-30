// HdrDisplay.cpp -- the HDR output's facts and its route choice (HdrDisplay.h says what is here).
//
// Written from the Windows display configuration and DXGI documentation, DXVK v3.2's published extension interfaces (DxvkExtensions.h) and ITU-R
// BT.2408.  No code from any other project.
#include "HdrDisplay.h"

#include <dxgi1_6.h>

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <vector>

namespace Direct3d9Hdr
{
    namespace
    {
        std::string narrow(const wchar_t *w)
        {
            std::string s;
            for (; w && *w; ++w) s.push_back(*w < 128 ? static_cast<char>(*w) : '?');
            return s;
        }

        std::string format(const char *f, ...)
        {
            char b[1024];
            va_list ap;
            va_start(ap, f);
            std::vsnprintf(b, sizeof b, f, ap);
            va_end(ap);
            return b;
        }

        // Declared from the documented layouts (wingdi.h, Windows 10 1709 and later): DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO (type 9) and
        // DISPLAYCONFIG_SDR_WHITE_LEVEL (type 11), so the code does not depend on the SDK version of the build machine
        struct AdvancedColorInfo { DISPLAYCONFIG_DEVICE_INFO_HEADER header; UINT32 value; UINT32 colorEncoding; UINT32 bitsPerColorChannel; };
        struct SdrWhiteLevel { DISPLAYCONFIG_DEVICE_INFO_HEADER header; ULONG sdrWhiteLevel; };
        // DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 (type 15, Windows 11 24H2 and later): type 9's head, then activeColorMode (0 SDR, 1 WCG, 2 HDR).
        // Its value bit 4 is highDynamicRangeSupported.  Type 9's value: bit 0 advancedColorSupported, bit 1 advancedColorEnabled, bit 2 wideColorEnforced.
        struct AdvancedColorInfo2 { DISPLAYCONFIG_DEVICE_INFO_HEADER header; UINT32 value; UINT32 colorEncoding; UINT32 bitsPerColorChannel; UINT32 activeColorMode; };
        const int kGetAdvancedColorInfo = 9, kGetSdrWhiteLevel = 11, kGetAdvancedColorInfo2 = 15;
        const UINT32 kColorModeWcg = 1, kColorModeHdr = 2;

        const char *yesNo(bool b) { return b ? "yes" : "no"; }

        std::string hr(HRESULT h)
        {
            char b[16];
            std::snprintf(b, sizeof b, "0x%08x", static_cast<unsigned>(h));
            return b;
        }
    }

    DisplayHdrInfo displayHdrInfo(HWND window)
    {
        DisplayHdrInfo info;
        HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        MONITORINFOEXW mi = {};
        mi.cbSize = sizeof mi;
        if (!monitor || !GetMonitorInfoW(monitor, &mi)) return info;
        info.device = narrow(mi.szDevice);
        // The display configuration: the active path whose source is the monitor's GDI device; its target's advanced colour state and SDR white level
        UINT32 pathCount = 0, modeCount = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) == ERROR_SUCCESS && pathCount)
        {
            std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
            std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
            if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) == ERROR_SUCCESS)
                for (UINT32 i = 0; i < pathCount && !info.valid; ++i)
                {
                    DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
                    source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
                    source.header.size = sizeof source;
                    source.header.adapterId = paths[i].sourceInfo.adapterId;
                    source.header.id = paths[i].sourceInfo.id;
                    if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || _wcsicmp(source.viewGdiDeviceName, mi.szDevice) != 0) continue;
                    info.valid = true;
                    // Windows HDR on: type 15 where Windows answers it (its activeColorMode tells HDR from WCG, which type 9 reports as "advanced
                    // colour enabled" too), else type 9 with wide colour not enforced
                    AdvancedColorInfo2 colour2 = {};
                    colour2.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetAdvancedColorInfo2);
                    colour2.header.size = sizeof colour2;
                    colour2.header.adapterId = paths[i].targetInfo.adapterId;
                    colour2.header.id = paths[i].targetInfo.id;
                    if (DisplayConfigGetDeviceInfo(&colour2.header) == ERROR_SUCCESS)
                    {
                        info.hdrKnown = true;
                        info.colorMode = static_cast<int>(colour2.activeColorMode);
                        info.advancedColorSupported = (colour2.value & 0x10u) != 0;
                        info.advancedColorEnabled = colour2.activeColorMode == kColorModeHdr;
                        info.wideColor = colour2.activeColorMode == kColorModeWcg;
                        info.bitsPerColorChannel = static_cast<int>(colour2.bitsPerColorChannel);
                    }
                    else
                    {
                        AdvancedColorInfo colour = {};
                        colour.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetAdvancedColorInfo);
                        colour.header.size = sizeof colour;
                        colour.header.adapterId = paths[i].targetInfo.adapterId;
                        colour.header.id = paths[i].targetInfo.id;
                        if (DisplayConfigGetDeviceInfo(&colour.header) == ERROR_SUCCESS)
                        {
                            const bool on = (colour.value & 2u) != 0, wideColorEnforced = (colour.value & 4u) != 0;
                            info.hdrKnown = true;
                            info.advancedColorSupported = (colour.value & 1u) != 0;
                            info.advancedColorEnabled = on && !wideColorEnforced;
                            info.wideColor = on && wideColorEnforced;
                            info.bitsPerColorChannel = static_cast<int>(colour.bitsPerColorChannel);
                        }
                    }
                    SdrWhiteLevel white = {};
                    white.header.type = static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(kGetSdrWhiteLevel);
                    white.header.size = sizeof white;
                    white.header.adapterId = paths[i].targetInfo.adapterId;
                    white.header.id = paths[i].targetInfo.id;
                    if (DisplayConfigGetDeviceInfo(&white.header) == ERROR_SUCCESS && white.sdrWhiteLevel)
                    {
                        info.sdrWhiteValid = true;
                        info.sdrWhiteNits = white.sdrWhiteLevel * 80.0 / 1000.0;   // the documented unit: 1000 = 80 nits
                    }
                }
        }
        // DXGI: the output of the same GDI device.  dxgi.dll is loaded at run time, so the plugin does not import it.
        if (HMODULE dxgi = LoadLibraryW(L"dxgi.dll"))
        {
            typedef HRESULT(WINAPI * CreateFactory1)(REFIID, void **);
            const CreateFactory1 create = reinterpret_cast<CreateFactory1>(reinterpret_cast<void *>(GetProcAddress(dxgi, "CreateDXGIFactory1")));
            IDXGIFactory1 *factory = nullptr;
            if (create && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))) && factory)
            {
                IDXGIAdapter1 *adapter = nullptr;
                for (UINT a = 0; !info.dxgiValid && SUCCEEDED(factory->EnumAdapters1(a, &adapter)) && adapter; ++a)
                {
                    IDXGIOutput *output = nullptr;
                    for (UINT o = 0; !info.dxgiValid && SUCCEEDED(adapter->EnumOutputs(o, &output)) && output; ++o)
                    {
                        IDXGIOutput6 *output6 = nullptr;
                        if (SUCCEEDED(output->QueryInterface(__uuidof(IDXGIOutput6), reinterpret_cast<void **>(&output6))) && output6)
                        {
                            DXGI_OUTPUT_DESC1 d = {};
                            if (SUCCEEDED(output6->GetDesc1(&d)) && _wcsicmp(d.DeviceName, mi.szDevice) == 0)
                            {
                                info.dxgiValid = true;
                                info.minNits = d.MinLuminance;
                                info.maxNits = d.MaxLuminance;
                                info.maxFullFrameNits = d.MaxFullFrameLuminance;
                                for (int k = 0; k < 2; ++k)
                                {
                                    info.red[k] = d.RedPrimary[k];
                                    info.green[k] = d.GreenPrimary[k];
                                    info.blue[k] = d.BluePrimary[k];
                                    info.white[k] = d.WhitePoint[k];
                                }
                            }
                            output6->Release();
                        }
                        output->Release();
                    }
                    adapter->Release();
                }
                factory->Release();
            }
            FreeLibrary(dxgi);
        }
        return info;
    }

    bool parseDisplayOverride(const std::string &text, DisplayHdrInfo &info, std::string &error)
    {
        std::string t;
        for (char c : text)
            if (!std::isspace(static_cast<unsigned char>(c))) t.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        DisplayHdrInfo d;
        d.valid = true;
        d.overridden = true;
        d.device = "SWG_HDR_DISPLAY";
        d.hdrKnown = true;
        d.advancedColorSupported = true;
        d.colorMode = 0;
        if (t == "off")
        {
            info = d;
            return true;
        }
        double white = 240.0, peak = 400.0;
        if (t != "on")
        {
            if (t.compare(0, 3, "on,") != 0)
            {
                error = "'" + text + "' is not off | on[,<sdrWhiteNits>,<peakNits>]";
                return false;
            }
            const char *p = t.c_str() + 3;
            char *end = nullptr;
            white = std::strtod(p, &end);
            if (end == p || *end != ',')
            {
                error = "'" + text + "': on needs two numbers, on,<sdrWhiteNits>,<peakNits>";
                return false;
            }
            p = end + 1;
            peak = std::strtod(p, &end);
            if (end == p || *end != 0)
            {
                error = "'" + text + "': on needs two numbers, on,<sdrWhiteNits>,<peakNits>";
                return false;
            }
            if (white < 1.0 || white > 10000.0 || peak < 1.0 || peak > 10000.0)
            {
                error = "'" + text + "': the nits must be 1 .. 10000";
                return false;
            }
        }
        d.advancedColorEnabled = true;
        d.colorMode = 2;
        d.sdrWhiteValid = true;
        d.sdrWhiteNits = white;
        d.dxgiValid = true;
        d.maxNits = peak;
        d.maxFullFrameNits = peak;
        const float bt709[8] = { 0.640f, 0.330f, 0.300f, 0.600f, 0.150f, 0.060f, 0.3127f, 0.3290f };
        for (int k = 0; k < 2; ++k)
        {
            d.red[k] = bt709[k];
            d.green[k] = bt709[2 + k];
            d.blue[k] = bt709[4 + k];
            d.white[k] = bt709[6 + k];
        }
        info = d;
        return true;
    }

    std::string describeDisplay(const DisplayHdrInfo &d)
    {
        if (!d.valid && d.device.empty()) return "the window's monitor could not be found";
        std::string s = d.device + (d.overridden ? " (a test switch, not Windows)" : "") + ": ";
        if (!d.valid)
            s += "not found in the display configuration (Windows HDR unknown)";
        else if (!d.hdrKnown)
            s += "Windows HDR unknown (no advanced colour answer)";
        else
        {
            s += format("Windows HDR %s (%s)", d.advancedColorEnabled ? "on" : "off", d.advancedColorSupported ? "the display can do HDR" : "the display cannot do HDR");
            if (d.wideColor) s += ", wide colour only (automatic colour management, SDR luminance)";
            static const char *const modes[] = { "SDR", "WCG", "HDR" };
            s += d.colorMode >= 0 && d.colorMode <= 2 ? format(", colour mode %s", modes[d.colorMode]) : std::string(", no colour mode (before Windows 11 24H2)");
            if (d.bitsPerColorChannel) s += format(", %d bits per channel", d.bitsPerColorChannel);
            s += d.sdrWhiteValid ? format(", SDR white %.0f nits", d.sdrWhiteNits) : std::string(", no SDR white level");
        }
        if (d.dxgiValid)
            s += format("; DXGI: luminance %.4f .. %.0f nits, full frame %.0f nits, primaries R (%.3f, %.3f) G (%.3f, %.3f) B (%.3f, %.3f) W (%.4f, %.4f)", d.minNits,
                        d.maxNits, d.maxFullFrameNits, d.red[0], d.red[1], d.green[0], d.green[1], d.blue[0], d.blue[1], d.white[0], d.white[1]);
        else
            s += "; DXGI: no output of that name";
        return s;
    }

    DxvkHdrAnswers queryDxvk(IDirect3D9 *object, IDirect3DDevice9 *device)
    {
        DxvkHdrAnswers a;
        if (!object || !device) return a;
        a.asked = true;
        DxvkExt::ID3D9VkExtInterface *extInterface = nullptr;
        ++a.calls;
        a.interfaceResult = object->QueryInterface(DxvkExt::IID_ID3D9VkExtInterface, reinterpret_cast<void **>(&extInterface));
        if (SUCCEEDED(a.interfaceResult) && extInterface)
        {
            a.extInterface = true;
            ++a.calls;
            extInterface->Release();
        }
        IDirect3DSwapChain9 *swapChain = nullptr;
        ++a.calls;
        a.swapChainResult = device->GetSwapChain(0, &swapChain);
        if (FAILED(a.swapChainResult) || !swapChain) return a;
        DxvkExt::ID3D9VkExtSwapchain *extSwapchain = nullptr;
        ++a.calls;
        a.swapchainExtResult = swapChain->QueryInterface(DxvkExt::IID_ID3D9VkExtSwapchain, reinterpret_cast<void **>(&extSwapchain));
        if (SUCCEEDED(a.swapchainExtResult) && extSwapchain)
        {
            a.extSwapchain = true;
            // the device was created on a live window, so the swap chain has its window presenter (DxvkExtensions.h)
            a.scRgb = extSwapchain->CheckColorSpaceSupport(DxvkExt::kColorSpaceExtendedSrgbLinear) != FALSE;
            a.hdr10 = extSwapchain->CheckColorSpaceSupport(DxvkExt::kColorSpaceHdr10St2084) != FALSE;
            a.srgb = extSwapchain->CheckColorSpaceSupport(DxvkExt::kColorSpaceSrgbNonlinear) != FALSE;
            DxvkExt::OutputMetadata out = {};
            a.outputDescResult = extSwapchain->GetCurrentOutputDesc(&out);
            a.calls += 4;
            if (SUCCEEDED(a.outputDescResult))
            {
                a.outputDescValid = true;
                a.outputMinNits = out.minLuminance;
                a.outputMaxNits = out.maxLuminance;
                a.outputMaxFullFrameNits = out.maxFullFrameLuminance;
            }
            ++a.calls;
            extSwapchain->Release();
        }
        ++a.calls;
        swapChain->Release();
        return a;
    }

    std::string describeAnswers(const DxvkHdrAnswers &a)
    {
        if (!a.asked) return "not asked";
        std::string s = format("ID3D9VkExtInterface %s", a.extInterface ? "yes" : ("no (" + hr(a.interfaceResult) + ")").c_str());
        if (FAILED(a.swapChainResult))
            return s + ", GetSwapChain(0) failed (" + hr(a.swapChainResult) + ")";
        s += format(", ID3D9VkExtSwapchain %s", a.extSwapchain ? "yes" : ("no (" + hr(a.swapchainExtResult) + ")").c_str());
        if (!a.extSwapchain) return s;
        s += format("; CheckColorSpaceSupport: scRGB (EXTENDED_SRGB_LINEAR) %s, HDR10 (HDR10_ST2084) %s, SRGB_NONLINEAR %s", yesNo(a.scRgb), yesNo(a.hdr10), yesNo(a.srgb));
        if (a.outputDescValid)
            s += format("; DXVK's output description (the primary monitor's EDID in a window: logged, not used): luminance %.4f .. %.0f nits, full frame %.0f nits",
                        a.outputMinNits, a.outputMaxNits, a.outputMaxFullFrameNits);
        else
            s += "; GetCurrentOutputDesc failed (" + hr(a.outputDescResult) + ")";
        return s;
    }

    const char *routeName(Route route)
    {
        switch (route)
        {
        case Route::Unavailable: return "unavailable";
        case Route::Sdr: return "SDR";
        case Route::ScRgb: return "scRGB (A16B16G16R16F back buffer, EXTENDED_SRGB_LINEAR)";
        case Route::Hdr10: return "HDR10 (A2R10G10B10 back buffer, HDR10_ST2084)";
        default: return "off";
        }
    }

    RouteChoice chooseRoute(const RouteInputs &in)
    {
        RouteChoice c;
        if (!in.request.on)
        {
            c.why = "hdr is off";
            return c;
        }
        if (!in.dxvk)
        {
            c.route = Route::Unavailable;
            c.why = "Direct3D 9 has no HDR output (renderer=vulkan has): SDR, nothing changed";
            if (!in.fallbackReason.empty()) c.why += " (fell back from Vulkan: " + in.fallbackReason + ")";
            return c;
        }
        // the numbers: the setting, else the display's, else the published defaults
        const DisplayHdrInfo &d = in.display;
        if (in.request.paperWhite > 0) { c.paperWhite = in.request.paperWhite; c.paperWhiteFrom = "hdrPaperWhite"; }
        else if (d.sdrWhiteValid) { c.paperWhite = d.sdrWhiteNits; c.paperWhiteFrom = "the Windows SDR white level of " + d.device; }
        else { c.paperWhite = 203.0; c.paperWhiteFrom = "Windows gives no SDR white level: BT.2408's graphics white"; }
        if (in.request.peak > 0) { c.peak = in.request.peak; c.peakFrom = "hdrPeak"; }
        else if (d.dxgiValid && d.maxNits > 0.0) { c.peak = d.maxNits; c.peakFrom = "DXGI MaxLuminance of " + d.device; }
        else { c.peak = 400.0; c.peakFrom = "DXGI gives none: 400"; }

        c.route = Route::Sdr;
        const DxvkHdrAnswers &a = in.answers;
        if (!a.extInterface) { c.why = "this DXVK has no HDR interface (ID3D9VkExtInterface)"; return c; }
        if (!a.extSwapchain) { c.why = "this DXVK's swap chain has no ID3D9VkExtSwapchain"; return c; }
        if (!in.windowed) { c.why = "full screen: SDR (HDR is windowed only)"; return c; }
        // Windows HDR must be on for the window's monitor; when Windows cannot say, the swap chain's colour spaces decide
        if (d.valid && d.hdrKnown && !d.advancedColorEnabled)
        {
            c.why = "Windows HDR is off on " + d.device + (d.advancedColorSupported ? "" : " (the display cannot do HDR)") +
                    (d.wideColor ? " (wide colour only: automatic colour management, SDR luminance)" : "");
            return c;
        }
        if (a.scRgb)
        {
            c.route = Route::ScRgb;
            c.backBufferFormat = D3DFMT_A16B16G16R16F;
            c.colorSpace = DxvkExt::kColorSpaceExtendedSrgbLinear;
        }
        else if (a.hdr10)
        {
            // (the scRGB-only route) the convert pass writes scRGB, which DXVK's present blit converts to HDR10 itself where
            // the surface lists only HDR10 -- and then CheckColorSpaceSupport(scRGB) answers yes (its fallback partner).  A swap chain that answers HDR10
            // but not scRGB would need the PQ program, which is not built: SDR.
            c.why = "the swap chain offers HDR10 (HDR10_ST2084) but not scRGB (EXTENDED_SRGB_LINEAR); the convert pass writes scRGB only (no PQ program)";
        }
        else
        {
            c.why = "the swap chain offers neither scRGB (EXTENDED_SRGB_LINEAR) nor HDR10 (HDR10_ST2084)";
            if (!d.valid || !d.hdrKnown) c.why += "; Windows did not say whether HDR is on";
        }
        return c;
    }

    std::string routeLine(const RouteChoice &c, const RouteInputs &in)
    {
        switch (c.route)
        {
        case Route::Off: return "off";
        case Route::Unavailable: return c.why;
        case Route::Sdr: return "SDR (the frame as with hdr=0): " + c.why;
        default: break;
        }
        const DisplayHdrInfo &d = in.display;
        return format("%s; paper white %.0f nits (%s), peak %.0f nits (%s), highlights %s; monitor %s, Windows HDR %s",
                      routeName(c.route), c.paperWhite, c.paperWhiteFrom.c_str(), c.peak, c.peakFrom.c_str(), in.request.highlights ? "on" : "off",
                      d.device.empty() ? "?" : d.device.c_str(), d.valid && d.hdrKnown ? (d.advancedColorEnabled ? "on" : "off") : "unknown");
    }
}

namespace Direct3d9Hdr
{
    // ---- DxgiWatch ---------------------------------------------------------------------------------------------------------------------------------
    DxgiWatch::~DxgiWatch() { close(); }

    void DxgiWatch::close()
    {
        if (m_factory)
        {
            static_cast<IDXGIFactory1 *>(m_factory)->Release();
            m_factory = nullptr;
        }
        if (m_module)
        {
            FreeLibrary(static_cast<HMODULE>(m_module));
            m_module = nullptr;
        }
    }

    bool DxgiWatch::open()
    {
        if (!m_module)
            m_module = LoadLibraryW(L"dxgi.dll");
        if (!m_module)
            return false;
        typedef HRESULT(WINAPI * CreateFactory1)(REFIID, void **);
        const CreateFactory1 create = reinterpret_cast<CreateFactory1>(reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(m_module), "CreateDXGIFactory1")));
        IDXGIFactory1 *factory = nullptr;
        if (!create || FAILED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))) || !factory)
            return false;
        m_factory = factory;
        return true;
    }

    bool DxgiWatch::changed()
    {
        if (!m_factory)
        {
            if (m_failed)
                return false;
            m_failed = !open();
            return false;                                // the first look: the factory of the configuration as it is now
        }
        if (static_cast<IDXGIFactory1 *>(m_factory)->IsCurrent())
            return false;
        // the adapters / outputs changed (a monitor, a mode, the HDR switch): a new factory for the next look
        static_cast<IDXGIFactory1 *>(m_factory)->Release();
        m_factory = nullptr;
        m_failed = !open();
        return true;
    }
}
