// w31_03_d3d9ex_mock_test.cpp -- the Direct3D 9Ex path of recon_s207_r.dll against the tracing Direct3D 9Ex
// mock of tests/graphics (MockConfig::exAvailable: an IDirect3D9Ex / IDirect3DDevice9Ex that keeps the 9Ex rules -- no D3DPOOL_MANAGED, no lock of a
// D3DPOOL_DEFAULT texture, no lockable back buffer and no rectangles with D3DSWAPEFFECT_FLIPEX, a display mode exactly for full screen).
//
// Every scenario loads the plugin, patches its d3d9 / ddraw imports to the mock and its window imports (SetWindowPos, SetWindowLongA, RedrawWindow,
// GetForegroundWindow) to fakes, so no window of this test is ever shown or moved, installs, runs a script and checks the Direct3D call trace, the
// device lost / restored callbacks, Fatal, the contents of textures and buffers and what Recon_GetDeviceInfo says.  The v1.0 behaviour the 9Ex path
// removes is checked on the plain path too ([ClientImprovements] d3d9Ex=0): the Fatal "Reset failed in setWindowedMode 2152 2152".
//
// The w32_02_* scenarios run as ctest w32_02_d3d9ex_mock_test, the w33_02_* ones ([ClientImprovements] maxFrameLatency) as ctest w33_02_d3d9ex_mock_test and
// the w34_05_* ones ([ClientImprovements] d3d9ExRetryCreate, the screen shot copy freed) as ctest w34_05_d3d9ex_mock_test.
//
//   w31_03_d3d9ex_mock_test --recon <recon_s207_r.dll> [--only <scenario>] [--dump]
#include "mock_d3d9.h"

#include "../../src/shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT
#include "ConfigFile.h"
#include "Direct3d9GraphicsData.h"
#include "Direct3d9LatencyProbe.h"   // ReconFrameLatencyStatistics (Recon_GetFrameLatencyStatistics)
#include "DllExport.h"
#include "GraphicsApi.h"
#include "EngineObjectLayout.h"   // the engine object fields the plugin reads, per architecture

