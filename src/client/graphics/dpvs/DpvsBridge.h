// DPVS library lifetime + the exe's Services subclass
// DpvsBridge.h
//
//   RenderWorldServices  vtable (RTTI "RenderWorldServices")
//        ctor (DPVS::LibraryDefs::Services::Services + a critical-section wrapper object at +4), deleting dtor / dtor
//        error ("DPVS error: %s" unless ExitChain::isFataling), allocateMemory -> MemoryManager::allocate
//        releaseMemory -> MemoryManager::free, getTime = the library's own default, enterMutex, leaveMutex
//   DpvsBridge::initialize  DPVS part of RenderWorld::install: new RenderWorldServices, DPVS::Library::init(1, services)
//   DpvsBridge::shutdown  DPVS part of RenderWorld::remove: DPVS::Library::exit, delete services
//   DpvsBridge::load         binds the ORIGINAL third-party dpvs.dll from the client directory (runtime dependency, like Mss32.dll)
#ifndef SWG_CLIENT_GRAPHICS_DPVS_DPVSBRIDGE_H
#define SWG_CLIENT_GRAPHICS_DPVS_DPVSBRIDGE_H

#include "DPVS.h"

class DpvsBridge
{
public:
    // LoadLibrary("<clientDirectory>\dpvs.dll"); the delay-load helper then resolves the 46 entry points from the already loaded module.
    static bool load(const char *clientDirectory);
    static bool isLoaded();

    static bool initialize();          // false when the library is not loaded; true when DPVS::Library::init(1, services) ran
    static void shutdown();
    static bool isInitialized();
    static DPVS::LibraryDefs::Services *getServices();

    // The memory the library gets from RenderWorldServices::allocateMemory / releaseMemory: in the exe these are MemoryManager::allocate / free;
    // the default here is malloc / free.  A replacement is for tests (a deterministic allocator makes the library's address
    // dependent decisions reproducible); pass NULL to restore the default.  Set before DpvsBridge::initialize.
    static void setMemoryFunctions(void *(*allocate)(unsigned int size), void (*release)(void *memory));

    // The 46 mangled names this bridge imports (same order as the exe's import table); see dpvs_imports_expected.txt
    static const char *const *getImportNames();
    static int getImportCount();
};

#endif
