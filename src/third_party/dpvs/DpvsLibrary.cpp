// dpvs.dll: Library, LibraryDefs::Services, the library's global state and its small global helpers
// DpvsLibrary.cpp
//
#include "DpvsLibrary.h"
#include "DpvsReconstruction.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <mutex>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace dpvs
{
    Statistics g_stats = {};
    LiveCounts g_counts = {};
    float g_currentTime = 0.0f;

    namespace
    {
        // the library's own services object (constructed by the static initialiser, destroyed)
        DPVS::LibraryDefs::Services &theDefaultServices()
        {
            static DPVS::LibraryDefs::Services *services = new DPVS::LibraryDefs::Services;     // never destroyed: the library can be called at process exit
            return *services;
        }

        bool g_initialized = false;
        u32 g_cpuFlags = 0;                // 1 MMX, 2 CMOV, 4 3DNow (AMD), 8 Athlon extensions (AMD), 0x10 SSE (Intel, OS support checked)
        bool g_cpuFlagsKnown = false;
        char g_versionString[64];
    }

    DPVS::LibraryDefs::Services *g_services = nullptr;
    bool g_matrixFormat0 = false;          // Library::init(MATRIX_FORMAT_0): the matrices the application passes are transposed (Matrix4x4 -> 3x4)

    DPVS::LibraryDefs::Services *defaultServices() { return &theDefaultServices(); }

    void setServices(DPVS::LibraryDefs::Services *services) { g_services = services ? services : defaultServices(); }

    namespace
    {
        // the services pointer starts as the default object
        struct ServicesInitialiser
        {
            ServicesInitialiser() { g_services = defaultServices(); }
        } s_servicesInitialiser;
    }

    void clearLiveCounts() { std::memset(&g_counts, 0, sizeof(g_counts)); }

    // every non-zero count is set to zero; the debug build would report them
    void releaseLiveCounts()
    {
        i32 *const counts = reinterpret_cast<i32 *>(&g_counts);
        for (size_t i = 0; i < sizeof(g_counts) / sizeof(i32); ++i)
            if (counts[i] != 0)
                counts[i] = 0;
    }

    // ---- what is not reconstructed --------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        std::mutex &unimplementedLock()
        {
            static std::mutex *lock = new std::mutex;
            return *lock;
        }
        std::map<u32, long> &unimplementedSites()
        {
            static std::map<u32, long> *sites = new std::map<u32, long>;
            return *sites;
        }
    }

    void unimplemented(u32 originalAddress, const char *what)
    {
        std::lock_guard<std::mutex> guard(unimplementedLock());
        long &count = unimplementedSites()[originalAddress];
        if (count++ == 0)
            std::fprintf(stderr, "UNIMPLEMENTED dpvs 0x%08x %s\n", originalAddress, what);
    }

    // ---- the table registry (DpvsReconstruction.h) ------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        std::map<uptr, std::pair<u32, const char *>> &registry()
        {
            static std::map<uptr, std::pair<u32, const char *>> *table = new std::map<uptr, std::pair<u32, const char *>>;
            return *table;
        }
    }

    void registerOriginalAddress(const void *ours, u32 original, const char *name) { registry()[reinterpret_cast<uptr>(ours)] = std::make_pair(original, name); }

    namespace
    {
        struct Range
        {
            uptr begin;
            u32 size;
            u32 original;
        };
        std::map<uptr, Range> &ranges()
        {
            static std::map<uptr, Range> *table = new std::map<uptr, Range>;
            return *table;
        }
    }

    void registerOriginalRange(const void *ours, u32 size, u32 original, const char *name)
    {
        (void)name;
        const uptr begin = reinterpret_cast<uptr>(ours);
        ranges()[begin] = Range{begin, size, original};
    }

    // the CPU detection (run once by the dll's static initialisers)
    namespace
    {
        void cpuid(int leaf, int out[4])
        {
#if defined(_MSC_VER)
            __cpuid(out, leaf);
#else
            out[0] = out[1] = out[2] = out[3] = 0;
            (void)leaf;
#endif
        }

        // GenuineIntel with FPU, CMOV, MMX, FXSR and SSE (cpuid 1 edx & 0x3808001) and a signature (eax & 0xfff) of at least 0x672; then an SSE
        // instruction (xorps) under a structured exception handler proves the operating system supports it.  The process this reconstruction runs in executes SSE
        // (the x86 build is compiled for SSE2, x64 always has it), so that last test always succeeds here.
        bool detectSse()
        {
            int r[4];
            cpuid(0, r);
            if (!(r[1] == 0x756e6547 && r[3] == 0x49656e69 && r[2] == 0x6c65746e))
                return false;
            cpuid(1, r);
            return (static_cast<u32>(r[3]) & 0x3808001u) == 0x3808001u && (r[0] & 0xfff) >= 0x672;
        }

        bool isAuthenticAmd()
        {
            int r[4];
            cpuid(0, r);
            char vendor[13];
            std::memcpy(vendor, &r[1], 4);
            std::memcpy(vendor + 4, &r[3], 4);
            std::memcpy(vendor + 8, &r[2], 4);
            vendor[12] = 0;
            return std::strcmp(vendor, "AuthenticAMD") == 0;     // the string
        }

        void detectCpu()
        {
            u32 flags = 0;
            int r[4];
            cpuid(1, r);
            if (static_cast<u32>(r[3]) & 0x800000u)
                flags = 1;
            cpuid(1, r);
            if (static_cast<u32>(r[3]) & 0x8000u)
                flags |= 2;
            int e[4];
            cpuid(static_cast<int>(0x80000001u), e);
            const bool has3dNow = (static_cast<u32>(e[3]) & 0x80000000u) != 0;
            if (isAuthenticAmd() && has3dNow)
                flags |= 4;
            cpuid(static_cast<int>(0x80000001u), e);
            if (isAuthenticAmd() && (static_cast<u32>(e[3]) & 0x80000000u) != 0)
            {
                cpuid(static_cast<int>(0x80000001u), e);
                if ((static_cast<u32>(e[3]) & 0x40400000u) == 0x40400000u)
                    flags |= 8;
            }
            if (detectSse())
                flags |= 0x10;
            g_cpuFlags = flags;
            g_cpuFlagsKnown = true;
        }

        struct CpuInitialiser
        {
            CpuInitialiser() { detectCpu(); }
        } s_cpuInitialiser;
    }

    u32 cpuFlags()
    {
        if (!g_cpuFlagsKnown)
            detectCpu();
        return g_cpuFlags;
    }

    // the temporary stack (one instance)
    TemporaryStack g_temporary;            // zeroed by the static initialiser, which is the folded Frustum constructor

    void TemporaryStack::resize(i32 newCapacity)
    {
        if (frames)
            release(reinterpret_cast<u8 *>(frames) - 0x10);
        frames = nullptr;
        frameCapacity = 0;
        release(raw);
        raw = nullptr;
        base = nullptr;
        used = 0;
        capacity = newCapacity;
        if (newCapacity > 0)
        {
            raw = static_cast<u8 *>(allocate(static_cast<u32>(newCapacity) + 0x20));
            base = reinterpret_cast<u8 *>((reinterpret_cast<uptr>(raw) + 0x1f) & ~static_cast<uptr>(0x1f));
        }
    }

    void *TemporaryStack::push(i32 size)
    {
        const u32 slot = static_cast<u32>(depth);
        depth = static_cast<i32>(slot + 1);
        const u32 rounded = static_cast<u32>(size + 15) & 0xfffffff0u;
        u32 frameCount = frameCapacity;
        if (frameCount <= slot)
        {
            const u32 grown = frameCount + 8 + slot;
            if (frameCount != grown)
            {
                Frame *newFrames = nullptr;
                if (grown != 0)
                {
                    u32 *const block = static_cast<u32 *>(allocate(grown * originalSize<Frame>() + 0x10));
                    block[0] = grown;
                    newFrames = reinterpret_cast<Frame *>(reinterpret_cast<u8 *>(block) + 0x10);
                    if (frames)
                    {
                        const u32 keep = grown <= frameCapacity ? grown : frameCapacity;
                        for (u32 i = 0; i < keep; ++i)
                            newFrames[i] = frames[i];
                    }
                }
                if (frames)
                    release(reinterpret_cast<u8 *>(frames) - 0x10);
                frames = newFrames;
                frameCapacity = grown;
            }
        }
        Frame &frame = frames[slot];
        if (static_cast<i32>(rounded + static_cast<u32>(used)) <= capacity)
        {
            frame.size = rounded;
            frame.heap = nullptr;
            const i32 offset = used;
            used = offset + static_cast<i32>(rounded);
            // the stack counts in the original's bytes; x64 lays its frames out kMemoryScale times as wide (its block is that much larger too)
            return base + static_cast<uptr>(offset) * kMemoryScale;
        }
        void *const p = allocate(rounded);
        frame.size = rounded;
        frame.heap = p;
        return p;
    }

    void TemporaryStack::pop()
    {
        const i32 d = --depth;
        Frame &frame = frames[d];
        if (frame.heap)
        {
            release(frame.heap);
            return;
        }
        used -= static_cast<i32>(frame.size);
    }

    // the name map of ReferenceCount::setName
    NameMap g_names;

    // the table grows to twice its capacity, at least 4
    void NameTable::grow()
    {
        u32 newCapacity = static_cast<u32>(capacity) << 1;
        if (newCapacity < 4)
            newCapacity = 4;
        u32 *const block = static_cast<u32 *>(allocate(newCapacity * originalSize<NameEntry>() + 0x10));
        block[0] = newCapacity;
        NameEntry *const newEntries = reinterpret_cast<NameEntry *>(reinterpret_cast<u8 *>(block) + 0x10);
        i32 *const newBuckets = static_cast<i32 *>(allocate(newCapacity * 4));
        for (u32 i = 0; i < newCapacity; ++i)
        {
            newEntries[i].next = -1;
            newBuckets[i] = -1;
        }
        u32 n = 0;
        if (capacity != 0)
        {
            for (i32 b = 0; b < capacity; ++b)
                for (i32 i = buckets[b]; i != -1; i = entries[i].next)
                {
                    const uptr key = entries[i].key;
                    newEntries[n].key = key;
                    newEntries[n].name = entries[i].name;
                    const u32 k = PointerSet::hash(key) & (newCapacity - 1);
                    newEntries[n].next = newBuckets[k];
                    newBuckets[k] = static_cast<i32>(n);
                    ++n;
                }
            release(buckets);
            if (entries)
                release(reinterpret_cast<u8 *>(entries) - 0x10);
        }
        if (static_cast<i32>(n) < static_cast<i32>(newCapacity))
            for (u32 u = n; static_cast<i32>(u) < static_cast<i32>(newCapacity);)
            {
                newEntries[u].next = static_cast<i32>(u + 1);
                ++u;
            }
        newEntries[newCapacity - 1].next = -1;
        freeHead = static_cast<i32>(n);
        entries = newEntries;
        capacity = static_cast<i32>(newCapacity);
        buckets = newBuckets;
    }

    // the name of `key` removed (the table goes away with its last name)
    void NameMap::remove(uptr key)
    {
        NameTable *const t = table;
        if (!t)
            return;
        const u32 h = PointerSet::hash(key);
        i32 i = t->buckets[(static_cast<u32>(t->capacity) - 1) & h];
        if (i == -1)
            return;
        while (t->entries[i].key != key)
        {
            i = t->entries[i].next;
            if (i == -1)
                return;
        }
        char *name = nullptr;
        for (i32 j = t->buckets[(static_cast<u32>(t->capacity) - 1) & h]; j != -1; j = t->entries[j].next)
            if (t->entries[j].key == key)
            {
                name = t->entries[j].name;
                break;
            }
        release(name);
        NameTable *const u = table;
        i32 *const head = &u->buckets[(static_cast<u32>(u->capacity) - 1) & h];
        i32 previous = -1;
        for (i32 j = *head; j != -1; previous = j, j = u->entries[j].next)
            if (u->entries[j].key == key)
            {
                if (previous == -1)
                    *head = u->entries[j].next;
                else
                    u->entries[previous].next = u->entries[j].next;
                u->entries[j].next = u->freeHead;
                u->freeHead = j;
                break;
            }
        if (--count == 0)
        {
            NameTable *const done = table;
            if (done)
            {
                release(done->buckets);
                if (done->entries)
                    release(reinterpret_cast<u8 *>(done->entries) - 0x10);
                release(done);
            }
            table = nullptr;
        }
    }

    void NameMap::set(uptr key, const char *name)
    {
        remove(key);
        if (!name || !*name)
            return;
        if (!table)
        {
            NameTable *t = static_cast<NameTable *>(allocate(originalSize<NameTable>()));
            if (t)
            {
                t->buckets = nullptr;
                t->entries = nullptr;
                t->freeHead = -1;
                t->capacity = 0;
                t->grow();
            }
            table = t;
        }
        i32 length = 0;
        while (name[length])
            ++length;
        char *const copy = static_cast<char *>(allocate(static_cast<u32>(length + 1)));
        i32 k = 0;
        for (; name[k]; ++k)
            copy[k] = name[k];
        copy[k] = 0;
        NameTable *const t = table;
        if (t->freeHead == -1)
            t->grow();
        const i32 i = t->freeHead;
        t->freeHead = t->entries[i].next;
        const u32 b = PointerSet::hash(key) & (static_cast<u32>(t->capacity) - 1);
        t->entries[i].key = key;
        t->entries[i].name = copy;
        t->entries[i].next = t->buckets[b];
        t->buckets[b] = i;
        ++count;
    }

    // ---- the library-level objects that Library::init / exit create and destroy --------------------------------------------------------------------------------------------
    MeshCache *g_meshCache = nullptr;
    DatabaseScratch *g_scratch = nullptr;
    ImpCommanderHeader *g_commanders = nullptr;   // the list of the commanders' implementation blocks

    void destroyScratch()
    {
        DatabaseScratch *const s = g_scratch;
        if (s)
        {
            release(s->buffer);
            release(s);
        }
        g_scratch = nullptr;
    }

    // every commander's implementation block freed; the commanders lose it
    void destroyCommanders()
    {
        ImpCommanderHeader *c = g_commanders;
        while (c)
        {
            if (!c->previous)
                g_commanders = c->next;
            else
            {
                g_commanders = c;
                c->previous->next = c->next;
            }
            if (c->next)
                c->next->previous = c->previous;
            c->previous = nullptr;
            c->next = nullptr;
            commanderImplementation(c->commander) = nullptr;
            c->instanceObject = nullptr;
            release(c);
            c = g_commanders;
        }
        g_commanders = c;
    }
}

