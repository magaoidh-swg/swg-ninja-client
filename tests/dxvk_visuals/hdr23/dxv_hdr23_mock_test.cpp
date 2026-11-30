// dxv_hdr23_mock_test.cpp -- the HDR swap chain's state machine (Direct3d9Hdr.h) on the tracing Direct3D 9 / 9Ex mock, seen by the plugin as
// DXVK: SWG_RECON_PLUGIN_RENDERER=vulkan and SWG_DXVK_DLL = fake_dxvk_d3d9.dll, whose Direct3DCreate9(Ex) forward to this program's mock (exports
// Hdr23MockCreate9(Ex)); the mock answers DXVK's extension interfaces (MockConfig::dxvkExtensions: the formats unlocked before CreateDevice, the colour
// spaces, SetColorSpace / SetHDRMetaData traced).  The display is forced with SWG_HDR_DISPLAY; no window of this test is shown or moved, nothing is presented.
//
// Every scenario loads the plugin, patches its imports (Direct3D to the mock -- also the "system" path --, the window functions to fakes), installs a 640 x 480
// window, draws frames (Clear + the UI marker), resizes, and removes.  The HDR code brackets each of its Direct3D calls with the test marker
// (Recon_TestHdrTraceMarker: "### hdr-begin <what>" ... "### hdr-end"), so the trace with the HDR output on, its blocks taken out, the back buffer format of a
// Reset read as the game's and the objects numbered by first use, must equal the trace with it off call for call (the hdr=1 trace minus
// the HDR-only calls equals the hdr=0 trace).
//
//   equal               hdr=1 (scRGB) vs hdr=0, 9Ex and plain, with and without highlights: the filtered trace equal; the formats unlocked once, before the
//                       first CreateDevice; the route reset at install (Reset with A16B16G16R16F) before any game object; SetColorSpace(scRGB) and the
//                       metadata after it and after the resize; a frame base of the window's size (the game's format, A16B16G16R16F with highlights) as the
//                       default target; convert passes == presents; the metadata's MaxCLL / MaxFALL (paper white, or the peak with highlights)
//   display off         SWG_HDR_DISPLAY=off: SDR, no Reset of the HDR code, no colour space, no frame base; the filtered trace equal hdr=0's
//   no interface        the DXVK object answers no ID3D9VkExtInterface: SDR ("no HDR interface"), the filtered trace equal
//   enabled=0           [ClientImprovements] enabled=0 with the request: no call at all, the trace of enabled=0
//   fallbacks           an A16B16G16R16F Reset refused at install, at a resize, at a lost device (plain), at a hung device (9Ex), at a mode change (9Ex): the
//                       route falls back to SDR (logged, the reason in the state), the Reset is made again with the game's format, never a Fatal; sRGB set
//                       back when the swap chain was scRGB; no convert pass after
//   full screen         Alt+Enter (setWindowedMode false / true): SDR in full screen (the game's format, SRGB_NONLINEAR, no frame base, no pass), scRGB again
//                       windowed
//   display changes     SWG_HDR_DISPLAY switched while running (Recon_TestHdrDisplayChanged): off -> a route reset to SDR at the next beginScene; on with new
//                       numbers -> scRGB again; new paper white only -> the metadata again, no Reset
//   screen shots        both branches ([Direct3d9] screenShotBackBuffer 0 / 1): read from the frame base inside the HDR code (no GetFrontBufferData, no back buffer
//                       read), the file written; with highlights through an A8R8G8B8 copy
//   highlights + scene  renderScale=150 / msaa=4 with highlights: the scene target's scene colour asked in A16B16G16R16F, no Fatal, every frame converted
//
//   dxv_hdr23_mock_test --recon <recon_s207_r.dll> --fake-dxvk <fake_dxvk_d3d9.dll> --work <dir> [--dump]
// New test code (the harness follows tests/dxvk_visuals/hdr/dxv_hd_mock_test.cpp).  Not part of the product.
#include "mock_d3d9.h"

#include "../../../src/shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT
#include "ConfigFile.h"
#include "Direct3d9GraphicsData.h"
#include "DllExport.h"
#include "GraphicsApi.h"
#include "EngineObjectLayout.h"
#include "HdrDisplay.h"
#include "SmaaStatisticsApi.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <string>
#include <vector>

// the fake DXVK library's way into the mock
extern "C" __declspec(dllexport) IDirect3D9 *__stdcall Hdr23MockCreate9(UINT sdkVersion) { return MockDirect3DCreate9(sdkVersion); }
extern "C" __declspec(dllexport) HRESULT __stdcall Hdr23MockCreate9Ex(UINT sdkVersion, IDirect3D9Ex **out) { return MockDirect3DCreate9Ex(sdkVersion, out); }

namespace
{
    const Gl_api *g_api = nullptr;
    HWND g_window = nullptr;

    class StaticIndexBufferImageBase
    {
    public:
        virtual ~StaticIndexBufferImageBase() {}
    protected:
        int m_unused4 = 0;
    };
    class StaticIndexBufferImage : public StaticIndexBufferImageBase
    {
    public:
        explicit StaticIndexBufferImage(int numberOfIndices) : m_count(numberOfIndices)
        {
            m_graphicsData = g_api->createStaticIndexBufferData(*reinterpret_cast<const StaticIndexBuffer *>(this));
        }
        ~StaticIndexBufferImage() override { delete m_graphicsData; }
        static void operator delete(void *p) { free(p); }
    private:
        int m_count;
        StaticIndexBufferGraphicsData *m_graphicsData = nullptr;
        void *m_locked = nullptr;
        bool m_flag = false;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(StaticIndexBufferImage) == 0x18, "StaticIndexBuffer is 0x18 bytes");
    void constructStaticIndexBuffer(void *self, int numberOfIndices) { new (self) StaticIndexBufferImage(numberOfIndices); }
    void textureFetch(const void *) {}
    void textureRelease(const void *) {}
    DllExportServices::EngineHooks g_hooks = { &constructStaticIndexBuffer, nullptr, &textureFetch, &textureRelease };

    void traceSink(const char *kind, const char *text)
    {
        std::string t = text ? text : "";
        while (!t.empty() && (t.back() == '\n' || t.back() == '\r')) t.pop_back();
        MockTrace::add(std::string("svc[") + kind + "] " + t);
    }
    void __cdecl hdrMarker(const char *text) { MockTrace::add(std::string("### ") + (text ? text : "")); }

