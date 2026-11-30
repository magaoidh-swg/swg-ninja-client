// foundation services are the REAL sharedFoundation classes (swg_shared_foundation_core)
// engine classes owned by other packages (StaticShader, TreeFile) are reached through DllExportBridge::EngineHooks.
// DllExportAbi.cpp -- the exe's export table as seen by the graphics plugins ("DllExport.dll" = the exe).
//
// The 53 names s205/s206/s207_r.dll import are MSVC-mangled C++ names (Report::printf, Fatal, StaticShader::getMaterial, ...).
//  * Foundation services (Fatal/Warning, MemoryBlockManager, PerformanceTimer, ExitChain::isFataling,
//    ConfigSharedFoundation::getVerboseHardwareLogging, CrcString::operator<, PersistentCrcString, TemporaryCrcString) are the
//    real reconstructed classes of src/shared/foundation (+ src/shared/debug/PerformanceTimer): the compiler already emits the exact
//    original mangled name for them, so they are exported with /EXPORT:<mangled> linker directives below (there is no second copy of the
//    classes).
//  * The ConfigFile static getters and MemoryManager
//    are declared here as the original class/signature so the compiler emits the exact mangled
//    name, and marked __declspec(dllexport) on the member (the linker cannot alias an export to a name containing '@').
//  * Engine classes behind the services (StaticShader, TreeFile) belong to other packages:
//    they reach the engine through DllExportBridge::EngineHooks and abort with "UNIMPLEMENTED DllExport <demangled name>" when a hook is not set.
//  * The 7 names client-graphics-shaders reconstructs with the original mangling (Material::Material/~Material, the destructors of
//    ShaderImplementationGraphicsData, ShaderImplementationPassPixelShaderProgramGraphicsData, ShaderImplementationPassVertexShaderGraphicsData
//    and StaticShaderGraphicsData, StaticShader::containsPrecalculatedVertexLighting) are handled the same way (DllExportShaderStandIns.cpp).
//    The other seven StaticShader getters stay here: the reconstruction declares them with Tag (unsigned int, mangled 'I') where the
//    original has unsigned long ('K'), so the export forwards through EngineHooks, which SwgClient points at the real getters.
//  * The 11 names that client-graphics-core reconstructs as real classes (Graphics::setLastError, StaticIndexBuffer(int), Texture::fetch/
//    release, TextureFormatInfo::getInfo/setSupported and five *GraphicsData destructors) are NOT defined here: SwgClient exports the real
//    swg_client_graphics_core members (src/game/client/application/SwgClient/EngineExports.cpp), and the test hosts that load a plugin
//    without the engine link the hook-based stand-ins of DllExportGraphicsCoreStandIns.cpp.
// Keep in sync with DllExportServices.inc.
//
// This file must NOT include project headers other than sharedFoundation (it defines classes that collide with project names
// such as ConfigFile and Graphics).
#include "DllExportBridge.h"
#include "DllExportNames.h"      // the export names per architecture (x86: the original's)
#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "CrcString.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "ConfigSharedFoundation.h"
#include "PerformanceTimer.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#pragma warning(disable : 4722)   // "destructor never returns": the unimplemented-service destructors abort on purpose
#define SWG_EXPORT __declspec(dllexport)
#define UNIMPLEMENTED(text) DllExportBridge::fatal("UNIMPLEMENTED DllExport " text)

// ---- real foundation classes, exported under their original mangled names --------------------------------------------------------
// (SWG_DLLEXPORT_* is the original x86 name on x86 and the x64 compiler's name for the same member on x64)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_Fatal)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_Warning)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MemoryBlockManagerConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MemoryBlockManagerDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MemoryBlockManagerAllocate)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_MemoryBlockManagerFree)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PerformanceTimerConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PerformanceTimerDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PerformanceTimerStart)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PerformanceTimerStop)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PerformanceTimerGetElapsedTime)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ExitChainIsFataling)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_ConfigSharedFoundationGetVerboseHardwareLogging)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_CrcStringLess)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PersistentCrcStringConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_PersistentCrcStringDestructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TemporaryCrcStringConstructor)
#pragma comment(linker, "/EXPORT:" SWG_DLLEXPORT_TemporaryCrcStringDestructor)

namespace
{
    void vlog(const char *prefix, const char *fmt, va_list ap)
    {
        char b[2048];
        _vsnprintf(b, sizeof(b) - 1, fmt ? fmt : "", ap);
        b[sizeof(b) - 1] = 0;
        DllExportBridge::log(prefix, b);
    }
}

int DllExportBridge::abiAnchor() { return 53; }