#include <cstdarg>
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

    // ------------------------------------------------------------------------------------------------ engine object images (Direct3d9Engine.h)
    template <size_t N> struct Image
    {
        alignas(8) unsigned char bytes[N];
        Image() { memset(bytes, 0, N); }
        template <class T> T &at(size_t offset) { return *reinterpret_cast<T *>(bytes + offset); }
        void *ptr() { return bytes; }
    };
    struct TextureImage : Image<0x40>
    {
        TextureImage(bool renderTarget, int width, int height, int levels, bool cube = false)
        {
            at<char>(EngineObjectLayout::Texture::renderTarget) = renderTarget ? 1 : 0; at<char>(EngineObjectLayout::Texture::cube) = cube ? 1 : 0; at<int>(EngineObjectLayout::Texture::width) = width; at<int>(EngineObjectLayout::Texture::height) = height; at<int>(EngineObjectLayout::Texture::mipmapLevelCount) = levels;
        }
        TextureGraphicsData *&data() { return at<TextureGraphicsData *>(EngineObjectLayout::Texture::graphicsData); }
        IDirect3DBaseTexture9 *d3d() { return *reinterpret_cast<IDirect3DBaseTexture9 **>(reinterpret_cast<char *>(data()) + SWG_ENGINE_OFFSET(8, 0x10)); }
    };
    struct LockDataImage : Image<SWG_ENGINE_OFFSET(0x2c, 0x38)>
    {
        LockDataImage(int format, int face, int level, int x, int y, int width, int height, bool readOnly)
        {
            at<int>(0) = format; at<int>(4) = face; at<int>(8) = level; at<int>(0xc) = x; at<int>(0x10) = y; at<int>(0x14) = width; at<int>(0x18) = height;
            at<char>(0x1d) = readOnly ? 1 : 0;
        }
        int pitch() { return at<int>(0x20); }
        unsigned char *bits() { return at<unsigned char *>(SWG_ENGINE_OFFSET(0x24, 0x28)); }
    };
    struct VertexBufferImage : Image<0x40>
    {
        VertexBufferImage(uint32_t format, int vertices) { at<uint32_t>(EngineObjectLayout::VertexBuffer::format) = format; at<int>(EngineObjectLayout::StaticVertexBuffer::numberOfVertices) = vertices; }
    };
    // the HardwareIndexBuffer part {vtable, type} is a base class, so the members follow it where the engine's do on x64 as well
    // (EngineObjectLayout::StaticIndexBuffer: count +8 / +0x10, graphics data +0xc / +0x18, ...); on x86 the layout is the one before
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
        StaticIndexBufferGraphicsData *data() { return m_graphicsData; }
        IDirect3DIndexBuffer9 *d3d() { return *reinterpret_cast<IDirect3DIndexBuffer9 **>(reinterpret_cast<char *>(m_graphicsData) + SWG_ENGINE_OFFSET(8, 0x10)); }
    private:
        int m_count;
        StaticIndexBufferGraphicsData *m_graphicsData = nullptr;
        void *m_locked = nullptr;
        bool m_flag = false;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(StaticIndexBufferImage) == 0x18, "StaticIndexBuffer is 0x18 bytes");
    StaticIndexBufferImage *newIndexBuffer(int count) { return new (malloc(sizeof(StaticIndexBufferImage))) StaticIndexBufferImage(count); }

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

    // ------------------------------------------------------------------------------------------------ window imports -> fakes
    BOOL WINAPI fakeSetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
    LONG WINAPI fakeSetWindowLongA(HWND, int, LONG) { return 0; }
    BOOL WINAPI fakeRedrawWindow(HWND, const RECT *, HRGN, UINT) { return TRUE; }
    HWND WINAPI fakeGetForegroundWindow() { return g_window; }
    BOOL g_fakeWindowVisible = TRUE;                                     // a scenario may hide the window (runScenario starts with TRUE)
    BOOL WINAPI fakeIsWindowVisible(HWND) { return g_fakeWindowVisible; }   // the plugin keeps the presented frame only for a window the player sees
    int patchImports(HMODULE module)
    {
        unsigned char *base = reinterpret_cast<unsigned char *>(module);
        const IMAGE_DOS_HEADER *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const IMAGE_NT_HEADERS *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        int patched = 0;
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
                ++patched;
            }
        }
        return patched;
    }

    // ------------------------------------------------------------------------------------------------ fatal -> exception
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

    // ------------------------------------------------------------------------------------------------ scenario frame
    std::string g_recon;
    bool g_dump = false;
    int g_checks = 0, g_failures = 0;
    std::string g_scenario;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (ok) return;
        ++g_failures;
        printf("FAIL: %s: %s\n", g_scenario.c_str(), what.c_str());
    }

    int g_lost = 0, g_restored = 0;
    std::vector<int> g_windowedChanges;

    struct Env
    {
        HMODULE dll = nullptr;
        Gl_install install = {};
        bool installed = false;
        std::string fatal;           // the Fatal text of the script ("" = none)
        bool crashed = false;
        int deviceFlags = -1;
        std::string deviceText;
    };

    int countLines(const std::string &needle)
    {
        int n = 0;
        for (const std::string &l : MockTrace::lines()) if (l.find(needle) != std::string::npos) ++n;
        return n;
    }
    int countLinesWithBoth(const std::string &a, const std::string &b)
    {
        int n = 0;
        for (const std::string &l : MockTrace::lines()) if (l.find(a) != std::string::npos && l.find(b) != std::string::npos) ++n;
        return n;
    }

    void frame()
    {
        g_api->update(0.016f);
        g_api->beginScene();
        g_api->clearViewport(true, 0xff102040u, true, 1.0f, true, 0);
        g_api->endScene();
    }

    typedef int (__cdecl *DeviceInfoFunction)(char *, int);
    typedef void (__cdecl *TestSetTextureFunction)(int, const void *);
    TestSetTextureFunction g_testSetTexture = nullptr;              // Recon_TestSetTexture: a stage binds a texture as the shader code does

    // runs one scenario: config text, mock setup, script (after install); returns the environment for the checks
    Env runScenario(const char *name, const std::string &config, const std::function<void(MockConfig &)> &mock, const std::function<void(Env &)> &script, bool windowed = true)
    {
        Env e;
        g_scenario = name;
        g_fakeWindowVisible = TRUE;
        g_mockConfig.resetToDefaults();
        g_mockConfig.exAvailable = true;
        if (mock) mock(g_mockConfig);
        MockTrace::clear();
        g_lost = g_restored = 0;
        g_windowedChanges.clear();
        g_lastFatal[0] = 0;
        ConfigFile configFile;
        configFile.loadString(config.empty() ? std::string("[ClientImprovements]\n") : config, ".");
        DllExportServices::setConfig(&configFile);
        e.dll = LoadLibraryA(g_recon.c_str());
        if (!e.dll) { check(false, "LoadLibrary " + g_recon); return e; }
        mockPatchImports(e.dll);
        patchImports(e.dll);
        g_api = reinterpret_cast<GetApiFunction>(GetProcAddress(e.dll, "GetApi"))();
        DeviceInfoFunction info = reinterpret_cast<DeviceInfoFunction>(GetProcAddress(e.dll, "Recon_GetDeviceInfo"));
        g_testSetTexture = reinterpret_cast<TestSetTextureFunction>(GetProcAddress(e.dll, "Recon_TestSetTexture"));
        e.install.window = g_window; e.install.width = 640; e.install.height = 480;
        e.install.colorBufferBitDepth = -1; e.install.alphaBufferBitDepth = -1; e.install.zBufferBitDepth = -1; e.install.stencilBufferBitDepth = -1;
        e.install.windowed = windowed; e.install.engineOwnsWindow = true; e.install.windowX = 0x7fffffff; e.install.windowY = 0x7fffffff;
        e.install.windowedModeChanged = [](bool w) { g_windowedChanges.push_back(w ? 1 : 0); MockTrace::add(std::string("host: windowedModeChanged(") + (w ? "1" : "0") + ")"); };
        const std::function<void()> body = [&]() {
            e.installed = g_api->install(&e.install);
            if (!e.installed) return;
            if (info)
            {
                char text[256] = "";
                e.deviceFlags = info(text, sizeof(text));
                e.deviceText = text;
            }
            g_api->addDeviceLostCallback([]() { ++g_lost; });
            g_api->addDeviceRestoredCallback([]() { ++g_restored; });
            script(e);
        };
        const int code = protectedCallImpl(&body);
        if (code == 1) { e.fatal = g_lastFatal; MockTrace::add(std::string("FATAL: ") + g_lastFatal); }
        if (code == 2) { e.crashed = true; char b[64]; sprintf(b, "CRASH 0x%08x", g_exceptionCode); MockTrace::add(b); }
        if (code == 0 && e.installed)
        {
            const std::function<void()> remove = [&]() { g_api->remove(); };
            if (protectedCallImpl(&remove) != 0) { e.crashed = true; MockTrace::add("CRASH in remove"); }
        }
        if (g_dump)
        {
            printf("---- %s (%u lines)\n", name, static_cast<unsigned>(MockTrace::lines().size()));
            for (const std::string &l : MockTrace::lines()) printf("%s\n", l.c_str());
        }
        check(!e.crashed, "no crash");
        FreeLibrary(e.dll);                                   // also after a Fatal: the next scenario gets fresh plugin statics
        g_api = nullptr;
        DllExportServices::setConfig(nullptr);
        return e;
    }

    unsigned char pattern(int salt, size_t i) { return static_cast<unsigned char>((salt * 131 + i * 7 + (i >> 9)) & 0xff); }

    // textures, buffers created and filled through the plugin; verified through their read-only locks and in the mock's D3DPOOL_DEFAULT objects
    struct Resources
    {
        TextureImage *tex = nullptr, *cube = nullptr, *target = nullptr, *dxt = nullptr;
        VertexBufferImage *vbImage = nullptr;
        StaticVertexBufferGraphicsData *vb = nullptr;
        StaticIndexBufferImage *ib = nullptr;
        static const int kVertices = 100, kIndices = 300;
        void create()
        {
            const TextureFormat argb[2] = { static_cast<TextureFormat>(0), static_cast<TextureFormat>(3) };
            const TextureFormat dxt5[2] = { static_cast<TextureFormat>(11), static_cast<TextureFormat>(0) };
            tex = new TextureImage(false, 64, 32, 3);
            tex->data() = g_api->createTextureData(*reinterpret_cast<const Texture *>(tex->ptr()), argb, 2);
            cube = new TextureImage(false, 16, 16, 1, true);
            cube->data() = g_api->createTextureData(*reinterpret_cast<const Texture *>(cube->ptr()), argb, 2);
            target = new TextureImage(true, 128, 128, 1);
            target->data() = g_api->createTextureData(*reinterpret_cast<const Texture *>(target->ptr()), argb, 2);
            dxt = new TextureImage(false, 32, 32, 1);
            dxt->data() = g_api->createTextureData(*reinterpret_cast<const Texture *>(dxt->ptr()), dxt5, 2);
            for (int level = 0; level < 3; ++level)                               // every level of the 2D texture, natively
            {
                const int w = 64 >> level, h = 32 >> level;
                LockDataImage l(0x11, 0, level, 0, 0, w, h, false);
                tex->data()->lock(l.ptr());
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w * 4; ++x) l.bits()[y * l.pitch() + x] = pattern(level, static_cast<size_t>(y * w * 4 + x));
                tex->data()->unlock(l.ptr());
            }
            {
                LockDataImage l(0x11, 2, 0, 0, 0, 16, 16, false);                 // a face of the cube map
                cube->data()->lock(l.ptr());
                memset(l.bits(), 0x5a, static_cast<size_t>(l.pitch()) * 16);
                cube->data()->unlock(l.ptr());
            }
            {
                LockDataImage l(0, 0, 0, 0, 0, 32, 32, false);                    // a DXT5 texture written as ARGB_8888: the staging conversion of lock / unlock
                dxt->data()->lock(l.ptr());
                for (int y = 0; y < 32; ++y) for (int x = 0; x < 128; ++x) l.bits()[y * l.pitch() + x] = static_cast<unsigned char>(x ^ y);
                dxt->data()->unlock(l.ptr());
            }
            vbImage = new VertexBufferImage(1u | 8u, kVertices);                 // position + colour: 16 bytes
            vb = g_api->createStaticVertexBufferData(*reinterpret_cast<const StaticVertexBuffer *>(vbImage->ptr()));
            unsigned char *v = static_cast<unsigned char *>(vb->lock(false));
            for (size_t i = 0; i < kVertices * 16u; ++i) v[i] = pattern(7, i);
            vb->unlock();
            ib = newIndexBuffer(kIndices);
            uint16_t *p = ib->data()->lock(false);
            for (int i = 0; i < kIndices; ++i) p[i] = static_cast<uint16_t>(i * 3 % kVertices);
            ib->data()->unlock();
        }
        // the stages bind the textures (their D3DPOOL_DEFAULT copies are made on the first bind), then unbind them
        void bind()
        {
            if (!g_testSetTexture) { check(false, "Recon_TestSetTexture"); return; }
            g_testSetTexture(0, tex->ptr()); g_testSetTexture(1, cube->ptr()); g_testSetTexture(2, target->ptr()); g_testSetTexture(3, dxt->ptr());
            for (int stage = 0; stage < 4; ++stage) g_testSetTexture(stage, nullptr);
        }
        // the contents as the engine sees them (read-only locks) and as the device has them (the mock's D3DPOOL_DEFAULT memory, bound first)
        int mismatches()
        {
            bind();
            int bad = 0;
            {
                LockDataImage l(0x11, 0, 1, 0, 0, 32, 16, true);
                tex->data()->lock(l.ptr());
                for (int y = 0; y < 16; ++y) for (int x = 0; x < 128; ++x) if (l.bits()[y * l.pitch() + x] != pattern(1, static_cast<size_t>(y * 128 + x))) { ++bad; y = 16; break; }
                tex->data()->unlock(l.ptr());
            }
            for (int level = 0; level < 3; ++level)
            {
                std::vector<unsigned char> bytes;
                if (!mockTextureLevelBytes(tex->d3d(), static_cast<unsigned>(level), bytes)) { ++bad; continue; }
                const size_t n = static_cast<size_t>(64 >> level) * static_cast<size_t>(32 >> level) * 4;
                for (size_t i = 0; i < n; ++i) if (bytes[i] != pattern(level, i)) { ++bad; break; }
            }
            const unsigned char *v = static_cast<const unsigned char *>(vb->lock(true));
            for (size_t i = 0; i < kVertices * 16u; ++i) if (v[i] != pattern(7, i)) { ++bad; break; }
            vb->unlock();
            void *mapped = nullptr;
            if (SUCCEEDED(vb->getVertexBuffer()->Lock(0, 0, &mapped, D3DLOCK_READONLY)))
            {
                for (size_t i = 0; i < kVertices * 16u; ++i) if (static_cast<unsigned char *>(mapped)[i] != pattern(7, i)) { ++bad; break; }
                vb->getVertexBuffer()->Unlock();
            }
            else ++bad;
            const uint16_t *p = ib->data()->lock(true);
            for (int i = 0; i < kIndices; ++i) if (p[i] != static_cast<uint16_t>(i * 3 % kVertices)) { ++bad; break; }
            ib->data()->unlock();
            if (SUCCEEDED(ib->d3d()->Lock(0, 0, &mapped, D3DLOCK_READONLY)))
            {
                for (int i = 0; i < kIndices; ++i) if (static_cast<uint16_t *>(mapped)[i] != static_cast<uint16_t>(i * 3 % kVertices)) { ++bad; break; }
                ib->d3d()->Unlock();
            }
            else ++bad;
            return bad;
        }
        void destroy()
        {
            for (TextureImage *t : { tex, cube, target, dxt }) { delete t->data(); delete t; }
            delete vb;
            delete vbImage;
            delete ib;
        }
    };

    const std::string kKeyOff = "[ClientImprovements]\n\td3d9Ex=0\n";
    const std::string kBackBufferShots = "[Direct3d9]\n\tscreenShotBackBuffer=1\n";

    // the w32_02_* scenarios (ctest w32_02_d3d9ex_mock_test = --only w32_02_)
    // S_PRESENT_MODE_CHANGED with and without a change of the display mode the swap chain was made for ([ClientImprovements] d3d9ExKeepSwapChain), the video memory
    // without DirectDraw (d3d9ExNoDirectDraw), the back buffer screen shot between a Present and the next frame under the flip model, full screen and back.
    typedef void (__cdecl *PresentStatisticsFunction)(unsigned *, unsigned *, unsigned *, unsigned *);
    struct PresentStatistics { unsigned presents = 0, modeChanged = 0, resets = 0, kept = 0; };
    PresentStatistics presentStatistics(const Env &e)
    {
        PresentStatistics s;
        PresentStatisticsFunction f = reinterpret_cast<PresentStatisticsFunction>(GetProcAddress(e.dll, "Recon_GetPresentStatistics"));
        if (f) f(&s.presents, &s.modeChanged, &s.resets, &s.kept);
        else check(false, "Recon_GetPresentStatistics");
        return s;
    }
    // the arguments of the last trace line that contains `needle` ("Device9Ex#1.StretchRect(Surface9#5,null,Surface9#9,null,0)" -> 5 strings)
    std::vector<std::string> lastCallArguments(const std::string &needle)
    {
        std::vector<std::string> arguments;
        for (const std::string &l : MockTrace::lines())
        {
            if (l.find(needle) == std::string::npos) continue;
            arguments.clear();
            const size_t open = l.find('('), close = l.rfind(')');
            if (open == std::string::npos || close == std::string::npos || close < open) continue;
            std::string current;
            for (size_t i = open + 1; i < close; ++i)
            {
                if (l[i] == ',') { arguments.push_back(current); current.clear(); }
                else current += l[i];
            }
            arguments.push_back(current);
        }
        return arguments;
    }
    LUID realPrimaryAdapterLuid()
    {
        LUID luid = {};
        IDirect3D9Ex *d3d = nullptr;
        if (SUCCEEDED(Direct3DCreate9Ex(D3D_SDK_VERSION, &d3d)) && d3d)       // the test's own (real) d3d9.dll: only the plugin's imports go to the mock
        {
            d3d->GetAdapterLUID(D3DADAPTER_DEFAULT, &luid);
            d3d->Release();
        }
        return luid;
    }

    void runW32_02(const std::function<bool(const char *)> &selected)
    {
        if (selected("w32_02_mode_changed_same_mode"))
        {
            PresentStatistics s;
            bool first = false;
            int presentedAll = 0;
            Env e = runScenario("w32_02_mode_changed_same_mode", "", nullptr, [&](Env &env) {
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                first = g_api->present();
                check(!g_api->wasDeviceReset(), "no reset: wasDeviceReset stays false");
                for (int i = 0; i < 50; ++i)
                {
                    frame();
                    g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                    if (g_api->present()) ++presentedAll;
                }
                s = presentStatistics(env);
            });
            check(e.installed && e.fatal.empty(), "install: " + e.fatal);
            check(first && presentedAll == 50, "S_PRESENT_MODE_CHANGED without a change of the display mode: the frame counts as presented (present returns true)");
            check(countLines(".ResetEx(") == 0 && g_lost == 0 && g_restored == 0, "no ResetEx, no device lost / restored callbacks (" + std::to_string(countLines(".ResetEx(")) + ")");
            // (Present repeats S_PRESENT_MODE_CHANGED on every frame until a reset: the mode is read again at most every 250 ms while the answer is "keep")
            check(countLines(".GetAdapterDisplayModeEx(") >= 2 && countLines(".GetAdapterDisplayModeEx(") <= 52, "the display mode is read at device creation and at the "
                  "first S_PRESENT_MODE_CHANGED, then at most every 250 ms (" + std::to_string(countLines(".GetAdapterDisplayModeEx(")) + ")");
            check(s.presents == 51 && s.modeChanged == 51 && s.resets == 0 && s.kept == 51, "Recon_GetPresentStatistics: 51 presents, 51 mode changed, 0 resets, 51 kept");
            check(countLines("has not changed") >= 1 && countLines("has not changed") <= 4, "the first answers are reported (" + std::to_string(countLines("has not changed")) + ")");
            check(countLines("S_PRESENT_MODE_CHANGED 51 times in 51 presents: 0 ResetEx, 51 kept presenting") == 1, "the device's summary at remove");
        }
        if (selected("w32_02_mode_changed_format"))
        {
            bool presented = true, keptAfter = false;
            Env e = runScenario("w32_02_mode_changed_format", "", nullptr, [&](Env &) {
                frame();
                g_api->present();
                g_mockConfig.adapterFormat = D3DFMT_A2R10G10B10;              // the desktop's format changed (e.g. a 10 bit / HDR desktop)
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                presented = g_api->present();
                check(g_api->wasDeviceReset(), "wasDeviceReset after the ResetEx");
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };     // again, the format is now the swap chain's own
                keptAfter = g_api->present();
            });
            check(e.fatal.empty(), "no Fatal: " + e.fatal);
            check(!presented && countLines(".ResetEx(") == 1 && g_lost == 1 && g_restored == 1, "a change of the desktop's format resets the swap chain");
            check(countLines("the display format changed") == 1, "the reason is reported");
            check(keptAfter && countLines(".ResetEx(") == 1, "the next S_PRESENT_MODE_CHANGED in the new format keeps presenting (the reset swap chain's mode was noted)");
        }
        if (selected("w32_02_mode_changed_desktop_size"))
        {
            bool presented = false;
            Env e = runScenario("w32_02_mode_changed_desktop_size", "", nullptr, [&](Env &) {
                frame();
                g_api->present();
                g_mockConfig.adapterWidth = 2560; g_mockConfig.adapterHeight = 1440; g_mockConfig.adapterRefreshRate = 144;   // a bigger desktop, the same format
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                presented = g_api->present();
            });
            check(e.fatal.empty() && presented && countLines(".ResetEx(") == 0, "a windowed swap chain keeps presenting when only the desktop's size / refresh rate changed: " + e.fatal);
            check(g_windowedChanges.empty(), "and stays windowed (WM_DISPLAYCHANGE -> displayModeChanged decides about a desktop that became too small, as v1.0)");
        }
        if (selected("w32_02_display_gone"))
        {
            // a monitor in standby drops off and comes back (GetAdapterDisplayModeEx fails in between): the windowed swap chain keeps presenting through both
            bool gone = false, back = false;
            Env e = runScenario("w32_02_display_gone", "", nullptr, [&](Env &) {
                frame(); g_api->present();
                g_mockConfig.adapterModeResult = D3DERR_NOTAVAILABLE;
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                gone = g_api->present();
                Sleep(300);                                                   // (the answer "keep" is reused for 250 ms)
                g_mockConfig.adapterModeResult = D3D_OK;
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                back = g_api->present();
            });
            check(e.fatal.empty() && gone && back && countLines(".ResetEx(") == 0 && g_lost == 0, "the display goes away and comes back: no ResetEx, every frame presented: " + e.fatal);
        }
        if (selected("w32_02_created_while_display_gone"))
        {
            // the device is made while the display mode cannot be read: the first mode that can be read becomes the swap chain's; a later format change still resets
            bool first = false, changed = true;
            Env e = runScenario("w32_02_created_while_display_gone", "", [](MockConfig &m) { m.adapterModeResult = D3DERR_NOTAVAILABLE; }, [&](Env &) {
                g_mockConfig.adapterModeResult = D3D_OK;
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                first = g_api->present();
                Sleep(300);                                                   // (the answer "keep" is reused for 250 ms)
                g_mockConfig.adapterFormat = D3DFMT_A2R10G10B10;
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                changed = g_api->present();
            });
            check(e.installed && e.fatal.empty() && first && !changed && countLines(".ResetEx(") == 1,
                  "made without a readable mode: the first readable mode is noted (no reset), a later format change resets: " + e.fatal);
        }
        if (selected("w32_02_display_gone_fullscreen"))
        {
            bool gone = false;
            Env e = runScenario("w32_02_display_gone_fullscreen", "", [](MockConfig &m) { m.exModelsDisplayMode = true; }, [&](Env &) {
                frame(); g_api->present();
                g_mockConfig.adapterModeResult = D3DERR_NOTAVAILABLE;
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                gone = g_api->present();
                g_mockConfig.adapterModeResult = D3D_OK;
            }, false);
            check(e.installed && e.fatal.empty() && gone && countLines(".ResetEx(") == 0, "full screen, the display gone: nothing to reset to, keeps presenting: " + e.fatal);
        }
        if (selected("w32_02_mode_changed_fullscreen"))
        {
            bool keptSame = false, resetChanged = true;
            Env e = runScenario("w32_02_mode_changed_fullscreen", "", [](MockConfig &m) { m.exModelsDisplayMode = true; }, [&](Env &) {
                frame();
                g_api->present();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                keptSame = g_api->present();
                Sleep(300);                                                   // (the answer "keep" is reused for 250 ms)
                g_mockConfig.adapterWidth = 800; g_mockConfig.adapterHeight = 600;     // another program changed the display mode under the full screen device
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                resetChanged = g_api->present();
                frame();
                check(g_api->present(), "full screen presents after the reset");
            }, false);
            check(e.installed && e.fatal.empty(), "full screen install: " + e.fatal);
            check(keptSame && countLinesWithBoth(".CreateDeviceEx(", "win0") == 1, "full screen: S_PRESENT_MODE_CHANGED in the swap chain's own mode keeps presenting");
            check(!resetChanged && countLines(".ResetEx(") == 1 && countLinesWithBoth(".ResetEx(", "win0") == 1, "a changed full screen mode is reset (ResetEx with the display mode)");
            check(countLines("the full screen mode changed") == 1, "the reason is reported");
        }
        if (selected("w32_02_mode_changed_key_off"))
        {
            bool presented = true;
            Env e = runScenario("w32_02_mode_changed_key_off", "[ClientImprovements]\n\td3d9ExKeepSwapChain=0\n", nullptr, [&](Env &) {
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                presented = g_api->present();
            });
            check(e.fatal.empty() && !presented && countLines(".ResetEx(") == 1 && g_lost == 1, "d3d9ExKeepSwapChain=0: every S_PRESENT_MODE_CHANGED resets the swap chain");
            check(countLines("GetAdapterDisplayModeEx(") == 0, "d3d9ExKeepSwapChain=0 reads no display mode (the plain reset path)");
            check(countLines("Present returned 2167: ResetEx of the swap chain") == 1, "the plain reset's report line");
        }
        if (selected("w32_02_occluded_fullscreen"))
        {
            // alt-tab out of a 9Ex full screen device: Present says S_PRESENT_OCCLUDED while it is not shown, S_PRESENT_MODE_CHANGED when the desktop's mode is back
            // under it; back in, the device resets to its own mode
            bool occluded = false, desktopBack = true;
            UINT widthAfter = 0;
            Env e = runScenario("w32_02_occluded_fullscreen", "", [](MockConfig &m) { m.exModelsDisplayMode = true; }, [&](Env &) {
                frame();
                g_api->present();
                g_mockConfig.presentResults = { S_PRESENT_OCCLUDED };
                frame();
                occluded = g_api->present();
                g_mockConfig.adapterWidth = 2560; g_mockConfig.adapterHeight = 1440;   // the desktop's mode while the game is not shown
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                frame();
                desktopBack = g_api->present();
                widthAfter = g_mockConfig.adapterWidth;
                frame();
                check(g_api->present(), "presents again");
            }, false);
            check(widthAfter == 640, "the reset gave the display the device's own mode back (" + std::to_string(widthAfter) + ")");
            check(e.fatal.empty() && occluded, "S_PRESENT_OCCLUDED: a presented frame, no reset: " + e.fatal);
            check(!desktopBack && countLines(".ResetEx(") == 1 && countLinesWithBoth(".ResetEx(", "win0") == 1, "the desktop's mode under a full screen device: ResetEx to the device's mode");
        }
        if (selected("w32_02_fullscreen_and_back"))
        {
            PresentStatistics s;
            Env e = runScenario("w32_02_fullscreen_and_back", "", [](MockConfig &m) { m.exModelsDisplayMode = true; }, [&](Env &env) {
                frame(); g_api->present();
                g_api->setWindowedMode(false);                                // Alt+Enter
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };      // the mode switch itself made by this device: its mode was noted at the ResetEx
                check(g_api->present(), "full screen: S_PRESENT_MODE_CHANGED after the device's own switch keeps presenting");
                g_api->setWindowedMode(true);                                 // Alt+Enter back
                frame();
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                check(g_api->present(), "windowed again: keeps presenting");
                s = presentStatistics(env);
            });
            check(e.fatal.empty() && countLines(".ResetEx(") == 2 && g_windowedChanges.size() == 2, "Alt+Enter both ways: two ResetEx, no more: " + e.fatal);
            check(s.modeChanged == 2 && s.kept == 2 && s.resets == 0, "both S_PRESENT_MODE_CHANGED kept presenting");
        }
        if (selected("w32_02_no_directdraw"))
        {
            const LUID luid = realPrimaryAdapterLuid();
            int memory = -1;
            Env e = runScenario("w32_02_no_directdraw", "", [&](MockConfig &m) { m.adapterLuid = luid; m.videoMemoryBytes = 256u << 20; }, [&](Env &) {
                memory = g_api->getVideoMemoryInMegabytes();
            });
            check(e.installed && e.fatal.empty(), "install: " + e.fatal);
            check(countLines("DirectDrawCreate()") == 0 && countLines("DirectDraw.GetCaps") == 0, "the 9Ex path makes no DirectDraw object");
            check(countLines("GetAdapterLUID(") == 1 && countLines("no DirectDraw object") == 1, "the video memory comes from DXGI for the adapter's LUID");
            check(memory > 0 && memory != 256, "the size is the real adapter's (" + std::to_string(memory) + " MB), not the mock DirectDraw's");
        }
        if (selected("w32_02_no_directdraw_no_luid"))
        {
            // Direct3D's adapter has no LUID (0:0) while the display is gone (a monitor in standby): DXGI's first adapter, still no DirectDraw
            int memory = -1;
            Env e = runScenario("w32_02_no_directdraw_no_luid", "", [](MockConfig &m) { m.videoMemoryBytes = 256u << 20; }, [&](Env &) {
                memory = g_api->getVideoMemoryInMegabytes();
            });
            check(e.fatal.empty() && countLines("has no LUID (no display?)") == 1 && countLines("DirectDrawCreate()") == 0 && memory > 0 && memory != 256,
                  "no LUID: DXGI's first adapter, no DirectDraw object (" + std::to_string(memory) + " MB)");
        }
        for (const char *name : { "w32_02_directdraw_key_off", "w32_02_directdraw_v1" })
        {
            if (!selected(name)) continue;
            const bool v1 = std::string(name) == "w32_02_directdraw_v1";
            const LUID luid = realPrimaryAdapterLuid();
            int memory = -1;
            Env e = runScenario(name, v1 ? kKeyOff : "[ClientImprovements]\n\td3d9ExNoDirectDraw=0\n", [&](MockConfig &m) { m.adapterLuid = luid; m.videoMemoryBytes = 256u << 20; },
                                [&](Env &) { memory = g_api->getVideoMemoryInMegabytes(); });
            check(e.fatal.empty() && countLines("DirectDrawCreate()") == 1 && countLines("DirectDraw.GetCaps") == 1 && memory == 256 && countLines("GetAdapterLUID(") == 0,
                  std::string(v1 ? "d3d9Ex=0 (v1.0)" : "d3d9ExNoDirectDraw=0") + ": the video memory comes from DirectDraw (" + std::to_string(memory) + " MB)");
        }
        if (selected("w32_02_shot_after_present"))
        {
            char temp[MAX_PATH];
            GetTempPathA(MAX_PATH, temp);
            const std::string name = std::string(temp) + "w32_02_mock_shot_" + std::to_string(GetCurrentProcessId());
            bool afterPresent = false, whileDrawing = false;
            int backBuffersAfter = -1, backBuffersWhile = -1;
            std::vector<std::string> stretch, readAfter;
            Env e = runScenario("w32_02_shot_after_present", kBackBufferShots, [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                frame();
                g_api->present();
                frame();
                g_api->present();
                stretch = lastCallArguments(".StretchRect(");
                int before = countLines(".GetBackBuffer(");
                afterPresent = g_api->screenShot(GSSF_tga, 80, name.c_str());      // the Print Screen key: between a Present and the next frame
                backBuffersAfter = countLines(".GetBackBuffer(") - before;
                readAfter = lastCallArguments(".GetRenderTargetData(");
                g_api->beginScene();
                g_api->clearViewport(true, 0xff0000ffu, true, 1.0f, true, 0);
                before = countLines(".GetBackBuffer(");
                whileDrawing = g_api->screenShot(GSSF_tga, 80, name.c_str());      // a replay's shot: the frame being drawn
                backBuffersWhile = countLines(".GetBackBuffer(") - before;
                g_api->endScene();
                g_api->present();
            });
            remove((name + ".tga").c_str());
            check(e.fatal.empty() && afterPresent && whileDrawing, "both screen shots written: " + e.fatal);
            check(countLines(".StretchRect(") == 3 && countLines(".CreateRenderTarget(") == 1, "every flip model Present keeps its frame (one StretchRect a Present, one render target)");
            check(stretch.size() == 5 && readAfter.size() == 2 && readAfter[0] == stretch[2] && backBuffersAfter == 0,
                  "the shot after a Present reads the kept frame (" + (readAfter.empty() ? std::string("?") : readAfter[0]) + "), not the back buffer");
            check(backBuffersWhile == 1, "the shot while a frame is drawn reads the back buffer");
        }
        if (selected("w32_02_no_frame_kept_without_backbuffer_shots"))
        {
            Env e = runScenario("w32_02_no_frame_kept_without_backbuffer_shots", "", nullptr, [](Env &) { for (int i = 0; i < 3; ++i) { frame(); g_api->present(); } });
            check(e.fatal.empty() && countLines(".StretchRect(") == 0 && countLines(".CreateRenderTarget(") == 0,
                  "screenShotBackBuffer=0 (the default; the shot reads the front buffer): no frame is kept");
        }
    }

    // the w33_02_* scenarios (ctest w33_02_d3d9ex_mock_test = --only w33_02_)
    // [ClientImprovements] maxFrameLatency: IDirect3DDevice9Ex::SetMaximumFrameLatency after CreateDeviceEx and kept through every ResetEx; no call with the key 0 /
    // negative / a word, on the plain device (d3d9Ex=0, enabled=0, no Direct3D 9Ex); a refused call; the frame latency probe (SWG_FRAME_LATENCY_PROBE) off by default.
    typedef int (__cdecl *FrameLatencyFunction)(int *, int *, unsigned *);
    struct FrameLatency { int set = -1, configured = -1, driverDefault = -2; unsigned restored = 0; };
    FrameLatency frameLatency(const Env &e)
    {
        FrameLatency f;
        FrameLatencyFunction get = reinterpret_cast<FrameLatencyFunction>(GetProcAddress(e.dll, "Recon_GetFrameLatency"));
        if (get) f.set = get(&f.configured, &f.driverDefault, &f.restored);
        else check(false, "Recon_GetFrameLatency");
        return f;
    }
    int firstLine(const std::string &needle)
    {
        const std::vector<std::string> &lines = MockTrace::lines();
        for (size_t i = 0; i < lines.size(); ++i) if (lines[i].find(needle) != std::string::npos) return static_cast<int>(i);
        return -1;
    }
    int lastLine(const std::string &needle)
    {
        const std::vector<std::string> &lines = MockTrace::lines();
        for (size_t i = lines.size(); i-- > 0;) if (lines[i].find(needle) != std::string::npos) return static_cast<int>(i);
        return -1;
    }

    void runW33_02(const std::function<bool(const char *)> &selected)
    {
        const auto threeFrames = [](Env &) { for (int i = 0; i < 3; ++i) { frame(); check(g_api->present(), "present returns true"); } };
        if (selected("w33_02_latency_default"))
        {
            FrameLatency f;
            Env e = runScenario("w33_02_latency_default", "", nullptr, [&](Env &env) { threeFrames(env); f = frameLatency(env); });
            check(e.installed && e.fatal.empty() && e.deviceFlags == 7, "install, a 9Ex flip model device: " + e.fatal);
            check(countLines(".SetMaximumFrameLatency(") == 1 && countLines(".SetMaximumFrameLatency(1)") == 1, "the default maxFrameLatency=1: SetMaximumFrameLatency(1) once (" +
                  std::to_string(countLines(".SetMaximumFrameLatency(")) + ")");
            check(firstLine(".CreateDeviceEx(") >= 0 && firstLine(".GetMaximumFrameLatency(") > lastLine(".CreateDeviceEx(") &&
                  firstLine(".SetMaximumFrameLatency(") > firstLine(".GetMaximumFrameLatency(") && firstLine(".SetMaximumFrameLatency(") < firstLine(".Present("),
                  "after the device is made (the driver's default asked first), before the first frame is presented");
            check(f.set == 1 && f.configured == 1 && f.driverDefault == 3 && f.restored == 0, "Recon_GetFrameLatency: 1 set, configured 1, the driver's default 3 (" +
                  std::to_string(f.set) + " / " + std::to_string(f.configured) + " / " + std::to_string(f.driverDefault) + ")");
            const int device = firstLine("Direct3d9 [ClientImprovements] d3d9Ex: Direct3D 9Ex device");
            const int latency = firstLine("Direct3d9 [ClientImprovements] d3d9Ex: maximum frame latency 1 (IDirect3DDevice9Ex::SetMaximumFrameLatency; the driver's default: 3)");
            check(device >= 0 && latency > device, "reported after the device line (which stays the first improvement line)");
            check(countLines(".CreateQuery(") == 0, "the frame latency probe is off by default: no query");
        }
        if (selected("w33_02_latency_values"))
        {
            const char *const values[][2] = { { "2", "2" }, { "16", "16" }, { "99", "16" }, { "0x3", "3" } };
            for (const auto &v : values)
            {
                FrameLatency f;
                const std::string name = std::string("w33_02_latency_values ") + v[0];
                Env e = runScenario(name.c_str(), std::string("[ClientImprovements]\n\tmaxFrameLatency=") + v[0] + "\n", nullptr, [&](Env &env) { threeFrames(env); f = frameLatency(env); });
                check(e.installed && e.fatal.empty(), "install: " + e.fatal);
                check(countLines(".SetMaximumFrameLatency(") == 1 && countLines(std::string(".SetMaximumFrameLatency(") + v[1] + ")") == 1 && f.set == atoi(v[1]),
                      std::string("maxFrameLatency=") + v[0] + ": SetMaximumFrameLatency(" + v[1] + ") (" + std::to_string(f.set) + ")");
            }
        }
        for (const char *off : { "0", "-1", "fast" })
        {
            const std::string name = std::string("w33_02_latency_off ") + off;
            if (!selected(name.c_str())) continue;
            FrameLatency f;
            Env e = runScenario(name.c_str(), std::string("[ClientImprovements]\n\tmaxFrameLatency=") + off + "\n", nullptr, [&](Env &env) { threeFrames(env); f = frameLatency(env); });
            check(e.installed && e.fatal.empty() && e.deviceFlags == 7, "install, the 9Ex device: " + e.fatal);
            check(countLines("FrameLatency(") == 0, std::string("maxFrameLatency=") + off + ": no Set / GetMaximumFrameLatency (the driver's default)");
            check(f.set == 0 && f.configured == 0 && f.driverDefault == -1, "Recon_GetFrameLatency: nothing set");
            check(countLines("maximum frame latency: the driver's default, not set ([ClientImprovements] maxFrameLatency=0)") == 1, "reported");
        }
        for (const char *plain : { "[ClientImprovements]\n\td3d9Ex=0\n\tmaxFrameLatency=2\n", "[ClientImprovements]\n\tenabled=0\n\tmaxFrameLatency=2\n" })
        {
            const std::string name = std::string("w33_02_latency_plain ") + (strstr(plain, "enabled") ? "enabled=0" : "d3d9Ex=0");
            if (!selected(name.c_str())) continue;
            FrameLatency f;
            Env e = runScenario(name.c_str(), plain, nullptr, [&](Env &env) { threeFrames(env); g_api->flushResources(true); threeFrames(env); f = frameLatency(env); });
            check(e.installed && e.fatal.empty() && e.deviceFlags == 0, "the plain Direct3D 9 device: " + e.fatal);
            // (train 2: with d3d9Ex=0 the other plugin improvements stay on -- the shader cache writes its own "[ClientImprovements] shaderCache"
            // lines, as in key_off below -- so that case checks the 9Ex improvement's lines; enabled=0 still has no improvement line at all)
            const bool disabled = strstr(plain, "enabled") != nullptr;
            check(countLines("FrameLatency(") == 0 && countLines("Device9Ex#") == 0 && countLines("[ClientImprovements] d3d9Ex") == 0 &&
                      (!disabled || countLines("[ClientImprovements]") == 0) && f.set == 0,
                  "the v1.0 device: no frame latency call, no improvement line");
        }
        if (selected("w33_02_latency_no_9ex"))
        {
            Env e = runScenario("w33_02_latency_no_9ex", "", [](MockConfig &m) { m.exAvailable = false; }, threeFrames);
            check(e.installed && e.fatal.empty() && e.deviceFlags == 4 && countLines("FrameLatency(") == 0, "no Direct3DCreate9Ex: the plain device, no frame latency call: " + e.fatal);
        }
        if (selected("w33_02_latency_reset_kept"))
        {
            FrameLatency f;
            Env e = runScenario("w33_02_latency_reset_kept", "", nullptr, [&](Env &env) {
                threeFrames(env);
                for (int i = 0; i < 3; ++i) { g_api->flushResources(true); frame(); g_api->present(); }
                g_api->resize(800, 600);
                g_api->setWindowedMode(false);
                frame(); g_api->present();
                g_api->setWindowedMode(true);
                frame(); g_api->present();
                f = frameLatency(env);
            });
            const int resets = countLines(".ResetEx(");
            check(e.fatal.empty() && resets == 6, "3 full resets, a resize and two mode switches: 6 ResetEx (" + std::to_string(resets) + "): " + e.fatal);
            check(countLines(".GetMaximumFrameLatency(") == 1 + resets && countLines(".SetMaximumFrameLatency(") == 1 && f.set == 1 && f.restored == 0,
                  "a ResetEx that keeps the latency: asked after each one, not set again (" + std::to_string(countLines(".SetMaximumFrameLatency(")) + " sets)");
        }
        if (selected("w33_02_latency_reset_lost"))
        {
            FrameLatency f;
            Env e = runScenario("w33_02_latency_reset_lost", "", [](MockConfig &m) { m.exResetKeepsFrameLatency = false; }, [&](Env &env) {
                threeFrames(env);
                for (int i = 0; i < 3; ++i) { g_api->flushResources(true); frame(); g_api->present(); }
                f = frameLatency(env);
            });
            check(e.fatal.empty() && countLines(".ResetEx(") == 3, "3 full resets: " + e.fatal);
            check(countLines(".SetMaximumFrameLatency(1)") == 4 && f.restored == 3 && f.set == 1, "a ResetEx that loses the latency: set again after each (" +
                  std::to_string(countLines(".SetMaximumFrameLatency(1)")) + " sets, " + std::to_string(f.restored) + " restored)");
            for (int i = 0; i < 3; ++i)
            {
                // every ResetEx is followed by the ask and the set before the next Present
                const std::vector<std::string> &lines = MockTrace::lines();
                int resetIndex = -1, seen = 0;
                for (size_t k = 0; k < lines.size(); ++k) if (lines[k].find(".ResetEx(") != std::string::npos && seen++ == i) { resetIndex = static_cast<int>(k); break; }
                bool setBeforePresent = false;
                for (size_t k = static_cast<size_t>(resetIndex + 1); resetIndex >= 0 && k < lines.size(); ++k)
                {
                    if (lines[k].find(".Present(") != std::string::npos) break;
                    if (lines[k].find(".SetMaximumFrameLatency(1)") != std::string::npos) { setBeforePresent = true; break; }
                }
                check(setBeforePresent, "ResetEx " + std::to_string(i + 1) + ": the latency is set again before the next Present");
            }
            check(countLines("maximum frame latency 1 set again after 3 of 3 ResetEx") == 1, "the device's summary at remove");
        }
        if (selected("w33_02_latency_refused"))
        {
            FrameLatency f;
            Env e = runScenario("w33_02_latency_refused", "", [](MockConfig &m) { m.setMaximumFrameLatencyResult = D3DERR_INVALIDCALL; }, [&](Env &env) {
                threeFrames(env);
                g_api->flushResources(true);
                frame(); g_api->present();
                f = frameLatency(env);
            });
            check(e.installed && e.fatal.empty(), "a refused SetMaximumFrameLatency is no Fatal: " + e.fatal);
            check(countLines("SetMaximumFrameLatency(1) failed (2156): the driver's default (3) stays") == 1 && f.set == 0, "reported, nothing set (" + std::to_string(f.set) + ")");
            check(countLines(".SetMaximumFrameLatency(") == 1 && countLines(".GetMaximumFrameLatency(") == 1, "not tried again after the ResetEx");
        }
        if (selected("w33_02_probe_mock"))
        {
            // SWG_FRAME_LATENCY_PROBE=1 on the mock (whose CreateQuery makes no query): the probe counts the frames, issues nothing it does not have, does not crash
            typedef int (__cdecl *StatisticsFunction)(ReconFrameLatencyStatistics *);
            ReconFrameLatencyStatistics s = {};
            int active = -1;
            SetEnvironmentVariableA("SWG_FRAME_LATENCY_PROBE", "1");
            Env e = runScenario("w33_02_probe_mock", "", nullptr, [&](Env &env) {
                threeFrames(env);
                StatisticsFunction get = reinterpret_cast<StatisticsFunction>(GetProcAddress(env.dll, "Recon_GetFrameLatencyStatistics"));
                if (get) active = get(&s);
            });
            SetEnvironmentVariableA("SWG_FRAME_LATENCY_PROBE", nullptr);
            check(e.installed && e.fatal.empty(), "install with the probe: " + e.fatal);
            check(active == 1 && s.frames == 3 && s.presents == 3 && s.queued[0] == 3 && s.completed == 0 && s.dropped == 3,
                  "Recon_GetFrameLatencyStatistics: 3 frames, 3 presents, nothing queued, 3 dropped (no query) (" + std::to_string(active) + ", " + std::to_string(s.frames) +
                  ", " + std::to_string(s.presents) + ", " + std::to_string(s.dropped) + ")");
            check(countLines(".CreateQuery(") == 3 && countLines("Direct3d9 frame latency probe (SWG_FRAME_LATENCY_PROBE): on") == 1 &&
                  countLines("Direct3d9 frame latency probe: 3 frames, 3 presents") == 1 && countLines("CreateQuery(D3DQUERYTYPE_EVENT) failed") == 1,
                  "the probe's lines: on at install, the summary at remove");
        }
    }

    // the w34_05_* scenarios (ctest w34_05_d3d9ex_mock_test = --only w34_05_)
    // [ClientImprovements] d3d9ExRetryCreate: CreateDeviceEx failed for every format on the install's Direct3D 9Ex object (made while the display was gone:
    // MockConfig::exGoneObjects, or refused for a moment: exCreateDeviceExFailures) -- a new object once its display mode reads, the same search again, bounded; the
    // key off: the fallback at once.  The flip model's screen shot copy freed when it is no longer used (Alt+Enter to full screen, a hidden window) and made
    // again on demand.
    typedef int (__cdecl *CreateRetryFunction)(unsigned *, unsigned *, unsigned *);
    typedef int (__cdecl *ScreenShotCopyFunction)(unsigned *, unsigned *, unsigned *, unsigned *);
    struct CreateRetry { int searches = -1; unsigned objects = 0, waitedMs = 0, outcome = 0; };
    CreateRetry createRetry(const Env &e)
    {
        CreateRetry r;
        CreateRetryFunction f = reinterpret_cast<CreateRetryFunction>(GetProcAddress(e.dll, "Recon_GetCreateRetry"));
        if (f) r.searches = f(&r.objects, &r.waitedMs, &r.outcome);
        else check(false, "Recon_GetCreateRetry");
        return r;
    }
    struct CopyState { int alive = -1; unsigned width = 0, height = 0, created = 0, released = 0; };
    CopyState copyState(HMODULE dll)
    {
        CopyState c;
        ScreenShotCopyFunction f = reinterpret_cast<ScreenShotCopyFunction>(GetProcAddress(dll, "Recon_GetScreenShotCopy"));
        if (f) c.alive = f(&c.width, &c.height, &c.created, &c.released);
        return c;
    }
    int lineIndex(const std::string &needle, int from = 0)
    {
        const std::vector<std::string> &lines = MockTrace::lines();
        for (size_t i = static_cast<size_t>(from); i < lines.size(); ++i) if (lines[i].find(needle) != std::string::npos) return static_cast<int>(i);
        return -1;
    }
    std::string firstD3d9ExLine()
    {
        for (const std::string &l : MockTrace::lines()) if (l.find("Direct3d9 [ClientImprovements] d3d9Ex:") != std::string::npos) return l;
        return "";
    }

    void runW34_05(const std::function<bool(const char *)> &selected)
    {
        if (selected("w34_05_retry_create_gone_object"))
        {
            // the install's object was made in a gone window: every CreateDeviceEx on it fails (E_OUTOFMEMORY); a new object is good
            CreateRetry r;
            Env e = runScenario("w34_05_retry_create_gone_object", "", [](MockConfig &m) { m.exGoneObjects = 1; }, [&](Env &env) {
                frame();
                check(g_api->present(), "the 9Ex device presents");
                r = createRetry(env);
            });
            printf("  w34_05_retry_create_gone_object: device '%s', Direct3DCreate9Ex %d, Direct3DCreate9 %d, CreateDeviceEx %d; new objects %u, searches %d, %u ms\n",
                   e.deviceText.c_str(), countLines("Direct3DCreate9Ex(32)"), countLines("Direct3DCreate9(32)"), countLines(".CreateDeviceEx("), r.objects, r.searches, r.waitedMs);
            check(e.installed && e.fatal.empty(), "install: " + e.fatal);
            check(e.deviceFlags == 7, "a 9Ex flip model device, not the plain one (flags " + std::to_string(e.deviceFlags) + ": " + e.deviceText + ")");
            check(countLines("Direct3DCreate9Ex(32)") == 2 && countLines("Direct3DCreate9(32)") == 0, "one new Direct3D 9Ex object, no plain object");
            check(countLines(".CreateDeviceEx(") == 145, "the first search's 144 attempts on the gone object, then the first candidate on the new one (" +
                  std::to_string(countLines(".CreateDeviceEx(")) + ")");
            check(r.objects == 1 && r.searches == 1 && r.outcome == 1, "Recon_GetCreateRetry: 1 new object, 1 search, a 9Ex device");
            check(countLines("the device was made on a new one") == 1 && countLines("d3d9ExRetryCreate") == 1, "the retry is reported");
            check(firstD3d9ExLine().find("Direct3D 9Ex device, flip model presentation") != std::string::npos,
                  "the device's line stays the first d3d9Ex line of the log (" + firstD3d9ExLine() + ")");
        }
        if (selected("w34_05_retry_create_waits_for_display"))
        {
            // the display is still gone for the first new objects: they are not searched, the retry waits for one whose display mode reads
            CreateRetry r;
            Env e = runScenario("w34_05_retry_create_waits_for_display", "", [](MockConfig &m) { m.exGoneObjects = 4; }, [&](Env &env) {
                frame();
                g_api->present();
                r = createRetry(env);
            });
            printf("  w34_05_retry_create_waits_for_display: device '%s', Direct3DCreate9Ex %d, CreateDeviceEx %d; new objects %u, searches %d, %u ms\n", e.deviceText.c_str(),
                   countLines("Direct3DCreate9Ex(32)"), countLines(".CreateDeviceEx("), r.objects, r.searches, r.waitedMs);
            check(e.installed && e.fatal.empty() && e.deviceFlags == 7, "a 9Ex flip model device after the display came back: " + e.deviceText + e.fatal);
            check(countLines("Direct3DCreate9Ex(32)") == 5 && countLines(".CreateDeviceEx(") == 145, "4 new objects, only the one with a display is searched");
            check(r.objects == 4 && r.searches == 1 && r.outcome == 1 && r.waitedMs >= 250 && r.waitedMs < 3000,
                  "Recon_GetCreateRetry: 4 objects, 1 search, waited about 3 x 100 ms (" + std::to_string(r.waitedMs) + " ms)");
            check(countLines("3 waits for the display") == 1, "the waits are reported");
        }
        if (selected("w34_05_retry_create_transient"))
        {
            // CreateDeviceEx refused for one whole search with the display readable (a desktop mode switch; also ex_device_create_fails with the key on)
            CreateRetry r;
            Env e = runScenario("w34_05_retry_create_transient", "", [](MockConfig &m) { m.createDeviceFailures = 144; }, [&](Env &env) {
                frame();
                g_api->present();
                r = createRetry(env);
            });
            check(e.installed && e.fatal.empty() && e.deviceFlags == 7, "a 9Ex flip model device from the second search: " + e.deviceText + e.fatal);
            check(countLines("Direct3DCreate9(32)") == 0 && countLines(".CreateDevice(") == 0, "no plain object or device");
            check(r.objects == 1 && r.searches == 1 && r.outcome == 1, "Recon_GetCreateRetry: 1 new object, 1 search");
        }
        if (selected("w34_05_retry_create_gives_up"))
        {
            // no 9Ex device on any object while the display is there (a driver that never makes one): at most 10 searches, then the fallback
            CreateRetry r;
            const DWORD start = GetTickCount();
            Env e = runScenario("w34_05_retry_create_gives_up", "", [](MockConfig &m) { m.exCreateDeviceExFailures = -1; }, [&](Env &env) {
                frame();
                check(g_api->present(), "the plain device presents");
                r = createRetry(env);
            });
            const DWORD took = GetTickCount() - start;
            printf("  w34_05_retry_create_gives_up: device '%s', Direct3DCreate9Ex %d, Direct3DCreate9 %d, CreateDeviceEx %d; new objects %u, searches %d, %u ms (scenario %lu ms)\n",
                   e.deviceText.c_str(), countLines("Direct3DCreate9Ex(32)"), countLines("Direct3DCreate9(32)"), countLines(".CreateDeviceEx("), r.objects, r.searches, r.waitedMs,
                   static_cast<unsigned long>(took));
            check(e.installed && e.fatal.empty(), "install: " + e.fatal);
            check(e.deviceFlags == 4 && e.deviceText.find("CreateDeviceEx failed for every format") != std::string::npos, "the fallback, the plain device: " + e.deviceText);
            check(countLines("Direct3DCreate9Ex(32)") == 11 && countLines("Direct3DCreate9(32)") == 1 && countLines(".CreateDeviceEx(") == 11 * 144,
                  "the first object and 10 new ones, each searched once, then the plain object");
            check(r.objects == 10 && r.searches == 10 && r.outcome == 2, "Recon_GetCreateRetry: 10 objects, 10 searches, the plain device");
            check(r.waitedMs >= 800 && r.waitedMs < 3000, "bounded: about 10 x 100 ms (" + std::to_string(r.waitedMs) + " ms)");
            check(countLines("also on 10 new Direct3D 9Ex objects") == 1, "the outcome is reported");
        }
        if (selected("w34_05_retry_create_display_never_back"))
        {
            // the display does not come back: the retry gives up after kRetryCreateMs (5 s) without one more search, then the fallback
            CreateRetry r;
            Env e = runScenario("w34_05_retry_create_display_never_back", "", [](MockConfig &m) { m.exGoneObjects = 100000; }, [&](Env &env) {
                frame();
                g_api->present();
                r = createRetry(env);
            });
            printf("  w34_05_retry_create_display_never_back: device '%s', new objects %u, searches %d, %u ms\n", e.deviceText.c_str(), r.objects, r.searches, r.waitedMs);
            check(e.installed && e.fatal.empty() && e.deviceFlags == 4, "the fallback, the plain device: " + e.deviceText + e.fatal);
            check(r.searches == 0 && r.outcome == 2 && r.waitedMs >= 5000 && r.waitedMs < 7000 && r.objects >= 20,
                  "no search on an object without a display, given up after 5 s (" + std::to_string(r.waitedMs) + " ms, " + std::to_string(r.objects) + " objects)");
            check(countLines(".CreateDeviceEx(") == 144, "only the first search ran");
        }
        for (const char *name : { "w34_05_retry_create_key_off", "w34_05_retry_create_v1" })
        {
            if (!selected(name)) continue;
            // d3d9ExRetryCreate=0: the fallback at once (the plain device for the session); d3d9Ex=0: the v1.0 device, no 9Ex object at all
            const bool v1 = std::string(name) == "w34_05_retry_create_v1";
            CreateRetry r;
            Env e = runScenario(name, v1 ? kKeyOff : "[ClientImprovements]\n\td3d9ExRetryCreate=0\n", [](MockConfig &m) { m.exGoneObjects = 1; }, [&](Env &env) {
                frame();
                g_api->present();
                r = createRetry(env);
            });
            check(e.installed && e.fatal.empty() && (e.deviceFlags & 1) == 0, std::string(v1 ? "d3d9Ex=0" : "d3d9ExRetryCreate=0") + ": the plain device: " + e.deviceText + e.fatal);
            check(countLines("Direct3DCreate9Ex(32)") == (v1 ? 0 : 1) && countLines("Direct3DCreate9(32)") == 1, "no new 9Ex object");
            check(r.objects == 0 && r.searches == 0 && r.outcome == 0 && countLines("d3d9ExRetryCreate") == 0, "no retry, no retry line");
        }
        if (selected("w34_05_shot_copy_fullscreen"))
        {
            // Alt+Enter to full screen frees the copy (before the ResetEx), full screen presents make none, back to windowed the next Present makes it again
            CopyState visible, fullscreen, back;
            std::string copyId;
            int releaseLine = -1, resetLine = -1, copiesInFullscreen = -1;
            bool shotAfter = false;
            char temp[MAX_PATH];
            GetTempPathA(MAX_PATH, temp);
            const std::string shotName = std::string(temp) + "w34_05_mock_shot_" + std::to_string(GetCurrentProcessId());
            Env e = runScenario("w34_05_shot_copy_fullscreen", kBackBufferShots, [](MockConfig &m) { m.exModelsDisplayMode = true; m.realSurfaces = true; }, [&](Env &env) {
                frame(); g_api->present();
                frame(); g_api->present();
                visible = copyState(env.dll);
                const std::vector<std::string> stretch = lastCallArguments(".StretchRect(");
                if (stretch.size() == 5) copyId = stretch[2];
                const int before = static_cast<int>(MockTrace::lines().size());
                g_api->setWindowedMode(false);                                // Alt+Enter
                fullscreen = copyState(env.dll);
                if (!copyId.empty()) releaseLine = lineIndex(copyId + ".Release", before);
                resetLine = lineIndex(".ResetEx(", before);
                const int renderTargets = countLines(".CreateRenderTarget("), stretches = countLines(".StretchRect(");
                for (int i = 0; i < 3; ++i) { frame(); g_api->present(); }
                copiesInFullscreen = (countLines(".CreateRenderTarget(") - renderTargets) + (countLines(".StretchRect(") - stretches);
                g_api->setWindowedMode(true);                                 // Alt+Enter back
                frame(); g_api->present();
                back = copyState(env.dll);
                shotAfter = g_api->screenShot(GSSF_tga, 80, shotName.c_str());
            });
            remove((shotName + ".tga").c_str());
            const bool aliveInFullscreen = copyId.empty() || releaseLine < 0;     // from the trace: also measurable with a plugin
            printf("  w34_05_shot_copy_fullscreen: the copy %s (%ux%u) after 2 windowed frames; after Alt+Enter: %s (its Release in the trace %s the ResetEx); %d copies in 3 "
                   "full screen frames; windowed again: alive %d, made %u, freed %u\n", copyId.c_str(), visible.width, visible.height,
                   releaseLine < 0 ? "STILL ALLOCATED" : "freed", releaseLine >= 0 && releaseLine < resetLine ? "before" : "not before", copiesInFullscreen, back.alive,
                   back.created, back.released);
            check(e.installed && e.fatal.empty(), "install / script: " + e.fatal);
            check(visible.alive == 1 && visible.width == 640 && visible.height == 480 && visible.created == 1, "two visible flip model frames keep one copy of the back buffer's size");
            check(!aliveInFullscreen && fullscreen.alive == 0 && fullscreen.released == 1, "Alt+Enter to full screen frees the copy");
            check(releaseLine >= 0 && resetLine >= 0 && releaseLine < resetLine, "the copy is freed before the full screen ResetEx");
            check(copiesInFullscreen == 0, "full screen presents make no copy (" + std::to_string(copiesInFullscreen) + ")");
            check(back.alive == 1 && back.created == 2 && back.released == 1 && shotAfter, "windowed again: the next Present makes the copy again, the shot after it works");
            check(countLines("is freed: the device goes full screen") == 1, "the free is reported");
        }
        if (selected("w34_05_shot_copy_hidden"))
        {
            // the window is hidden: Print Screen cannot be pressed for it -- the copy is freed and not made while hidden; visible again: made on demand
            CopyState visible, hidden, again;
            int copiesWhileHidden = -1;
            Env e = runScenario("w34_05_shot_copy_hidden", kBackBufferShots, nullptr, [&](Env &env) {
                frame(); g_api->present();
                visible = copyState(env.dll);
                g_fakeWindowVisible = FALSE;
                frame(); g_api->present();
                hidden = copyState(env.dll);
                const int renderTargets = countLines(".CreateRenderTarget("), stretches = countLines(".StretchRect(");
                for (int i = 0; i < 3; ++i) { frame(); g_api->present(); }
                copiesWhileHidden = (countLines(".CreateRenderTarget(") - renderTargets) + (countLines(".StretchRect(") - stretches);
                g_fakeWindowVisible = TRUE;
                frame(); g_api->present();
                again = copyState(env.dll);
            });
            printf("  w34_05_shot_copy_hidden: visible alive %d; hidden alive %d (freed %u); %d copies while hidden; visible again alive %d (made %u)\n", visible.alive, hidden.alive,
                   hidden.released, copiesWhileHidden, again.alive, again.created);
            check(e.installed && e.fatal.empty(), "install / script: " + e.fatal);
            check(visible.alive == 1 && hidden.alive == 0 && hidden.released == 1, "a hidden window's copy is freed");
            check(copiesWhileHidden == 0, "a hidden window makes no copy");
            check(again.alive == 1 && again.created == 2, "visible again: the copy is made on demand");
            check(countLines("is freed: the window is hidden or minimised") == 1, "the free is reported once");
        }
    }

    void runAll(const std::string &only)
    {
        auto selected = [&](const char *name) { return only.empty() || std::string(name).find(only) != std::string::npos; };

        if (selected("install_flip"))
        {
            Env e = runScenario("install_flip", "", nullptr, [](Env &) {
                for (int i = 0; i < 3; ++i) { frame(); check(g_api->present(), "present returns true"); }
            });
            check(e.installed && e.fatal.empty(), "install and three frames without Fatal: " + e.fatal);
            check(countLines("Direct3DCreate9Ex(32)") == 1 && countLines("Direct3DCreate9(32)") == 0, "Direct3DCreate9Ex instead of Direct3DCreate9");
            check(countLinesWithBoth(".CreateDeviceEx(", "swap5") == 1 && countLinesWithBoth(".CreateDeviceEx(", ",n2,") == 1, "CreateDeviceEx with D3DSWAPEFFECT_FLIPEX and 2 back buffers");
            check(countLines("Device9Ex#") > 0 && countLines("Device9#") == 0, "every device call goes to the 9Ex device");
            char nullWindow[64];   // was [40]: ".Present(null,null,hwnd" + 16 digits + ",null)" is 45 characters on x64 -- the x64 Debug runtime caught the overrun (RTC #2)
            snprintf(nullWindow, sizeof(nullWindow), ".Present(null,null,hwnd%p,null)", static_cast<void *>(nullptr));   // the mock prints the window with %p (16 digits on x64)
            check(countLines(nullWindow) == 3, "the flip model presents without rectangles and window");
            check(e.deviceFlags == 7, "Recon_GetDeviceInfo: 9Ex device, flip model, requested (flags " + std::to_string(e.deviceFlags) + ": " + e.deviceText + ")");
            check(countLines("svc[Report:") > 0 && countLines("Direct3d9 [ClientImprovements] d3d9Ex: Direct3D 9Ex device, flip model presentation") == 1, "the device is reported");
        }
        if (selected("install_flip_refused"))
        {
            Env e = runScenario("install_flip_refused", kBackBufferShots, [](MockConfig &m) { m.exRefuseFlip = true; }, [](Env &) { frame(); g_api->present(); });
            check(e.installed && e.fatal.empty(), "no Fatal when the driver refuses the flip model: " + e.fatal);
            check(countLinesWithBoth(".CreateDeviceEx(", "swap5") == 1 && countLinesWithBoth(".CreateDeviceEx(", "swap3") == 1, "FLIPEX first, then D3DSWAPEFFECT_COPY");
            check(countLinesWithBoth(".CreateDeviceEx(", "flags1") == 1, "the copy swap chain keeps the lockable back buffer of [Direct3d9] screenShotBackBuffer");
            check(e.deviceFlags == 5 && e.deviceText.find("refused the flip model") != std::string::npos, "Recon_GetDeviceInfo: 9Ex device with the copy swap effect: " + e.deviceText);
            check(countLines(".Present(rect{0,0,640,480},null,hwnd") == 1, "the copy swap chain presents like v1.0");
        }
        if (selected("flip_model_off"))
        {
            Env e = runScenario("flip_model_off", "[ClientImprovements]\n\td3d9ExFlipModel=0\n", nullptr, [](Env &) { frame(); g_api->present(); });
            check(e.installed && e.fatal.empty() && countLinesWithBoth(".CreateDeviceEx(", "swap3") == 1 && countLinesWithBoth(".CreateDeviceEx(", "swap5") == 0,
                  "[ClientImprovements] d3d9ExFlipModel=0: a 9Ex device with D3DSWAPEFFECT_COPY");
        }
        for (const char *off : { "key_off", "enabled_off" })
        {
            if (!selected(off)) continue;
            const std::string config = std::string(off) == "key_off" ? kKeyOff : std::string("[ClientImprovements]\n\tenabled=0\n");
            Env e = runScenario(off, config, nullptr, [](Env &) { frame(); g_api->present(); });
            check(e.installed && e.fatal.empty(), "install");
            check(countLines("Direct3DCreate9Ex") == 0 && countLines("Direct3DCreate9(32)") == 1 && countLines("Device9Ex#") == 0, "the v1.0 Direct3D 9 object and device although Direct3D 9Ex is available");
            // the shader cache, on in key_off, writes its own "[ClientImprovements] shaderCache" lines; the 9Ex improvement must write none
            check(countLines("[ClientImprovements] d3d9Ex") == 0 && (std::string(off) == "key_off" || countLines("[ClientImprovements]") == 0),
                  "no improvement line in the trace");
            check(e.deviceFlags == 0, "Recon_GetDeviceInfo says plain: " + e.deviceText);
        }
        if (selected("ex_unavailable"))
        {
            Env e = runScenario("ex_unavailable", "", [](MockConfig &m) { m.exAvailable = false; }, [](Env &) { frame(); g_api->present(); });
            check(e.installed && e.fatal.empty() && countLines("Direct3DCreate9(32)") == 1 && countLines("Device9Ex#") == 0, "no Direct3DCreate9Ex: the v1.0 device");
            check(e.deviceFlags == 4 && e.deviceText.find("Direct3DCreate9Ex failed") != std::string::npos, "Recon_GetDeviceInfo: requested, plain: " + e.deviceText);
        }
        if (selected("ex_device_create_fails"))
        {
            // CreateDeviceEx fails for all 6 x 6 colour / depth candidates of the hardware and the software pass (144 calls: every candidate is tried
            // with the flip model and then the copy swap effect -- a candidate whose copy swap chain fails as well did not fail because of the flip
            // model, so the next one tries the flip model again): the plain object and device.  (the fallback at once is the path of
            // [ClientImprovements] d3d9ExRetryCreate=0; with the key on a new 9Ex object is tried first -- w34_05_retry_create_transient)
            Env e = runScenario("ex_device_create_fails", "[ClientImprovements]\n\td3d9ExRetryCreate=0\n", [](MockConfig &m) { m.createDeviceFailures = 144; }, [](Env &) {});
            check(e.fatal.empty(), "no Fatal");
            check(e.deviceFlags == 4 && e.deviceText.find("CreateDeviceEx failed for every format") != std::string::npos, "a plain device after the 9Ex attempts: " + e.deviceText);
            check(countLinesWithBoth(".CreateDeviceEx(", "swap5") == 72 && countLinesWithBoth(".CreateDeviceEx(", "swap3") == 72,
                  "every candidate tries the flip model, then the copy swap effect (" + std::to_string(countLinesWithBoth(".CreateDeviceEx(", "swap5")) + " / " +
                  std::to_string(countLinesWithBoth(".CreateDeviceEx(", "swap3")) + ")");
        }
        if (selected("ex_device_first_candidate_fails"))
        {
            // the first candidate fails with both swap effects (a format the driver does not take, not the flip model): the next candidate gets the flip model
            Env e = runScenario("ex_device_first_candidate_fails", "", [](MockConfig &m) { m.createDeviceFailures = 2; }, [](Env &) { frame(); g_api->present(); });
            check(e.installed && e.fatal.empty(), "install: " + e.fatal);
            check(e.deviceFlags == 7, "Recon_GetDeviceInfo: a 9Ex flip model device from the second candidate (flags " + std::to_string(e.deviceFlags) + ": " + e.deviceText + ")");
        }
        if (selected("resources_no_managed"))
        {
            int bad = -1, texturesAtCreate = -1, texturesAtBind = -1, texturesAtRebind = -1, updatesAtBind = -1, partialUploads = -1, rewritten = -1;
            Env e = runScenario("resources_no_managed", "", [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                auto textures = []() { return countLines(".CreateTexture(") + countLines(".CreateCubeTexture("); };
                const int t0 = textures();
                Resources r;
                r.create();
                const int t1 = textures();
                texturesAtCreate = t1 - t0;
                r.bind();
                const int t2 = textures();
                texturesAtBind = t2 - t1;
                updatesAtBind = countLines(".UpdateTexture(");
                r.bind();                                                     // bound again: nothing new
                texturesAtRebind = textures() - t2;
                const int surfaceUpdates = countLines(".UpdateSurface(");
                // a part of level 1 written again after the first bind (as the radar map rewrites its texture): new texels, then the old ones again
                auto rewrite = [&](int salt) {
                    LockDataImage l(0x11, 0, 1, 8, 4, 16, 8, false);
                    r.tex->data()->lock(l.ptr());
                    for (int y = 0; y < 8; ++y) for (int x = 0; x < 64; ++x) l.bits()[y * l.pitch() + x] = pattern(salt, static_cast<size_t>((y + 4) * 128 + 32 + x));
                    r.tex->data()->unlock(l.ptr());
                };
                rewrite(9);
                std::vector<unsigned char> level1;
                rewritten = mockTextureLevelBytes(r.tex->d3d(), 1, level1) ? 0 : -1;
                for (size_t i = 0; rewritten == 0 && i < 32u * 16u * 4u; ++i)
                {
                    const size_t x = (i % 128) / 4, y = i / 128;
                    const bool inside = x >= 8 && x < 24 && y >= 4 && y < 12;
                    if (level1[i] != pattern(inside ? 9 : 1, i)) rewritten = 1;
                }
                rewrite(1);
                partialUploads = countLines(".UpdateSurface(") - surfaceUpdates;
                bad = r.mismatches();
                frame();
                g_api->present();
                r.destroy();
            });
            check(e.installed && e.fatal.empty(), "textures (2D, cube, render target, DXT through the staging conversion), vertex and index buffers without D3DPOOL_MANAGED: " + e.fatal);
            check(texturesAtCreate == 1, "only the render target has a device texture before it is drawn, as with D3DPOOL_MANAGED (" + std::to_string(texturesAtCreate) + ")");
            check(texturesAtBind == 6 && updatesAtBind == 3 && texturesAtRebind == 0, "the first bind makes the device copy of each texture from its heap copy ("
                  + std::to_string(texturesAtBind) + " creations, " + std::to_string(updatesAtBind) + " UpdateTexture)");
            check(partialUploads == 2 && countLinesWithBoth(".UpdateSurface(", "rect{8,4,24,12}") == 2, "a write after the first bind uploads the locked rectangle");
            check(rewritten == 0, "the device texture has the new texels in the rectangle and the old ones around it (" + std::to_string(rewritten) + ")");
            check(bad == 0, "the engine reads back what it wrote, and the D3DPOOL_DEFAULT objects hold it (mismatches " + std::to_string(bad) + ")");
        }
        if (selected("resets_keep_resources"))
        {
            int before = -1, after = -1, createsBefore = 0, createsAfter = 0;
            IDirect3DBaseTexture9 *textureBefore = nullptr, *textureAfter = nullptr;
            Env e = runScenario("resets_keep_resources", "", [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                Resources r;
                r.create();
                before = r.mismatches();
                textureBefore = r.tex->d3d();
                createsBefore = countLines(".CreateTexture(") + countLines(".CreateVertexBuffer(") + countLines(".CreateIndexBuffer(");
                g_api->setWindowedMode(false);                 // full screen: ResetEx with the display mode
                frame(); g_api->present();
                g_api->setWindowedMode(true);
                frame(); g_api->present();
                for (int i = 0; i < 10; ++i) { g_api->flushResources(true); frame(); g_api->present(); }
                g_api->resize(800, 600);
                frame(); g_api->present();
                g_api->resize(640, 480);
                createsAfter = countLines(".CreateTexture(") + countLines(".CreateVertexBuffer(") + countLines(".CreateIndexBuffer(");
                after = r.mismatches();
                textureAfter = r.tex->d3d();
                r.destroy();
            });
            check(e.installed && e.fatal.empty(), "mode switches, 10 full resets and 2 resizes without Fatal: " + e.fatal);
            check(countLines(".ResetEx(") == 14 && countLines("Device9Ex#1.Reset(") == 0, "every reset is a ResetEx (" + std::to_string(countLines(".ResetEx(")) + ")");
            check(countLinesWithBoth(".ResetEx(", "win0") == 1 && countLinesWithBoth(".ResetEx(", "swap1") == 1, "the full screen ResetEx has D3DSWAPEFFECT_DISCARD and a display mode");
            check(g_lost == 14 && g_restored == 14, "the engine's device lost / restored callbacks run around every reset (" + std::to_string(g_lost) + "/" + std::to_string(g_restored) + ")");
            check(before == 0 && after == 0, "the contents survive the resets");
            // (the dynamic vertex / index buffers and the two 512 x 512 textures of the render target support are created again by the plugin's own
            // restored handlers on every reset, as on v1.0: 4 creations a reset)
            check(createsAfter - createsBefore == 4 * 14 && textureBefore == textureAfter, "no texture or static buffer is created again: ResetEx keeps D3DPOOL_DEFAULT objects ("
                  + std::to_string(createsAfter - createsBefore) + " creations)");
            check(g_windowedChanges.size() >= 2 && g_windowedChanges[0] == 0 && g_windowedChanges[1] == 1, "the engine is told full screen, then windowed");
        }
        if (selected("live10_fatal_v1"))
        {
            // the v1.0 path: both Resets of setWindowedMode lost (2152 = D3DERR_DEVICELOST) -> the Fatal; kept with the key off
            Env e = runScenario("live10_fatal_v1", kKeyOff, [](MockConfig &m) { m.resetResults = { D3DERR_DEVICELOST, D3DERR_DEVICELOST }; }, [](Env &) { g_api->setWindowedMode(false); });
            check(e.fatal.find("Reset failed in setWindowedMode 2152 2152") != std::string::npos, "the v1.0 path keeps the original's Fatal (" + e.fatal + ")");
        }
        if (selected("live10_ex"))
        {
            Env e = runScenario("live10_ex", "", [](MockConfig &m) { m.resetResults = { D3DERR_DEVICELOST, D3DERR_DEVICELOST, D3D_OK }; }, [](Env &) {
                g_api->setWindowedMode(false);
                frame();
                g_api->present();
            });
            check(e.fatal.empty(), "the 9Ex device retries the lost ResetEx instead of the Fatal: " + e.fatal);
            check(countLines(".ResetEx(") == 3 && !g_windowedChanges.empty() && g_windowedChanges.back() == 0, "full screen after the third ResetEx");
        }
        if (selected("mode_switch_refused"))
        {
            Env e = runScenario("mode_switch_refused", "", [](MockConfig &m) { m.resetResults = { D3DERR_INVALIDCALL, D3D_OK }; }, [](Env &) {
                g_api->setWindowedMode(false);
                frame();
                check(g_api->present(), "the windowed device presents after the refused switch");
            });
            check(e.fatal.empty(), "a full screen mode the device refuses keeps the windowed mode: " + e.fatal);
            check(countLines(".ResetEx(") == 2 && g_windowedChanges.size() == 1 && g_windowedChanges[0] == 1, "back to windowed, and the engine is told so");
            check(g_lost == 1 && g_restored == 1, "one lost / restored pair");
        }
        if (selected("fullscreen_reset_refused"))
        {
            // a forced reset of the full screen mode is refused twice: the windowed mode is the last resort
            Env e = runScenario("fullscreen_reset_refused", "", [](MockConfig &m) { m.resetResults = { D3DERR_INVALIDCALL, D3DERR_NOTAVAILABLE, D3D_OK }; }, [](Env &) {
                g_api->flushResources(true);
                frame();
                g_api->present();
            }, false);
            check(e.installed && e.fatal.empty(), "no Fatal: " + e.fatal);
            check(countLines(".ResetEx(") == 3 && countLinesWithBoth(".ResetEx(", "win1") == 1 && !g_windowedChanges.empty() && g_windowedChanges.back() == 1, "windowed after the full screen resets failed");
        }
        if (selected("transient_reset"))
        {
            Env e = runScenario("transient_reset", "", [](MockConfig &m) { m.resetResults = { D3DERR_DEVICELOST, D3DERR_DEVICELOST, D3DERR_DEVICELOST, D3DERR_DEVICELOST, D3D_OK }; }, [](Env &) {
                g_api->resize(800, 600);
            });
            check(e.fatal.empty() && countLines(".ResetEx(") == 5, "a resize whose ResetEx is lost four times succeeds on the fifth: " + e.fatal);
        }
        if (selected("present_results"))
        {
            int bad = -1, recreated = -1, before = 0, after = 0;
            Env e = runScenario("present_results", "", [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                Resources r;
                r.create();
                r.bind();
                before = MockTrace::idOf(r.tex->d3d());
                frame();
                g_mockConfig.presentResults = { S_PRESENT_OCCLUDED };
                check(g_api->present(), "S_PRESENT_OCCLUDED is a presented frame");
                check(countLines(".ResetEx(") == 0, "no reset for an occluded window");
                frame();
                g_mockConfig.adapterFormat = D3DFMT_R5G6B5;                  // a real change of the desktop's format (one without a change keeps presenting)
                g_mockConfig.presentResults = { S_PRESENT_MODE_CHANGED };
                check(!g_api->present(), "S_PRESENT_MODE_CHANGED: the frame resets the swap chain");
                check(countLines(".ResetEx(") == 1 && g_lost == 1 && g_restored == 1 && g_api->wasDeviceReset(), "one ResetEx with the callbacks, wasDeviceReset");
                frame();
                check(g_api->present() && !g_api->wasDeviceReset(), "the next frame presents");
                const int createsBefore = countLines(".CreateTexture(") + countLines(".CreateCubeTexture(") + countLines(".CreateVertexBuffer(") + countLines(".CreateIndexBuffer(");
                frame();
                g_mockConfig.presentResults = { D3DERR_DEVICEHUNG };
                check(!g_api->present(), "D3DERR_DEVICEHUNG: the device is recovered");
                const int createsAfter = countLines(".CreateTexture(") + countLines(".CreateCubeTexture(") + countLines(".CreateVertexBuffer(") + countLines(".CreateIndexBuffer(");
                recreated = createsAfter - createsBefore;
                check(r.tex->d3d() == nullptr, "after the recovery a texture waits for its next bind");
                bad = r.mismatches();                                         // (binds)
                after = MockTrace::idOf(r.tex->d3d());
                frame();
                g_mockConfig.presentResults = { D3DERR_DEVICELOST };
                g_mockConfig.checkDeviceStateResults = { D3DERR_DEVICELOST };
                const int resets = countLines(".ResetEx(");
                check(!g_api->present() && countLines(".ResetEx(") == resets, "D3DERR_DEVICELOST that cannot be reset yet: no reset (as v1.0)");
                g_mockConfig.presentResults = { D3DERR_DEVICELOST };
                g_mockConfig.checkDeviceStateResults = { D3D_OK };
                check(!g_api->present() && countLines(".ResetEx(") == resets + 1, "D3DERR_DEVICELOST that can be reset: ResetEx");
                frame();
                check(g_api->present(), "presenting again");
                r.destroy();
            });
            check(e.fatal.empty(), "no Fatal: " + e.fatal);
            // the render target texture, 1 vertex buffer, 1 index buffer + the quad index buffer; then the restored handlers: the 2 dynamic buffers and the 2
            // textures of the render target support (the other textures get their device copies again on their next bind, in mismatches())
            check(recreated == 1 + 1 + 1 + 1 + 2 + 2, "a hung device gets every D3DPOOL_DEFAULT object again (" + std::to_string(recreated) + " creations)");
            check(before != 0 && after != 0 && before != after && bad == 0, "the textures and buffers are new objects with the contents of their system memory copies (mismatches "
                  + std::to_string(bad) + ")");
            check(countLines(".UpdateTexture(") == 6, "the textures were filled from their heap copies, at the first bind and again after the recovery");
        }
        if (selected("device_removed"))
        {
            Env e = runScenario("device_removed", "", [](MockConfig &m) { m.presentResults = { D3DERR_DEVICEREMOVED }; }, [](Env &) { frame(); g_api->present(); });
            check(e.fatal.find("Direct3D 9Ex device removed 2160") != std::string::npos, "a removed device is a Fatal (" + e.fatal + ")");
        }
        if (selected("display_mode_change"))
        {
            // the desktop becomes smaller than the window (WM_DISPLAYCHANGE -> displayModeChanged): as v1.0 the device goes full screen (beginScene sees it first)
            Env e = runScenario("display_mode_change", "", nullptr, [](Env &) {
                frame(); g_api->present();
                g_mockConfig.adapterWidth = 320; g_mockConfig.adapterHeight = 240;
                g_api->displayModeChanged();
                frame();
                check(countLinesWithBoth(".ResetEx(", "win0") == 1, "beginScene switched to full screen");
                check(g_api->present(), "full screen presents");
            });
            check(e.fatal.empty() && countLinesWithBoth(".ResetEx(", "win0") == 1 && !g_windowedChanges.empty() && g_windowedChanges.back() == 0, "full screen after the desktop became too small: " + e.fatal);
        }
        if (selected("display_mode_change_refused"))
        {
            Env e = runScenario("display_mode_change_refused", "", [](MockConfig &m) { m.resetResults = { D3DERR_NOTAVAILABLE, D3D_OK }; }, [](Env &) {
                g_mockConfig.adapterWidth = 320; g_mockConfig.adapterHeight = 240;
                g_api->displayModeChanged();
                frame();
                g_api->present();
                frame();
                g_api->present();
            });
            check(e.fatal.empty(), "no Fatal (and no endless switching) when the full screen mode is refused: " + e.fatal);
            check(countLines(".ResetEx(") == 2 && !g_windowedChanges.empty() && g_windowedChanges.back() == 1, "the windowed mode that works is kept");
        }
        if (selected("screenshot_flip"))
        {
            char temp[MAX_PATH];
            GetTempPathA(MAX_PATH, temp);
            const std::string name = std::string(temp) + "w31_03_mock_shot_" + std::to_string(GetCurrentProcessId());
            bool written = false;
            Env e = runScenario("screenshot_flip", kBackBufferShots, [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                frame();
                written = g_api->screenShot(GSSF_tga, 80, name.c_str());
                g_api->present();
            });
            FILE *f = fopen((name + ".tga").c_str(), "rb");
            long size = 0;
            if (f) { fseek(f, 0, SEEK_END); size = ftell(f); fclose(f); remove((name + ".tga").c_str()); }
            check(e.fatal.empty() && written && size == 18 + 640 * 480 * 4, "a back buffer screen shot under the flip model (no lockable back buffer): " + e.fatal);
            check(countLinesWithBoth(".CreateDeviceEx(", "flags0") == 1 && countLines(".GetRenderTargetData(") == 1, "the back buffer is copied to system memory");
        }
        if (selected("render_target_copy"))
        {
            bool copied = false;
            Env e = runScenario("render_target_copy", "", [](MockConfig &m) { m.realSurfaces = true; }, [&](Env &) {
                Resources r;
                r.create();
                r.bind();
                g_api->beginScene();
                g_api->setRenderTarget(reinterpret_cast<Texture *>(r.tex->ptr()), 6, 0);
                g_api->clearViewport(true, 0xff00ff00u, false, 1.0f, false, 0);
                const int updates = countLines(".UpdateSurface(");
                copied = g_api->copyRenderTargetToNonRenderTargetTexture();
                check(countLines(".UpdateSurface(") == updates + 1, "the copy is stored in the heap copy and uploaded to the device texture");
                g_api->setRenderTarget(nullptr, 6, 0);
                g_api->endScene();
                g_api->present();
                r.destroy();
            });
            check(e.fatal.empty() && copied, "copyRenderTargetToNonRenderTargetTexture into a D3DPOOL_DEFAULT texture: " + e.fatal);
        }
        if (selected("cursor"))
        {
            bool set = false;
            Env e = runScenario("cursor", "", nullptr, [&](Env &) {
                TextureImage cursor(false, 32, 32, 1);
                const TextureFormat argb[1] = { static_cast<TextureFormat>(0) };
                cursor.data() = g_api->createTextureData(*reinterpret_cast<const Texture *>(cursor.ptr()), argb, 1);
                set = g_api->setMouseCursor(*reinterpret_cast<const Texture *>(cursor.ptr()), 2, 3);
                delete cursor.data();
            });
            check(e.fatal.empty() && set && countLines(".SetCursorProperties(2,3,") == 1, "the hardware cursor comes from the texture's system memory copy: " + e.fatal);
        }
        runW32_02(selected);
        runW33_02(selected);
        runW34_05(selected);
    }
}

