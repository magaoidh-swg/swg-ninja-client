// DpvsBridge.cpp -- see DpvsBridge.h
#include "DpvsBridge.h"
#include "DpvsTrace.h"                // the DPVS call trace (SWG_DPVS_TRACE, x86 only, off by default)

#include "ExitChain.h"
#include "Fatal.h"
#include "X87Precision.h"             // the x87 word change of the x86 dll load, on the software word

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    void *(*s_allocate)(unsigned int) = nullptr;
    void (*s_release)(void *) = nullptr;
}

#if defined(_M_X64) && defined(SWG_DPVS_RECONSTRUCTION)
// The memory of the library's services on x64 -- a deterministic arena.  The library's pointer hash sets order their entries by the hash of the
// low 32 bits of an object's address (src/third_party/dpvs DpvsInternal.h PointerSet::hash), and its allocator hands out addresses inside the chunks the
// services return; with malloc those chunks land wherever the heap puts them (address space randomisation), so the iteration order of a cell's portals or
// cameras could change from run to run.  The arena reserves one region at a fixed address below 4 GB (the same low 32 bits in every run, as the 32-bit
// original's heap gives a repeatable layout) and serves the requests from it in call order: first fit from a free list, else the end of the region.
// If the fixed address is taken the reservation goes anywhere (logged once; the order then follows the address space) and, if even that fails, malloc.
namespace
{
    constexpr std::uintptr_t kArenaHint = 0x30000000u;            // a 32-bit address: the low 32 bits of every block equal the full address
    constexpr std::size_t kArenaSize = std::size_t(1) << 30;      // reserved; committed as the end moves
    constexpr std::size_t kArenaStep = std::size_t(1) << 16;
    constexpr std::size_t kHeader = 16;                           // {size of the block (header included), next free}

    struct ArenaBlock { std::size_t size; ArenaBlock *next; };

    CRITICAL_SECTION s_arenaSection;
    INIT_ONCE s_arenaOnce = INIT_ONCE_STATIC_INIT;
    unsigned char *s_arenaBase = nullptr;
    std::size_t s_arenaUsed = 0;
    std::size_t s_arenaCommitted = 0;
    ArenaBlock *s_arenaFree = nullptr;

    BOOL CALLBACK arenaInit(PINIT_ONCE, PVOID, PVOID *)
    {
        InitializeCriticalSection(&s_arenaSection);
        void *base = VirtualAlloc(reinterpret_cast<void *>(kArenaHint), kArenaSize, MEM_RESERVE, PAGE_READWRITE);
        if (!base)
        {
            base = VirtualAlloc(nullptr, kArenaSize, MEM_RESERVE, PAGE_READWRITE);
            std::fprintf(stderr, "DpvsBridge: the fixed arena address 0x%llx is taken; the library's set order follows the address space\n",
                         static_cast<unsigned long long>(kArenaHint));
        }
        s_arenaBase = static_cast<unsigned char *>(base);
        return TRUE;
    }

    bool inArena(const void *p)
    {
        const unsigned char *c = static_cast<const unsigned char *>(p);
        return s_arenaBase && c >= s_arenaBase && c < s_arenaBase + kArenaSize;
    }

    void *arenaAllocate(unsigned int request)
    {
        InitOnceExecuteOnce(&s_arenaOnce, arenaInit, nullptr, nullptr);
        if (!s_arenaBase)
            return std::malloc(request);
        const std::size_t need = (static_cast<std::size_t>(request) + kHeader + 15) & ~std::size_t(15);
        EnterCriticalSection(&s_arenaSection);
        void *result = nullptr;
        ArenaBlock **link = &s_arenaFree;
        for (ArenaBlock *b = s_arenaFree; b; link = &b->next, b = b->next)
        {
            if (b->size >= need)
            {
                *link = b->next;                  // the whole block (no split: simple and deterministic; the library asks for few, large chunks)
                result = reinterpret_cast<unsigned char *>(b) + kHeader;
                break;
            }
        }
        if (!result && s_arenaUsed + need <= kArenaSize)
        {
            if (s_arenaUsed + need > s_arenaCommitted)
            {
                const std::size_t target = (s_arenaUsed + need + kArenaStep - 1) & ~(kArenaStep - 1);
                if (VirtualAlloc(s_arenaBase + s_arenaCommitted, target - s_arenaCommitted, MEM_COMMIT, PAGE_READWRITE))
                    s_arenaCommitted = target;
            }
            if (s_arenaUsed + need <= s_arenaCommitted)
            {
                ArenaBlock *b = reinterpret_cast<ArenaBlock *>(s_arenaBase + s_arenaUsed);
                b->size = need;
                b->next = nullptr;
                s_arenaUsed += need;
                result = reinterpret_cast<unsigned char *>(b) + kHeader;
            }
        }
        LeaveCriticalSection(&s_arenaSection);
        return result ? result : std::malloc(request);
    }