    BOOL WINAPI fakeSetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
    LONG WINAPI fakeSetWindowLongA(HWND, int, LONG) { return 0; }
    BOOL WINAPI fakeRedrawWindow(HWND, const RECT *, HRGN, UINT) { return TRUE; }
    HWND WINAPI fakeGetForegroundWindow() { return g_window; }
    BOOL WINAPI fakeIsWindowVisible(HWND) { return TRUE; }
    void patchWindowImports(HMODULE module)
    {
        unsigned char *base = reinterpret_cast<unsigned char *>(module);
        const IMAGE_DOS_HEADER *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const IMAGE_NT_HEADERS *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        for (const IMAGE_IMPORT_DESCRIPTOR *d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + dir.VirtualAddress); dir.VirtualAddress && d->Name; ++d)
        {
            if (_stricmp(reinterpret_cast<const char *>(base + d->Name), "user32.dll") != 0) continue;
            const IMAGE_THUNK_DATA *names = reinterpret_cast<const IMAGE_THUNK_DATA *>(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
            IMAGE_THUNK_DATA *iat = reinterpret_cast<IMAGE_THUNK_DATA *>(base + d->FirstThunk);
            for (; names->u1.AddressOfData; ++names, ++iat)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
                const char *name = reinterpret_cast<const char *>(reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData)->Name);
                void *replacement = nullptr;
                if (!strcmp(name, "SetWindowPos")) replacement = reinterpret_cast<void *>(&fakeSetWindowPos);
                else if (!strcmp(name, "SetWindowLongA")) replacement = reinterpret_cast<void *>(&fakeSetWindowLongA);
                else if (!strcmp(name, "RedrawWindow")) replacement = reinterpret_cast<void *>(&fakeRedrawWindow);
                else if (!strcmp(name, "GetForegroundWindow")) replacement = reinterpret_cast<void *>(&fakeGetForegroundWindow);
                else if (!strcmp(name, "IsWindowVisible")) replacement = reinterpret_cast<void *>(&fakeIsWindowVisible);
                if (!replacement) continue;
                DWORD old = 0;
                VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old);
                iat->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
                VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
            }
        }
    }

    char g_lastFatal[1024] = "";
    void __cdecl testFatal(const char *message)
    {
        _snprintf(g_lastFatal, sizeof(g_lastFatal) - 1, "%s", message ? message : "");
        RaiseException(0xE0DEAD01, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }
    unsigned g_exceptionCode = 0;
    int filter(EXCEPTION_POINTERS *e) { g_exceptionCode = e->ExceptionRecord->ExceptionCode; return EXCEPTION_EXECUTE_HANDLER; }
    int protectedCallImpl(const std::function<void()> *f)
    {
        __try { (*f)(); return 0; }
        __except (filter(GetExceptionInformation())) { return g_exceptionCode == 0xE0DEAD01u ? 1 : 2; }
    }

    std::string g_recon, g_fake, g_work;
    // the directory and its parents
    void makeDirectories(const std::string &path)
    {
        for (size_t i = 3; i <= path.size(); ++i)
            if (i == path.size() || path[i] == '\\' || path[i] == '/')
                CreateDirectoryA(path.substr(0, i).c_str(), nullptr);
    }

    bool g_dump = false;
    int g_checks = 0, g_failures = 0;
    std::string g_scenario;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (ok) return;
        ++g_failures;
        std::printf("FAIL: %s: %s\n", g_scenario.c_str(), what.c_str());
    }

    typedef void (__cdecl *TestHdrRequestFunction)(int on, int paperWhite, int peak, int highlights);
    typedef int (__cdecl *GetHdrStateFunction)(Direct3d9Hdr::ReconHdrState *state);
    typedef void (__cdecl *TraceMarkerFunction)(void (__cdecl *)(const char *));
    typedef void (__cdecl *DisplayChangedFunction)();
    typedef int (__cdecl *SceneLayerFunction)(int);

    struct Request { bool set = false; int on = 0, paperWhite = 0, peak = 0, highlights = 0; };
    Request hdrOn(int highlights = 0) { Request r; r.set = true; r.on = 1; r.highlights = highlights; return r; }

    struct Setup
    {
        std::string config = "[ClientImprovements]\n";
        bool ex = true;
        bool fakeDxvk = true;                    // the plugin sees the mock as DXVK
        bool extensions = true;                  // the mock answers DXVK's extension interfaces
        const char *display = "on,240,400";      // SWG_HDR_DISPLAY at install
        int f16Failures = 0;                     // MockConfig::dxvkF16ResetFailures at install
        int frames = 4;
        int resizeAfter = 1;                     // -1: no resize
        std::function<void(int frame)> afterFrame;   // after each frame's present
        Request request;
        bool stateCheck = false;                 // MockConfig::answerStateGets: after every present the device's states against the plugin's caches
        bool startFullScreen = false;            // install in full screen (the mock's window functions are fakes: nothing on the screen changes)
        bool shaderModel3 = false;               // the mock's caps at vs_3_0 / ps_3_0 (SMAA and the soft shadows need them), SMAA's self-check
                                                 // skipped (Recon_TestSmaa: the mock has no pixels)
    };

    struct Run
    {
        bool installed = false, crashed = false;
        std::string fatal;
        std::vector<std::string> d3d, log, hdr;
        Direct3d9Hdr::ReconHdrState state = {};
        bool stateRead = false;
        MockDxvkState dxvk;
        int gameFormat = 0;
        int mismatches = 0;                      // Recon_TestSceneStateMismatches after the presents (Setup::stateCheck)
        std::string firstMismatch;
        SmaaStatisticsApi::Statistics smaa = {}; // Recon_GetSmaaStatistics before the remove
    };

    std::string withoutCacheCounts(const std::string &line)
    {
        if (line.find("shaderCache:") == std::string::npos)
            return line;
        std::string out;
        bool inNumber = false;
        for (char c : line)
        {
            const bool digit = c >= '0' && c <= '9';
            if (digit || (inNumber && c == '.'))
            {
                if (!inNumber) out += '#';
                inNumber = true;
                continue;
            }
            inNumber = false;
            out += c;
        }
        return out;
    }

    DisplayChangedFunction g_displayChanged = nullptr;
    SceneLayerFunction g_sceneLayer = nullptr;
    GetHdrStateFunction g_getState = nullptr;

    bool readState(Direct3d9Hdr::ReconHdrState &s)
    {
        s = Direct3d9Hdr::ReconHdrState();
        s.size = sizeof s;
        return g_getState && g_getState(&s) == 1;
    }

    Run runScenario(const std::string &name, const Setup &setup)
    {
        Run r;
        g_scenario = name;
        g_mockConfig.resetToDefaults();
        g_mockConfig.exAvailable = setup.ex;
        g_mockConfig.dxvkExtensions = setup.extensions;
        g_mockConfig.dxvkObject = setup.fakeDxvk;          // the factory asks a DXVK object for IDirect3D9Ex
        g_mockConfig.dxvkF16ResetFailures = setup.f16Failures;
        g_mockConfig.answerStateGets = setup.stateCheck;
        if (setup.shaderModel3)
        {
            // what Smaa::capabilitiesFit asks of a device
            D3DCAPS9 &c = g_mockConfig.caps;
            c.VertexShaderVersion = D3DVS_VERSION(3, 0);
            c.PixelShaderVersion = D3DPS_VERSION(3, 0);
            c.MaxVertexShader30InstructionSlots = c.MaxPixelShader30InstructionSlots = 4096;
            c.TextureAddressCaps |= D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_WRAP;
            c.TextureFilterCaps |= D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFLINEAR;
            c.TextureCaps &= ~static_cast<DWORD>(D3DPTEXTURECAPS_POW2 | D3DPTEXTURECAPS_NONPOW2CONDITIONAL);
            c.DevCaps2 |= D3DDEVCAPS2_CAN_STRETCHRECT_FROM_TEXTURES;
        }
        MockTrace::clear();
        g_lastFatal[0] = 0;
        SetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", setup.fakeDxvk ? "vulkan" : nullptr);
        SetEnvironmentVariableA("SWG_DXVK_DLL", setup.fakeDxvk ? g_fake.c_str() : nullptr);
        SetEnvironmentVariableA("SWG_HDR_DISPLAY", setup.display);
        SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
        ConfigFile configFile;
        configFile.loadString(setup.config + (setup.ex ? "" : "\td3d9Ex=0\n"), ".");
        DllExportServices::setConfig(&configFile);
        HMODULE dll = LoadLibraryA(g_recon.c_str());
        if (!dll) { check(false, "LoadLibrary " + g_recon); return r; }
        mockPatchImports(dll);
        patchWindowImports(dll);
        g_api = reinterpret_cast<GetApiFunction>(GetProcAddress(dll, "GetApi"))();
        const TestHdrRequestFunction testRequest = reinterpret_cast<TestHdrRequestFunction>(GetProcAddress(dll, "Recon_TestHdrRequest"));
        g_getState = reinterpret_cast<GetHdrStateFunction>(GetProcAddress(dll, "Recon_GetHdrState"));
        const TraceMarkerFunction marker = reinterpret_cast<TraceMarkerFunction>(GetProcAddress(dll, "Recon_TestHdrTraceMarker"));
        g_displayChanged = reinterpret_cast<DisplayChangedFunction>(GetProcAddress(dll, "Recon_TestHdrDisplayChanged"));
        g_sceneLayer = reinterpret_cast<SceneLayerFunction>(GetProcAddress(dll, "Recon_SceneLayer"));
        // (the scene target's test export; it compares the device's render / sampler states, textures and shaders with the plugin's caches)
        typedef int (__cdecl *MismatchesFunction)(void *entries, int capacity);
        const MismatchesFunction mismatches = reinterpret_cast<MismatchesFunction>(GetProcAddress(dll, "Recon_TestSceneStateMismatches"));
        check(testRequest && g_getState && marker && g_displayChanged && g_sceneLayer, "the plugin's test exports");
        if (marker) marker(&hdrMarker);
        const auto smaaTest = reinterpret_cast<SmaaStatisticsApi::TestFunction>(GetProcAddress(dll, SWG_SMAA_TEST_EXPORT));
        const auto smaaStatistics = reinterpret_cast<SmaaStatisticsApi::GetStatisticsFunction>(GetProcAddress(dll, SWG_SMAA_STATISTICS_EXPORT));
        if (setup.shaderModel3 && smaaTest) smaaTest(1, 0);
        if (setup.request.set && testRequest) testRequest(setup.request.on, setup.request.paperWhite, setup.request.peak, setup.request.highlights);
        Gl_install install = {};
        install.window = g_window; install.width = 640; install.height = 480;
        install.colorBufferBitDepth = -1; install.alphaBufferBitDepth = -1; install.zBufferBitDepth = -1; install.stencilBufferBitDepth = -1;
        install.windowed = !setup.startFullScreen; install.engineOwnsWindow = true; install.windowX = 0x7fffffff; install.windowY = 0x7fffffff;
        install.windowedModeChanged = [](bool) {};
        const std::function<void()> body = [&]() {
            if (setup.startFullScreen) SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);   // headless refuses full screen
            r.installed = g_api->install(&install);
            if (setup.startFullScreen) SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
            if (!r.installed) return;
            for (int frame = 0; frame < setup.frames; ++frame)
            {
                g_api->update(0.016f);
                g_api->beginScene();
                g_api->clearViewport(true, 0xff102040u, true, 1.0f, true, 0);
                g_sceneLayer(1);                               // SceneLayerApi::E_uiBegins
                g_api->clearViewport(false, 0, true, 1.0f, false, 0);
                g_api->endScene();
                g_api->present();
                if (setup.stateCheck && mismatches)
                {
                    // the convert pass ran just before this Present: every state it set must hold the cached value again (restored)
                    struct Entry { uint32_t kind, index; uint64_t device, cache; } e[8] = {};
                    const int n = mismatches(e, 8);
                    if (n && r.firstMismatch.empty())
                        r.firstMismatch = "frame " + std::to_string(frame) + ": kind " + std::to_string(e[0].kind) + " index " + std::to_string(e[0].index) +
                                          " device " + std::to_string(e[0].device) + " cache " + std::to_string(e[0].cache);
                    r.mismatches += n;
                }
                if (frame == setup.resizeAfter) g_api->resize(800, 600);
                if (setup.afterFrame) setup.afterFrame(frame);
            }
            r.stateRead = readState(r.state);
            r.smaa.size = sizeof r.smaa;
            if (!smaaStatistics || smaaStatistics(&r.smaa) != 1) r.smaa = SmaaStatisticsApi::Statistics();
        };
        const int code = protectedCallImpl(&body);
        if (code == 1) r.fatal = g_lastFatal;
        if (code == 2) r.crashed = true;
        if (code == 0 && r.installed)
        {
            const std::function<void()> remove = [&]() { g_api->remove(); };
            if (protectedCallImpl(&remove) != 0) r.crashed = true;
        }
        r.dxvk = mockDxvkState();
        for (const std::string &l : MockTrace::lines())
        {
            if (l.compare(0, 4, "svc[") != 0) r.d3d.push_back(l);
            else if (l.find("[ClientImprovements] hdr:") != std::string::npos) r.hdr.push_back(l);
            else r.log.push_back(withoutCacheCounts(l));
            if (!r.gameFormat && l.find("CreateDevice") != std::string::npos)
            {
                const size_t at = l.find("fmt");
                if (at != std::string::npos) r.gameFormat = std::atoi(l.c_str() + at + 3);
            }
        }
        if (g_dump)
        {
            std::printf("---- %s (%u lines)\n", name.c_str(), static_cast<unsigned>(MockTrace::lines().size()));
            for (const std::string &l : MockTrace::lines()) std::printf("%s\n", l.c_str());
        }
        check(!r.crashed, "no crash");
        check(r.fatal.empty(), "no Fatal: " + r.fatal);
        check(r.installed, "installed");
        if (marker) marker(nullptr);
        FreeLibrary(dll);
        g_api = nullptr;
        DllExportServices::setConfig(nullptr);
        SetEnvironmentVariableA("SWG_HDR_DISPLAY", nullptr);
        SetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", nullptr);
        SetEnvironmentVariableA("SWG_DXVK_DLL", nullptr);
        return r;
    }

    // ---- trace helpers ------------------------------------------------------------------------------------------------------------------------------------
    // the HDR code's blocks taken out, the HDR back buffer format of a Reset read as the game's, the objects numbered by their first use (per kind)
    std::vector<std::string> withoutHdr(const std::vector<std::string> &lines, int gameFormat)
    {
        std::vector<std::string> kept;
        int depth = 0;
        const std::string f16 = "fmt113,", game = "fmt" + std::to_string(gameFormat) + ",";
        for (const std::string &l : lines)
        {
            if (l.compare(0, 14, "### hdr-begin ") == 0) { ++depth; continue; }
            if (l == "### hdr-end") { --depth; continue; }
            if (depth > 0) continue;
            std::string t = l;
            // an HDR route Reset presents without vsync (applyFormat): its immediate interval stands for the game's own
            const std::string immediate = ",int2147483648}";
            if (t.find(f16) != std::string::npos && t.find(immediate) != std::string::npos)
                t.replace(t.find(immediate), immediate.size(), ",int1}");
            for (size_t at = t.find(f16); at != std::string::npos; at = t.find(f16, at + 1))
                t.replace(at, f16.size(), game);
            kept.push_back(t);
        }
        std::map<std::string, int> next;
        std::map<std::string, std::string> names;
        for (std::string &l : kept)
        {
            std::string out;
            for (size_t i = 0; i < l.size();)
            {
                const size_t hash = l.find('#', i);
                if (hash == std::string::npos) { out.append(l, i, std::string::npos); break; }
                size_t k = hash;
                while (k > i && (isalnum(static_cast<unsigned char>(l[k - 1])))) --k;
                size_t e = hash + 1;
                while (e < l.size() && isdigit(static_cast<unsigned char>(l[e]))) ++e;
                out.append(l, i, k - i);
                if (k == hash || e == hash + 1) { out.append(l, k, e - k); i = e; continue; }
                const std::string kind = l.substr(k, hash - k), token = l.substr(k, e - k);
                auto it = names.find(token);
                if (it == names.end()) it = names.emplace(token, kind + "#" + std::to_string(++next[kind])).first;
                out += it->second;
                i = e;
            }
            l = out;
        }
        return kept;
    }

    std::string firstDifference(const std::vector<std::string> &a, const std::vector<std::string> &b)
    {
        const size_t n = a.size() < b.size() ? a.size() : b.size();
        for (size_t i = 0; i < n; ++i)
            if (a[i] != b[i]) return "line " + std::to_string(i + 1) + ": '" + a[i] + "' vs '" + b[i] + "'";
        if (a.size() != b.size()) return "lengths " + std::to_string(a.size()) + " vs " + std::to_string(b.size());
        return "";
    }
    int countWith(const std::vector<std::string> &lines, const char *needle)
    {
        int n = 0;
        for (const std::string &l : lines) if (l.find(needle) != std::string::npos) ++n;
        return n;
    }
    int firstIndex(const std::vector<std::string> &lines, const char *needle)
    {
        for (size_t i = 0; i < lines.size(); ++i) if (lines[i].find(needle) != std::string::npos) return static_cast<int>(i);
        return -1;
    }
    std::string list(const std::vector<std::string> &lines)
    {
        std::string t;
        for (const std::string &l : lines) t += "    " + l + "\n";
        return t;
    }
    int resetsWith(const std::vector<std::string> &lines, int format)
    {
        int n = 0;
        const std::string f = "fmt" + std::to_string(format) + ",";
        for (const std::string &l : lines)
            if ((l.find(".Reset(") != std::string::npos || l.find(".ResetEx(") != std::string::npos) && l.find(f) != std::string::npos) ++n;
        return n;
    }
    const int kF16 = 113;
    const int kScRgb = 1000104002;

    // ---- the scenarios ------------------------------------------------------------------------------------------------------------------------------------
    void equalPair(const char *what, bool ex, int highlights)
    {
        Setup off;
        off.ex = ex;
        const Run a = runScenario(std::string(what) + ": hdr off", off);
        Setup on = off;
        on.request = hdrOn(highlights);
        const Run b = runScenario(std::string(what) + ": hdr on", on);
        // the states after the convert pass: the device holds what the plugin's caches say (the trace cannot see a state left changed: the game's next
        // cached set of the same value makes no call)
        Setup offStates = off, onStates = on;
        offStates.stateCheck = onStates.stateCheck = true;
        const Run sa = runScenario(std::string(what) + ": hdr off, states", offStates);
        const Run sb = runScenario(std::string(what) + ": hdr on, states", onStates);
        g_scenario = std::string(what) + ": hdr on";
        check(sa.mismatches == 0 && sb.mismatches == 0, "after every convert pass the device's states equal the plugin's caches: " + std::to_string(sb.mismatches) +
              " mismatch(es) (hdr off " + std::to_string(sa.mismatches) + ") " + sb.firstMismatch + sa.firstMismatch);
        check(a.gameFormat == 21 || a.gameFormat == 22, "the game's back buffer format read from CreateDevice: " + std::to_string(a.gameFormat));
        const std::vector<std::string> fa = withoutHdr(a.d3d, a.gameFormat), fb = withoutHdr(b.d3d, a.gameFormat);
        check(countWith(a.d3d, "### hdr-") == 0 && countWith(a.d3d, "fmt113,") == 0, "hdr off: the trace has no HDR block and no A16B16G16R16F");
        const std::string diff = firstDifference(fa, fb);
        check(diff.empty(), "the trace without the HDR code's calls equals hdr=0's: " + diff);
        check(a.hdr.empty() && a.dxvk.unlockCalls == 0 && a.dxvk.setColorSpaceCalls == 0, "hdr off: no hdr line, no extension call");
        const int unlock = firstIndex(b.d3d, "UnlockAdditionalFormats"), create = firstIndex(b.d3d, "CreateDevice");
        check(unlock >= 0 && create > unlock && b.dxvk.unlockCalls == 1, "the formats unlocked once, before the first CreateDevice");
        const int routeReset = firstIndex(b.d3d, "### hdr-begin route reset"), firstTexture = firstIndex(b.d3d, "CreateTexture");
        check(routeReset > create && (firstTexture < 0 || routeReset < firstTexture), "the route reset inside install, before any game object");
        check(resetsWith(b.d3d, kF16) == 2 && resetsWith(a.d3d, kF16) == 0, "two Resets with A16B16G16R16F (install, resize): " + std::to_string(resetsWith(b.d3d, kF16)));
        {
            int immediate = 0;
            for (const std::string &l : b.d3d)
                if ((l.find(".Reset(") != std::string::npos || l.find(".ResetEx(") != std::string::npos) && l.find("fmt113,") != std::string::npos &&
                    l.find(",int2147483648}") != std::string::npos)
                    ++immediate;
            check(immediate == 2 && countWith(b.hdr, "presenting without vsync on the HDR route") == 1,
                  "both HDR Resets present without vsync (D3DPRESENT_INTERVAL_IMMEDIATE), logged once: " + std::to_string(immediate));
        }
        check(b.dxvk.colorSpace == kScRgb && b.dxvk.setColorSpaceCalls == 2 && b.dxvk.metadataCalls == 2, "SetColorSpace(scRGB) and the metadata after both Resets: " +
              std::to_string(b.dxvk.setColorSpaceCalls) + " / " + std::to_string(b.dxvk.metadataCalls));
        const Direct3d9Hdr::ReconHdrState &s = b.state;
        check(b.stateRead && s.presenting == 1 && s.route == static_cast<int>(Direct3d9Hdr::Route::ScRgb) && s.dxvk == 1, "state: presenting scRGB on DXVK");
        check(s.convertPasses == 4 && s.presents == 4, "convert passes == presents == 4: " + std::to_string(s.convertPasses) + " / " + std::to_string(s.presents));
        check(s.routeResets == 1 && s.afterResets == 2 && s.frameBases == 2 && s.fallbacks == 0, "one route reset, two Resets followed, two frame bases");
        check(s.frameBaseWidth == 800 && s.frameBaseHeight == 600 && s.frameBaseFormat == static_cast<unsigned>(highlights ? kF16 : a.gameFormat),
              "the frame base: 800 x 600 after the resize, format " + std::to_string(s.frameBaseFormat));
        check(s.paperWhite == 240.0f && s.peak == 400.0f, "paper white 240 and peak 400 from SWG_HDR_DISPLAY");
        check(b.dxvk.maxContentLightLevel == (highlights ? 400.0f : 240.0f) && b.dxvk.maxFrameAverageLightLevel == 240.0f,
              "MaxCLL " + std::to_string(b.dxvk.maxContentLightLevel) + " (peak with highlights, else paper white), MaxFALL paper white");
        check(countWith(b.hdr, "hdr: presenting: scRGB back buffer") == 1 && countWith(b.hdr, "hdr: summary: scRGB") == 1, "the presenting and summary lines:\n" + list(b.hdr));
        check(firstDifference(a.log, b.log).empty(), "the log without the hdr lines equals hdr=0's: " + firstDifference(a.log, b.log));
        check(countWith(b.d3d, "GetFrontBufferData") == 0, "nothing read from the screen");
        if (highlights)
            check(s.highlights == 1 && s.sceneFloat == 0, "highlights without the scene target: the float frame base only");
        for (const std::string &l : b.hdr) std::printf("  %s\n", l.c_str());
    }

    void sdrPair(const char *what, Setup on, const char *why)
    {
        Setup off = on;
        off.request = Request();
        const Run a = runScenario(std::string(what) + ": hdr off", off);
        const Run b = runScenario(std::string(what) + ": hdr on", on);
        g_scenario = what;
        const std::string diff = firstDifference(withoutHdr(a.d3d, a.gameFormat), withoutHdr(b.d3d, a.gameFormat));
        check(diff.empty(), "the trace without the HDR code's calls equals hdr=0's: " + diff);
        check(resetsWith(b.d3d, kF16) == 0 && b.dxvk.setColorSpaceCalls == 0 && b.state.presenting == 0 && b.state.frameBases == 0 && b.state.convertPasses == 0,
              "SDR: no A16B16G16R16F Reset, no colour space, no frame base, no pass");
        check(b.stateRead && b.state.route == static_cast<int>(Direct3d9Hdr::Route::Sdr) && std::string(b.state.why).find(why) != std::string::npos,
              std::string("state: SDR, why: ") + b.state.why);
    }

    void fallback(const char *what, Setup setup, int expectedF16Resets, bool expectSrgbBack)
    {
        const Run r = runScenario(what, setup);
        g_scenario = what;
        const Direct3d9Hdr::ReconHdrState &s = r.state;
        check(r.stateRead && s.fallbacks >= 1 && s.presenting == 0 && std::string(s.fallbackWhy).find("A16B16G16R16F") != std::string::npos,
              std::string("fell back to SDR: ") + s.fallbackWhy);
        check(countWith(r.hdr, "SDR for the rest of this run") == 1, "one fallback line:\n" + list(r.hdr));
        check(resetsWith(r.d3d, kF16) == expectedF16Resets, "A16B16G16R16F Resets: " + std::to_string(resetsWith(r.d3d, kF16)));
        if (expectSrgbBack)
            check(r.dxvk.colorSpace == 0, "the colour space set back to SRGB_NONLINEAR: " + std::to_string(r.dxvk.colorSpace));
        // after the fallback every Reset carries the game's format, and no pass runs
        const int last = static_cast<int>(r.d3d.size()) - 1;
        int lastF16 = -1;
        for (int i = 0; i <= last; ++i)
            if ((r.d3d[i].find(".Reset(") != std::string::npos || r.d3d[i].find(".ResetEx(") != std::string::npos) && r.d3d[i].find("fmt113,") != std::string::npos) lastF16 = i;
        int passesAfter = 0;
        for (int i = lastF16 + 1; i <= last; ++i)
            if (r.d3d[i] == "### hdr-begin convert") ++passesAfter;
        check(passesAfter == 0, "no convert pass after the refused Reset: " + std::to_string(passesAfter));
        std::printf("  %s: %s; %u convert pass(es)\n", what, s.fallbackWhy, s.convertPasses);
    }

    void runAll()
    {
        equalPair("9Ex", true, 0);
        equalPair("plain", false, 0);
        equalPair("9Ex highlights", true, 1);
        equalPair("plain highlights", false, 1);

        {
            Setup s;
            s.request = hdrOn();
            s.display = "off";
            sdrPair("display off (9Ex)", s, "Windows HDR is off");
            s.ex = false;
            sdrPair("display off (plain)", s, "Windows HDR is off");
        }
        {
            Setup s;
            s.request = hdrOn();
            s.extensions = false;
            sdrPair("no extension interface", s, "no HDR interface");
        }
        {
            Setup s;
            s.request = hdrOn();
            s.config = "[ClientImprovements]\n\tenabled=0\n";
            Setup off = s;
            off.request = Request();
            const Run a = runScenario("enabled=0: hdr off", off), b = runScenario("enabled=0: hdr on", s);
            g_scenario = "enabled=0";
            check(firstDifference(a.d3d, b.d3d).empty(), "the trace equals enabled=0's: " + firstDifference(a.d3d, b.d3d));
            check(b.hdr.empty() && b.dxvk.unlockCalls == 0 && countWith(b.d3d, "### hdr-begin") == 0, "no hdr line, no call");
        }

        // ---- fallbacks: an A16B16G16R16F Reset refused --------------------------------------------------------------------------------------------
        for (int ex = 1; ex >= 0; --ex)
        {
            const std::string device = ex ? " (9Ex)" : " (plain)";
            Setup install;
            install.ex = ex != 0;
            install.request = hdrOn();
            install.f16Failures = -1;
            fallback(("refused at install" + device).c_str(), install, 1, false);

            Setup resize = install;
            resize.f16Failures = 0;
            resize.afterFrame = [](int frame) { if (frame == 0) g_mockConfig.dxvkF16ResetFailures = -1; };
            fallback(("refused at the resize" + device).c_str(), resize, 2, true);
        }
        {
            Setup lost;
            lost.ex = false;
            lost.request = hdrOn();
            lost.resizeAfter = -1;
            lost.afterFrame = [](int frame) {
                if (frame == 0)
                {
                    g_mockConfig.dxvkF16ResetFailures = -1;
                    g_mockConfig.presentResults = { D3DERR_DEVICELOST };
                    g_mockConfig.testCooperativeLevelResults = { D3DERR_DEVICENOTRESET };
                }
            };
            fallback("refused at a lost device (plain)", lost, 2, true);
            // and the same lost device with the Reset accepted: still scRGB, the colour space and metadata sent again
            lost.afterFrame = [](int frame) {
                if (frame == 0)
                {
                    g_mockConfig.presentResults = { D3DERR_DEVICELOST };
                    g_mockConfig.testCooperativeLevelResults = { D3DERR_DEVICENOTRESET };
                }
            };
            const Run r = runScenario("lost device, Reset accepted (plain)", lost);
            check(r.state.presenting == 1 && r.state.fallbacks == 0 && r.dxvk.setColorSpaceCalls == 2 && r.dxvk.colorSpace == kScRgb && r.state.frameBases == 2,
                  "scRGB after the lost device: colour space " + std::to_string(r.dxvk.setColorSpaceCalls) + " times, frame bases " + std::to_string(r.state.frameBases));
        }
        {
            Setup hung;
            hung.request = hdrOn();
            hung.resizeAfter = -1;
            hung.afterFrame = [](int frame) {
                if (frame == 0)
                {
                    g_mockConfig.dxvkF16ResetFailures = -1;
                    g_mockConfig.presentResults = { D3DERR_DEVICEHUNG };
                }
            };
            fallback("refused at a hung device (9Ex)", hung, 2, true);
            Setup mode = hung;
            mode.config = "[ClientImprovements]\n\td3d9ExKeepSwapChain=0\n";
            mode.afterFrame = [](int frame) {
                if (frame == 0)
                {
                    g_mockConfig.dxvkF16ResetFailures = -1;
                    g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                }
            };
            fallback("refused at a mode change (9Ex)", mode, 2, true);
        }

        // ---- full screen: SDR there, scRGB again windowed -------------------------------------------------------------------------------------------
        for (int ex = 1; ex >= 0; --ex)
        {
            Setup s;
            s.ex = ex != 0;
            s.request = hdrOn();
            s.resizeAfter = -1;
            s.frames = 4;
            std::vector<int> presenting;
            s.afterFrame = [&presenting](int frame) {
                Direct3d9Hdr::ReconHdrState st;
                readState(st);
                presenting.push_back(st.presenting);
                // (the mock's window functions are fakes: nothing on the screen changes; headless refuses full screen, so it is off for this switch)
                SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);
                if (frame == 0) g_api->setWindowedMode(false);
                if (frame == 1) g_api->setWindowedMode(true);
                SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
            };
            const std::string name = std::string("full screen and back") + (ex ? " (9Ex)" : " (plain)");
            const Run r = runScenario(name, s);
            g_scenario = name;
            check(presenting.size() == 4 && presenting[0] == 1 && presenting[1] == 0 && presenting[2] == 1 && presenting[3] == 1,
                  "presenting windowed, SDR in full screen, scRGB windowed again");
            check(r.state.convertPasses == 3, "no convert pass in full screen: " + std::to_string(r.state.convertPasses));
            check(r.dxvk.setColorSpaceCalls == 3 && r.dxvk.colorSpace == kScRgb, "scRGB, sRGB (full screen), scRGB: " + std::to_string(r.dxvk.setColorSpaceCalls));
            check(resetsWith(r.d3d, kF16) == 2 && resetsWith(r.d3d, r.gameFormat) >= 1, "the full screen Reset in the game's format");
            check(countWith(r.hdr, "full screen: SDR (HDR is windowed only)") == 1, "the full screen line:\n" + list(r.hdr));
        }
        // a run that starts in full screen: SDR there, scRGB (with highlights, the A16B16G16R16F frame base) once windowed -- no display change needed
        for (int ex = 1; ex >= 0; --ex)
        {
            Setup s;
            s.ex = ex != 0;
            s.request = hdrOn(1);
            s.resizeAfter = -1;
            s.frames = 3;
            s.startFullScreen = true;
            std::vector<int> presenting;
            s.afterFrame = [&presenting](int frame) {
                Direct3d9Hdr::ReconHdrState st;
                readState(st);
                presenting.push_back(st.presenting);
                SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);
                if (frame == 0) g_api->setWindowedMode(true);
                SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
            };
            const std::string name = std::string("starts in full screen") + (ex ? " (9Ex)" : " (plain)");
            const Run r = runScenario(name, s);
            g_scenario = name;
            check(presenting.size() == 3 && presenting[0] == 0 && presenting[1] == 1 && presenting[2] == 1, "SDR in full screen, scRGB once windowed");
            check(r.state.presenting == 1 && r.state.frameBaseFormat == static_cast<unsigned>(kF16) && r.dxvk.colorSpace == kScRgb,
                  "scRGB with the A16B16G16R16F frame base: format " + std::to_string(r.state.frameBaseFormat));
            check(r.state.convertPasses == 2 && countWith(r.hdr, "full screen: SDR (HDR is windowed only)") == 1,
                  "two passes (the windowed frames), the full screen line once:\n" + list(r.hdr));
        }

        // ---- the display changes while running ------------------------------------------------------------------------------------------------------
        {
            Setup s;
            s.request = hdrOn();
            s.resizeAfter = -1;
            s.frames = 7;
            std::vector<Direct3d9Hdr::ReconHdrState> states;
            s.afterFrame = [&states](int frame) {
                Direct3d9Hdr::ReconHdrState st;
                readState(st);
                states.push_back(st);
                const char *next = frame == 0 ? "off" : (frame == 2 ? "on,300,600" : (frame == 4 ? "on,250,600" : nullptr));
                if (next)
                {
                    SetEnvironmentVariableA("SWG_HDR_DISPLAY", next);
                    g_displayChanged();
                }
            };
            const Run r = runScenario("display changes", s);
            g_scenario = "display changes";
            check(states.size() == 7, "seven frames");
            if (states.size() == 7)
            {
                // frame 1's present reads "off": the route reset at frame 2's beginScene; frame 3's present reads "on": scRGB again at frame 4
                check(states[0].presenting == 1 && states[1].presenting == 1 && states[2].presenting == 0 && states[3].presenting == 0 && states[4].presenting == 1,
                      "scRGB, SDR from the next frame after the switch, scRGB again");
                check(states[4].paperWhite == 300.0f && states[4].peak == 600.0f, "the new numbers 300 / 600");
                check(states[6].paperWhite == 250.0f && states[6].routeResets == states[5].routeResets, "paper white 250: no Reset for new numbers");
                check(states[6].routeChanges == 2 && states[6].routeResets == 3, "two route changes (three route resets with the install's)");
            }
            check(r.dxvk.maxFrameAverageLightLevel == 250.0f, "the metadata sent again with paper white 250: " + std::to_string(r.dxvk.maxFrameAverageLightLevel));
            check(countWith(r.hdr, "display changed") == 3, "three display change lines:\n" + list(r.hdr));
            check(r.state.convertPasses == r.state.presents, "convert passes == presents");
        }

        // ---- highlights across route changes: scRGB -> SDR -> scRGB, and a run that starts SDR, end with the A16B16G16R16F frame base (and with
        // the scene target on, its float scene) -- the frame base's format follows the request, not the state before the route reset
        for (int variant = 0; variant < 3; ++variant)
        {
            const bool startOff = variant != 0, scene = variant == 2;
            Setup s;
            s.request = hdrOn(1);
            s.resizeAfter = -1;
            s.frames = 6;
            s.display = startOff ? "off" : "on,240,400";
            if (scene) s.config = "[ClientImprovements]\n\trenderScale=150\n";
            std::vector<Direct3d9Hdr::ReconHdrState> states;
            s.afterFrame = [&states, startOff](int frame) {
                Direct3d9Hdr::ReconHdrState st;
                readState(st);
                states.push_back(st);
                const char *next = startOff ? (frame == 0 ? "on,240,400" : nullptr) : (frame == 0 ? "off" : (frame == 2 ? "on,240,400" : nullptr));
                if (next)
                {
                    SetEnvironmentVariableA("SWG_HDR_DISPLAY", next);
                    g_displayChanged();
                }
            };
            const std::string name = std::string("highlights across route changes: ") +
                                     (startOff ? (scene ? "starts SDR, renderScale=150" : "starts SDR") : "scRGB, SDR, scRGB");
            const Run r = runScenario(name, s);
            g_scenario = name;
            check(states.size() == 6 && states[0].presenting == (startOff ? 0 : 1) && states[2].presenting == (startOff ? 1 : 0) && states[5].presenting == 1,
                  "the route follows the display");
            check(r.state.presenting == 1 && r.state.frameBaseFormat == static_cast<unsigned>(kF16) && r.state.highlights == 1,
                  "the frame base is A16B16G16R16F again: format " + std::to_string(r.state.frameBaseFormat));
            check(r.dxvk.colorSpace == kScRgb && r.dxvk.maxContentLightLevel == 400.0f, "scRGB, MaxCLL the peak: " + std::to_string(r.dxvk.maxContentLightLevel));
            if (scene)
                check(r.state.sceneFloat == 1 && countWith(r.log, "the scene colour in A16B16G16R16F for the HDR highlights") == 1,
                      "the scene target's scene colour asked in A16B16G16R16F at the route change");
            check(r.state.convertPasses == r.state.presents, "convert passes == presents");
        }

        // ---- screen shots read the frame base ---------------------------------------------------------------------------------------------------------
        for (int backBuffer = 0; backBuffer < 2; ++backBuffer)
            for (int highlights = 0; highlights < 2; ++highlights)
            {
                Setup s;
                s.request = hdrOn(highlights);
                s.frames = 2;
                if (backBuffer) s.config = "[ClientImprovements]\n[Direct3d9]\n\tscreenShotBackBuffer=1\n";
                const std::string base = g_work + "\\shot_" + std::to_string(backBuffer) + std::to_string(highlights);
                bool shot = false;
                s.afterFrame = [&shot, base](int frame) {
                    if (frame == 1) shot = g_api->screenShot(static_cast<GlScreenShotFormat>(0), 0, base.c_str());
                };
                const std::string name = std::string("screen shot") + (backBuffer ? " (back buffer branch)" : " (front buffer branch)") +
                                         (highlights ? " with highlights" : "");
                DeleteFileA((base + ".tga").c_str());
                const Run r = runScenario(name, s);
                g_scenario = name;
                WIN32_FILE_ATTRIBUTE_DATA a = {};
                const bool written = GetFileAttributesExA((base + ".tga").c_str(), GetFileExInfoStandard, &a) != 0;
                check(shot && written && a.nFileSizeLow == 18u + 800u * 600u * 4u, "the shot written (800 x 600, 32 bit TGA): " + std::to_string(a.nFileSizeLow));
                check(countWith(r.d3d, "GetFrontBufferData") == 0 && r.state.screenShots == 1, "read from the frame base, not the screen");
                const int at = firstIndex(r.d3d, "### hdr-begin screen shot");
                check(at >= 0 && at + 1 < static_cast<int>(r.d3d.size()), "the shot's calls are the HDR code's");
                int reads = 0;
                for (int i = at + 1; at >= 0 && i < static_cast<int>(r.d3d.size()) && r.d3d[i] != "### hdr-end"; ++i)
                    reads += r.d3d[i].find("GetRenderTargetData") != std::string::npos ? 1 : 0;
                check(reads == 1, "one GetRenderTargetData of the frame base");
                if (highlights)
                    check(firstIndex(r.d3d, "CreateRenderTarget(800,600,21") > at, "highlights: through an A8R8G8B8 copy");
            }

        // ---- highlights with the scene target on ------------------------------------------------------------------------------------------------------
        {
            const char *configs[] = { "[ClientImprovements]\n\trenderScale=150\n", "[ClientImprovements]\n\tmsaa=4\n" };
            for (const char *c : configs)
            {
                Setup s;
                s.config = c;
                s.request = hdrOn(1);
                const std::string name = std::string("highlights with ") + (c[22] == 'r' ? "renderScale=150" : "msaa=4");
                const Run r = runScenario(name, s);
                g_scenario = name;
                check(r.state.sceneFloat == 1 && r.state.frameBaseFormat == static_cast<unsigned>(kF16) && r.state.convertPasses == 4,
                      "the scene colour asked in A16B16G16R16F, the float frame base, four passes");
                check(countWith(r.log, "the scene colour in A16B16G16R16F for the HDR highlights") == 1, "the scene target's line");
            }
        }

        // ---- highlights with SMAA and the soft shadows ---------------------------------------------------------------------------------------------------
        // smaa and shadowSoftness refused on the mock's own caps (ps_2_0): the scene target, on only for them, goes off -- the HDR route is chosen after the
        // refusals (Direct3d9Device.cpp), so the float scene never keeps the target on by itself (only a target on for its own keys)
        {
            Setup s;
            s.config = "[ClientImprovements]\n\tsmaa=1\n\tshadowSoftness=2\n";
            s.request = hdrOn(1);
            s.stateCheck = true;
            const std::string name = "highlights with smaa=1 shadowSoftness=2, both refused (ps_2_0)";
            const Run r = runScenario(name, s);
            g_scenario = name;
            check(r.state.sceneFloat == 0 && countWith(r.log, "the scene colour in A16B16G16R16F") == 0, "no float scene asked: the scene target is off");
            check(countWith(r.log, "smaa: not available") == 1 && countWith(r.log, "scene target off") == 1, "SMAA not available, the scene target off (logged once)");
            check(r.state.frameBaseFormat == static_cast<unsigned>(kF16) && r.state.convertPasses == 4 && r.mismatches == 0,
                  "the float frame base, four passes, the caches hold: " + r.firstMismatch);
        }
        // smaa on ps_3_0, at 100 % and 150 %: the float scene (Full mode), SMAA into the scene-size texture (at 100 % too: the float scene is not in the back
        // buffer's format), then the copy / filter; the caches hold after every present; the target's lines under the keys that make it
        for (int scaled = 0; scaled < 2; ++scaled)
        {
            Setup s;
            s.config = scaled ? "[ClientImprovements]\n\tsmaa=1\n\trenderScale=150\n" : "[ClientImprovements]\n\tsmaa=1\n";
            s.request = hdrOn(1);
            s.stateCheck = true;
            s.shaderModel3 = true;
            const std::string name = scaled ? "highlights with smaa=1 renderScale=150 (ps_3_0)" : "highlights with smaa=1 (ps_3_0)";
            const Run r = runScenario(name, s);
            g_scenario = name;
            check(r.state.sceneFloat == 1 && countWith(r.log, "the scene colour in A16B16G16R16F for the HDR highlights") == 1, "the float scene asked");
            check(r.smaa.state == SmaaStatisticsApi::S_on && r.smaa.runs >= 4 && r.smaa.failures == 0 && r.smaa.intoScratch == r.smaa.runs &&
                      r.smaa.intoDestination == 0 && r.smaa.liteMode == 0,
                  "SMAA ran in every frame into the scene-size texture (Full mode): runs " + std::to_string(r.smaa.runs) + ", into scratch " +
                      std::to_string(r.smaa.intoScratch) + ", failures " + std::to_string(r.smaa.failures) + " " + r.smaa.reason);
            check(r.smaa.formatChecks >= 1, "the scene's float format checked by SMAA");
            check(countWith(r.log, scaled ? "renderScale + smaa + hdr: scene target" : "smaa + hdr: scene target") >= 1,
                  "the scene target's lines name the keys that make it (smaa, hdr)");
            check(countWith(r.log, "; float scene A16B16G16R16F (hdrHighlights)") >= 1 && countWith(r.log, "float scene A16B16G16R16F (test)") == 0,
                  "the create line names the float scene as the highlights' (not a test switch's)");
            check(countWith(r.log, scaled ? "(150 %), before the scale filter)" : "into a scene-size texture, then copied") == 1, "SMAA's line says where it writes");
            check(r.state.frameBaseFormat == static_cast<unsigned>(kF16) && r.state.convertPasses == 4 && r.mismatches == 0,
                  "the float frame base, four passes, the caches hold: " + r.firstMismatch);
        }
    }
}

