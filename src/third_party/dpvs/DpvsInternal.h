// internal declarations of the dPVS 4.8.24 reconstruction (dpvs.dll)
// DpvsInternal.h
//
//
// Conventions of the reconstruction
//   * Layouts are the original's x86 layouts (field offsets in the comments, sizes pinned by SWG_ORIGINAL_LAYOUT); pointer fields are pointers, so the code
//     compiles on x64 (where the layouts are not the original's).
//   * Objects with a vtable in the original keep an EXPLICIT vtable pointer (a pointer to a static table of function pointers, `const XxxVtable *vtable`) as
//     their first member, written where the original writes it (constructors, destructors).  That keeps every vptr store of the original (also the base-class
//     stores of the destructor chains that stay behind in freed memory) and lets a test map each table to the original's address
//     (DpvsReconstruction.h, originalAddressOf).  Virtual calls go through the tables.
//   * Floating point: the library is x87 code.  Expressions are written with X87::Rounder (src/shared/foundation/X87Precision.h): every operation the x87
//     performs is rounded to the precision control (24 bits in the client, a float rounding), values stored to float memory are floats.
//   * The library's allocator (Memory) is reconstructed exactly: the addresses it hands out, given the same sequence of requests and the same
//     memory from Services::allocateMemory, are the original's.
#ifndef SWG_THIRD_PARTY_DPVS_DPVSINTERNAL_H
#define SWG_THIRD_PARTY_DPVS_DPVSINTERNAL_H

#include "DPVS.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <initializer_list>

#include "../../shared/foundation/LayoutAssert.h"

namespace dpvs
{
    using u8 = std::uint8_t;
    using u16 = std::uint16_t;
    using u32 = std::uint32_t;
    using i32 = std::int32_t;
    using uptr = std::uintptr_t;

    // the application services
    extern DPVS::LibraryDefs::Services *g_services;              // Library::init's argument, or the default services object
    DPVS::LibraryDefs::Services *defaultServices();               // the library's own Services instance
    void setServices(DPVS::LibraryDefs::Services *services);

    // the guard every exported function wraps around its body: services->enterMutex() / leaveMutex()
    inline void enter() { g_services->enterMutex(); }
    inline void leave() { g_services->leaveMutex(); }

