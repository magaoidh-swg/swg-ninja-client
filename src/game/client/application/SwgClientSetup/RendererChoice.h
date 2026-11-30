// RendererChoice.h -- can the client use the Vulkan renderer on this machine?  (x64 only; new code, no counterpart in the original setup program.)
//
// The client's Vulkan renderer is DXVK: the Direct3D 9 plugin runs on DXVK's d3d9.dll instead of the system's (src/client/graphics/Direct3d9/
// Direct3d9Renderer.cpp).  That needs two things, and this is the check for both: a Vulkan driver (its loader vulkan-1.dll) and the DXVK library beside the
// client.  The Graphics page offers "Vulkan (DXVK)" only when this says usable; the Information page shows the two findings.  Nothing is created: no
// Vulkan instance, no window, no device.
#ifndef SWG_CLIENT_SETUP_RENDERER_CHOICE_H
#define SWG_CLIENT_SETUP_RENDERER_CHOICE_H

#include <string>

namespace RendererChoice
{
    struct Probe
    {
        bool usable = false;          // loaderFound && libraryFound
        std::wstring reason;          // !usable: the sentence for the label next to the greyed out choice
        bool loaderFound = false;     // the Vulkan loader (vulkan-1.dll) loads: a Vulkan driver is installed
        bool libraryFound = false;    // the DXVK library exists
        std::wstring libraryPath;     // where the DXVK library is looked for
    };

    // Runs the check.  `loader`: the Vulkan loader to load (nullptr: vulkan-1.dll); `library`: the DXVK library (nullptr: dxvkLibraryPath()).  The tests
    // name missing ones.
    Probe run(const wchar_t *loader = nullptr, const wchar_t *library = nullptr);
    // Cached: the first call runs the check (the loader named by SWG_SETUP_VULKAN_LIBRARY when that variable is set -- a way to see the greyed out
    // state), later calls return the result.
    const Probe &get();

    // The text of the two renderer rows of the Information page: "installed" / "not available"; the DXVK library's path / "not installed".
    std::wstring loaderRowText(const Probe &p);
    std::wstring libraryRowText(const Probe &p);

    // The DXVK library the client would load: SWG_DXVK_DLL when that variable is set, otherwise <this program's folder>\dxvk\d3d9.dll (the setup
    // program sits beside the client; the same rule as Direct3d9Renderer.cpp).
    std::wstring dxvkLibraryPath();
}

#endif
