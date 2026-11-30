// dxv_hd_mock_test.cpp -- recon_s207_r.dll's HDR code on the tracing Direct3D 9 / 9Ex mock of tests/graphics.  To the plugin the mock is
// the system's Direct3D 9 (its Direct3DCreate9(Ex) imports are patched to the mock), where HDR is not available.
//
// Every scenario loads the plugin, patches its d3d9 / ddraw imports to the mock and its window imports to fakes (no window of this test is shown or
// moved), sets the HDR request through the test hook Recon_TestHdrRequest (or not), installs, draws three frames, resizes once, removes, and compares:
//   * the Direct3D call trace with the request on equals the trace with it off, line for line (the plain device and the 9Ex device, a fallback from
//     renderer=vulkan, numbers in the request);
//   * the plugin's log lines are equal too (the shader cache's counts left out: the user-wide cache, which parallel tests write), except the "hdr:"
//     lines: with the request on exactly one "unavailable" line and one summary line;
//   * Recon_GetHdrState: route unavailable, not DXVK, no interface asked, 0 calls by the HDR code;
//   * [ClientImprovements] enabled=0: the request is ignored, no "hdr:" line, the trace of enabled=0 without it;
//   * the request from the keys (no hook; the settings module -> Hdr::setRequest at install): hdr absent / hdr=0 / enabled=0 give no request
//     and no hdr line of any hdr key; hdr=1 with hdrPaperWhite / hdrPeak / hdrHighlights gives the request with those numbers (clamped as read), the
//     settings' "hdr: on" line, the "unavailable" and summary lines, and the Direct3D trace of hdr absent (plain and 9Ex devices).
//
//   dxv_hd_mock_test --recon <recon_s207_r.dll> [--dump]
#include "mock_d3d9.h"

#include "../../../src/shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT
#include "ConfigFile.h"
#include "Direct3d9GraphicsData.h"
#include "DllExport.h"
#include "GraphicsApi.h"
#include "EngineObjectLayout.h"
#include "HdrDisplay.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
#include <string>
#include <vector>

namespace
{
    const Gl_api *g_api = nullptr;
    HWND g_window = nullptr;

    // the engine's StaticIndexBuffer, which the plugin constructs through the exe's exported constructor for its quad index buffer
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

    // window imports -> fakes (the plugin never moves or shows the test's window)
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

    std::string g_recon;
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

    struct Request { bool set = false; int on = 0, paperWhite = 0, peak = 0, highlights = 0; };
    struct Run
    {
        bool installed = false;
        std::string fatal;
        bool crashed = false;
        std::vector<std::string> d3d;        // the Direct3D call trace
        std::vector<std::string> log;        // the plugin's log lines without "hdr:"
        std::vector<std::string> hdr;        // the "hdr:" lines
        Direct3d9Hdr::ReconHdrState state = {};
        bool stateRead = false;
    };

