// a diagnostics tool, not part of the original executable
// DpvsTrace.h
//
// The DPVS call trace: when the environment variable SWG_DPVS_TRACE names a file, DpvsBridge::load installs this trace after it has loaded dpvs.dll, and every
// call the process makes into the library through its 46 imports (DpvsImportNames.inc) is written to that file as one text line with its arguments and its result,
// plus the library's calls back into the process that pass through the same imports or the exe's Commander (command(what), Services::error).
//
//   How: the delay-load import table of the module that holds this code (the exe; dpvs.dll is delay-loaded, CMakeLists.txt) gets, for each dpvs.dll import, the
//   address of a wrapper here instead of the delay-load thunk.  The wrapper calls the real function (GetProcAddress in the loaded dpvs.dll) and logs.  For
//   Camera::resolveVisibility the commander's vtable pointer is pointed, for the duration of the call, at a copy whose slot 1 (command) logs the command and calls
//   the exe's handler; it is restored before resolveVisibility returns.
//   Off (the default, SWG_DPVS_TRACE unset or empty): nothing is patched, the import table resolves as before and no code here runs.  x86 only: the wrappers rely on
//   __fastcall with a dummy edx having the thiscall layout; on x64 installFromEnvironment reports that and does nothing.
//
//   Line format: "Class::method(this, args) = result".  Library objects get stable names in the order the
//   process creates them (M models, O objects, R regions of influence, P physical portals, C cells, K cameras, S services, X commanders), library internals in the
//   order first seen (I instances, V viewers), the process's user pointers U1, U2 ...; a pointer the trace does not know is printed as ?<hex>.  Floats are printed
//   with %.9g (exact for a float), matrices as their 16 floats in memory order.  Calls from a thread other than the one that installed the trace start with T<n>.
#ifndef SWG_CLIENT_GRAPHICS_DPVS_DPVSTRACE_H
#define SWG_CLIENT_GRAPHICS_DPVS_DPVSTRACE_H

namespace DpvsTrace
{
    // Reads SWG_DPVS_TRACE; when it names a file, opens it and installs the trace (once).  dpvs.dll must be loaded.  Returns true when the trace is active.
    bool installFromEnvironment();

    // The same with an explicit file (tests).  Returns true when the trace is active.
    bool install(const char *path);

    bool isActive();
    int getPatchedImportCount();             // import slots that now go through a wrapper (46 in the client)
    void flush();
    void note(const char *what, const char *text);   // a "# what: text" line (Services::error)
}

#endif
