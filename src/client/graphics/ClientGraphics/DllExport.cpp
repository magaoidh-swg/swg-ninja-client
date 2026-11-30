// the foundation services behind the exports are the real swg_shared_foundation_core classes
// Fatal() is routed through FoundationDebug::setFatalHook so the plugin's Fatal calls land in the handler below.
// DllExport.cpp -- project side of the exe-exported services the graphics plugin calls back into (see DllExport.h and
// DllExportAbi.cpp, which defines the 53 exact-mangled exports and forwards here through DllExportBridge.h).
#include "DllExport.h"
#include "DllExportBridge.h"
#include "ConfigFile.h"
#include "Log.h"
#include "Fatal.h"
#include "ConfigSharedFoundation.h"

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
{ return s_config ? s_config->getKeyInt(section ? section : "", key ? key : "", 0, def) : def; }

void DllExportBridge::setLastError(const char *table, const char *text)
{
    s_errTable = table ? table : "";
    s_errText = text ? text : "";
    if (s_traceSink) s_traceSink("Graphics::setLastError", (s_errTable + "|" + s_errText).c_str());
    Log::write("[plugin] Graphics::setLastError(%s, %s)", s_errTable.c_str(), s_errText.c_str());
}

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
