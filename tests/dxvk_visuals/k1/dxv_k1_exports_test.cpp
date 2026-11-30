// dxv_k1_exports_test.cpp -- the game finds the plugin's two marker exports (Recon_SceneLayer, SceneLayerApi.h; Recon_ShadowAlpha,
// ShadowAlphaApi.h) through the same code the client runs (Graphics::sceneLayer / Graphics::shadowAlpha, src/client/graphics/core).
//
// Graphics looks the exports up in the module of the installed Gl_api's verify slot.  This program installs a recording Gl_api table (no device, no
// window) and points its verify slot at:
//   1. this program, which exports a counting Recon_SceneLayer / Recon_ShadowAlpha of its own: both are called once per Graphics call with the game's
//      arguments, and their answers come back (the lookup and the call path);
//   2. recon_s207_r.dll (--plugin): both exports are found (Graphics answers the plugin's 0, not -1 for "no export"), this program's are no longer called,
//      and the plugin answers 0 with every key at its default -- the scene target and the soft shadows are off;
//   3. a module without the exports (kernel32.dll, as another plugin or the original s207_r.dll): -1, nothing is called;
// and before any install Graphics answers -1.  The lookup is made again at every install.  Also the plugin file's own exports (GetProcAddress).
// Exit code 0 = pass, 1 = fail, 77 = skipped (no --plugin file).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "GraphicsDiffSupport.h"   // RecordingApi (tests/clientGraphics)
#include "SceneLayerApi.h"
#include "ShadowAlphaApi.h"
#include "clientGraphics/Graphics.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    // what this program's own exports saw
    int g_sceneLayerCalls = 0, g_sceneLayerEvent = 0;
    int g_shadowAlphaCalls = 0;
    unsigned g_shadowArgb = 0;
    int g_shadowRect[4] = {};
}

extern "C" __declspec(dllexport) int __cdecl Recon_SceneLayer(int event)
{
    ++g_sceneLayerCalls;
    g_sceneLayerEvent = event;
    return 7;
}

