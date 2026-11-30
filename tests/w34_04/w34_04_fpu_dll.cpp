// w34_04_fpu_dll.cpp -- test support: a DLL whose start-up sets the loading thread's x87 precision to 64 bits and leaves it there, as the C runtime
// start-up of an older DLL sets 53 bits (s207_r.dll, Direct3d9Support.cpp shaderCompiler).  w34_04_x87_shadow_test loads it to check that the main thread's
// control word shadow ([ClientImprovements] fastFpuControl) is switched off by the load.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <float.h>

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        unsigned ignored = 0;
        _controlfp_s(&ignored, _PC_64, _MCW_PC);
    }
    return TRUE;
}

extern "C" __declspec(dllexport) int w34_04_fpu_dll_marker() { return 3404; }
