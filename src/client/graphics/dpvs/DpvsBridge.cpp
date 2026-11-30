// DpvsBridge.cpp -- see DpvsBridge.h.  The sequence follows RenderWorld::install / RenderWorld::remove and RenderWorldServices of the original.
#include "DpvsBridge.h"

#include "ExitChain.h"
#include "Fatal.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdlib>
#include <string>

namespace
{
    void *(*s_allocate)(unsigned int) = nullptr;
    void (*s_release)(void *) = nullptr;
}

namespace
{
    // RenderWorldServices: vtable, 8 bytes in the original (vptr + CRITICAL_SECTION wrapper pointer); here the section is a member.
    class RenderWorldServices : public DPVS::LibraryDefs::Services
    {
    public:
        RenderWorldServices() { InitializeCriticalSection(&m_section); }             // constructs the wrapper
        ~RenderWorldServices() override { DeleteCriticalSection(&m_section); }
        void error(const char *message) override
        {
            if (!ExitChain::isFataling())
                Fatal("DPVS error: %s", message);
        }
        void *allocateMemory(unsigned int size) override { return s_allocate ? s_allocate(size) : std::malloc(size); } // MemoryManager::allocate(size, ret, false, true)
        void releaseMemory(void *memory) override { if (s_release) s_release(memory); else std::free(memory); }   // MemoryManager::free(memory, false)
        void enterMutex() override { EnterCriticalSection(&m_section); }              // jmp to the wrapper's enter
        void leaveMutex() override { LeaveCriticalSection(&m_section); }
        // getTime (slot 4): not overridden, the vtable keeps the library's default
    private:
        CRITICAL_SECTION m_section;
    };

    RenderWorldServices *s_services = nullptr;
    bool s_loaded = false;

    const char *const kImports[] = {
#define DPVS_IMPORT(n) n,
#include "DpvsImportNames.inc"
#undef DPVS_IMPORT
    };
}

bool DpvsBridge::load(const char *clientDirectory)
{
    if (s_loaded)
        return true;
    std::string path = clientDirectory ? clientDirectory : "";
    if (!path.empty() && path.back() != '\\' && path.back() != '/')
        path += '\\';
    path += "dpvs.dll";
    s_loaded = LoadLibraryA(path.c_str()) != nullptr;
    return s_loaded;
}

void DpvsBridge::setMemoryFunctions(void *(*allocate)(unsigned int size), void (*release)(void *memory))
{
    s_allocate = allocate;
    s_release = release;
}

bool DpvsBridge::isLoaded() { return s_loaded || GetModuleHandleA("dpvs.dll") != nullptr; }

bool DpvsBridge::initialize()
{
    if (!isLoaded())
        return false;
    if (s_services)
        return true;
    s_services = new RenderWorldServices;
    DPVS::Library::init(DPVS::LibraryDefs::MATRIX_FORMAT_1, s_services);
    return true;
}

void DpvsBridge::shutdown()
{
    if (!s_services)
        return;
    DPVS::Library::exit();
    delete s_services;                               // virtual deleting destructor
    s_services = nullptr;
}

bool DpvsBridge::isInitialized() { return s_services != nullptr; }
DPVS::LibraryDefs::Services *DpvsBridge::getServices() { return s_services; }
const char *const *DpvsBridge::getImportNames() { return kImports; }
int DpvsBridge::getImportCount() { return static_cast<int>(sizeof(kImports) / sizeof(kImports[0])); }