extern "C" __declspec(dllexport) int __cdecl Recon_ShadowAlpha(unsigned argb, int x0, int y0, int width, int height)
{
    ++g_shadowAlphaCalls;
    g_shadowArgb = argb;
    g_shadowRect[0] = x0;
    g_shadowRect[1] = y0;
    g_shadowRect[2] = width;
    g_shadowRect[3] = height;
    return 5;
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::string pluginPath;
    for (int i = 1; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "--plugin") == 0) pluginPath = argv[++i];
    if (pluginPath.empty() || GetFileAttributesA(pluginPath.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        std::printf("SKIP: no plugin file (--plugin <recon_s207_r.dll>)\n");
        return 77;
    }

    // before any install: no plugin, nothing to call
    check(Graphics::sceneLayer(SceneLayerApi::E_uiBegins) == -1, "no plugin installed: sceneLayer answers -1");
    check(Graphics::shadowAlpha(0xff000000u, 0, 0, 640, 480) == -1, "no plugin installed: shadowAlpha answers -1");

    // the plugin file's exports (loaded as Graphics::install loads it; nothing of it is installed)
    HMODULE plugin = LoadLibraryA(pluginPath.c_str());
    check(plugin != nullptr, "the plugin loads: " + pluginPath);
    if (!plugin)
    {
        std::printf("dxv_k1_exports_test: %d checks, %d failures\n", g_checks, g_failures);
        return 1;
    }
    typedef const Gl_api *(__cdecl *GetApiFunction)(void);
    const GetApiFunction getApi = reinterpret_cast<GetApiFunction>(GetProcAddress(plugin, "GetApi"));
    const SceneLayerApi::SceneLayerFunction pluginSceneLayer =
        reinterpret_cast<SceneLayerApi::SceneLayerFunction>(GetProcAddress(plugin, SWG_SCENE_LAYER_EXPORT));
    const ShadowAlphaApi::ShadowAlphaFunction pluginShadowAlpha =
        reinterpret_cast<ShadowAlphaApi::ShadowAlphaFunction>(GetProcAddress(plugin, SWG_SHADOW_ALPHA_EXPORT));
    check(getApi != nullptr, "the plugin exports GetApi");
    check(pluginSceneLayer != nullptr, "the plugin exports " SWG_SCENE_LAYER_EXPORT);
    check(pluginShadowAlpha != nullptr, "the plugin exports " SWG_SHADOW_ALPHA_EXPORT);
    if (pluginSceneLayer)
        check(pluginSceneLayer(SceneLayerApi::E_uiBegins) == 0 && pluginSceneLayer(SceneLayerApi::E_frameBegins) == 0, "the plugin's Recon_SceneLayer answers 0");
    if (pluginShadowAlpha)
        check(pluginShadowAlpha(0x80102030u, 0, 0, 0, 0) == 0 && pluginShadowAlpha(0x80102030u, 0, 0, 1280, 720) == 0,
              "the plugin's Recon_ShadowAlpha answers 0 (shadowSoftness at its default)");
    const Gl_api *const pluginApi = getApi ? getApi() : nullptr;
    check(pluginApi && pluginApi->verify, "the plugin's GetApi gives a verify slot");

    Gl_api table = RecordingApi::make();
    RecordingApi::log().clear();

    // 1. the verify slot in this program: this program's exports are the ones found
    check(Graphics::installApi(&table), "install of the recording table");
    check(Graphics::sceneLayer(SceneLayerApi::E_uiBegins) == 7, "sceneLayer answers what the export answered");
    check(g_sceneLayerCalls == 1 && g_sceneLayerEvent == SceneLayerApi::E_uiBegins, "Recon_SceneLayer called once with E_uiBegins");
    check(Graphics::shadowAlpha(0x80102030u, 16, 32, 1248, 688) == 5, "shadowAlpha answers what the export answered");
    check(g_shadowAlphaCalls == 1 && g_shadowArgb == 0x80102030u && g_shadowRect[0] == 16 && g_shadowRect[1] == 32 && g_shadowRect[2] == 1248 &&
          g_shadowRect[3] == 688, "Recon_ShadowAlpha called once with the colour and the rectangle");
    const size_t slotCalls = RecordingApi::log().size();
    Graphics::sceneLayer(SceneLayerApi::E_uiBegins);
    Graphics::shadowAlpha(0x80102030u, 16, 32, 1248, 688);
    check(g_sceneLayerCalls == 2 && g_shadowAlphaCalls == 2, "every call reaches the export (the lookup is kept)");
    check(RecordingApi::log().size() == slotCalls, "the markers call no Gl_api slot");

    // 2. the verify slot in the plugin (set after the install: the recording verify answered it, the plugin is not installed)
    if (pluginApi && pluginApi->verify)
    {
        check(Graphics::installApi(&table), "second install of the recording table");
        table.verify = pluginApi->verify;
        const int sceneCallsBefore = g_sceneLayerCalls, shadowCallsBefore = g_shadowAlphaCalls;
        check(Graphics::sceneLayer(SceneLayerApi::E_uiBegins) == 0, "with the plugin: sceneLayer answers the plugin's 0 (found, not -1)");
        check(Graphics::shadowAlpha(0x80102030u, 0, 0, 1280, 720) == 0, "with the plugin: shadowAlpha answers the plugin's 0 (found, not -1)");
        check(g_sceneLayerCalls == sceneCallsBefore && g_shadowAlphaCalls == shadowCallsBefore, "with the plugin: this program's exports are not called");
    }

    // 3. a module without the exports
    {
        const HMODULE kernel = GetModuleHandleA("kernel32.dll");
        const FARPROC inKernel = kernel ? GetProcAddress(kernel, "GetTickCount") : nullptr;
        check(inKernel != nullptr, "an address in kernel32.dll");
        if (inKernel)
        {
            table = RecordingApi::make();
            check(Graphics::installApi(&table), "third install of the recording table");
            table.verify = reinterpret_cast<bool (__cdecl *)()>(reinterpret_cast<void *>(inKernel));
            const int sceneCallsBefore = g_sceneLayerCalls, shadowCallsBefore = g_shadowAlphaCalls;
            check(Graphics::sceneLayer(SceneLayerApi::E_uiBegins) == -1, "a module without the export: sceneLayer answers -1");
            check(Graphics::shadowAlpha(0x80102030u, 0, 0, 1280, 720) == -1, "a module without the export: shadowAlpha answers -1");
            check(g_sceneLayerCalls == sceneCallsBefore && g_shadowAlphaCalls == shadowCallsBefore, "nothing is called");
        }
    }

    std::printf("dxv_k1_exports_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