// ---- services declared here for their mangled names ----------------------------------------------------------------------------------
// Report (Report::printf / Report::setFlags) is the reconstructed sharedDebug class (src/shared/diagnostics/Report.cpp, exported
// by SwgClient/EngineExports.cpp); the test hosts that load a plugin without the engine link the stand-in of DllExportGraphicsCoreStandIns.cpp.
// CrashReportInformation::addStaticText is the reconstructed sharedDebug class (src/shared/crashReport/CrashReportInformation.cpp, exported by SwgClient/EngineExports.cpp);
// the test hosts that load a plugin without the engine link the stand-in of DllExportGraphicsCoreStandIns.cpp.
class ConfigFile
{
public:
    SWG_EXPORT static bool getKeyBool(const char *section, const char *key, bool def) { return DllExportBridge::getKeyBool(section, key, def); }
    SWG_EXPORT static int  getKeyInt(const char *section, const char *key, int def)   { return DllExportBridge::getKeyInt(section, key, def); }
};
class MemoryManager
{
public:
    SWG_EXPORT static void *allocate(unsigned int size, unsigned long /*owner*/, bool /*array*/, bool /*leakTest*/) { return malloc(size ? size : 1); }
    SWG_EXPORT static void  free(void *p, bool /*array*/) { ::free(p); }
};

// ---- engine classes: answered through the hook table ---------------------------------------------------------------------------------------------
// Material: the real class is client-graphics-shaders' (SwgClient exports it; test hosts link DllExportShaderStandIns.cpp).
class Material;

// The *GraphicsData classes are the engine-side abstract bases of the plugin's data classes.  VertexBufferVectorGraphicsData is a real class of
// client-graphics-core (clientGraphics/VertexBufferVector.h): SwgClient exports it (EngineExports.cpp), the test hosts link
// the stand-in of DllExportGraphicsCoreStandIns.cpp.

class StaticShaderTemplate { public: struct TextureData; struct TextureScroll; };
// StaticShader (engine class): every query is answered by the engine through the hook table (DllExportBridge::EngineHooks).
#define SHADER_HOOK(hook, text)     const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();     if (!h->hook) UNIMPLEMENTED(text);
class StaticShader
{
public:
    SWG_EXPORT bool getAlphaTestReferenceValue(unsigned long tag, unsigned char &out) const
    { SHADER_HOOK(staticShaderGetAlphaTestReferenceValue, "StaticShader::getAlphaTestReferenceValue(unsigned long,unsigned char &)const") return h->staticShaderGetAlphaTestReferenceValue(this, tag, &out); }
    SWG_EXPORT bool getMaterial(unsigned long tag, Material &out) const
    { SHADER_HOOK(staticShaderGetMaterial, "StaticShader::getMaterial(unsigned long,class Material &)const") return h->staticShaderGetMaterial(this, tag, &out); }
    SWG_EXPORT bool getStencilReferenceValue(unsigned long tag, unsigned long &out) const
    { SHADER_HOOK(staticShaderGetStencilReferenceValue, "StaticShader::getStencilReferenceValue(unsigned long,unsigned long &)const") return h->staticShaderGetStencilReferenceValue(this, tag, &out); }
    SWG_EXPORT bool getTextureCoordinateSet(unsigned long tag, unsigned char &out) const
    { SHADER_HOOK(staticShaderGetTextureCoordinateSet, "StaticShader::getTextureCoordinateSet(unsigned long,unsigned char &)const") return h->staticShaderGetTextureCoordinateSet(this, tag, &out); }
    SWG_EXPORT bool getTextureData(unsigned long tag, StaticShaderTemplate::TextureData &out) const
    { SHADER_HOOK(staticShaderGetTextureData, "StaticShader::getTextureData(unsigned long,struct StaticShaderTemplate::TextureData &)const") return h->staticShaderGetTextureData(this, tag, &out); }
    SWG_EXPORT bool getTextureFactor(unsigned long tag, unsigned long &out) const
    { SHADER_HOOK(staticShaderGetTextureFactor, "StaticShader::getTextureFactor(unsigned long,unsigned long &)const") return h->staticShaderGetTextureFactor(this, tag, &out); }
    SWG_EXPORT bool getTextureScroll(unsigned long tag, StaticShaderTemplate::TextureScroll &out) const
    { SHADER_HOOK(staticShaderGetTextureScroll, "StaticShader::getTextureScroll(unsigned long,struct StaticShaderTemplate::TextureScroll &)const") return h->staticShaderGetTextureScroll(this, tag, &out); }
};
class AbstractFile { public: enum PriorityType { PriorityType_unused }; };
class TreeFile
{
public:
    SWG_EXPORT static AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool allowCache)
    {
        const DllExportBridge::EngineHooks *h = DllExportBridge::engineHooks();
        if (!h->treeFileOpen) UNIMPLEMENTED("TreeFile::open(char const *,enum AbstractFile::PriorityType,bool)");
        return static_cast<AbstractFile *>(h->treeFileOpen(name, static_cast<int>(priority), allowCache));
    }
};