    // The shader cache's lines ("shaderCache: on, <dir> (N entries, X MB)", the summary's program counts) name the user-wide cache in %LOCALAPPDATA%, which
    // the tests running beside this one write to: its counts are not this test's subject and differ between two scenarios of one run.  Every digit of a
    // "shaderCache:" line becomes '#' before the logs are compared; every other line (the hdr lines, the settings' key lines) is compared exactly.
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
                if (!inNumber)
                    out += '#';
                inNumber = true;
                continue;
            }
            inNumber = false;
            out += c;
        }
        return out;
    }

    Run runScenario(const char *name, const std::string &config, bool exAvailable, const Request &request)
    {
        Run r;
        g_scenario = name;
        g_mockConfig.resetToDefaults();
        g_mockConfig.exAvailable = exAvailable;
        MockTrace::clear();
        g_lastFatal[0] = 0;
        ConfigFile configFile;
        configFile.loadString(config, ".");
        DllExportServices::setConfig(&configFile);
        HMODULE dll = LoadLibraryA(g_recon.c_str());
        if (!dll) { check(false, "LoadLibrary " + g_recon); return r; }
        mockPatchImports(dll);
        patchWindowImports(dll);
        g_api = reinterpret_cast<GetApiFunction>(GetProcAddress(dll, "GetApi"))();
        const TestHdrRequestFunction testRequest = reinterpret_cast<TestHdrRequestFunction>(GetProcAddress(dll, "Recon_TestHdrRequest"));
        const GetHdrStateFunction getState = reinterpret_cast<GetHdrStateFunction>(GetProcAddress(dll, "Recon_GetHdrState"));
        check(testRequest && getState, "the exports Recon_TestHdrRequest / Recon_GetHdrState");
        if (request.set && testRequest) testRequest(request.on, request.paperWhite, request.peak, request.highlights);
        Gl_install install = {};
        install.window = g_window; install.width = 640; install.height = 480;
        install.colorBufferBitDepth = -1; install.alphaBufferBitDepth = -1; install.zBufferBitDepth = -1; install.stencilBufferBitDepth = -1;
        install.windowed = true; install.engineOwnsWindow = true; install.windowX = 0x7fffffff; install.windowY = 0x7fffffff;
        install.windowedModeChanged = [](bool) {};
        const std::function<void()> body = [&]() {
            r.installed = g_api->install(&install);
            if (!r.installed) return;
            if (getState)
            {
                r.state.size = sizeof r.state;
                r.stateRead = getState(&r.state) == 1;
            }
            for (int frame = 0; frame < 3; ++frame)
            {
                g_api->update(0.016f);
                g_api->beginScene();
                g_api->clearViewport(true, 0xff102040u, true, 1.0f, true, 0);
                g_api->endScene();
                g_api->present();
                if (frame == 1) g_api->resize(800, 600);
            }
        };
        const int code = protectedCallImpl(&body);
        if (code == 1) r.fatal = g_lastFatal;
        if (code == 2) r.crashed = true;
        if (code == 0 && r.installed)
        {
            const std::function<void()> remove = [&]() { g_api->remove(); };
            if (protectedCallImpl(&remove) != 0) r.crashed = true;
        }
        for (const std::string &l : MockTrace::lines())
        {
            if (l.compare(0, 4, "svc[") != 0) r.d3d.push_back(l);
            else if (l.find("[ClientImprovements] hdr:") != std::string::npos) r.hdr.push_back(l);
            else r.log.push_back(withoutCacheCounts(l));
        }
        if (g_dump)
        {
            std::printf("---- %s (%u lines)\n", name, static_cast<unsigned>(MockTrace::lines().size()));
            for (const std::string &l : MockTrace::lines()) std::printf("%s\n", l.c_str());
        }
        check(!r.crashed, "no crash");
        check(r.fatal.empty(), "no Fatal: " + r.fatal);
        check(r.installed, "installed");
        FreeLibrary(dll);
        g_api = nullptr;
        DllExportServices::setConfig(nullptr);
        return r;
    }

    // the first difference of two traces ("" when equal)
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

    // request off against request on in the same setting
    void pair(const char *name, const std::string &config, bool exAvailable, const Request &on, bool expectFallback)
    {
        const std::string offName = std::string(name) + " (request off)";
        const Run off = runScenario(offName.c_str(), config, exAvailable, Request());
        g_scenario = offName;
        check(!off.d3d.empty(), "a Direct3D trace");
        check(off.hdr.empty(), "no hdr line with the request off");
        check(off.stateRead && off.state.requested == 0 && off.state.route == 0 && off.state.d3dCalls == 0 && off.state.choices == 0, "state: off, no choice");

        const std::string onName = std::string(name) + " (request on)";
        const Run r = runScenario(onName.c_str(), config, exAvailable, on);
        g_scenario = onName;
        const std::string d3dDiff = firstDifference(off.d3d, r.d3d);
        check(d3dDiff.empty(), "the Direct3D trace equals the request off's: " + d3dDiff);
        const std::string logDiff = firstDifference(off.log, r.log);
        check(logDiff.empty(), "the log without the hdr lines equals the request off's: " + logDiff);
        check(countWith(r.hdr, "hdr: Direct3D 9 has no HDR output (renderer=vulkan has): SDR, nothing changed") == 1, "one unavailable line");
        check(countWith(r.hdr, "hdr: summary: unavailable, 0 Direct3D call(s) made by hdr") == 1, "one summary line");
        check(countWith(r.hdr, "the test hook Recon_TestHdrRequest") == 1, "the test hook named");
        check(r.hdr.size() == 3, "three hdr lines (test hook, unavailable, summary): " + std::to_string(r.hdr.size()));
        check(countWith(r.hdr, "fell back from Vulkan") == (expectFallback ? 1 : 0), expectFallback ? "the fallback's reason in the line" : "no fallback named");
        check(r.stateRead && r.state.requested == 1 && r.state.route == static_cast<int>(Direct3d9Hdr::Route::Unavailable) && r.state.dxvk == 0,
              "state: requested, unavailable, not DXVK");
        check(r.state.extInterface == -1 && r.state.extSwapchain == -1 && r.state.scRgbSupported == -1 && r.state.d3dCalls == 0 && r.state.choices == 1,
              "state: nothing asked, no call, one choice");
        check(r.state.displayValid == 0 && r.state.paperWhite == 0.0f && r.state.backBufferFormat == 0, "state: no display read, no numbers, the game's format");
        check(std::string(r.state.why).find("Direct3D 9 has no HDR output") == 0, std::string("state why: ") + r.state.why);
        for (const std::string &l : r.hdr) std::printf("  %s\n", l.c_str());
    }

    int countKeyLines(const std::vector<std::string> &lines, const char *prefix)
    {
        return countWith(lines, (std::string("[ClientImprovements] ") + prefix).c_str());
    }

    // the request from the configuration's keys (the settings module -> Hdr::setRequest), no test hook
    void keys()
    {
        const char *const subKeys = "\thdrPaperWhite=250\n\thdrPeak=600\n\thdrHighlights=1\n";
        for (int ex = 1; ex >= 0; --ex)
        {
            const std::string section = ex ? "[ClientImprovements]\n" : "[ClientImprovements]\n\td3d9Ex=0\n";
            const std::string device = ex ? " (9Ex)" : " (plain)";
            const Run absent = runScenario(("keys: hdr absent" + device).c_str(), section, ex != 0, Request());
            g_scenario = "keys: hdr absent" + device;
            check(!absent.d3d.empty(), "a Direct3D trace");
            check(absent.hdr.empty() && countKeyLines(absent.log, "hdr") == 0, "no hdr line of any hdr key");
            check(absent.stateRead && absent.state.requested == 0 && absent.state.choices == 0 && absent.state.requestPaperWhite == 0 &&
                  absent.state.requestPeak == 0, "state: no request, no choice");

            const Run zero = runScenario(("keys: hdr=0 with its sub-keys" + device).c_str(), section + "\thdr=0\n" + subKeys, ex != 0, Request());
            g_scenario = "keys: hdr=0 with its sub-keys" + device;
            check(firstDifference(absent.d3d, zero.d3d).empty(), "the Direct3D trace equals hdr absent's: " + firstDifference(absent.d3d, zero.d3d));
            check(firstDifference(absent.log, zero.log).empty() && zero.hdr.empty(), "the log equals hdr absent's, no hdr line: " + firstDifference(absent.log, zero.log));
            check(zero.stateRead && zero.state.requested == 0 && zero.state.choices == 0, "state: no request, no choice");

            const Run on = runScenario(("keys: hdr=1 with the numbers" + device).c_str(), section + "\thdr=1\n" + subKeys, ex != 0, Request());
            g_scenario = "keys: hdr=1 with the numbers" + device;
            check(firstDifference(absent.d3d, on.d3d).empty(), "the Direct3D trace equals hdr absent's: " + firstDifference(absent.d3d, on.d3d));
            check(firstDifference(absent.log, on.log).empty(), "the log without the hdr lines equals hdr absent's: " + firstDifference(absent.log, on.log));
            check(countWith(on.hdr, "hdr: on (an HDR swapchain where the monitor is in HDR mode); paper white 250 nits, highlights on, peak 600 nits") == 1,
                  "the settings module's hdr line with the numbers");
            check(countWith(on.hdr, "hdr: Direct3D 9 has no HDR output (renderer=vulkan has): SDR, nothing changed") == 1, "one unavailable line");
            check(countWith(on.hdr, "hdr: summary: unavailable, 0 Direct3D call(s) made by hdr") == 1, "one summary line");
            check(countWith(on.hdr, "Recon_TestHdrRequest") == 0, "the test hook not named");
            check(on.hdr.size() == 3, "three hdr lines (the keys, unavailable, summary): " + std::to_string(on.hdr.size()));
            check(on.stateRead && on.state.requested == 1 && on.state.route == static_cast<int>(Direct3d9Hdr::Route::Unavailable) && on.state.dxvk == 0 &&
                  on.state.d3dCalls == 0 && on.state.choices == 1, "state: requested, unavailable, no call, one choice");
            check(on.state.requestPaperWhite == 250 && on.state.requestPeak == 600 && on.state.highlights == 1,
                  "state: the request's numbers 250 / 600 / highlights: " + std::to_string(on.state.requestPaperWhite) + " / " +
                  std::to_string(on.state.requestPeak) + " / " + std::to_string(on.state.highlights));
            for (const std::string &l : on.hdr) std::printf("  %s\n", l.c_str());
        }

        // the numbers clamped by the settings module reach the request as clamped
        {
            const Run r = runScenario("keys: hdr=1, numbers clamped", "[ClientImprovements]\n\thdr=1\n\thdrPaperWhite=50\n\thdrPeak=20000\n", true, Request());
            g_scenario = "keys: hdr=1, numbers clamped";
            check(r.stateRead && r.state.requested == 1 && r.state.requestPaperWhite == 80 && r.state.requestPeak == 10000 && r.state.highlights == 0,
                  "state: 80 / 10000 / highlights off: " + std::to_string(r.state.requestPaperWhite) + " / " + std::to_string(r.state.requestPeak));
            check(countKeyLines(r.log, "hdrPaperWhite: 50 clamped to 80") == 1 && countKeyLines(r.log, "hdrPeak: 20000 clamped to 10000") == 1, "the clamp lines");
        }

        // enabled=0 with hdr=1 and its keys: nothing read, so no request; the trace of enabled=0 alone
        {
            const Run plain = runScenario("keys: enabled=0", "[ClientImprovements]\n\tenabled=0\n", true, Request());
            const Run r = runScenario("keys: enabled=0 with hdr=1", std::string("[ClientImprovements]\n\tenabled=0\n\thdr=1\n") + subKeys, true, Request());
            g_scenario = "keys: enabled=0 with hdr=1";
            check(firstDifference(plain.d3d, r.d3d).empty(), "the Direct3D trace equals enabled=0's: " + firstDifference(plain.d3d, r.d3d));
            check(firstDifference(plain.log, r.log).empty(), "the log equals enabled=0's: " + firstDifference(plain.log, r.log));
            check(r.hdr.empty() && countKeyLines(r.log, "hdr") == 0, "no hdr line of any hdr key");
            check(r.stateRead && r.state.requested == 0 && r.state.choices == 0 && r.state.requestPaperWhite == 0, "state: no request, no choice");
        }
    }

    void runAll()
    {
        Request on;
        on.set = true;
        on.on = 1;
        pair("plain Direct3D 9", "[ClientImprovements]\n\td3d9Ex=0\n", false, on, false);
        pair("Direct3D 9Ex", "[ClientImprovements]\n", true, on, false);
        Request numbers = on;
        numbers.paperWhite = 300;
        numbers.peak = 1000;
        numbers.highlights = 1;
        pair("numbers in the request", "[ClientImprovements]\n", true, numbers, false);

        // renderer=vulkan asked for, DXVK's library missing: the fallback to Direct3D 9 (the mock) is named
        char missing[MAX_PATH + 64];
        GetModuleFileNameA(nullptr, missing, MAX_PATH);
        std::strcat(missing, ".no-such-dxvk\\d3d9.dll");
        SetEnvironmentVariableA("SWG_DXVK_DLL", missing);
        SetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", "vulkan");
        pair("fallback from renderer=vulkan", "[ClientImprovements]\n", true, on, true);
        SetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", nullptr);
        SetEnvironmentVariableA("SWG_DXVK_DLL", nullptr);

        // enabled=0: the original's path; the test hook's request is ignored as well
        {
            const Run off = runScenario("enabled=0 (request off)", "[ClientImprovements]\n\tenabled=0\n", true, Request());
            const Run r = runScenario("enabled=0 (request on)", "[ClientImprovements]\n\tenabled=0\n", true, on);
            g_scenario = "enabled=0";
            const std::string d3dDiff = firstDifference(off.d3d, r.d3d);
            check(d3dDiff.empty(), "the Direct3D trace equals the request off's: " + d3dDiff);
            check(firstDifference(off.log, r.log).empty(), "the log equals the request off's");
            check(r.hdr.empty() && off.hdr.empty(), "no hdr line");
            check(r.stateRead && r.state.requested == 0 && r.state.choices == 0, "state: nothing requested, no choice");
        }

        // The keys of [ClientImprovements], no test hook: the plugin's settings module (Direct3d9SceneSettings) reads them at install and installDevice hands
        // hdrRequest(...) to Hdr::setRequest before the device is made.  hdr absent / hdr=0 / enabled=0: off, no hdr line, no choice; hdr=1: on with the
        // numbers as read (and clamped), the settings' "hdr: on" line + the "unavailable" line + the summary, and the Direct3D trace of hdr absent.
        keys();

        // the request off explicitly (on = 0 through the hook): as without the hook
        {
            Request zero;
            zero.set = true;
            const Run off = runScenario("hook with on=0 (no hook)", "[ClientImprovements]\n", true, Request());
            const Run r = runScenario("hook with on=0", "[ClientImprovements]\n", true, zero);
            g_scenario = "hook with on=0";
            check(firstDifference(off.d3d, r.d3d).empty() && firstDifference(off.log, r.log).empty(), "trace and log equal");
            check(r.hdr.empty(), "no hdr line");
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
        else if (!strcmp(argv[i], "--dump")) g_dump = true;
    }
    if (g_recon.empty()) { std::printf("usage: dxv_hd_mock_test --recon <recon_s207_r.dll> [--dump]\n"); return 2; }
    char full[MAX_PATH];
    if (_fullpath(full, g_recon.c_str(), MAX_PATH)) g_recon = full;
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
    SetEnvironmentVariableA("SWG_RECON_PLUGIN_RENDERER", nullptr);   // the plugin host's default: the system's Direct3D 9 (here: the mock)
    SetEnvironmentVariableA("SWG_HDR_DISPLAY", nullptr);
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "DxvHdMockTestWindow";
    RegisterClassA(&wc);
    g_window = CreateWindowExA(WS_EX_NOACTIVATE, wc.lpszClassName, "dxv_hd_mock_test", WS_OVERLAPPEDWINDOW, 0, 0, 656, 519, nullptr, nullptr, wc.hInstance, nullptr);   // never shown
    if (!g_window) { std::printf("FAIL: cannot create the window\n"); return 1; }
    DllExportServices::setFatalHandler(testFatal);
    DllExportServices::setEngineHooks(&g_hooks);
    DllExportServices::setTraceSink(traceSink);
    runAll();
    DestroyWindow(g_window);
    std::printf("dxv_hd_mock_test: %d checks, %d failures -> %s\n", g_checks, g_failures, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