int main(int argc, char **argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    for (int i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--recon") && i + 1 < argc) g_recon = argv[++i];
        else if (!strcmp(argv[i], "--fake-dxvk") && i + 1 < argc) g_fake = argv[++i];
        else if (!strcmp(argv[i], "--work") && i + 1 < argc) g_work = argv[++i];
        else if (!strcmp(argv[i], "--dump")) g_dump = true;
    }
    if (g_recon.empty() || g_fake.empty() || g_work.empty())
    {
        std::printf("usage: dxv_hdr23_mock_test --recon <recon_s207_r.dll> --fake-dxvk <fake_dxvk_d3d9.dll> --work <dir> [--dump]\n");
        return 2;
    }
    char full[MAX_PATH];
    if (_fullpath(full, g_recon.c_str(), MAX_PATH)) g_recon = full;
    if (_fullpath(full, g_fake.c_str(), MAX_PATH)) g_fake = full;
    if (_fullpath(full, g_work.c_str(), MAX_PATH)) g_work = full;
    makeDirectories(g_work);
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "DxvHdr23MockTestWindow";
    RegisterClassA(&wc);
    g_window = CreateWindowExA(WS_EX_NOACTIVATE, wc.lpszClassName, "dxv_hdr23_mock_test", WS_OVERLAPPEDWINDOW, 0, 0, 656, 519, nullptr, nullptr, wc.hInstance, nullptr);   // never shown
    if (!g_window) { std::printf("FAIL: cannot create the window\n"); return 1; }
    DllExportServices::setFatalHandler(testFatal);
    DllExportServices::setEngineHooks(&g_hooks);
    DllExportServices::setTraceSink(traceSink);
    runAll();
    DestroyWindow(g_window);
    std::printf("dxv_hdr23_mock_test: %d checks, %d failures -> %s\n", g_checks, g_failures, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