// =================================================================================================================================================================================
// the exported functions
// =================================================================================================================================================================================

DPVS::LibraryDefs::Services::Services() {}
DPVS::LibraryDefs::Services::~Services() {}
// printf("%s", message)
void DPVS::LibraryDefs::Services::error(const char *message) { std::printf("%s", message); }
void *DPVS::LibraryDefs::Services::allocateMemory(unsigned int size) { return std::malloc(size); }
void DPVS::LibraryDefs::Services::releaseMemory(void *memory) { std::free(memory); }
// the C runtime's clock (milliseconds since the process started, from GetSystemTimeAsFileTime) * 0.001
float DPVS::LibraryDefs::Services::getTime()
{
    const double t = static_cast<double>(static_cast<int>(std::clock())) * 0.001;
    return static_cast<float>(t);
}
// the same empty function as Library::checkConsistency
void DPVS::LibraryDefs::Services::enterMutex() {}
void DPVS::LibraryDefs::Services::leaveMutex() {}

void DPVS::Library::init(LibraryDefs::MatrixFormat matrixFormat, LibraryDefs::Services *services)
{
    using namespace dpvs;
    if (!g_initialized)
    {
        g_matrixFormat0 = matrixFormat == 0;
        g_initialized = true;
        setServices(services);
        enter();
        clearLiveCounts();
        createMeshCache();
        g_meshCache->setBudget(0x40000);
        g_temporary.resize(0x10000);
        leave();
    }
    checkConsistency();
}

