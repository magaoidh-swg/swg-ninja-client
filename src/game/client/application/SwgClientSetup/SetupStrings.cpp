// SetupStrings.cpp -- see SetupStrings.h.
#include "SetupStrings.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
    HINSTANCE s_module = nullptr;
}

namespace SetupStrings
{

void setResourceModule(HINSTANCE__ *module)
{
    s_module = module;
}

HINSTANCE__ *getResourceModule()
{
    return s_module ? s_module : GetModuleHandleW(nullptr);
}

std::wstring load(unsigned int id)
{
    const wchar_t *text = nullptr;
    // nBufferMax == 0 returns a read-only pointer into the resource (the length is the return value): no truncation
    const int length = LoadStringW(getResourceModule(), id, reinterpret_cast<LPWSTR>(&text), 0);
    if (length <= 0 || !text)
        return std::wstring();
    return std::wstring(text, static_cast<size_t>(length));
}

}
