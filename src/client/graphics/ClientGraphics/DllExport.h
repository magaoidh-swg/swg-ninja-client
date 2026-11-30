// DllExport.h -- host side of the engine-services ABI ("DllExport.dll" = the exe's own export table).
// The exports themselves (exact MSVC-mangled names, 53 of them) are defined in DllExportAbi.cpp + DllExport.cpp and are
// linked into the exe (and into the ABI conformance test exe, whose process hosts the ORIGINAL plugin DLL).
#ifndef SWG_CLIENT_GRAPHICS_DLLEXPORT_H
#define SWG_CLIENT_GRAPHICS_DLLEXPORT_H

#include "DllExportBridge.h"

#include <string>

class ConfigFile;

namespace DllExportServices
{
    // Config source for ConfigFile::getKeyBool/getKeyInt exports (NULL = always return the caller's default).
    void setConfig(const ConfigFile *config);

    // Fatal() handler. Default: log and TerminateProcess(8) (the original Fatal terminates the client).
    typedef void (*FatalHandler)(const char *message);
    void setFatalHandler(FatalHandler handler);

    // Graphics::setLastError(table, text) -- what the plugin reported last.
    std::string lastErrorTable();
    std::string lastErrorText();

    // Engine-class hooks (StaticIndexBuffer, ...): installed by the owner of those classes (the exe at integration, test hosts today).
    // Pass NULL to remove. The table must outlive the plugin.
    typedef DllExportBridge::EngineHooks EngineHooks;
    void setEngineHooks(const EngineHooks *hooks);

    // Observer of every plugin->exe service call that has an observable text effect (Report::printf, Warning, Fatal,
    // CrashReportInformation::addStaticText, Graphics::setLastError). `kind` is the log prefix. Used by the D3D9 call-trace
    // differential test to compare the original and the reconstructed plugin; NULL = off.
    typedef void (*TraceSink)(const char *kind, const char *text);
    void setTraceSink(TraceSink sink);

    // Number of exports that are real implementations / UNIMPLEMENTED stubs (from DllExportServices.inc).
    unsigned implementedCount();
    unsigned stubCount();
}

#endif