void DPVS::Library::exit()
{
    using namespace dpvs;
    if (!g_initialized)
        return;
    enter();
    checkConsistency();
    destroyMeshCache();
    releaseLiveCounts();
    g_temporary.resize(0);
    destroyCommanders();
    destroyScratch();
    destroyMemory();
    leave();
    g_services = defaultServices();
    g_initialized = false;
}

void DPVS::Library::checkConsistency() {}

const char *DPVS::Library::getInfoString(LibraryDefs::InfoString which)
{
    using namespace dpvs;
    enter();
    const char *result = "";
    switch (static_cast<int>(which))
    {
    case 0:
        std::snprintf(g_versionString, sizeof(g_versionString), "dPVS %d.%d.%d", 4, 8, 24);
        result = g_versionString;
        break;
    case 1:
        result = "Copyright (c) 1999-2003 Hybrid Graphics, Ltd. All Rights Reserved.";
        break;
    case 2:
        result = "Aug 24 2003 15:50:05";
        break;
    case 3:
        result = "registered version";
        break;
    case 4:
        result = "dpvs@surrender3d.com";
        break;
    case 5:
    {
        const u32 flags = cpuFlags();
        if (flags & 8)
            result = "X86+MMX+Athlon";
        else if (flags & 0x10)
            result = "X86+MMX+SSE";
        else if (flags & 4)
            result = "X86+MMX+3DNow";
        else if (!(flags & 1))
            result = "X86 (32-bit)";
        else
            result = "X86+MMX";
        break;
    }
    case 6:
        result = "Microsoft Visual C++";
        break;
    default:
        break;
    }
    leave();
    return result;
}