    void arenaRelease(void *memory)
    {
        if (!memory)
            return;
        if (!inArena(memory))
        {
            std::free(memory);
            return;
        }
        EnterCriticalSection(&s_arenaSection);
        ArenaBlock *b = reinterpret_cast<ArenaBlock *>(static_cast<unsigned char *>(memory) - kHeader);
        b->next = s_arenaFree;
        s_arenaFree = b;
        LeaveCriticalSection(&s_arenaSection);
    }
}
#define DPVS_DEFAULT_ALLOCATE arenaAllocate
#define DPVS_DEFAULT_RELEASE arenaRelease
#else
#define DPVS_DEFAULT_ALLOCATE std::malloc
#define DPVS_DEFAULT_RELEASE std::free
#endif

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
            DpvsTrace::note("Services::error", message);                              // nothing unless the trace is on
            if (!ExitChain::isFataling())
                Fatal("DPVS error: %s", message);
        }
        void *allocateMemory(unsigned int size) override { return s_allocate ? s_allocate(size) : DPVS_DEFAULT_ALLOCATE(size); } // MemoryManager::allocate(size, ret, false, true)
        void releaseMemory(void *memory) override { if (s_release) s_release(memory); else DPVS_DEFAULT_RELEASE(memory); }   // MemoryManager::free(memory, false)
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
#if defined(SWG_DPVS_RECONSTRUCTION)
    // the bridge over the reconstruction (src/third_party/dpvs, linked in): nothing to load, no import table to trace
    (void)clientDirectory;
    // x64 only: on x86 the LoadLibrary below runs the C runtime start-up of the original dpvs.dll on this (the main) thread, and that
    // start-up sets the x87 precision control to 53 bits (the main thread's word is 0x007f at the load and 0x027f after it, the other
    // fields unchanged -- what _controlfp(_PC_53, _MCW_PC) does).  The x64 client binds the reconstruction instead: no dll, no start-up, so the same change is
    // applied to the thread's software word here.  Until the next FloatingPointUnit::update both builds then compute at 53 bits -- the naboo terrain template the
    // first scene loads in that window takes its generator precision from the word (PC53 on x86; with PC24 the terrain heights would differ by 1 .. 4 ulp).
    X87::setPrecision(53);
    s_loaded = true;
    return true;
#else
    std::string path = clientDirectory ? clientDirectory : "";
    if (!path.empty() && path.back() != '\\' && path.back() != '/')
        path += '\\';
    path += "dpvs.dll";
    s_loaded = LoadLibraryA(path.c_str()) != nullptr;
    // SWG_DPVS_TRACE=<file> routes the delay-load import slots of dpvs.dll through the trace wrappers (DpvsTrace.h); unset, nothing changes
    if (s_loaded)
        DpvsTrace::installFromEnvironment();
    return s_loaded;
#endif
}

void DpvsBridge::setMemoryFunctions(void *(*allocate)(unsigned int size), void (*release)(void *memory))
{
    s_allocate = allocate;
    s_release = release;
}

#if defined(SWG_DPVS_RECONSTRUCTION)
bool DpvsBridge::isLoaded() { return s_loaded; }
#else
bool DpvsBridge::isLoaded() { return s_loaded || GetModuleHandleA("dpvs.dll") != nullptr; }
#endif

bool DpvsBridge::initialize()
{
    if (!isLoaded())
        return false;
    if (s_services)
        return true;
    s_services = new RenderWorldServices;            // an 8 byte allocation constructed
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
