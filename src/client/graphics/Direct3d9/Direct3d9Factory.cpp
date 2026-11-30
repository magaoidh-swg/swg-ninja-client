// Direct3d9Factory.cpp -- see Direct3d9Factory.h.  x64 only (CMake compiles the file into the plugin only for x64).
#include "Direct3d9Factory.h"


namespace Direct3d9Factory
{
    namespace
    {
        RendererHook s_rendererHook = nullptr;   // Direct3d9Renderer.cpp ([ClientImprovements] renderer)
    }

    void setRendererHook(RendererHook hook)
    {
        s_rendererHook = hook;
    }

    IDirect3D9 *create()
    {
        if (s_rendererHook)
            if (IDirect3D9 *object = s_rendererHook(false))
                return object;
        return Direct3DCreate9(D3D_SDK_VERSION);
    }

    HRESULT createEx(IDirect3D9Ex **object)
    {
        if (s_rendererHook && object)
            if (IDirect3D9 *hooked = s_rendererHook(true))
            {
                // the hook made an object that implements IDirect3D9Ex (ex = true); hand out that interface
                IDirect3D9Ex *ex = nullptr;
                const HRESULT hr = hooked->QueryInterface(__uuidof(IDirect3D9Ex), reinterpret_cast<void **>(&ex));
                hooked->Release();
                if (SUCCEEDED(hr) && ex)
                {
                    *object = ex;
                    return S_OK;
                }
            }
        return Direct3DCreate9Ex(D3D_SDK_VERSION, object);
    }
}
