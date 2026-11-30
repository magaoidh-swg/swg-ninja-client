// the foundation services behind the exports are the real swg_shared_foundation_core classes
// Fatal() is routed through FoundationDebug::setFatalHook so the plugin's Fatal calls land in the handler below.
// DllExport.cpp -- project side of the exe-exported services the graphics plugin calls back into (see DllExport.h and
// DllExportAbi.cpp, which defines the 53 exact-mangled exports and forwards here through DllExportBridge.h).
#include "DllExport.h"
#include "DllExportBridge.h"
#include "BoundedCaches.h"
#include "ConfigFile.h"
#include "Log.h"
#include "Fatal.h"
#include "ConfigSharedFoundation.h"
#if defined(_M_X64)
#include "X87Precision.h"   // the module's software x87 control word (Recon_GetX87ControlWord)
#endif

#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    const ConfigFile *s_config = nullptr;
    DllExportServices::FatalHandler s_fatalHandler = nullptr;
    std::string s_errTable, s_errText;
    DllExportServices::TraceSink s_traceSink = nullptr;
    const DllExportBridge::EngineHooks s_noHooks = {};
    const DllExportBridge::EngineHooks *s_hooks = nullptr;
}

namespace
{
    // FoundationDebug::FatalHook: Fatal() has already reported the text; hand it to the process-level handler. Does not return
    // (the original Fatal never returns into the plugin either).
    void foundationFatalHook(const char *text) { DllExportBridge::fatal(text ? text : "Fatal"); }

    // FoundationDebug::ReportSink for Warning()/Fatal() text coming from the plugin (and from foundation classes it links).
    void foundationReportSink(int flags, const char *text)
    {
        if (s_traceSink)
        {
            char kind[32];
            _snprintf(kind, sizeof(kind) - 1, "foundation report %d", flags);
            kind[sizeof(kind) - 1] = 0;
            s_traceSink(kind, text);
        }
        Log::write("%s", text);
    }

    struct FatalHookInstaller
    {
        FatalHookInstaller()
        {
            FoundationDebug::setFatalHook(&foundationFatalHook);
            FoundationDebug::setReportSink(&foundationReportSink);
        }
    } s_fatalHookInstaller;
}

void DllExportBridge::log(const char *prefix, const char *message)
{
    if (s_traceSink) s_traceSink(prefix, message);
    Log::write("[%s] %s", prefix, message);
}

const DllExportBridge::EngineHooks *DllExportBridge::engineHooks() { return s_hooks ? s_hooks : &s_noHooks; }

void DllExportBridge::fatal(const char *message)
{
    if (s_traceSink) s_traceSink("plugin FATAL", message);
    Log::write("[plugin FATAL] %s", message);
    if (s_fatalHandler) s_fatalHandler(message);       // test hosts raise an exception here
    TerminateProcess(GetCurrentProcess(), 8);            // the original Fatal terminates the client; a stub can never return cleanly
    for (;;) {}
}

bool DllExportBridge::getKeyBool(const char *section, const char *key, bool def)
{ return s_config ? s_config->getKeyBool(section ? section : "", key ? key : "", 0, def) : def; }

int DllExportBridge::getKeyInt(const char *section, const char *key, int def)
{
    // Improvement: [ClientImprovements] boundedCaches gives the plugin's dynamic index buffer a larger default (BoundedCaches.h); a configured value and the
    // switch off answer as v1.0
    if (s_config && section && key && _stricmp(section, "Direct3d9") == 0 && _stricmp(key, "dynamicIndexBufferSize") == 0)
    {
        const int size = BoundedCaches::dynamicIndexBufferSize(s_config, def);
        if (size != def && s_config->getKeyCount("Direct3d9", "dynamicIndexBufferSize") == 0)
            Log::write("ClientImprovements: boundedCaches gives [Direct3d9] dynamicIndexBufferSize the improved default 0x%x (the plugin's default 0x%x)", size, def);
        return size;
    }
    return s_config ? s_config->getKeyInt(section ? section : "", key ? key : "", 0, def) : def;
}

void DllExportBridge::setLastError(const char *table, const char *text)
{
    s_errTable = table ? table : "";
    s_errText = text ? text : "";
    if (s_traceSink) s_traceSink("Graphics::setLastError", (s_errTable + "|" + s_errText).c_str());
    Log::write("[plugin] Graphics::setLastError(%s, %s)", s_errTable.c_str(), s_errText.c_str());
}

#if defined(_M_X64)
// x64 only (reconstruction only, no original counterpart): the calling thread's x87 control word of THIS module (the exe, or a test host
// that links this library).  On x86 the exe and the graphics plugin share the thread's one hardware word; on x64 the word is a software word per module
// (X87Precision.h: an inline thread_local of each module), so the plugin reads the exe's through this export (Direct3d9::hostX87ControlWord).  The name is
// DllExportNames.h's SWG_RECON_X87_CONTROL_WORD_EXPORT.
extern "C" __declspec(dllexport) unsigned short __cdecl Recon_GetX87ControlWord()
{
    return X87::controlWord();
}
// and the way to load it (SWG_RECON_SET_X87_CONTROL_WORD_EXPORT): the x64 plugin does to the exe's word what x86 Direct3D 9 does to the thread's
// hardware word when it creates or resets a device (Direct3d9::applyDirect3dFpuSetup)
extern "C" __declspec(dllexport) void __cdecl Recon_SetX87ControlWord(unsigned short word)
{
    X87::setControlWord(word);
}
#endif

namespace DllExportServices
{
    void setConfig(const ConfigFile *config)
    {
        s_config = config;
        (void)DllExportBridge::abiAnchor();
        // ConfigSharedFoundation::getVerboseHardwareLogging (exported to the plugin) reads the [SharedFoundation] section.
        if (config) ConfigSharedFoundation::install(*config, ConfigSharedFoundation::Defaults());
        else ConfigSharedFoundation::installDefaults(ConfigSharedFoundation::Defaults());
    }
    void setFatalHandler(FatalHandler handler) { s_fatalHandler = handler; }
    void setEngineHooks(const EngineHooks *hooks) { s_hooks = hooks; }
    void setTraceSink(TraceSink sink) { s_traceSink = sink; }
    std::string lastErrorTable() { return s_errTable; }
    std::string lastErrorText() { return s_errText; }
    unsigned implementedCount()
    {
        unsigned n = 0;
#define DLLEXPORT_IMPL(mangled, demangled, conv, impl) ++n;
#define DLLEXPORT_CLASS(mangled, demangled, conv) ++n;
#define DLLEXPORT_STUB(mangled, demangled, conv, stub)
#include "DllExportServices.inc"
#undef DLLEXPORT_IMPL
#undef DLLEXPORT_CLASS
#undef DLLEXPORT_STUB
        return n;
    }
    unsigned stubCount()
    {
        unsigned n = 0;
#define DLLEXPORT_IMPL(mangled, demangled, conv, impl)
#define DLLEXPORT_CLASS(mangled, demangled, conv)
#define DLLEXPORT_STUB(mangled, demangled, conv, stub) ++n;
#include "DllExportServices.inc"
#undef DLLEXPORT_IMPL
#undef DLLEXPORT_CLASS
#undef DLLEXPORT_STUB
        return n;
    }
}