    // ---- the library's statistics counters; they only count, nothing reads them in the reconstructed part -------------------------------------------
    struct Statistics
    {
        u32 memoryOperations;     // allocations + releases
        u32 servicesMemoryCalls;  // Services::allocateMemory / releaseMemory calls of the allocator
        u32 instanceVisibilityChanges;
        u32 instanceInserts;
        u32 instanceRemoves;
        u32 linksCreated;
        u32 linksDestroyed;
        u32 nodesCreated;
        u32 nodesDestroyed;
        u32 objectMatrixSets;
        u32 coverageClears;
        u32 coverageTileClears;
    };
    extern Statistics g_stats;
    // the other counters of the statistics area (0x7c words) the visibility query increments, by their dll address
    extern u32 g_statisticsArea[0x7c];
    inline u32 &statistic(u32 address) { return g_statisticsArea[((address - 0x61a45980u) >> 2) % 0x7cu]; }
    // The dll addresses of those counters, named by what the code that writes them counts (statistic(kStat...)).  A counter whose meaning the call sites do
    // not settle is still written by its raw address.
    // -- the query
    constexpr u32 kStatQueries = 0x61a459b0;                     // Camera::resolveVisibility
    constexpr u32 kStatObjectCameraMatrices = 0x61a459a4;        // object-to-camera matrices computed (a miss of the 64-entry cache)
    constexpr u32 kStatModelTests = 0x61a45acc;                  // objects given their model's own test (Model slot 1) ...
    constexpr u32 kStatModelTestsHidden = 0x61a45ad0;            // ... and hidden by it
    constexpr u32 kStatSamplePointsPicked = 0x61a45ad4;          // new sample points of objects
    constexpr u32 kStatSamplePointsVisible = 0x61a45ac0;         // objects found visible by their sample point alone ...
    constexpr u32 kStatSamplePointsHidden = 0x61a459a8;          // ... and those whose sample point was hidden
    constexpr u32 kStatObjectsEmitted = 0x61a459b4;              // objects handed to the sorted sweep ...
    constexpr u32 kStatRegionsEmitted = 0x61a45ae4;              // ... and regions of influence
    constexpr u32 kStatRegionCommands = 0x61a45ae8;              // region enter / leave commands sent
    constexpr u32 kStatSweepPairsTested = 0x61a45aec;            // (object, region) pairs the sweep looked at ...
    constexpr u32 kStatSweepPairsTouching = 0x61a45af0;          // ... and those whose boxes touch
    // -- a cell's database
    constexpr u32 kStatDatabaseQueries = 0x61a45a40;
    constexpr u32 kStatNodesTested = 0x61a45a50;
    constexpr u32 kStatLeafNodesTested = 0x61a45a54;             // ... of nodes without children
    constexpr u32 kStatNodeClipTests = 0x61a45a5c;               // node boxes tested against the clip planes ...
    constexpr u32 kStatNodesOutside = 0x61a45a60;                // ... and outside them
    constexpr u32 kStatNodesOccluded = 0x61a45a6c;               // nodes hidden by the occlusion test
    constexpr u32 kStatNodesVisible = 0x61a45a7c;                // nodes whose objects were queued ...
    constexpr u32 kStatNodeObjects = 0x61a45aa0;                 // ... and the objects linked to them
    constexpr u32 kStatObjectsVisited = 0x61a45aa4;              // objects reached for the first time by a walk
    constexpr u32 kStatObjectClipTests = 0x61a45aa8;             // object boxes tested against the clip planes ...
    constexpr u32 kStatObjectsOutside = 0x61a45aac;              // ... and outside them
    constexpr u32 kStatObjectBoxTests = 0x61a45ab0;              // the refined plane test falling back to the model box ...
    constexpr u32 kStatObjectsRefinedOut = 0x61a45ab4;           // ... and objects it culled
    constexpr u32 kStatObjectsVisible = 0x61a45ab8;              // objects reported visible
    constexpr u32 kStatObjectOcclusionTests = 0x61a45ac4;        // objects tested with occlusion culling on ...
    constexpr u32 kStatObjectsHidden = 0x61a45ac8;               // ... and hidden
    constexpr u32 kStatNodeUpdates = 0x61a45a4c;                 // nodes brought up to date
    constexpr u32 kStatNodeSplits = 0x61a45a80;                  // nodes split
    constexpr u32 kStatRootGrowths = 0x61a45a84;                 // a new root above the tree
    constexpr u32 kStatObjectUpdates = 0x61a45a98;               // objects whose box changed ...
    constexpr u32 kStatObjectsMoved = 0x61a45a9c;                // ... and moved to another node
    constexpr u32 kStatLinksMoved = 0x61a45ae0;                  // links moved between nodes
    // the occlusion test of a database node
    constexpr u32 kStatNodeSamplesVisible = 0x61a45a74;          // nodes found visible by their sample point alone
    constexpr u32 kStatNodeFaceTests = 0x61a45a68;               // nodes whose box faces were tested
    constexpr u32 kStatNodesAtNearPlane = 0x61a45a88;            // visible because a face reaches behind the near plane
    constexpr u32 kStatNodeSamplesStale = 0x61a45a70;            // visible although the node had a sample point (which was hidden)
    constexpr u32 kStatNodeSamplesMoved = 0x61a45a78;            // the node's sample point moved to the visible pixel found
    // -- the occluders
    constexpr u32 kStatOccluderPointTests = 0x61a459bc;
    constexpr u32 kStatOccluderPolygonTests = 0x61a459c0;
    constexpr u32 kStatOccluderObjectTests = 0x61a459c4;
    constexpr u32 kStatOccluderTestsOutOfRange = 0x61a459c8;     // of the two above: outside the depth range (hidden without a test)
    constexpr u32 kStatOccludersAdded = 0x61a459cc;              // objects given an occluder record
    constexpr u32 kStatOccludersWritten = 0x61a459d0;            // occluder silhouettes written into the coverage buffer
    constexpr u32 kStatOccludersOverLimit = 0x61a459d4;          // pending occluders left for later (the limit of one pass)
    constexpr u32 kStatOccluderSilhouettesFailed = 0x61a459d8;   // pending occluders dropped: no silhouette
    constexpr u32 kStatOccluderRecordFlushes = 0x61a459dc;       // every record in use: the pending occluders written at the object's depth ...
    constexpr u32 kStatOccluderRecordFlushesAll = 0x61a459e0;    // ... and, still none free, at any depth
    constexpr u32 kStatOccluderRasterizeCalls = 0x61a459ec;      // rasterize calls with records in use and tiles to look at
    constexpr u32 kStatOccluderRecordsConsidered = 0x61a459f0;   // pending occluders it looked at
    constexpr u32 kStatOccluderWritesFailed = 0x61a459f4;        // occluders whose polygon the coverage buffer refused
    constexpr u32 kStatOccluderLinksFolded = 0x61a45af4;         // links folded into the occluders' gain
    // -- the coverage buffer
    constexpr u32 kStatHierarchyBaseRefreshes = 0x61a459b8;      // level 0 of the depth hierarchy recomputed
    constexpr u32 kStatCoverageBlocksWritten = 0x61a459e4;       // blocks written by occluders
    constexpr u32 kStatCoveragePolygonTests = 0x61a45a00;
    constexpr u32 kStatCoveragePointTests = 0x61a45a04;
    constexpr u32 kStatCoverageRectTests = 0x61a45a08;
    constexpr u32 kStatPointMaskTests = 0x61a45a0c;              // point tests decided by a partial block's mask ...
    constexpr u32 kStatPointMaskCovered = 0x61a45a14;            // ... and covered
    constexpr u32 kStatRectMaskTests = 0x61a45a10;               // partial blocks a rectangle test looked into ...
    constexpr u32 kStatRectMaskCovered = 0x61a45a18;             // ... and covered
    constexpr u32 kStatCoverageTiles = 0x61a45a20;               // tiles written, or tested block by block
    constexpr u32 kStatWrittenEdges = 0x61a45a24;                // edges of the polygons written
    constexpr u32 kStatTestedEdges = 0x61a45a28;                 // edges of the polygons tested
    constexpr u32 kStatEdgesClipped = 0x61a45a2c;                // edges cut at the view's border
    constexpr u32 kStatPolygonTestDepths = 0x61a45a3c;           // block depths a polygon test compared with its depth planes
    // -- the models
    constexpr u32 kStatSilhouetteBlocksCreated = 0x61a45984;     // cached silhouettes of meshes made
    constexpr u32 kStatSilhouetteBlocksEvicted = 0x61a45988;     // and freed
    constexpr u32 kStatMeshSilhouettes = 0x61a4598c;             // silhouettes of meshes asked for
    constexpr u32 kStatSilhouetteBlocksSearched = 0x61a45990;    // cached silhouettes looked at for the nearest eye
    constexpr u32 kStatMeshCacheBytes = 0x61a45998;              // the mesh cache's bytes in use (set, not counted)
    constexpr u32 kStatNearRegionTests = 0x61a459f8;
    constexpr u32 kStatMeshNearSilhouettes = 0x61a459fc;         // silhouettes of meshes reaching behind the near plane
    constexpr u32 kStatBoxScreenRects = 0x61a45b14;
    constexpr u32 kStatMeshScreenRects = 0x61a45b18;
    constexpr u32 kStatBoxSilhouettes = 0x61a45b1c;
    constexpr u32 kStatBoxNearSilhouettes = 0x61a45b20;
    constexpr u32 kStatBoxNearSilhouettesFailed = 0x61a45b24;    // ... returning false
    constexpr u32 kStatMeshOccluderSilhouettes = 0x61a45b28;
    constexpr u32 kStatDerivedComputed = 0x61a45b2c;             // derived data of meshes computed
    constexpr u32 kStatDerivedBytes = 0x61a45b30;                // the bytes of the derived data held (set, not counted)
    constexpr u32 kStatDerivedCount = 0x61a45b34;                // the meshes holding derived data (set, not counted)

