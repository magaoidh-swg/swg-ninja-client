// fake_dxvk_d3d9.cpp -- a stand-in for DXVK's d3d9.dll for the mock test.
// The plugin loads DXVK by the full path of SWG_DXVK_DLL and makes its objects with the library's Direct3DCreate9 / Direct3DCreate9Ex; this library forwards
// both to the tracing mock of the test program that loaded the plugin (its exports Hdr23MockCreate9 / Hdr23MockCreate9Ex), so the plugin sees the mock
// as DXVK -- with no seam in the product.  Test code only; no Direct3D header is needed here (the objects pass through as pointers).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    template <class F> F hostFunction(const char *name)
    {
        return reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(nullptr), name)));
    }
}

extern "C" __declspec(dllexport) void *__stdcall Direct3DCreate9(unsigned sdkVersion)
{
    typedef void *(__stdcall * Create)(unsigned);
    const Create create = hostFunction<Create>("Hdr23MockCreate9");
    return create ? create(sdkVersion) : nullptr;
}

extern "C" __declspec(dllexport) long __stdcall Direct3DCreate9Ex(unsigned sdkVersion, void **out)
{
    typedef long(__stdcall * CreateEx)(unsigned, void **);
    const CreateEx create = hostFunction<CreateEx>("Hdr23MockCreate9Ex");
    if (!create)
    {
        if (out)
            *out = nullptr;
        return static_cast<long>(0x8876086Au);   // D3DERR_NOTAVAILABLE
    }
    return create(sdkVersion, out);
}
