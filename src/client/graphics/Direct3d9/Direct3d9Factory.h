// Direct3d9Factory.h -- the one place where the graphics plugin makes its Direct3D 9 object (new code, no counterpart in the original, which calls
// Direct3DCreate9 / Direct3DCreate9Ex in place).
//
// The plugin makes its IDirect3D9 / IDirect3D9Ex in five places (Direct3d9Device.cpp: two Direct3DCreate9; Direct3d9Ex.cpp: three Direct3DCreate9Ex); they
// all call these macros.
//   x86: the macros ARE the two calls they replace (the same arguments, no function), so the object code of the plugin is what it was.
//   x64: the object comes from the renderer hook when one is installed and it hands out an object -- Direct3d9Renderer.cpp installs it for
//        [ClientImprovements] renderer=vulkan (a Direct3D 9 object made by DXVK) -- otherwise from the system's Direct3D 9.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>

namespace Direct3d9Factory
{
    IDirect3D9 *create();                              // the hook's object, or Direct3DCreate9(D3D_SDK_VERSION); NULL when that fails
    HRESULT createEx(IDirect3D9Ex **object);           // the hook's object, or Direct3DCreate9Ex(D3D_SDK_VERSION, object)

    // The renderer hook: returns the Direct3D 9 object of another implementation (`ex`: it must also implement IDirect3D9Ex), or NULL for the system's
    // Direct3D 9.  Without a hook (the unit tests of the factory) the system's Direct3D 9 is always used.
    typedef IDirect3D9 *(*RendererHook)(bool ex);
    void setRendererHook(RendererHook hook);
}

// What the plugin calls:  SWG_D3D9_CREATE() -> IDirect3D9 *,  SWG_D3D9_CREATE_EX(IDirect3D9Ex **) -> HRESULT
#define SWG_D3D9_CREATE() Direct3d9Factory::create()
#define SWG_D3D9_CREATE_EX(object) Direct3d9Factory::createEx(object)