int main(int argc, char **argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    std::string only;
    for (int i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--recon") && i + 1 < argc) g_recon = argv[++i];
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (!strcmp(argv[i], "--dump")) g_dump = true;
    }
    if (g_recon.empty()) { printf("usage: w31_03_d3d9ex_mock_test --recon <recon_s207_r.dll> [--only <scenario>] [--dump]\n"); return 2; }
    char full[MAX_PATH];
    if (_fullpath(full, g_recon.c_str(), MAX_PATH)) g_recon = full;
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);           // the full screen switches run against the mock (the window imports are faked)
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "W31_03_MockTestWindow";
    RegisterClassA(&wc);
    g_window = CreateWindowExA(WS_EX_NOACTIVATE, wc.lpszClassName, "w31_03_d3d9ex_mock_test", WS_OVERLAPPEDWINDOW, 0, 0, 656, 519, nullptr, nullptr, wc.hInstance, nullptr);   // never shown
    if (!g_window) { printf("FAIL: cannot create the window\n"); return 1; }
    DllExportServices::setFatalHandler(testFatal);
    DllExportServices::setEngineHooks(&g_hooks);
    DllExportServices::setTraceSink(traceSink);
    runAll(only);
    DestroyWindow(g_window);
    printf("%d checks, %d failures -> %s\n", g_checks, g_failures, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
