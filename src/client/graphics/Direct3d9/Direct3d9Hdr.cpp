// Direct3d9Hdr.cpp -- the HDR output of the plugin (Direct3d9Hdr.h says what it does).
// New code, x64 only.  No code from any other project: DXVK's interfaces are declared from their binary interface (DxvkExtensions.h), the colour arithmetic
// is HdrConvert.h's (IEC 61966-2-1 / -2-2, Reinhard et al. 2002).
#include "Direct3d9Internal.h"
#include "Direct3d9Hdr.h"
#include "Direct3d9HdrShaders.h"
#include "Direct3d9SceneTarget.h"
#include "Direct3d9StateCache.h"
#include "Direct3d9TestSwitches.h"
#include "Direct3d9Ex.h"
#include "Direct3d9Engine.h"
#include "HdrConvert.h"
#include "HdrShaderCensus.h"
#include "PixelSaturateRewriter.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Direct3d9
{
    namespace Hdr
    {
        bool g_active = false;
        bool g_presenting = false;
        bool g_routeHdr = false;
        bool g_variants = false;
        bool g_highlights = false;
        bool g_viewportWhole = true, g_scissorWhole = true;

        namespace
        {
            Direct3d9Hdr::HdrRequest s_request;          // the settings module's
            Direct3d9Hdr::HdrRequest s_testRequest;      // Recon_TestHdrRequest's
            bool s_testRequestSet = false;
            bool s_requested = false;                    // the request was on at the last device creation
            Direct3d9Hdr::RouteInputs s_inputs;
            Direct3d9Hdr::RouteChoice s_choice;
            unsigned s_choices = 0;
            Direct3d9Hdr::ReconHdrState s_counters = {}; // the HDR counters (and d3dCalls), copied into Recon_GetHdrState's record

            // the process: a refused A16B16G16R16F Reset keeps the route SDR until the plugin is loaded again
            bool s_fallenBack = false;
            std::string s_fallbackWhy;

            TraceMarker s_marker = nullptr;
            bool s_testDisplayChanged = false;
            bool s_readbackWanted = false;
            bool s_intervalOverridden = false;           // applyFormat set D3DPRESENT_INTERVAL_IMMEDIATE for the HDR route
            DWORD s_gameInterval = D3DPRESENT_INTERVAL_ONE;   // the interval the game asked for, put back when the route is SDR again
            std::vector<uint16_t> s_readback;
            unsigned s_readbackWidth = 0, s_readbackHeight = 0;

            // the frame base and the convert pass's objects
            IDirect3DTexture9 *s_frameBaseTex = nullptr;
            IDirect3DSurface9 *s_frameBase = nullptr;
            D3DFORMAT s_frameBaseFormat = D3DFMT_UNKNOWN;
            unsigned s_width = 0, s_height = 0;
            IDirect3DVertexShader9 *s_vs = nullptr;
            IDirect3DPixelShader9 *s_ps[2] = {};
            IDirect3DVertexDeclaration9 *s_declaration = nullptr;
            bool s_programsTried = false, s_programsOk = false;
            IDirect3DSurface9 *s_readbackSurface = nullptr;
            bool s_fullScreenReported = false;
            DxvkExt::VkColorSpace s_colorSpace = 0;
            bool s_colorSpaceSet = false;
            bool s_pendingRoute = false;                 // the poll found a new route: a route reset at the next beginScene
            bool s_sceneFloatAsked = false;
            bool s_floatFrameBaseRefused = false;        // an A16B16G16R16F frame base could not be made: the game's format, no highlights, for this device

            // the display poll
            Direct3d9Hdr::DxgiWatch *s_watch = nullptr;
            HMONITOR s_monitor = nullptr;

            // the scissor rectangle the plugin set last (the convert pass puts it back after its target switches)
            RECT s_scissor = {};

            // the highlights
            struct Program
            {
                std::vector<uint32_t> tokens;
                bool canExceed = true;
                bool bloom = false;
                bool tried = false;
                IDirect3DPixelShader9 *saturated = nullptr;
            };
            std::unordered_map<void *, Program> s_programs;           // the game's programs (the key: the original)
            std::unordered_map<void *, void *> s_variantOf;           // a saturated variant -> its original
            bool s_ui = false;                                        // the UI phase of this frame (the marker came)
            bool s_sceneClamp = false;

            void report(const char *format, ...)
            {
                va_list ap;
                va_start(ap, format);
                improvementReportV("hdr", format, ap);
                va_end(ap);
            }

            // brackets every call the HDR code makes, for the tests' trace (Recon_TestHdrTraceMarker; nothing without a marker)
            struct Block
            {
                explicit Block(const char *what)
                {
                    if (s_marker)
                    {
                        const std::string t = std::string("hdr-begin ") + what;
                        s_marker(t.c_str());
                    }
                }
                ~Block()
                {
                    if (s_marker)
                        s_marker("hdr-end");
                }
                Block(const Block &) = delete;
                Block &operator=(const Block &) = delete;
            };

            template <class T> void releaseAndClear(T *&p)
            {
                if (p)
                {
                    p->Release();
                    p = nullptr;
                }
            }

            int hr16(HRESULT hr) { return static_cast<int>(static_cast<unsigned>(hr) & 0xffffu); }

            // a test switch (Direct3d9TestSwitches.h: none is read with [ClientImprovements] enabled=0), listed for Recon_DvGetTestSwitches when it applies
            bool envFlag(const char *name, const char *value)
            {
                std::string text;
                if (!TestSwitches::read(name, text) || text != value)
                    return false;
                TestSwitches::noteAlso(name, text);
                return true;
            }

            // The display state: SWG_HDR_DISPLAY when a test sets it, otherwise what Windows says about the window's monitor
            Direct3d9Hdr::DisplayHdrInfo readDisplay(bool quiet)
            {
                char value[128] = {};
                const DWORD n = GetEnvironmentVariableA("SWG_HDR_DISPLAY", value, sizeof value);
                if (n > 0 && n < sizeof value)
                {
                    Direct3d9Hdr::DisplayHdrInfo info;
                    std::string error;
                    if (Direct3d9Hdr::parseDisplayOverride(value, info, error))
                    {
                        if (!quiet)
                            report("SWG_HDR_DISPLAY=%s replaces the display read (a test switch)", value);
                        return info;
                    }
                    if (!quiet)
                        report("SWG_HDR_DISPLAY %s: ignored, the display is read", error.c_str());
                }
                return Direct3d9Hdr::displayHdrInfo(window);
            }

            void copyText(char *to, size_t size, const std::string &from)
            {
                std::snprintf(to, size, "%s", from.c_str());
            }

            Direct3d9Hdr::HdrRequest effectiveRequest()
            {
                if (s_testRequestSet)
                {
                    // [ClientImprovements] enabled=0 is the original's path for the test hook too
                    if (!svc.getKeyBool || !svc.getKeyBool("ClientImprovements", "enabled", true))
                        return Direct3d9Hdr::HdrRequest();
                    return s_testRequest;
                }
                return s_request;
            }

            Direct3d9Hdr::ConvertParameters parameters()
            {
                Direct3d9Hdr::ConvertParameters p;
                p.paperWhite = s_choice.paperWhite > 0.0 ? s_choice.paperWhite : 203.0;
                p.peak = s_choice.peak > 0.0 ? s_choice.peak : 400.0;
                p.highlights = s_inputs.request.highlights && s_frameBaseFormat == D3DFMT_A16B16G16R16F;
                return p;
            }

            // the swap chain's extension (GetSwapChain(0) + QueryInterface); null when the swap chain does not answer it.  The caller releases it.
            DxvkExt::ID3D9VkExtSwapchain *swapchainExtension()
            {
                IDirect3DSwapChain9 *swapChain = nullptr;
                if (FAILED(device->GetSwapChain(0, &swapChain)) || !swapChain)
                    return nullptr;
                DxvkExt::ID3D9VkExtSwapchain *ext = nullptr;
                if (FAILED(swapChain->QueryInterface(DxvkExt::IID_ID3D9VkExtSwapchain, reinterpret_cast<void **>(&ext))))
                    ext = nullptr;
                swapChain->Release();
                return ext;
            }

            void sendMetadata(DxvkExt::ID3D9VkExtSwapchain *ext)
            {
                const Direct3d9Hdr::DisplayHdrInfo &d = s_inputs.display;
                Direct3d9Hdr::ConvertParameters p = parameters();
                // (the frame base may not exist yet -- it is made after the Reset: the metadata follows the request)
                p.highlights = s_inputs.request.highlights && !s_floatFrameBaseRefused;
                DxvkExt::VkHdrMetadata md = {};
                md.sType = DxvkExt::kStructureTypeHdrMetadata;
                if (d.dxgiValid && d.red[0] > 0.0f && d.white[0] > 0.0f)
                {
                    md.displayPrimaryRed = { d.red[0], d.red[1] };
                    md.displayPrimaryGreen = { d.green[0], d.green[1] };
                    md.displayPrimaryBlue = { d.blue[0], d.blue[1] };
                    md.whitePoint = { d.white[0], d.white[1] };
                }
                else
                {
                    // the BT.709 / sRGB primaries and D65 (ITU-R BT.709): what scRGB content is made in
                    md.displayPrimaryRed = { 0.64f, 0.33f };
                    md.displayPrimaryGreen = { 0.30f, 0.60f };
                    md.displayPrimaryBlue = { 0.15f, 0.06f };
                    md.whitePoint = { 0.3127f, 0.3290f };
                }
                md.maxLuminance = static_cast<float>(d.dxgiValid && d.maxNits > 0.0 ? d.maxNits : p.peak);
                md.minLuminance = static_cast<float>(d.dxgiValid ? d.minNits : 0.0);
                // MaxCLL: the peak where the roll-off ends (highlights), else paper white; MaxFALL: paper white (measured: the frame mean above
                // white is under a nit)
                md.maxContentLightLevel = static_cast<float>(Direct3d9Hdr::maxContentLight(p));
                md.maxFrameAverageLightLevel = static_cast<float>(p.paperWhite);
                if (SUCCEEDED(ext->SetHDRMetaData(&md)))
                {
                    s_counters.maxContentLight = md.maxContentLightLevel;
                    s_counters.maxFrameAverageLight = md.maxFrameAverageLightLevel;
                }
                ++s_counters.metadataCalls;
                ++s_counters.d3dCalls;
            }

            // the convert pass's programs, once per device (they are kept over Resets)
            bool programs()
            {
                if (s_programsTried)
                    return s_programsOk;
                s_programsTried = true;
                static const D3DVERTEXELEMENT9 kElements[] = { { 0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 }, D3DDECL_END() };
                HRESULT hr = device->CreateVertexDeclaration(kElements, &s_declaration);
                if (SUCCEEDED(hr))
                    hr = device->CreateVertexShader(reinterpret_cast<const DWORD *>(hdrShaders::kVertex), &s_vs);
                if (SUCCEEDED(hr))
                    hr = device->CreatePixelShader(reinterpret_cast<const DWORD *>(hdrShaders::kConvert), &s_ps[0]);
                if (SUCCEEDED(hr))
                    hr = device->CreatePixelShader(reinterpret_cast<const DWORD *>(hdrShaders::kConvertHighlights), &s_ps[1]);
                s_programsOk = SUCCEEDED(hr) && s_declaration && s_vs && s_ps[0] && s_ps[1];
                if (!s_programsOk)
                {
                    report("the convert programs could not be made (%d): no convert pass", hr16(hr));
                    releaseAndClear(s_vs);
                    releaseAndClear(s_ps[0]);
                    releaseAndClear(s_ps[1]);
                    releaseAndClear(s_declaration);
                }
                return s_programsOk;
            }

            void releasePrograms()
            {
                releaseAndClear(s_vs);
                releaseAndClear(s_ps[0]);
                releaseAndClear(s_ps[1]);
                releaseAndClear(s_declaration);
                s_programsTried = s_programsOk = false;
            }

            void releaseVariants()
            {
                for (auto &e : s_programs)
                    releaseAndClear(e.second.saturated);
                s_programs.clear();
                s_variantOf.clear();
            }

            // the texture the device holds at a stage when the plugin's cache names `textureData` (setTextureStage's rule)
            IDirect3DBaseTexture9 *deviceTextureOf(const void *textureData)
            {
                if (!textureData)
                    return nullptr;
                IDirect3DBaseTexture9 *texture =
                    *reinterpret_cast<IDirect3DBaseTexture9 *const *>(static_cast<const char *>(textureData) + DataLayout::textureD3dTexture);
                if (Ex::active && !texture)
                    texture = Ex::materializeTexture(textureData);
                if (Scene::active())
                    texture = Scene::textureForStage(textureData, texture);
                return texture;
            }

            // the route falls back to SDR for the process
            void fallBack(const std::string &why)
            {
                if (!s_fallenBack)
                    report("%s: SDR for the rest of this run (the next start tries HDR again)", why.c_str());
                s_fallenBack = true;
                s_fallbackWhy = why;
                g_routeHdr = false;
                ++s_counters.fallbacks;
            }

            // the route is the display's and DXVK's: full screen is SDR through the back buffer's format (applyFormat, afterReset), not through the route, so
            // Alt+Enter back to a window presents scRGB again without a display change -- also when the run started in full screen
            Direct3d9Hdr::RouteChoice chooseRouteForDisplay(const Direct3d9Hdr::RouteInputs &in)
            {
                Direct3d9Hdr::RouteInputs display = in;
                display.windowed = true;
                return Direct3d9Hdr::chooseRoute(display);
            }

            void setRouteFromChoice()
            {
                g_routeHdr = !s_fallenBack && s_choice.route == Direct3d9Hdr::Route::ScRgb;
            }
        }

        void setRequest(const Direct3d9Hdr::HdrRequest &request) { s_request = request; }

        void setTestRequest(const Direct3d9Hdr::HdrRequest &request)
        {
            s_testRequest = request;
            s_testRequestSet = true;
        }

        void libraryLoaded(HMODULE dxvk)
        {
            if (!dxvk || !effectiveRequest().on)
                return;                                  // the default: DXVK's image untouched
            // NVIDIA's Windows driver keeps a windowed swap chain of a Vulkan instance whose VkApplicationInfo::pEngineName is exactly "DXVK" off the
            // DXGI path, so Windows composes the scRGB back buffer as an SDR sRGB surface (measured 2026-12-01 with desktop duplication on an RTX 3080 Ti:
            // nits = SDR white * sRGB-decode(clamp(scRGB value, 0, 1)), whatever the paper white).  Any other name presents scRGB.  So with the request on,
            // the one standalone "DXVK" string of DXVK's read-only data (its engine name) becomes "DXVk" before DXVK makes its instance.
            const auto *base = reinterpret_cast<const unsigned char *>(dxvk);
            const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
            const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
            const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
            unsigned char *found = nullptr;
            int count = 0;
            for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
            {
                const DWORD flags = section->Characteristics;
                if (!(flags & IMAGE_SCN_MEM_READ) || (flags & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)))
                    continue;                            // read-only data only (.rdata)
                unsigned char *p = const_cast<unsigned char *>(base) + section->VirtualAddress;
                const DWORD size = section->Misc.VirtualSize;
                for (DWORD k = 1; k + 5 <= size; ++k)
                    if (p[k - 1] == 0 && p[k] == 'D' && p[k + 1] == 'X' && p[k + 2] == 'V' && p[k + 3] == 'K' && p[k + 4] == 0)
                    {
                        found = p + k;
                        ++count;
                    }
            }
            if (count != 1)
            {
                report("DXVK's engine name: %d standalone \"DXVK\" strings in its read-only data (1 expected): left as it is (on NVIDIA a window "
                       "may then be composed as SDR)", count);
                return;
            }
            DWORD old = 0;
            if (!VirtualProtect(found + 3, 1, PAGE_READWRITE, &old))
            {
                report("DXVK's engine name: VirtualProtect failed (%lu): left as it is", GetLastError());
                return;
            }
            found[3] = 'k';
            VirtualProtect(found + 3, 1, old, &old);
            report("DXVK's Vulkan engine name is \"DXVk\" for this run (NVIDIA's driver composes a window of the engine \"DXVK\" as SDR)");
        }

        void objectMade(IDirect3D9 *object)
        {
            if (!object || !effectiveRequest().on)
                return;                                  // the default: no call at all
            Block block("unlock");
            DxvkExt::ID3D9VkExtInterface *ext = nullptr;
            ++s_counters.d3dCalls;
            if (SUCCEEDED(object->QueryInterface(DxvkExt::IID_ID3D9VkExtInterface, reinterpret_cast<void **>(&ext))) && ext)
            {
                // before CreateDevice(Ex): the device copies the flag when it is made (DXVK v3.2)
                ext->UnlockAdditionalFormats();
                ext->Release();
                s_counters.d3dCalls += 2;
                ++s_counters.unlocks;
            }
        }

        void deviceCreated()
        {
            s_inputs = Direct3d9Hdr::RouteInputs();      // (the state of the device made before, if any, is not this device's)
            s_choice = Direct3d9Hdr::RouteChoice();
            const unsigned unlocks = s_counters.unlocks, calls = s_counters.d3dCalls;
            std::memset(&s_counters, 0, sizeof s_counters);
            s_counters.unlocks = unlocks;
            s_counters.d3dCalls = calls;
            s_counters.colorSpaceSet = -1;
            g_active = g_presenting = g_routeHdr = g_variants = g_highlights = false;
            s_colorSpaceSet = false;
            s_intervalOverridden = false;                // a new device starts from the game's present parameters
            s_floatFrameBaseRefused = false;
            s_pendingRoute = false;
            s_fullScreenReported = false;
            s_sceneFloatAsked = false;
            s_ui = false;
            const Direct3d9Hdr::HdrRequest request = effectiveRequest();
            if (s_testRequestSet && request.on)
                report("the request comes from the test hook Recon_TestHdrRequest");
            s_requested = request.on;
            if (!request.on) return;                    // the default: nothing read, nothing logged, no call

            Direct3d9Hdr::RouteInputs in;
            in.request = request;
            const char *fallback = "";
            in.dxvk = rendererObjectIsDxvk(d3d, &fallback);
            in.fallbackReason = fallback ? fallback : "";
            in.windowed = windowed;
            if (in.dxvk)
            {
                Block block("route");
                in.display = readDisplay(false);
                report("display: %s", Direct3d9Hdr::describeDisplay(in.display).c_str());
                in.answers = Direct3d9Hdr::queryDxvk(d3d, device);
                s_counters.d3dCalls += in.answers.calls;
                report("DXVK: %s", Direct3d9Hdr::describeAnswers(in.answers).c_str());
            }
            s_inputs = in;
            s_choice = chooseRouteForDisplay(in);
            ++s_choices;
            report("%s", Direct3d9Hdr::routeLine(s_choice, s_inputs).c_str());
            if (!in.dxvk)
                return;                                  // unavailable: nothing more, no call

            g_active = true;
            g_highlights = request.highlights;           // the game's programs are remembered from now on (a variant needs the program's tokens)
            s_sceneClamp = request.highlights && envFlag("SWG_HDR_SCENE_CLAMP", "1");
            s_readbackWanted = envFlag("SWG_HDR_TEST_READBACK", "1");
            s_monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
            if (!s_watch)
                s_watch = new Direct3d9Hdr::DxgiWatch();
            s_watch->changed();                          // the factory of the configuration as it is now
            if (s_fallenBack && s_choice.route == Direct3d9Hdr::Route::ScRgb)
                report("SDR: an A16B16G16R16F back buffer was refused earlier in this run (%s)", s_fallbackWhy.c_str());
            setRouteFromChoice();
            if (!g_routeHdr)
                return;
            if (!windowed)
            {
                report("full screen: SDR (HDR is windowed only)");
                s_fullScreenReported = true;
                return;
            }
            // The first route reset, here, inside install: the device was made exactly as with hdr=0; nothing of the game exists yet, so no lost / restored
            // callback runs and no frame is dropped
            {
                Block block("route reset");
                ++s_counters.routeResets;
                applyFormat(presentParameters);
                const HRESULT hr = resetForHdr();        // the plugin's Reset wrapper: a refused A16B16G16R16F back buffer is retried with the game's format
                if (FAILED(hr))
                    fatalHr("Reset failed at the HDR route %d", hr);
            }
            if (!g_presenting)
                return;
            report("presenting: scRGB back buffer (A16B16G16R16F, EXTENDED_SRGB_LINEAR), frame base %s, paper white %.0f nits, peak %.0f nits, highlights %s%s",
                   request.highlights ? "A16B16G16R16F" : "in the game's format (bit-equal to hdr=0 before the convert pass)", s_choice.paperWhite, s_choice.peak,
                   request.highlights ? "on (rolled off above white; the UI saturated)" : "off",
                   s_sceneClamp ? "; SWG_HDR_SCENE_CLAMP=1: the scene's non-additive draws saturated too (a test switch)" : "");
        }

        void applyFormat(D3DPRESENT_PARAMETERS &pp)
        {
            if (!g_active)
                return;
            const bool hdr = g_routeHdr && pp.Windowed;
            pp.BackBufferFormat = hdr ? D3DFMT_A16B16G16R16F : static_cast<D3DFORMAT>(backBufferFormat);
            // The HDR route presents without vsync.  The renamed engine (libraryLoaded) puts the window on NVIDIA's DXGI-layered present, and with a
            // FIFO present mode DXVK's frame thread waits for every present with no timeout (vkWaitForPresentKHR, UINT64_MAX); a window left in the
            // background for a long time stopped completing presents there, so the wait never returned and the game froze in Present (seen
            // 2026-12-01 after a long alt-tab: dxvk-frame sleeping in nvoglv64, the main thread in Present).  An immediate interval makes DXVK pick
            // MAILBOX / IMMEDIATE, which it never waits on; the window is composed by Windows, so it does not tear, and the frame rate limit paces it.
            if (hdr)
            {
                if (!s_intervalOverridden)
                {
                    s_gameInterval = pp.PresentationInterval;
                    s_intervalOverridden = true;
                    if (s_gameInterval != D3DPRESENT_INTERVAL_IMMEDIATE)
                        report("presenting without vsync on the HDR route (the game's interval 0x%lx -> D3DPRESENT_INTERVAL_IMMEDIATE): DXVK waits for "
                               "a vsync present with no timeout, which froze a window left in the background", static_cast<unsigned long>(s_gameInterval));
                }
                pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
            }
            else if (s_intervalOverridden)
            {
                pp.PresentationInterval = s_gameInterval;     // SDR again (full screen, Windows HDR off): the game's own interval
                s_intervalOverridden = false;
            }
        }

        bool resetFailed(HRESULT hr, D3DPRESENT_PARAMETERS &pp)
        {
            if (!g_active || pp.BackBufferFormat != D3DFMT_A16B16G16R16F)
                return false;
            char why[160];
            std::snprintf(why, sizeof why, "the Reset with the A16B16G16R16F back buffer failed (%d)", hr16(hr));
            fallBack(why);
            pp.BackBufferFormat = static_cast<D3DFORMAT>(backBufferFormat);
            return true;
        }

        void afterReset()
        {
            if (!g_active)
                return;
            const bool f16 = presentParameters.BackBufferFormat == D3DFMT_A16B16G16R16F;
            g_presenting = false;
            g_variants = false;                          // (the frame base made after this Reset says whether the variants apply: frameBaseFor)
            if (f16)
                s_fullScreenReported = false;
            else if (g_routeHdr && !presentParameters.Windowed && !s_fullScreenReported)
            {
                report("full screen: SDR (HDR is windowed only)");
                s_fullScreenReported = true;
            }
            if (!f16 && (!s_colorSpaceSet || s_colorSpace == DxvkExt::kColorSpaceSrgbNonlinear))
                return;                                  // SDR, never set otherwise: nothing to undo, no call
            Block block("after reset");
            const DxvkExt::VkColorSpace wanted = f16 ? DxvkExt::kColorSpaceExtendedSrgbLinear : DxvkExt::kColorSpaceSrgbNonlinear;
            ++s_counters.afterResets;
            DxvkExt::ID3D9VkExtSwapchain *ext = swapchainExtension();
            s_counters.d3dCalls += 2;
            if (!ext)
            {
                if (f16)
                    fallBack("the swap chain does not answer ID3D9VkExtSwapchain after a Reset: no colour space");
                s_pendingRoute = f16;
                return;
            }
            const HRESULT hr = ext->SetColorSpace(wanted);
            ++s_counters.colorSpaceCalls;
            ++s_counters.d3dCalls;
            if (SUCCEEDED(hr))
            {
                s_colorSpace = wanted;
                s_colorSpaceSet = true;
                s_counters.colorSpaceSet = wanted;
            }
            if (f16)
            {
                if (SUCCEEDED(hr))
                {
                    sendMetadata(ext);
                    g_presenting = true;
                    if (s_inputs.request.highlights && !s_floatFrameBaseRefused && Scene::active() && !s_sceneFloatAsked)
                    {
                        // the scene target is on for its own keys: its scene colour keeps the values above 1 too (the sample count and the
                        // composite follow the scene's format, Direct3d9SceneTarget.cpp).  Here, between the lost handlers (the scene target released) and
                        // the restored ones (made again in the new format): at install, and at a later route change to scRGB
                        Scene::floatScene();
                        s_sceneFloatAsked = true;
                    }
                }
                else
                {
                    // an scRGB back buffer the swap chain does not tag as scRGB would be shown as sRGB-encoded values: back to SDR at the next frame
                    char why[160];
                    std::snprintf(why, sizeof why, "SetColorSpace(EXTENDED_SRGB_LINEAR) failed (%d)", hr16(hr));
                    fallBack(why);
                    s_pendingRoute = true;
                }
            }
            ext->Release();
            ++s_counters.d3dCalls;
        }

        IDirect3DSurface9 *frameBaseFor(IDirect3DSurface9 *backBuffer)
        {
            if (!g_presenting)
                return backBuffer;
            Block block("frame base");
            s_width = presentParameters.BackBufferWidth;
            s_height = presentParameters.BackBufferHeight;
            // with highlights A16B16G16R16F -- from the request, not from the state before this Reset (a route change SDR -> scRGB, full screen -> windowed)
            D3DFORMAT format = s_inputs.request.highlights && !s_floatFrameBaseRefused ? D3DFMT_A16B16G16R16F : static_cast<D3DFORMAT>(backBufferFormat);
            HRESULT hr = device->CreateTexture(s_width, s_height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &s_frameBaseTex, nullptr);
            ++s_counters.d3dCalls;
            if ((FAILED(hr) || !s_frameBaseTex) && format == D3DFMT_A16B16G16R16F)
            {
                report("the A16B16G16R16F frame base could not be made (%d): the game's format, no highlights", hr16(hr));
                s_frameBaseTex = nullptr;
                format = static_cast<D3DFORMAT>(backBufferFormat);
                s_floatFrameBaseRefused = true;
                hr = device->CreateTexture(s_width, s_height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &s_frameBaseTex, nullptr);
                ++s_counters.d3dCalls;
            }
            if (SUCCEEDED(hr) && s_frameBaseTex)
            {
                hr = s_frameBaseTex->GetSurfaceLevel(0, &s_frameBase);
                ++s_counters.d3dCalls;
            }
            if (FAILED(hr) || !s_frameBase)
            {
                releaseAndClear(s_frameBase);
                releaseAndClear(s_frameBaseTex);
                char why[160];
                std::snprintf(why, sizeof why, "the frame base of %ux%u could not be made (%d)", s_width, s_height, hr16(hr));
                fallBack(why);
                s_pendingRoute = true;                    // the scRGB back buffer goes at the next frame; until then nothing is converted
                g_presenting = false;
                g_variants = false;
                return backBuffer;
            }
            s_frameBaseFormat = format;
            g_variants = format == D3DFMT_A16B16G16R16F;  // hdrHighlights: the per-draw choice of saturated variants (only into a float frame base)
            ++s_counters.frameBases;
            hr = device->SetRenderTarget(0, s_frameBase);
            ++s_counters.d3dCalls;
            if (FAILED(hr))
                fatalHr("SetRenderTarget (the HDR frame base) failed %d", hr);
            noteTargetSwitch();
            backBuffer->Release();                       // the frame base is the default target now; the back buffer is asked for at every pass
            s_frameBase->AddRef();
            return s_frameBase;
        }

        void releaseFrameBase()
        {
            releaseAndClear(s_readbackSurface);
            if (!s_frameBaseTex)
                return;
            Block block("frame base release");
            // a Reset needs the window's own target bound: the real back buffer again first
            IDirect3DSurface9 *back = nullptr;
            if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && back)
            {
                device->SetRenderTarget(0, back);
                back->Release();
                s_counters.d3dCalls += 2;
            }
            ++s_counters.d3dCalls;
            noteTargetSwitch();
            releaseAndClear(s_frameBase);
            releaseAndClear(s_frameBaseTex);
            s_frameBaseFormat = D3DFMT_UNKNOWN;
        }

        void beginScene()
        {
            s_ui = false;
            if (!s_pendingRoute)
                return;
            s_pendingRoute = false;
            Block block("route change");
            ++s_counters.routeResets;
            routeChangeReset();                           // Direct3d9Device.cpp: lost handlers, the route's format, the Reset wrapper, restored handlers
                                                          // (g_variants follows the frame base made there: frameBaseFor)
            if (g_presenting)
                report("presenting again: scRGB back buffer, paper white %.0f nits, peak %.0f nits", s_choice.paperWhite, s_choice.peak);
            else
                report("the route is SDR now: the back buffer in the game's format, the colour space SRGB_NONLINEAR");
        }

        void beforePresent()
        {
            if (!g_presenting)
                return;
            ++s_counters.presents;
            if (!s_frameBaseTex)
                return;
            Block block("convert");
            if (!programs())
                return;
            IDirect3DSurface9 *back = nullptr;
            if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back)
                return;
            if (FAILED(device->BeginScene()))
            {
                back->Release();
                return;
            }
            IDirect3DSurface9 *bound = nullptr;
            device->GetRenderTarget(0, &bound);
            device->SetRenderTarget(0, back);

            // render states: set where the plugin's cache (= the device) holds another value; put back afterwards
            struct Saved { D3DRENDERSTATETYPE state; DWORD value; };
            static const Saved kPass[] = {
                { D3DRS_ZENABLE, D3DZB_FALSE }, { D3DRS_ZWRITEENABLE, FALSE }, { D3DRS_STENCILENABLE, FALSE }, { D3DRS_ALPHABLENDENABLE, FALSE },
                { D3DRS_ALPHATESTENABLE, FALSE }, { D3DRS_SCISSORTESTENABLE, FALSE }, { D3DRS_COLORWRITEENABLE, 0xfu }, { D3DRS_CULLMODE, D3DCULL_NONE },
                { D3DRS_FOGENABLE, FALSE }, { D3DRS_DITHERENABLE, FALSE }, { D3DRS_SRGBWRITEENABLE, FALSE }, { D3DRS_CLIPPLANEENABLE, 0 },
                { D3DRS_CLIPPING, TRUE }, { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_ADAPTIVETESS_Y, 0 } };
            Saved restore[sizeof kPass / sizeof kPass[0] + 1];
            size_t restores = 0;
            for (const Saved &s : kPass)
                if (renderStateCache[s.state] != s.value)
                {
                    renderDevice->SetRenderState(s.state, s.value);
                    restore[restores++] = { s.state, renderStateCache[s.state] };
                }
            if (renderStateCache[D3DRS_POINTSIZE] == static_cast<unsigned>(MAKEFOURCC('A', '2', 'M', '1')))
            {
                // AMD's alpha to coverage switch lives in the point size: off for the pass
                const float one = 1.0f;
                DWORD bits;
                std::memcpy(&bits, &one, 4);
                renderDevice->SetRenderState(D3DRS_POINTSIZE, bits);
                restore[restores++] = { D3DRS_POINTSIZE, renderStateCache[D3DRS_POINTSIZE] };
            }
            struct SavedSampler { D3DSAMPLERSTATETYPE type; DWORD value; };
            static const SavedSampler kSampler[] = { { D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP }, { D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP },
                                                     { D3DSAMP_MAGFILTER, D3DTEXF_POINT }, { D3DSAMP_MINFILTER, D3DTEXF_POINT },
                                                     { D3DSAMP_MIPFILTER, D3DTEXF_POINT }, { D3DSAMP_MIPMAPLODBIAS, 0 }, { D3DSAMP_MAXMIPLEVEL, 0 },
                                                     { D3DSAMP_SRGBTEXTURE, 0 } };
            SavedSampler samplerRestore[sizeof kSampler / sizeof kSampler[0]];
            size_t samplerRestores = 0;
            for (const SavedSampler &s : kSampler)
                if (samplerCache[0][s.type] != s.value)
                {
                    renderDevice->SetSamplerState(0, s.type, s.value);
                    samplerRestore[samplerRestores++] = { s.type, samplerCache[0][s.type] };
                }
            renderDevice->SetTexture(0, s_frameBaseTex);
            device->SetVertexShader(s_vs);
            const Direct3d9Hdr::ConvertParameters p = parameters();
            device->SetPixelShader(s_ps[p.highlights ? 1 : 0]);
            device->SetVertexDeclaration(s_declaration);
            float c[8];
            Direct3d9Hdr::shaderConstants(p, s_width, s_height, c, c + 4);
            setPixelShaderConstantF(34, c, 2);           // c34 / c35: above every register of the game's programs (shader level at most 2.0)
            // clip -1 lies on the first column's centre in Direct3D 9: one triangle past the edges covers every centre with no half pixel term
            static const float kTriangle[3][4] = { { -1.0f, 1.0f, 0.0f, 1.0f }, { 3.0f, 1.0f, 0.0f, 1.0f }, { -1.0f, -3.0f, 0.0f, 1.0f } };
            device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, kTriangle, sizeof kTriangle[0]);
            ++s_counters.convertPasses;
            StateCache::count(RenderStatisticsApi::C_upgradePassDraws);   // the render statistics: the convert pass is an upgrade's pass draw

            if (s_readbackWanted)
            {
                // (tests) the converted back buffer before Present: a flip model back buffer is undefined after it
                if (!s_readbackSurface)
                    device->CreateOffscreenPlainSurface(s_width, s_height, D3DFMT_A16B16G16R16F, D3DPOOL_SYSTEMMEM, &s_readbackSurface, nullptr);
                D3DLOCKED_RECT locked;
                if (s_readbackSurface && SUCCEEDED(device->GetRenderTargetData(back, s_readbackSurface)) &&
                    SUCCEEDED(s_readbackSurface->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
                {
                    if (locked.pBits && locked.Pitch >= static_cast<INT>(s_width * 8))
                    {
                        s_readback.resize(static_cast<size_t>(s_width) * s_height * 4);
                        for (unsigned y = 0; y < s_height; ++y)
                            std::memcpy(&s_readback[static_cast<size_t>(y) * s_width * 4], static_cast<const char *>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
                                        static_cast<size_t>(s_width) * 8);
                        s_readbackWidth = s_width;
                        s_readbackHeight = s_height;
                    }
                    s_readbackSurface->UnlockRect();
                }
            }

            // everything back to the values the plugin's caches hold (restored, not forgotten -- the next frame's calls are hdr=0's)
            for (size_t i = 0; i < restores; ++i)
                renderDevice->SetRenderState(restore[i].state, restore[i].value);
            for (size_t i = 0; i < samplerRestores; ++i)
                renderDevice->SetSamplerState(0, samplerRestore[i].type, samplerRestore[i].value);
            renderDevice->SetTexture(0, deviceTextureOf(boundTexture[0]));
            device->SetVertexShader(static_cast<IDirect3DVertexShader9 *>(currentVertexShader));
            device->SetPixelShader(static_cast<IDirect3DPixelShader9 *>(currentPixelShader));
            const void *declaration = nullptr;
            if (StateCache::knownDeclaration(declaration))
                device->SetVertexDeclaration(static_cast<IDirect3DVertexDeclaration9 *>(const_cast<void *>(declaration)));
            // (not known: the plugin sets its declaration again at the next draw)
            if (streamCache && streamCount > 0)          // DrawPrimitiveUP left stream 0 unset
                device->SetStreamSource(0, static_cast<IDirect3DVertexBuffer9 *>(streamCache[0].vertexBuffer), static_cast<UINT>(streamCache[0].offset),
                                        static_cast<UINT>(streamCache[0].stride));
            device->SetRenderTarget(0, bound ? bound : s_frameBase);
            // SetRenderTarget reset the viewport and the scissor rectangle: the ones the device held before
            D3DVIEWPORT9 vp;
            if (Scene::active())
            {
                if (Scene::deviceViewport(vp))
                    device->SetViewport(&vp);
                Scene::restoreScissor();
            }
            else
            {
                if (!g_viewportWhole)
                {
                    vp.X = static_cast<DWORD>(viewportX);
                    vp.Y = static_cast<DWORD>(viewportY);
                    vp.Width = static_cast<DWORD>(viewportWidth);
                    vp.Height = static_cast<DWORD>(viewportHeight);
                    std::memcpy(&vp.MinZ, &viewportMinZBits, sizeof(float));
                    std::memcpy(&vp.MaxZ, &viewportMaxZBits, sizeof(float));
                    device->SetViewport(&vp);
                }
                if (!g_scissorWhole)
                    device->SetScissorRect(&s_scissor);
            }
            device->EndScene();
            if (bound)
                bound->Release();
            back->Release();
        }

        void afterPresent()
        {
            if (!g_active)
                return;
            bool look = s_testDisplayChanged || displayModeChangedFlag;
            const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
            if (monitor != s_monitor)
                look = true;
            if (s_watch && s_watch->changed())
                look = true;
            if (!look)
                return;
            s_testDisplayChanged = false;
            s_monitor = monitor;
            Block block("display poll");
            ++s_counters.displayReads;
            Direct3d9Hdr::RouteInputs in = s_inputs;
            in.display = readDisplay(true);
            in.windowed = windowed;
            in.answers = Direct3d9Hdr::queryDxvk(d3d, device);
            s_counters.d3dCalls += in.answers.calls;
            const Direct3d9Hdr::RouteChoice c = chooseRouteForDisplay(in);
            const bool routeChanged = c.route != s_choice.route;
            const bool numbersChanged = c.paperWhite != s_choice.paperWhite || c.peak != s_choice.peak;
            s_inputs = in;
            s_choice = c;
            ++s_choices;
            if (!routeChanged && !numbersChanged)
                return;
            report("display changed: %s", Direct3d9Hdr::routeLine(s_choice, s_inputs).c_str());
            const bool wasHdr = g_routeHdr;
            setRouteFromChoice();
            if (g_routeHdr != wasHdr)
            {
                ++s_counters.routeChanges;
                s_pendingRoute = true;                    // the route reset at the next beginScene (never between a frame's draws and its Present)
                return;
            }
            if (g_presenting)
            {
                // new paper white / peak: the constants follow at the next pass; the metadata now
                if (DxvkExt::ID3D9VkExtSwapchain *ext = swapchainExtension())
                {
                    sendMetadata(ext);
                    ext->Release();
                    s_counters.d3dCalls += 3;
                }
            }
        }

        void marker(int event)
        {
            if (g_active && event == 1 /* SceneLayerApi::E_uiBegins */)
                s_ui = true;
        }

        IDirect3DSurface9 *readFrameBase()
        {
            if (!s_frameBase)
                return nullptr;
            Block block("screen shot");
            ++s_counters.screenShots;
            IDirect3DSurface9 *source = s_frameBase, *converted = nullptr, *copy = nullptr;
            D3DFORMAT format = s_frameBaseFormat;
            if (format == D3DFMT_A16B16G16R16F)
            {
                // an SDR picture: the float frame base through StretchRect into 8 bit (values above 1 clamp there)
                if (FAILED(device->CreateRenderTarget(s_width, s_height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &converted, nullptr)) || !converted ||
                    FAILED(device->StretchRect(s_frameBase, nullptr, converted, nullptr, D3DTEXF_NONE)))
                {
                    releaseAndClear(converted);
                    return nullptr;
                }
                source = converted;
                format = D3DFMT_A8R8G8B8;
            }
            if (FAILED(device->CreateOffscreenPlainSurface(s_width, s_height, format, D3DPOOL_SYSTEMMEM, &copy, nullptr)) || !copy ||
                FAILED(device->GetRenderTargetData(source, copy)))
                releaseAndClear(copy);
            releaseAndClear(converted);
            return copy;
        }

        void noteScissor(long left, long top, long right, long bottom)
        {
            s_scissor.left = left;
            s_scissor.top = top;
            s_scissor.right = right;
            s_scissor.bottom = bottom;
            g_scissorWhole = false;
        }

        // ---- the highlights' variants -------------------------------------------------------------------------------------------------------------
        void pixelShaderMade(const DWORD *tokens, IDirect3DPixelShader9 *shader, const char *fileName)
        {
            if (!g_highlights || !shader || !tokens)
                return;
            Program p;
            // the stream's length: the census reads it up to its end token (a game program is far below 64 K tokens)
            const Direct3d9::HdrShaderCensus::Info info = Direct3d9::HdrShaderCensus::analyse(reinterpret_cast<const uint32_t *>(tokens), 65536);
            if (info.valid)
                p.tokens.assign(reinterpret_cast<const uint32_t *>(tokens), reinterpret_cast<const uint32_t *>(tokens) + info.tokens);
            const std::string bound = Direct3d9::HdrShaderCensus::bound(info);
            p.canExceed = !(bound == "sat" || bound == "bounded");
            p.bloom = Direct3d9::PixelSaturate::isBloomComposite(fileName);
            s_programs[shader] = p;
            ++s_counters.programsSeen;
        }

        void pixelShaderReleased(IDirect3DPixelShader9 *shader)
        {
            const auto it = s_programs.find(shader);
            if (it == s_programs.end())
                return;
            if (it->second.saturated)
            {
                if (currentPixelShader == it->second.saturated)
                    currentPixelShader = shader;          // the cache names the original again, as without HDR
                s_variantOf.erase(it->second.saturated);
                it->second.saturated->Release();
            }
            s_programs.erase(it);
        }

        void *originalOf(void *bound)
        {
            const auto it = s_variantOf.find(bound);
            return it == s_variantOf.end() ? bound : it->second;
        }

        void beforeDraw()
        {
            void *bound = currentPixelShader;
            if (s_ui)
                ++s_counters.uiDraws;
            if (!bound)
                return;                                  // fixed function: DXVK clamps its arithmetic
            void *original = originalOf(bound);
            const auto it = s_programs.find(original);
            if (it == s_programs.end())
                return;
            Program &p = it->second;
            Direct3d9::PixelSaturate::DrawFacts f;
            f.phase = s_ui ? Direct3d9::PixelSaturate::Phase::Ui : Direct3d9::PixelSaturate::Phase::Scene;
            f.sceneClamp = s_sceneClamp;
            f.hasProgram = true;
            f.canExceed = p.canExceed;
            f.alphaBlend = renderStateCache[D3DRS_ALPHABLENDENABLE] != 0;
            f.blendOp = renderStateCache[D3DRS_BLENDOP];
            f.destBlend = renderStateCache[D3DRS_DESTBLEND];
            f.bloomComposite = p.bloom;
            void *want = original;
            if (Direct3d9::PixelSaturate::saturateDraw(f))
            {
                if (!p.tried)
                {
                    p.tried = true;
                    const Direct3d9::PixelSaturate::Output o = Direct3d9::PixelSaturate::rewrite(p.tokens.data(), p.tokens.size());
                    if (o.result == Direct3d9::PixelSaturate::Result::Rewritten &&
                        SUCCEEDED(device->CreatePixelShader(reinterpret_cast<const DWORD *>(o.tokens.data()), &p.saturated)) && p.saturated)
                    {
                        s_variantOf[p.saturated] = original;
                        ++s_counters.variantsMade;
                    }
                    else
                    {
                        p.saturated = nullptr;
                        if (o.result != Direct3d9::PixelSaturate::Result::AlreadySaturated)
                            ++s_counters.variantFailures;
                    }
                }
                if (p.saturated)
                {
                    want = p.saturated;
                    ++s_counters.saturatedDraws;
                }
            }
            if (want != bound)
            {
                renderDevice->SetPixelShader(static_cast<IDirect3DPixelShader9 *>(want));
                currentPixelShader = want;
            }
        }

        void removeDevice()
        {
            if (s_requested)
            {
                if (g_active)
                    report("summary: %s%s; %u convert pass(es) in %u present(s), %u route reset(s), %u Reset(s) followed, %u colour space / %u metadata call(s), "
                           "%u frame base(s), %u display read(s), %u route change(s), %u screen shot(s); highlights: %u program(s) seen, %u variant(s) made, "
                           "%u refused, %u saturated draw(s), %u draw(s) in the UI phase; %u Direct3D call(s) made by hdr outside the passes",
                           Direct3d9Hdr::routeName(s_choice.route), s_fallenBack ? " (fell back to SDR)" : "", s_counters.convertPasses, s_counters.presents,
                           s_counters.routeResets, s_counters.afterResets, s_counters.colorSpaceCalls, s_counters.metadataCalls, s_counters.frameBases,
                           s_counters.displayReads, s_counters.routeChanges, s_counters.screenShots, s_counters.programsSeen, s_counters.variantsMade,
                           s_counters.variantFailures, s_counters.saturatedDraws, s_counters.uiDraws, s_counters.d3dCalls);
                else
                    report("summary: %s, %u Direct3D call(s) made by hdr", Direct3d9Hdr::routeName(s_choice.route), s_counters.d3dCalls);
            }
            if (s_requested)
            {
                Block block("remove");
                releaseFrameBase();
                releasePrograms();
                releaseVariants();
            }
            if (s_watch)
            {
                delete s_watch;
                s_watch = nullptr;
            }
            g_active = g_presenting = g_routeHdr = g_variants = g_highlights = false;
            s_requested = false;
            s_pendingRoute = false;
            s_request = Direct3d9Hdr::HdrRequest();
            s_testRequest = Direct3d9Hdr::HdrRequest();
            s_testRequestSet = false;
            s_counters.unlocks = 0;
            s_counters.d3dCalls = 0;
        }

        void state(Direct3d9Hdr::ReconHdrState &out)
        {
            const Direct3d9Hdr::RouteInputs &in = s_inputs;
            const Direct3d9Hdr::RouteChoice &c = s_choice;
            const Direct3d9Hdr::DxvkHdrAnswers &a = in.answers;
            const Direct3d9Hdr::DisplayHdrInfo &d = in.display;
            out = s_counters;
            out.size = static_cast<int>(sizeof out);
            out.requested = in.request.on ? 1 : 0;
            out.route = static_cast<int>(c.route);
            out.dxvk = in.dxvk ? 1 : 0;
            out.windowed = in.windowed ? 1 : 0;
            out.extInterface = a.asked ? (a.extInterface ? 1 : 0) : -1;
            out.extSwapchain = a.asked && SUCCEEDED(a.swapChainResult) ? (a.extSwapchain ? 1 : 0) : -1;
            out.scRgbSupported = a.extSwapchain ? (a.scRgb ? 1 : 0) : -1;
            out.hdr10Supported = a.extSwapchain ? (a.hdr10 ? 1 : 0) : -1;
            out.srgbSupported = a.extSwapchain ? (a.srgb ? 1 : 0) : -1;
            out.displayValid = d.valid ? 1 : 0;
            out.displayOverridden = d.overridden ? 1 : 0;
            out.advancedColorSupported = d.advancedColorSupported ? 1 : 0;
            out.advancedColorEnabled = d.advancedColorEnabled ? 1 : 0;
            out.hdrKnown = d.hdrKnown ? 1 : 0;
            out.wideColor = d.wideColor ? 1 : 0;
            out.colorMode = d.colorMode;
            out.sdrWhiteValid = d.sdrWhiteValid ? 1 : 0;
            out.dxgiValid = d.dxgiValid ? 1 : 0;
            out.sdrWhiteNits = static_cast<float>(d.sdrWhiteNits);
            out.minNits = static_cast<float>(d.minNits);
            out.maxNits = static_cast<float>(d.maxNits);
            out.maxFullFrameNits = static_cast<float>(d.maxFullFrameNits);
            out.outputDescValid = a.outputDescValid ? 1 : 0;
            out.outputMinNits = a.outputMinNits;
            out.outputMaxNits = a.outputMaxNits;
            out.outputMaxFullFrameNits = a.outputMaxFullFrameNits;
            out.paperWhite = static_cast<float>(c.paperWhite);
            out.peak = static_cast<float>(c.peak);
            out.highlights = in.request.highlights ? 1 : 0;
            out.backBufferFormat = static_cast<unsigned>(c.backBufferFormat);
            out.colorSpace = c.colorSpace;
            out.choices = s_choices;
            copyText(out.display, sizeof out.display, d.device);
            copyText(out.why, sizeof out.why, c.route == Direct3d9Hdr::Route::ScRgb || c.route == Direct3d9Hdr::Route::Hdr10 ? Direct3d9Hdr::routeName(c.route) : c.why);
            out.requestPaperWhite = in.request.paperWhite;
            out.requestPeak = in.request.peak;
            out.presenting = g_presenting ? 1 : 0;
            out.frameBaseFormat = s_frameBaseTex ? static_cast<unsigned>(s_frameBaseFormat) : 0u;
            out.frameBaseWidth = s_frameBaseTex ? s_width : 0u;
            out.frameBaseHeight = s_frameBaseTex ? s_height : 0u;
            out.sceneFloat = s_sceneFloatAsked ? 1 : 0;
            out.sceneClamp = s_sceneClamp ? 1 : 0;
            copyText(out.fallbackWhy, sizeof out.fallbackWhy, s_fallenBack ? s_fallbackWhy : std::string());
        }

        void setTraceMarker(TraceMarker marker) { s_marker = marker; }
        void testDisplayChanged() { s_testDisplayChanged = true; }

        int testReadback(uint16_t *rgba, int capacity, int *width, int *height)
        {
            if (width)
                *width = static_cast<int>(s_readbackWidth);
            if (height)
                *height = static_cast<int>(s_readbackHeight);
            if (s_readback.empty())
                return 0;
            const size_t n = s_readback.size();
            if (rgba && capacity >= static_cast<int>(n))
                std::memcpy(rgba, s_readback.data(), n * sizeof(uint16_t));
            return static_cast<int>(n);
        }

        int testFillFrameBase(const uint16_t *rgba, int width, int height)
        {
            if (!s_frameBase || !rgba || width != static_cast<int>(s_width) || height != static_cast<int>(s_height))
                return 0;
            Block block("test fill");
            const bool f16 = s_frameBaseFormat == D3DFMT_A16B16G16R16F;
            IDirect3DSurface9 *staging = nullptr, *plain = nullptr;
            if (FAILED(device->CreateOffscreenPlainSurface(s_width, s_height, s_frameBaseFormat, D3DPOOL_SYSTEMMEM, &staging, nullptr)) || !staging)
                return 0;
            D3DLOCKED_RECT locked;
            if (FAILED(staging->LockRect(&locked, nullptr, 0)))
            {
                staging->Release();
                return 0;
            }
            for (unsigned y = 0; y < s_height; ++y)
            {
                char *row = static_cast<char *>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch;
                const uint16_t *in = rgba + static_cast<size_t>(y) * s_width * 4;
                for (unsigned x = 0; x < s_width; ++x)
                {
                    if (f16)
                        std::memcpy(row + static_cast<size_t>(x) * 8, in + static_cast<size_t>(x) * 4, 8);
                    else
                    {
                        // an 8 bit frame base: the halves as codes (round(clamp(v) 255)); B G R A in memory
                        unsigned char px[4];
                        for (int c = 0; c < 4; ++c)
                        {
                            float v = Direct3d9::HdrShaderCensus::halfToFloat(in[static_cast<size_t>(x) * 4 + c]);
                            v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
                            px[c == 3 ? 3 : 2 - c] = static_cast<unsigned char>(v * 255.0f + 0.5f);
                        }
                        std::memcpy(row + static_cast<size_t>(x) * 4, px, 4);
                    }
                }
            }
            staging->UnlockRect();
            // system memory -> a D3DPOOL_DEFAULT plain surface (UpdateSurface) -> the frame base (StretchRect, same size and format)
            HRESULT hr = device->CreateOffscreenPlainSurface(s_width, s_height, s_frameBaseFormat, D3DPOOL_DEFAULT, &plain, nullptr);
            if (SUCCEEDED(hr) && plain)
                hr = device->UpdateSurface(staging, nullptr, plain, nullptr);
            if (SUCCEEDED(hr) && plain)
                hr = device->StretchRect(plain, nullptr, s_frameBase, nullptr, D3DTEXF_NONE);
            releaseAndClear(plain);
            staging->Release();
            return SUCCEEDED(hr) ? 1 : 0;
        }
    }
}