// ---- DpvsReconstruction.h ----------------------------------------------------------------------------------------------------------------------------------------------------------
namespace DpvsReconstruction
{
    unsigned originalAddressOf(const void *pointer)
    {
        const auto &table = dpvs::registry();
        const dpvs::uptr p = reinterpret_cast<dpvs::uptr>(pointer);
        const auto it = table.find(p);
        if (it != table.end())
            return it->second.first;
        const auto &areas = dpvs::ranges();
        auto r = areas.upper_bound(p);
        if (r == areas.begin())
            return 0u;
        --r;
        if (p >= r->second.begin && p < r->second.begin + r->second.size)
            return r->second.original + static_cast<unsigned>(p - r->second.begin);
        return 0u;
    }

    long unimplementedCount()
    {
        std::lock_guard<std::mutex> guard(dpvs::unimplementedLock());
        long total = 0;
        for (const auto &site : dpvs::unimplementedSites())
            total += site.second;
        return total;
    }

    void forEachUnimplemented(void (*callback)(unsigned address, long count, void *context), void *context)
    {
        std::lock_guard<std::mutex> guard(dpvs::unimplementedLock());
        for (const auto &site : dpvs::unimplementedSites())
            callback(site.first, site.second, context);
    }

    unsigned cpuFlags() { return dpvs::cpuFlags(); }

    void setTimeStampCounter(double (*counter)()) { dpvs::setTimeStampCounter(counter); }
}