    // the mask that clears `bits` in a byte of flags: flags &= allBut(bit)
    constexpr u8 allBut(int bits) { return static_cast<u8>(~bits); }

    // the object counts (zeroed by Library::init and Library::exit)
    struct LiveCounts
    {
        i32 cells;
        i32 cameras;
        i32 cameraIds;            // incremented by ImpCamera's constructor, decremented by its destructor
        i32 unused28;
        i32 portals;
        i32 regions;
        i32 objects;
        i32 meshModels;
        i32 models;
    };
    extern LiveCounts g_counts;
    void clearLiveCounts();
    void releaseLiveCounts();

    extern float g_currentTime;   // the library's notion of "now" (written by the visibility query; read by the database's timestamps)

    // ---- reporting what is not reconstructed --------------------------------------------------------------------------------------------------------------------------
    // logs "UNIMPLEMENTED dpvs <address> <what>" once per address (stderr) and counts it; never a fake result: callers stop or do nothing observable
    void unimplemented(u32 originalAddress, const char *what);

    // the library's time stamp counter replaced by the caller's (the replay test; DpvsQuery.cpp)
    void setTimeStampCounter(double (*counter)());

    // ---- explicit vtables (see the conventions above) ----------------------------------------------------------------------------------------------------------------
    // the one slot every library object's table starts with: the scalar deleting destructor (flags & 1: also free the memory, with the C runtime's operator delete
    // in the original -- the library only ever passes 0)
    struct BaseVtable
    {
        void (*deletingDestructor)(void *self, u32 flags);
    };

