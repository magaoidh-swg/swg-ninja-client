// services, configuration and format tables of s207_r.dll
// Direct3d9Support.cpp
//
//   readConfig            [Direct3d9] ConfigFile keys
//   formatName            D3DFORMAT -> "D3DFMT_xxx"
//   adapterFormatFor      back buffer format -> display (adapter) format
//   colorFormatCandidates (colorBits, alphaBits) -> zero-terminated D3DFORMAT list (static tables)
//   depthBitsOf / stencilBitsOf
//   depthFormatCandidates
//   delay-load hook of "dllexport.dll" -> replaced by resolveServices() (GetProcAddress on the exe)
#include "Direct3d9Internal.h"

#include <float.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <intrin.h>

namespace Direct3d9
{
    Services svc = {};
    ConfigData config = {};

    // The original binds the plugin's imports through its delay-load hook (dliNotePreLoadLibrary for "dllexport.dll" ->
    // GetModuleHandleA(NULL)); we resolve the same exported names on the host module.
    bool resolveServices()
    {
        HMODULE exe = GetModuleHandleA(nullptr);
        bool ok = true;
        auto get = [&](const char *mangled, auto &fn) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(exe, mangled));
            if (!fn) ok = false;
        };
        get("?printf@Report@@SAXPBDZZ", svc.reportPrintf);
        get("?setFlags@Report@@SAXH@Z", svc.reportSetFlags);
        get("?Warning@@YAXPBDZZ", svc.warning);
        get("?Fatal@@YAXPBDZZ", svc.fatal);
        get("?addStaticText@CrashReportInformation@@SAXPBDZZ", svc.addStaticText);
        get("?getKeyBool@ConfigFile@@SA_NPBD0_N@Z", svc.getKeyBool);
        get("?getKeyInt@ConfigFile@@SAHPBD0H@Z", svc.getKeyInt);
        get("?getVerboseHardwareLogging@ConfigSharedFoundation@@SA_NXZ", svc.verboseHardwareLogging);
        get("?setLastError@Graphics@@SAXPBD0@Z", svc.setLastError);
        get("?setSupported@TextureFormatInfo@@SAXW4TextureFormat@@_N@Z", svc.setTextureFormatSupported);
        get("?allocate@MemoryManager@@SAPAXIK_N0@Z", svc.memoryAllocate);
        get("?free@MemoryManager@@SAXPAX_N@Z", svc.memoryFree);
        get("??0StaticIndexBuffer@@QAE@H@Z", svc.constructStaticIndexBuffer);
        get("?getTransform_o2w@Object@@QBEABVTransform@@XZ", svc.getTransformObjectToWorld);
        get("?fetch@Texture@@QBEXXZ", svc.textureFetch);
        get("?release@Texture@@QBEXXZ", svc.textureRelease);
        get("?getInfo@TextureFormatInfo@@SAABU1@W4TextureFormat@@@Z", svc.textureFormatInfo);
        get("?isFataling@ExitChain@@SA_NXZ", svc.isFataling);
        get("?containsPrecalculatedVertexLighting@StaticShader@@QBE_NXZ", svc.shaderContainsPrecalculatedVertexLighting);
        get("?getAlphaTestReferenceValue@StaticShader@@QBE_NKAAE@Z", svc.shaderGetAlphaTestReferenceValue);
        get("?getMaterial@StaticShader@@QBE_NKAAVMaterial@@@Z", svc.shaderGetMaterial);
        get("?getStencilReferenceValue@StaticShader@@QBE_NKAAK@Z", svc.shaderGetStencilReferenceValue);
        get("?getTextureCoordinateSet@StaticShader@@QBE_NKAAE@Z", svc.shaderGetTextureCoordinateSet);
        get("?getTextureData@StaticShader@@QBE_NKAAUTextureData@StaticShaderTemplate@@@Z", svc.shaderGetTextureData);
        get("?getTextureFactor@StaticShader@@QBE_NKAAK@Z", svc.shaderGetTextureFactor);
        get("?getTextureScroll@StaticShader@@QBE_NKAAUTextureScroll@StaticShaderTemplate@@@Z", svc.shaderGetTextureScroll);
        get("??0Material@@QAE@XZ", svc.materialConstruct);
        get("??1Material@@QAE@XZ", svc.materialDestruct);
        get("?open@TreeFile@@SAPAVAbstractFile@@PBDW4PriorityType@2@_N@Z", svc.treeFileOpen);
        svc.ok = ok;
        return ok;
    }

    namespace
    {
        HMODULE s_compilerProvider = nullptr;
        ShaderCompiler s_compiler = {};
        // RVAs of the statically linked D3DX entry points inside the original s207_r.dll.  D3DXAssembleShader is not used any
        // more (ShaderAssembler.cpp); its thunk is still checked to recognise the original dll.
        const size_t kAssembleShaderRva = 0x4f42e;
        const size_t kCompileShaderRva = 0x4f9db;
        const unsigned char kThunkPrologue[5] = { 0x8b, 0xff, 0x55, 0x8b, 0xec };       // mov edi, edi / push ebp / mov ebp, esp
    }

    const ShaderCompiler *shaderCompiler()
    {
        if (s_compilerProvider)
            return &s_compiler;
        // The provider's C runtime start-up resets the x87 control word (53-bit precision); the thread keeps the word Direct3D set for the device
        unsigned control = 0;
        _controlfp_s(&control, 0, 0);
        HMODULE module = LoadLibraryA("s207_r.dll");
        unsigned ignored = 0;
        _controlfp_s(&ignored, control, _MCW_PC | _MCW_RC | _MCW_EM);
        if (!module)
            return nullptr;
        const unsigned char *base = reinterpret_cast<const unsigned char *>(module);
        if (std::memcmp(base + kAssembleShaderRva, kThunkPrologue, sizeof(kThunkPrologue)) != 0 || std::memcmp(base + kCompileShaderRva, kThunkPrologue, sizeof(kThunkPrologue)) != 0)
        {
            FreeLibrary(module);                                  // some other s207_r.dll
            return nullptr;
        }
        s_compilerProvider = module;
        s_compiler.compile = reinterpret_cast<decltype(s_compiler.compile)>(const_cast<unsigned char *>(base) + kCompileShaderRva);
        return &s_compiler;
    }

    // reconstruction only.  The provider stays loaded until the process ends: the display driver compiles shaders on its own threads and calls back into the
    // D3DX library the provider links; unloading it at device removal let such a thread jump into the unloaded image (an access violation in nvd3dum.dll right
    // after "Shutdown complete" whenever shader compiles were still queued, found by with the terrain's still refining water and chunk shaders).
    void releaseShaderCompiler()
    {
    }

    void fatalHr(const char *format, HRESULT hr) { svc.fatal(format, (unsigned)hr & 0xffffu); }

    // the original's operator new: push 1 (leakTest), push 0 (array), push [ebp+4] (owner = return address), push size -> MemoryManager::allocate
    __declspec(noinline) void *engineAllocate(unsigned size)
    {
        return svc.memoryAllocate(size, static_cast<unsigned long>(reinterpret_cast<uintptr_t>(_ReturnAddress())), false, true);
    }
    void engineFree(void *p)
    {
        if (p) svc.memoryFree(p, false);
    }

    // the order of the ConfigFile lookups is the original's.
    void readConfig()
    {
        config.adapter = svc.getKeyInt("Direct3d9", "adapter", -1);
        config.useReferenceRasterizer = svc.getKeyBool("Direct3d9", "useReferenceRasterizer", false);
        config.usePureDevice = svc.getKeyBool("Direct3d9", "usePureDevice", false);
        config.disableVertexAndPixelShaders = svc.getKeyBool("Direct3d9", "disableVertexAndPixelShaders", false);
        config.shaderCapabilityOverride = svc.getKeyInt("Direct3d9", "shaderCapabilityOverride", 0);
        config.allowTearing = svc.getKeyBool("Direct3d9", "allowTearing", false);
        config.fullscreenRefreshRate = svc.getKeyInt("Direct3d9", "fullscreenRefreshRate", 0);
        config.disableMultiStreamVertexBuffers = svc.getKeyBool("Direct3d9", "disableMultiStreamVertexBuffers", false);
        config.screenShotBackBuffer = svc.getKeyBool("Direct3d9", "screenShotBackBuffer", false);
        config.createShaders = svc.getKeyBool("Direct3d9", "createShaders", true);
        config.dynamicVertexBufferSize = svc.getKeyInt("Direct3d9", "dynamicVertexBufferSize", 0x100);
        config.dynamicIndexBufferSize = svc.getKeyInt("Direct3d9", "dynamicIndexBufferSize", 0x40);
        config.maxVertexShaderVersion = svc.getKeyInt("Direct3d9", "maxVertexShaderVersion", 0xffff);
        config.maxPixelShaderVersion = svc.getKeyInt("Direct3d9", "maxPixelShaderVersion", 0xffff);
        config.discardDynamicBuffersAtBeginning = svc.getKeyBool("Direct3d9", "discardDynamicBuffersAtBeginningOfFrame", false);
        const int mode = svc.getKeyInt("Direct3d9", "vertexProcessingMode", 0);
        if (mode < 0 || 2 < mode)
            svc.fatal("vertexProcessingMode setting invalid %d [0..2]", mode);
        config.vertexProcessingMode = mode;
        svc.addStaticText("DiscardDynamicBuffersAtBeginningOfFrame: %d\n", (unsigned)(config.discardDynamicBuffersAtBeginning ? 1 : 0));
    }

    // switch over D3DFORMAT values; unknown values give "bad format".
    const char *formatName(int f)
    {
        switch (f)
        {
            case 0:     return "D3DFMT_UNKNOWN";
            case 0x14:  return "D3DFMT_R8G8B8";
            case 0x15:  return "D3DFMT_A8R8G8B8";
            case 0x16:  return "D3DFMT_X8R8G8B8";
            case 0x17:  return "D3DFMT_R5G6B5";
            case 0x18:  return "D3DFMT_X1R5G5B5";
            case 0x19:  return "D3DFMT_A1R5G5B5";
            case 0x1a:  return "D3DFMT_A4R4G4B4";
            case 0x1b:  return "D3DFMT_R3G3B2";
            case 0x1c:  return "D3DFMT_A8";
            case 0x1d:  return "D3DFMT_A8R3G3B2";
            case 0x1e:  return "D3DFMT_X4R4G4B4";
            case 0x1f:  return "D3DFMT_A2B10G10R10";
            case 0x20:  return "D3DFMT_A8B8G8R8";
            case 0x21:  return "D3DFMT_X8B8G8R8";
            case 0x22:  return "D3DFMT_G16R16";
            case 0x23:  return "D3DFMT_A2R10G10B10";
            case 0x24:  return "D3DFMT_A16B16G16R16";
            case 0x28:  return "D3DFMT_A8P8";
            case 0x29:  return "D3DFMT_P8";
            case 0x32:  return "D3DFMT_L8";
            case 0x33:  return "D3DFMT_A8L8";
            case 0x34:  return "D3DFMT_A4L4";
            case 0x3c:  return "D3DFMT_V8U8";
            case 0x3d:  return "D3DFMT_L6V5U5";
            case 0x3e:  return "D3DFMT_X8L8V8U8";
            case 0x3f:  return "D3DFMT_Q8W8V8U8";
            case 0x40:  return "D3DFMT_V16U16";
            case 0x43:  return "D3DFMT_A2W10V10U10";
            case 0x46:  return "D3DFMT_D16_LOCKABLE";
            case 0x47:  return "D3DFMT_D32";
            case 0x49:  return "D3DFMT_D15S1";
            case 0x4b:  return "D3DFMT_D24S8";
            case 0x4d:  return "D3DFMT_D24X8";
            case 0x4f:  return "D3DFMT_D24X4S4";
            case 0x50:  return "D3DFMT_D16";
            case 0x51:  return "D3DFMT_L16";
            case 0x52:  return "D3DFMT_D32F_LOCKABLE";
            case 0x53:  return "D3DFMT_D24FS8";
            case 100:   return "D3DFMT_VERTEXDATA";
            case 0x65:  return "D3DFMT_INDEX16";
            case 0x66:  return "D3DFMT_INDEX32";
            case 0x6e:  return "D3DFMT_Q16W16V16U16";
            case 0x6f:  return "D3DFMT_R16F";
            case 0x70:  return "D3DFMT_G16R16F";
            case 0x71:  return "D3DFMT_A16B16G16R16F";
            case 0x72:  return "D3DFMT_R32F";
            case 0x73:  return "D3DFMT_G32R32F";
            case 0x74:  return "D3DFMT_A32B32G32R32F";
            case 0x75:  return "D3DFMT_CxV8U8";
            case 0x31545844: return "D3DFMT_DXT1";
            case 0x32545844: return "D3DFMT_DXT2";
            case 0x33545844: return "D3DFMT_DXT3";
            case 0x34545844: return "D3DFMT_DXT4";
            case 0x35545844: return "D3DFMT_DXT5";
            case 0x32595559: return "D3DFMT_YUY2";
            case 0x59565955: return "D3DFMT_UYVY";
            case 0x47424752: return "D3DFMT_R8G8_B8G8";
            case 0x42475247: return "D3DFMT_G8R8_G8B8";
            case 0x3154454d: return "D3DFMT_MULTI2_ARGB8";
            default:    return "bad format";
        }
    }

    // display format a windowed device must be created for; 0 when none.
    int adapterFormatFor(int f)
    {
        switch (f)
        {
            case 0x14: return 0x14;
            case 0x15: case 0x16: return 0x16;
            case 0x17: return 0x17;
            case 0x18: case 0x19: return 0x18;
            default: return 0;
        }
    }

    namespace
    {
        // Candidate tables (zero terminated lists of D3DFORMAT).
        const int c_any[]      = { 0x15, 0x14, 0x16, 0x19, 0x17, 0x18, 0 };   // (-1,-1)
        const int c_a0[]       = { 0x14, 0x16, 0x17, 0x18, 0 };               // (-1,0)
        const int c_a1[]       = { 0x19, 0 };                                  // (-1,1)
        const int c_a8[]       = { 0x15, 0 };                                  // (-1,8)
        const int c15_any[]    = { 0x19, 0x18, 0 };                            // (15,-1)
        const int c15_0[]      = { 0x18, 0 };                                  // (15,0)
        const int c15_1[]      = { 0x19, 0 };                                  // (15,1)
        const int c16[]        = { 0x17, 0 };                                  // (16,-1..0)
        const int c24_any[]    = { 0x15, 0x16, 0x14, 0 };                      // (24,-1)
        const int c24_0[]      = { 0x16, 0x14, 0 };                            // (24,0)
        const int c24_8[]      = { 0x15, 0 };                                  // (24,8)

        const int d_any[]      = { 0x4b, 0x4f, 0x47, 0x4d, 0x50, 0x49, 0 };   // (-1,-1)
        const int d_s0[]       = { 0x47, 0x4d, 0x50, 0 };                      // (-1,0)
        const int d_s1[]       = { 0x49, 0 };                                  // (-1,1)
        const int d_s4[]       = { 0x4f, 0 };                                  // (-1,4)
        const int d_s8[]       = { 0x4b, 0 };                                  // (-1,8)
        const int d15[]        = { 0x49, 0 };                                  // 15,-1|1
        const int d16[]        = { 0x50, 0 };                                  // (16,-1..0)
        const int d24_any[]    = { 0x4b, 0x4f, 0x4d, 0 };                      // (24,-1)
        const int d24_0[]      = { 0x4d, 0 };                                  // (24,0)
        const int d24_4[]      = { 0x4f, 0 };                                  // (24,4)
        const int d24_8[]      = { 0x4b, 0 };                                  // (24,8)
        const int d32[]        = { 0x47, 0 };                                  // (32,-1..0)
    }

    const int *colorFormatCandidates(int colorBits, int alphaBits)
    {
        switch (colorBits)
        {
            case 15:
                if (alphaBits == -1) return c15_any;
                if (alphaBits == 0) return c15_0;
                if (alphaBits == 1) return c15_1;
                break;
            case 16:
                if (-2 < alphaBits && alphaBits < 1) return c16;
                break;
            case 24:
                if (alphaBits == -1) return c24_any;
                if (alphaBits == 0) return c24_0;
                if (alphaBits == 8) return c24_8;
                break;
            case -1:
                switch (alphaBits)
                {
                    case 0: return c_a0;
                    case 1: return c_a1;
                    case 8: return c_a8;
                    case -1: return c_any;
                }
                break;
        }
        return nullptr;
    }

    // depth bits of a D3D depth format (0 for formats that are not accepted)
    int depthBitsOf(int f)
    {
        switch (f)
        {
            case 0x47: return 0x20;
            case 0x49: return 0xf;
            case 0x4b: case 0x4d: case 0x4f: return 0x18;
            case 0x50: return 0x10;
            default: return 0;
        }
    }

    int stencilBitsOf(int f)
    {
        switch (f)
        {
            case 0x49: return 1;
            case 0x4b: return 8;
            case 0x4f: return 4;
            default: return 0;
        }
    }

    const int *depthFormatCandidates(int depthBits, int stencilBits)
    {
        switch (depthBits)
        {
            case 15:
                if (stencilBits == -1 || stencilBits == 1) return d15;
                break;
            case 16:
                if (-2 < stencilBits && stencilBits < 1) return d16;
                break;
            case 24:
                switch (stencilBits)
                {
                    case 0: return d24_0;
                    case 4: return d24_4;
                    case 8: return d24_8;
                    case -1: return d24_any;
                }
                break;
            case 32:
                if (-2 < stencilBits && stencilBits < 1) return d32;
                break;
            case -1:
                switch (stencilBits)
                {
                    case 0: return d_s0;
                    case 1: return d_s1;
                    case 4: return d_s4;
                    case 8: return d_s8;
                    case -1: return d_any;
                }
                break;
        }
        return nullptr;
    }
}
