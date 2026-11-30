// dpvs.dll: the library-level state (temporary stack, name map, commanders, the mesh cache)
// DpvsLibrary.h
//
#ifndef SWG_THIRD_PARTY_DPVS_DPVSLIBRARY_H
#define SWG_THIRD_PARTY_DPVS_DPVSLIBRARY_H

#include "DpvsInternal.h"

namespace dpvs
{
    extern bool g_matrixFormat0;
    u32 cpuFlags();                        // set by the CPU detection

    // the temporary stack: LIFO scratch memory for the mesh processing; frames beyond the capacity come from the allocator
    struct TemporaryStack
    {
        struct Frame
        {
            void *heap;                    // +0: the block when the frame did not fit (0: inside the stack)
            u32 size;                      // +4
        };
        i32 capacity;                      // +0x00
        i32 used;                          // +0x04
        u8 *raw;                           // +0x08
        u8 *base;                          // +0x0c: raw rounded up to 32 bytes
        i32 depth;                         // +0x10
        Frame *frames;                     // +0x14 (allocated with a 0x10-byte header)
        u32 frameCapacity;                 // +0x18

        void resize(i32 newCapacity);
        void *push(i32 size);
        void pop();
    };
    SWG_ORIGINAL_LAYOUT(sizeof(TemporaryStack) == 0x1c, "TemporaryStack");
    DPVS_ORIGINAL_SIZE(TemporaryStack::Frame, 8);
    extern TemporaryStack g_temporary;

    // the names of ReferenceCount::setName: a hash table pointer -> copied string -
    struct NameEntry
    {
        i32 next;
        uptr key;
        char *name;
    };
    struct NameTable
    {
        i32 *buckets;                      // +0x00
        NameEntry *entries;                // +0x04 (allocated with a 0x10-byte header)
        i32 freeHead;                      // +0x08
        i32 capacity;                      // +0x0c
        void grow();
    };
    SWG_ORIGINAL_LAYOUT(sizeof(NameTable) == 0x10, "NameTable");
    DPVS_ORIGINAL_SIZE(NameEntry, 0xc);
    DPVS_ORIGINAL_SIZE(NameTable, 0x10);
    struct NameMap
    {
        NameTable *table;                  // +0x00 (created by the first name)
        i32 count;                         // +0x04
        void remove(uptr key);
        void set(uptr key, const char *name);
    };
    extern NameMap g_names;

    // the commanders' implementation blocks (0x68 bytes, allocated by Commander::Commander)
    struct ImpCommanderHeader
    {
        void *viewer;                      // +0x00: Commander::getViewer (a query camera +0x2dc, whose first word is the camera)
        u32 f04;                           // +0x04
        float color[4];                    // +0x08: the colour of the debug lines (commands 0x61 / 0x62)
        u32 debugMask;                     // +0x18 (1): the debug flag of the line
        void *buffer;                      // +0x1c: the buffer command 99 shows (the coverage buffer)
        u32 bufferMask;                    // +0x20 (1): which of its buffers
        i32 f24;                           // +0x24: (commands 0x10 / 0x11)
        i32 f28;                           // +0x28
        DPVS::Commander *commander;        // +0x2c
        void *instanceObject;              // +0x30: the instance (Commander::getInstance returns &instanceObject when it is set)
        float line2d[2][2];                // +0x34: the end points of a 2D debug line (command 0x61)
        float line3d[2][3];                // +0x44: of a 3D debug line (command 0x62)
        ImpCommanderHeader *previous;      // +0x5c
        ImpCommanderHeader *next;          // +0x60
        void *cell;                        // +0x64: Commander::getCell
    };
    SWG_ORIGINAL_LAYOUT(sizeof(ImpCommanderHeader) == 0x68, "ImpCommander 0x68");
    DPVS_ORIGINAL_SIZE(ImpCommanderHeader, 0x68);
    extern ImpCommanderHeader *g_commanders;

    // the implementation pointer of a Commander (DPVS.h: vptr, m_implementation), written by the library as raw memory as the original does
    inline ImpCommanderHeader *&commanderImplementation(DPVS::Commander *c)
    {
        return *reinterpret_cast<ImpCommanderHeader **>(reinterpret_cast<u8 *>(c) + sizeof(void *));
    }
    void destroyCommanders();

    // ---- a scratch block of the database code (freed by Library::exit) ----
    struct DatabaseScratch
    {
        u32 f00[2];
        void *buffer;                      // +0x08
    };
    extern DatabaseScratch *g_scratch;
    void destroyScratch();

    // the mesh cache: the memory budget of the derived data of the meshes
    struct MeshCacheEntry;
    // a block of a mesh's cached query data (frees one; the blocks are created by the occlusion part of the query): the frame of its last
    // use, its mesh, the mesh's list of blocks, the cache's list (newest .. oldest) and the sizes the cache counts.
    // The block is a cached silhouette of the mesh: the eye it was made for, the distance within which it stays valid, and the edges
    // in two lists {edge << 16 | orientation << 15 | level} (the silhouette edges, then the nearest other edges; 0x7fff in the low bits ends each list)
    struct MeshCacheBlock
    {
        i32 frame;                         // +0x00
        MeshCacheEntry *owner;             // +0x04
        float eye[3];                      // +0x08: the eye in the object the silhouette was made for
        float radius;                      // +0x14: the nearest plane distance of the edges it left out (the block is used while the eye stays within it)
        MeshCacheBlock *ownerPrevious;     // +0x18
        MeshCacheBlock *ownerNext;         // +0x1c
        MeshCacheBlock *previous;          // +0x20 (toward the newest)
        MeshCacheBlock *next;              // +0x24 (toward the oldest)
        i32 silhouetteEdgeCount;           // +0x28: the silhouette edges (the first list)
        i32 otherEdgeCount;                // +0x2c: the other edges kept (the second list)
        void *data;                        // +0x30 (allocated with a 0x10-byte header): the two lists, each ended by a marker
    };
    SWG_ORIGINAL_LAYOUT(offsetof(MeshCacheBlock, previous) == 0x20 && offsetof(MeshCacheBlock, data) == 0x30 && sizeof(MeshCacheBlock) == 0x34, "MeshCacheBlock");
    DPVS_ORIGINAL_SIZE(MeshCacheBlock, 0x34);
    struct MeshCache
    {
        i32 usedBytes;                     // +0x00
        i32 budget;                        // +0x04 (Library::init: 0x40000)
        MeshCacheBlock *newest;            // +0x08
        MeshCacheBlock *oldest;            // +0x0c (evicted first)
        i32 entries;                       // +0x10
        u32 f14[0x1d];                     // +0x14 .. +0x87 (the processing state)

        void construct();
        void destroy();
        void setBudget(i32 bytes);
        void evictOverBudget();
        void evict(MeshCacheBlock *block);
    };
    SWG_ORIGINAL_LAYOUT(sizeof(MeshCache) == 0x88, "MeshCache 0x88");
    extern MeshCache *g_meshCache;
    void createMeshCache();
    void destroyMeshCache();
}

#endif