    // registers a table of this reconstruction with the address of the original's table it reproduces (for the tests' heap comparison); the tables register
    // themselves from static initialisers (DPVS_REGISTER_TABLE)
    void registerOriginalAddress(const void *ours, u32 original, const char *name);
    // a static area of `size` bytes: every address inside it maps to the same offset in the original's area (the library computes pointers into its static buffers)
    void registerOriginalRange(const void *ours, u32 size, u32 original, const char *name);
    struct TableRegistration
    {
        TableRegistration(const void *ours, u32 original, const char *name) { registerOriginalAddress(ours, original, name); }
    };
#define DPVS_REGISTER_TABLE(table, original) static const ::dpvs::TableRegistration s_registration_##table(&table, original, #table)

    // ---- the allocator's decisions follow the original's sizes on x64 too ---------------------------------------------------------------------------------------------
    // The library's decisions depend on which block its allocator reuses (the names a trace gives the library's objects, the order of the pointer sets), so the
    // x64 build has to reuse the same blocks in the same order as the x86 build (= the original).  Every request is therefore made in the ORIGINAL's bytes (the
    // x86 layout of what is allocated: originalSize<T>()), and the x64 allocator lays its whole geometry out kMemoryScale times as wide -- blocks, pages, chunk
    // headers and the temporary stack -- so it takes exactly the x86 decisions, and every x64 structure (at most twice its x86 size) fits.  x86: scale 1, the
    // original's sizes are the sizeofs (asserted), nothing changes.
    constexpr u32 kMemoryScale = 2;
    template <typename T> struct OriginalSize
    {
        static constexpr u32 value = static_cast<u32>(sizeof(T));    // a type without pointers: the same on both builds
    };
    template <typename T> struct OriginalSize<T *>
    {
        static constexpr u32 value = 4;
    };
    template <> struct OriginalSize<uptr>
    {
        static constexpr u32 value = 4;
    };
    template <typename T> constexpr u32 originalSize() { return OriginalSize<T>::value; }
    // the original's size of a type with pointers (asserted on x86; on x64 the type must fit twice that)
#define DPVS_ORIGINAL_SIZE(T, n)                                                                                                                                   \
    template <> struct OriginalSize<T>                                                                                                                             \
    {                                                                                                                                                             \
        static constexpr u32 value = (n);                                                                                                                         \
    };                                                                                                                                                            \
    SWG_ORIGINAL_LAYOUT(sizeof(T) == (n), #T ": the original's size");                                                                                           \
    SWG_PORTABLE_LAYOUT(sizeof(T) <= kMemoryScale * (n), #T ": fits its scaled block")

    // the library's allocator: Memory (one instance) -
    // Small requests (rounded size <= 0x110) come from pages of 0x2000 bytes per size class (16-byte steps); larger ones from chunks of at least 0x8110 bytes that the
    // allocator gets from Services::allocateMemory, as blocks with a two-word header {next block, previous block | tag} kept in 32 size bins.  Tags: 0 free, 1 used,
    // 2 chunk sentinel, 3 small (the header word of a small block is its page | 3).
    struct MemoryPage;
    struct MemoryBlock;
    struct Memory
    {
        MemoryPage *pages[17];        // +0x00: the page lists of the 17 small size classes (16, 32, ... 272 bytes)
        u8 *chunks;                   // +0x44: the chunk list (chunk header {prev, next, raw allocation, size})
        u32 chunkBytes;               // +0x48
        u32 usedBytes;                // +0x4c
        u32 binMask;                  // +0x50: bit i set: bins[i] is not empty
        MemoryBlock *bins[32];        // +0x54: free blocks by size: bin 31 - bsr(size)

        void *allocate(u32 size);
        void *allocateSmall(u32 rounded);
        void release(void *memory);
        void releaseChunk(MemoryBlock *block);
        void destroy();
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Memory) == 0xd4, "Memory");
    extern Memory g_memory;
    extern u32 g_allocations;
    extern u32 g_releases;

    void *allocate(u32 size);
    void release(void *memory);
    void destroyMemory();

    // ---- the pointer hash set the library uses everywhere (Cell, PhysicalPortal, the database) ------------------------------------------------------------------------
    // capacity a power of two (at least 8, the 8 first entries inline), chained by entry index, a free list through the entries; grows when full, shrinks when
    // the count falls below a third of the capacity (capacity > 8).  Hash: (v >> 5) + (v >> 10) + v + (v >> 20).
    struct PointerSetEntry
    {
        i32 next;
        uptr value;
    };
    struct PointerSet
    {
        u32 capacity;                 // +0x00
        i32 *buckets;                 // +0x04
        PointerSetEntry *entries;     // +0x08 (allocated: a 0x10-byte header holding the capacity, then the entries)
        i32 freeHead;                 // +0x0c (-1: full)
        i32 count;                    // +0x10
        i32 inlineBuckets[8];         // +0x14
        PointerSetEntry inlineEntries[8];   // +0x34

        static u32 hash(uptr v)
        {
            const u32 x = static_cast<u32>(v);
            return (x >> 5) + (x >> 10) + x + (x >> 20);
        }
        void construct();             // the inline initialisation of the constructors
        void rehash(u32 newCapacity); // the same code is inlined in insert / remove
        void insert(uptr v);
        void remove(uptr v);
        bool contains(uptr v) const;
        i32 copyValues(uptr *out) const;   // the bucket-order walk of the destructors
    };
    SWG_ORIGINAL_LAYOUT(sizeof(PointerSet) == 0x74, "PointerSet");
    DPVS_ORIGINAL_SIZE(PointerSetEntry, 8);
    DPVS_ORIGINAL_SIZE(PointerSet, 0x74);

    // ---- forward declarations of the reconstructed classes -------------------------------------------------------------------------------------------------------------
    struct ImpCell;
    struct ImpObject;
    struct ImpModel;
    struct ImpCamera;
    struct ImpPhysicalPortal;
    struct ImpRegionOfInfluence;
    struct PublicObject;
    struct Database;
}

#endif
