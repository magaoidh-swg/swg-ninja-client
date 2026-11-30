// RendererChoice.cpp -- see RendererChoice.h.
#include "RendererChoice.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

namespace
{
    bool fileExists(const std::wstring &path)
    {
        if (path.empty())
            return false;
        const DWORD attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    // The loader is loaded and released again: that it loads is all the setup program needs to know.
    bool loaderLoads(const wchar_t *loader)
    {
        const HMODULE module = LoadLibraryW(loader);
        if (!module)
            return false;
        FreeLibrary(module);
        return true;
    }
}

namespace RendererChoice
{

std::wstring dxvkLibraryPath()
{
    std::wstring path(32768, L'\0');
    DWORD n = GetEnvironmentVariableW(L"SWG_DXVK_DLL", &path[0], static_cast<DWORD>(path.size()));
    if (n > 0 && n < path.size())
    {
        path.resize(n);
        return path;
    }
    n = GetModuleFileNameW(nullptr, &path[0], static_cast<DWORD>(path.size()));
    if (n == 0 || n >= path.size())
        return std::wstring();
    path.resize(n);
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
        return std::wstring();
    return path.substr(0, slash + 1) + L"dxvk\\d3d9.dll";
}

Probe run(const wchar_t *loader, const wchar_t *library)
{
    Probe p;
    p.libraryPath = library ? std::wstring(library) : dxvkLibraryPath();
    p.loaderFound = loaderLoads(loader ? loader : L"vulkan-1.dll");
    p.libraryFound = fileExists(p.libraryPath);
    p.usable = p.loaderFound && p.libraryFound;
    if (!p.loaderFound)
        p.reason = L"Vulkan is not available: no Vulkan driver is installed (vulkan-1.dll).";
    else if (!p.libraryFound)
        p.reason = L"Vulkan is not available: the DXVK library dxvk\\d3d9.dll is missing beside the client.";
    return p;
}

const Probe &get()
{
    static bool done = false;
    static Probe probe;
    if (!done)
    {
        done = true;
        wchar_t loader[MAX_PATH] = {};
        const DWORD n = GetEnvironmentVariableW(L"SWG_SETUP_VULKAN_LIBRARY", loader, MAX_PATH);
        probe = run(n > 0 && n < MAX_PATH ? loader : nullptr);
    }
    return probe;
}

std::wstring loaderRowText(const Probe &p)
{
    return p.loaderFound ? L"installed" : L"not available";
}

std::wstring libraryRowText(const Probe &p)
{
    return p.libraryFound ? p.libraryPath : L"not installed";
}

}
