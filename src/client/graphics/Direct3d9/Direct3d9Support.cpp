// services, configuration and format tables of s207_r.dll
// Direct3d9Support.cpp
//
//   readConfig               [Direct3d9] ConfigFile keys
//   formatName               D3DFORMAT -> "D3DFMT_xxx"
//   adapterFormatFor         back buffer format -> display (adapter) format
//   colorFormatCandidates    (colorBits, alphaBits) -> zero-terminated D3DFORMAT list (static tables)
//   depthBitsOf / stencilBitsOf
//   depthFormatCandidates
//   resolveServices          replaces the original's delay-load hook of "dllexport.dll" (GetProcAddress on the exe)
#include "Direct3d9Internal.h"

#include <float.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <intrin.h>
#include "../../../shared/foundation/X87Precision.h"   // the plugin's own software x87 control word (the fallback of hostX87ControlWord)
#include "HlslHelperClient.h"                            // the 32-bit HLSL compiler helper (src/tools/hlslHelper)
#include "HlslInProcess.h"                               // [ClientImprovements] hlslInProcess: a 64-bit compiler dll in this process
#include "ConfigFile.h"                                  // improvementWord: the exe's configuration read again for a key's word (src/shared/config)

#include <shellapi.h>
#include <string>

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
        // (the names are DllExportNames.h's -- on x86 exactly the original's strings, on x64 the x64 compiler's names of the same members)
        get(SWG_DLLEXPORT_ReportPrintf, svc.reportPrintf);
        get(SWG_DLLEXPORT_ReportSetFlags, svc.reportSetFlags);
        get(SWG_DLLEXPORT_Warning, svc.warning);
        get(SWG_DLLEXPORT_Fatal, svc.fatal);
        get(SWG_DLLEXPORT_CrashReportInformationAddStaticText, svc.addStaticText);
        get(SWG_DLLEXPORT_ConfigFileGetKeyBool, svc.getKeyBool);
        get(SWG_DLLEXPORT_ConfigFileGetKeyInt, svc.getKeyInt);
        get(SWG_DLLEXPORT_ConfigSharedFoundationGetVerboseHardwareLogging, svc.verboseHardwareLogging);
        get(SWG_DLLEXPORT_GraphicsSetLastError, svc.setLastError);
        get(SWG_DLLEXPORT_TextureFormatInfoSetSupported, svc.setTextureFormatSupported);
        get(SWG_DLLEXPORT_MemoryManagerAllocate, svc.memoryAllocate);
        get(SWG_DLLEXPORT_MemoryManagerFree, svc.memoryFree);
        get(SWG_DLLEXPORT_StaticIndexBufferConstructor, svc.constructStaticIndexBuffer);
        get(SWG_DLLEXPORT_ObjectGetTransformObjectToWorld, svc.getTransformObjectToWorld);
        get(SWG_DLLEXPORT_TextureFetch, svc.textureFetch);
        get(SWG_DLLEXPORT_TextureRelease, svc.textureRelease);
        get(SWG_DLLEXPORT_TextureFormatInfoGetInfo, svc.textureFormatInfo);
        get(SWG_DLLEXPORT_ExitChainIsFataling, svc.isFataling);
        get(SWG_DLLEXPORT_StaticShaderContainsPrecalculatedVertexLighting, svc.shaderContainsPrecalculatedVertexLighting);
        get(SWG_DLLEXPORT_StaticShaderGetAlphaTestReferenceValue, svc.shaderGetAlphaTestReferenceValue);
        get(SWG_DLLEXPORT_StaticShaderGetMaterial, svc.shaderGetMaterial);
        get(SWG_DLLEXPORT_StaticShaderGetStencilReferenceValue, svc.shaderGetStencilReferenceValue);
        get(SWG_DLLEXPORT_StaticShaderGetTextureCoordinateSet, svc.shaderGetTextureCoordinateSet);
        get(SWG_DLLEXPORT_StaticShaderGetTextureData, svc.shaderGetTextureData);
        get(SWG_DLLEXPORT_StaticShaderGetTextureFactor, svc.shaderGetTextureFactor);
        get(SWG_DLLEXPORT_StaticShaderGetTextureScroll, svc.shaderGetTextureScroll);
        get(SWG_DLLEXPORT_MaterialConstructor, svc.materialConstruct);
        get(SWG_DLLEXPORT_MaterialDestructor, svc.materialDestruct);
        get(SWG_DLLEXPORT_TreeFileOpen, svc.treeFileOpen);
        // optional (a host without it leaves the plugin on its own module's word), so it does not decide `ok`
        svc.x87ControlWord = reinterpret_cast<unsigned short (__cdecl *)()>(reinterpret_cast<void *>(GetProcAddress(exe, SWG_RECON_X87_CONTROL_WORD_EXPORT)));
        svc.setX87ControlWord = reinterpret_cast<void (__cdecl *)(unsigned short)>(reinterpret_cast<void *>(GetProcAddress(exe, SWG_RECON_SET_X87_CONTROL_WORD_EXPORT)));
        svc.ok = ok;
        return ok;
    }

    // see Direct3d9Internal.h
    unsigned short hostX87ControlWord()
    {
        return svc.x87ControlWord ? svc.x87ControlWord() : X87::controlWord();
    }
    DWORD deviceBehaviorFlags = 0;

    // see Direct3d9Internal.h -- what x86 Direct3D 9 does to the thread's x87 word, done to the exe's (or, without the exports, the plugin's own) word
    void applyDirect3dFpuSetup(DWORD behaviorFlags)
    {
        if (behaviorFlags & D3DCREATE_FPU_PRESERVE)
            return;
        const unsigned short word = static_cast<unsigned short>((hostX87ControlWord() & 0x1000) | 0x007f);
        if (svc.setX87ControlWord && svc.x87ControlWord)
            svc.setX87ControlWord(word);
        else
            X87::setControlWord(word);
    }

    // Improvement (no original counterpart): see Direct3d9Internal.h
    bool improvementOn(const char *key)
    {
        return svc.getKeyBool && svc.getKeyBool("ClientImprovements", "enabled", true) && svc.getKeyBool("ClientImprovements", key, true);
    }

    void improvementReportV(const char *key, const char *format, va_list ap)
    {
        if (!svc.reportPrintf)
            return;
        char text[1024];
        _vsnprintf(text, sizeof(text) - 1, format, ap);
        text[sizeof(text) - 1] = 0;
        if (svc.reportSetFlags) svc.reportSetFlags(2);
        if (key)
            svc.reportPrintf("Direct3d9 [ClientImprovements] %s: %s\n", key, text);
        else
            svc.reportPrintf("Direct3d9 [ClientImprovements] %s\n", text);
    }

    namespace { RendererNoteHook s_rendererNoteHook = nullptr; }
    void setRendererNoteHook(RendererNoteHook hook) { s_rendererNoteHook = hook; }
    void noteRendererInUse(const char *d3dDescription, unsigned driverA, unsigned driverB, unsigned driverC, unsigned driverD)
    {
        if (s_rendererNoteHook)
            s_rendererNoteHook(d3dDescription, driverA, driverB, driverC, driverD);
    }
    namespace { RendererSearchFailedHook s_rendererSearchFailedHook = nullptr; }
    void setRendererSearchFailedHook(RendererSearchFailedHook hook) { s_rendererSearchFailedHook = hook; }
    bool rendererSearchFailed(IDirect3D9 *object) { return s_rendererSearchFailedHook && s_rendererSearchFailedHook(object); }
    namespace { RendererObjectIsDxvkHook s_rendererObjectIsDxvkHook = nullptr; }
    void setRendererObjectIsDxvkHook(RendererObjectIsDxvkHook hook) { s_rendererObjectIsDxvkHook = hook; }
    bool rendererObjectIsDxvk(IDirect3D9 *object, const char **fallbackReason)
    {
        if (fallbackReason) *fallbackReason = "";
        return s_rendererObjectIsDxvkHook && s_rendererObjectIsDxvkHook(object, fallbackReason);
    }

    void improvementReport(const char *key, const char *format, ...)
    {
        va_list ap;
        va_start(ap, format);
        improvementReportV(key, format, ap);
        va_end(ap);
    }

    namespace
    {
        std::string utf8(const wchar_t *wide)
        {
            const int n = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
            if (n <= 1) return std::string();
            std::string s(static_cast<size_t>(n - 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, &s[0], n, nullptr, nullptr);
            return s;
        }
    }

    namespace
    {
        // the configuration of improvementWord, read once per install (not again for every word, up to three times an install)
        ConfigFile *s_wordSettings = nullptr;
        std::string s_wordSource;
    }

    void improvementWordsReload()
    {
        delete s_wordSettings;
        s_wordSettings = nullptr;
        s_wordSource.clear();
    }

    // Improvement (no original counterpart): see Direct3d9Internal.h
    std::string improvementWord(const char *key, std::string &source)
    {
        if (!s_wordSettings)
        {
            s_wordSettings = new ConfigFile;
            ConfigFile &settings = *s_wordSettings;
            const bool loaded = settings.load("swgemu.cfg");
            int argc = 0;
            LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
            int overrides = 0;
            if (argv)
            {
                for (int i = 1; i < argc; ++i)
                {
                    if (std::wstring(argv[i]) != L"-s" || i + 2 >= argc) continue;
                    const std::string section = utf8(argv[i + 1]), keyValue = utf8(argv[i + 2]);
                    i += 2;
                    const size_t equals = keyValue.find('=');
                    if (equals == std::string::npos || equals == 0) continue;
                    settings.loadString("[" + section + "]\n" + keyValue.substr(0, equals) + "=" + keyValue.substr(equals + 1) + "\n", ".", "<command line>");
                    ++overrides;
                }
                LocalFree(argv);
            }
            s_wordSource = std::string(loaded ? "swgemu.cfg" : "no swgemu.cfg") + (overrides ? " and the command line" : "");
        }
        source = s_wordSource;
        return s_wordSettings->getKeyString("ClientImprovements", key, 0, "");
    }

    namespace
    {
        HMODULE s_compilerProvider = nullptr;
        ShaderCompiler s_compiler = {};
        // RVAs of the statically linked D3DX entry points inside the original s207_r.dll (image base 0x62A00000).  D3DXAssembleShader is not used any
        // more (ShaderAssembler.cpp); its thunk is still checked to recognise the original dll.
        const size_t kAssembleShaderRva = 0x4f42e;
        const size_t kCompileShaderRva = 0x4f9db;
        const unsigned char kThunkPrologue[5] = { 0x8b, 0xff, 0x55, 0x8b, 0xec };       // mov edi, edi / push ebp / mov ebp, esp
    }

    namespace
    {
        // The x64 process cannot load the original 32-bit s207_r.dll; hlslHelper.exe (x86) does and compiles through a pipe.  The files
        // are looked up next to the exe (SWG_HLSL_HELPER_EXE and SWG_HLSL_COMPILER_DLL name others).
        bool s_helperTried = false;
        bool s_helperUsable = false;
        std::wstring s_compilerFile;

        void helperFloatingPoint(unsigned &x87, unsigned &sse)
        {
            // the words the x86 plugin reads from the hardware: the exe's x87 word of this thread, the C runtime's SSE word
            x87 = X87::crtFromControlWord(hostX87ControlWord());
            sse = _control87(0, 0);
        }

        std::wstring environmentValue(const wchar_t *name)
        {
            wchar_t buffer[MAX_PATH * 2] = {};
            const DWORD n = GetEnvironmentVariableW(name, buffer, MAX_PATH * 2 - 1);
            return n > 0 && n < MAX_PATH * 2 - 1 ? std::wstring(buffer, n) : std::wstring();
        }
    }

    namespace
    {
        // Improvement (no original counterpart): [ClientImprovements] hlslInProcess, default 1 (0: the helper).  1: the "//hlsl" programs are compiled in this
        // process by a 64-bit dll of the system -- D3DCompiler_47.dll, or the first that loads of the list SWG_HLSL_INPROCESS_DLL names (separated by ';';
        // d3dx9_24.dll .. d3dx9_31.dll of the DirectX end-user runtime are the compilers nearest to the original's).  Their bytecode is not the original's
        // (docs/improvements.md).  SWG_HLSL_INPROCESS=1 | 0 does the same for a run whose configuration does not set the key (the tests' clients).
        bool s_inProcess = false;

        bool inProcessWanted()
        {
            if (!svc.getKeyBool || !svc.getKeyBool("ClientImprovements", "enabled", true))
                return false;
            const bool withTrue = svc.getKeyBool("ClientImprovements", "hlslInProcess", true), withFalse = svc.getKeyBool("ClientImprovements", "hlslInProcess", false);
            if (withTrue == withFalse)
                return withTrue;                                  // the key is set
            const std::wstring environment = environmentValue(L"SWG_HLSL_INPROCESS");
            return environment != L"0";                           // default 1: the helper only with 0
        }

        // true: s_compiler is the in-process compiler.  false (a line in the log says why): the helper is used.
        bool useInProcessCompiler()
        {
            const std::wstring candidates = environmentValue(L"SWG_HLSL_INPROCESS_DLL");
            std::string why;
            if (!HlslInProcess::configure(candidates.empty() ? nullptr : candidates.c_str(), why))
            {
                improvementReport("hlslInProcess", "no 64-bit compiler could be loaded (%s) -- the helper process compiles", why.c_str());
                return false;
            }
            const HlslInProcess::Compiler &compiler = HlslInProcess::shared();
            improvementReport("hlslInProcess", "on: the \"//hlsl\" vertex programs are compiled in this process by %ls (%s)", compiler.file().c_str(),
                              compiler.kind() == HlslInProcess::kD3dx9 ? "D3DXCompileShader" : "D3DCompile, the programs rewritten for it");
            s_compiler.compile = &HlslInProcess::compileThunk;
            s_compilerFile = compiler.file();
            s_inProcess = true;
            return true;
        }
    }

    const wchar_t *shaderCompilerFile() { return s_helperUsable ? s_compilerFile.c_str() : nullptr; }

    bool shaderCompilerInProcess() { return s_inProcess; }

    const ShaderCompiler *shaderCompiler()
    {
        if (s_helperTried)
            return s_helperUsable ? &s_compiler : nullptr;
        s_helperTried = true;
        if (inProcessWanted())
        {
            if (useInProcessCompiler())
            {
                s_helperUsable = true;                            // "a compiler is usable": the helper's files are not looked for
                return &s_compiler;
            }
        }
        else if (svc.getKeyBool && svc.getKeyBool("ClientImprovements", "enabled", true))
            improvementReport("hlslInProcess", "off ([ClientImprovements] hlslInProcess=0 or SWG_HLSL_INPROCESS=0) -- the helper process compiles");
        wchar_t exe[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH * 2 - 1);
        std::wstring directory = exe;
        const size_t slash = directory.find_last_of(L"\\/");
        directory = slash == std::wstring::npos ? std::wstring(L".") : directory.substr(0, slash);
        std::wstring helper = environmentValue(L"SWG_HLSL_HELPER_EXE");
        std::wstring dll = environmentValue(L"SWG_HLSL_COMPILER_DLL");
        if (helper.empty())
            helper = directory + L"\\hlslHelper.exe";
        if (dll.empty())
        {
            // the places the x86 branch's LoadLibraryA("s207_r.dll") finds the dll the client runs with: the exe's directory first, then the
            // working directory (the install, or an automated run's profile root that holds a copy of the install's dlls, ProfileRoot.h).  The system
            // directories the loader searches in between never hold s207_r.dll.
            dll = directory + L"\\s207_r.dll";
            if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES)
            {
                wchar_t current[MAX_PATH * 2] = {};
                const DWORD n = GetCurrentDirectoryW(MAX_PATH * 2 - 1, current);
                if (n > 0 && n < MAX_PATH * 2 - 1)
                {
                    const std::wstring candidate = std::wstring(current, n) + L"\\s207_r.dll";
                    if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
                        dll = candidate;
                }
            }
        }
        HlslHelper::shared().configure(helper, dll);
        // The original dll's FILE is needed here (the cache identity, as on x86).  The helper exe is needed only for a program the cache does not have: a prewarmed
        // cache (hlslHelper --prewarm) serves a client that ships without it, and a compile that finds it missing fails with the helper's own message (Fatal).
        if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES)
            return nullptr;                                       // the caller reports it (Fatal for an HLSL program the cache does not have)
        HlslHelper::setFloatingPointProvider(helperFloatingPoint);
        s_compiler.compile = &HlslHelper::compileThunk;
        s_compilerFile = dll;
        s_helperUsable = true;
        return &s_compiler;
    }

    // the module whose D3DXCompileShader shaderCompiler() hands out (NULL before the first HLSL program): the shader cache keys on its file
    HMODULE shaderCompilerModule() { return s_compilerProvider; }

    // reconstruction only.  The provider stays loaded until the process ends: the display driver compiles shaders on its own threads and calls back into the
    // D3DX library the provider links; unloading it at device removal would let such a thread jump into the unloaded image (an access violation in nvd3dum.dll right
    // after "Shutdown complete" whenever shader compiles are still queued, for example the terrain's still refining water and chunk shaders).
    void releaseShaderCompiler()
    {
    }

    void fatalHr(const char *format, HRESULT hr) { svc.fatal(format, (unsigned)hr & 0xffffu); }

    // MemoryManager::allocate(size, owner = the caller's return address, array = false, leakTest = true)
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
        config.dynamicVertexBufferSize = svc.getKeyInt("Direct3d9", "dynamicVertexBufferSize", 256);
        config.dynamicIndexBufferSize = svc.getKeyInt("Direct3d9", "dynamicIndexBufferSize", 64);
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
        const int c_any[]      = { 0x15, 0x14, 0x16, 0x19, 0x17, 0x18, 0 };
        const int c_a0[]       = { 0x14, 0x16, 0x17, 0x18, 0 };
        const int c_a1[]       = { 0x19, 0 };
        const int c_a8[]       = { 0x15, 0 };
        const int c15_any[]    = { 0x19, 0x18, 0 };
        const int c15_0[]      = { 0x18, 0 };
        const int c15_1[]      = { 0x19, 0 };
        const int c16[]        = { 0x17, 0 };
        const int c24_any[]    = { 0x15, 0x16, 0x14, 0 };
        const int c24_0[]      = { 0x16, 0x14, 0 };
        const int c24_8[]      = { 0x15, 0 };

        const int d_any[]      = { 0x4b, 0x4f, 0x47, 0x4d, 0x50, 0x49, 0 };
        const int d_s0[]       = { 0x47, 0x4d, 0x50, 0 };
        const int d_s1[]       = { 0x49, 0 };
        const int d_s4[]       = { 0x4f, 0 };
        const int d_s8[]       = { 0x4b, 0 };
        const int d15[]        = { 0x49, 0 };
        const int d16[]        = { 0x50, 0 };
        const int d24_any[]    = { 0x4b, 0x4f, 0x4d, 0 };
        const int d24_0[]      = { 0x4d, 0 };
        const int d24_4[]      = { 0x4f, 0 };
        const int d24_8[]      = { 0x4b, 0 };
        const int d32[]        = { 0x47, 0 };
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
            case 0x47: return 32;
            case 0x49: return 15;
            case 0x4b: case 0x4d: case 0x4f: return 24;
            case 0x50: return 16;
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
