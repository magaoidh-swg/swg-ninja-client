// see DpvsTrace.h.  A diagnostics tool of the reconstruction; it reconstructs no function of the original executable.
// DpvsTrace.cpp
#include "DpvsTrace.h"

#include "DPVS.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT


bool DpvsTrace::install(const char *path)
{
    if (path && *path)
        std::fprintf(stderr, "DpvsTrace: the DPVS trace is x86 only; no trace\n");
    return false;
}

bool DpvsTrace::installFromEnvironment()
{
    char path[16];
    if (GetEnvironmentVariableA("SWG_DPVS_TRACE", path, sizeof(path)) != 0)
        std::fprintf(stderr, "DpvsTrace: the DPVS trace is x86 only; SWG_DPVS_TRACE ignored\n");
    return false;
}

bool DpvsTrace::isActive() { return false; }
int DpvsTrace::getPatchedImportCount() { return 0; }
void DpvsTrace::flush() {}
void DpvsTrace::note(const char *, const char *) {}

