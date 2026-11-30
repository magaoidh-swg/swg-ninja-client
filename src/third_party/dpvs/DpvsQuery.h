// dpvs.dll: the state of the visibility query (Camera::resolveVisibility)
// DpvsQuery.h
//
//
// The query state a camera owns (CameraQuery, 0x1f8 bytes) and the library-wide state of a running query: the view of the camera
// being processed, the commander of the query, the frame counters.  The arrays of the query are the
// library's growable arrays: a block from the allocator with a 0x10-byte header holding the capacity, the elements after it; growing to `capacity + 8 +
// index` when an index reaches the capacity.
#ifndef SWG_THIRD_PARTY_DPVS_DPVSQUERY_H
#define SWG_THIRD_PARTY_DPVS_DPVSQUERY_H

#include "DpvsObjects.h"
#include "DpvsCamera.h"
#include "DpvsLibrary.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    // ---- the growable arrays ------------------------------------------------------------------------------------------------------------------------------------------------
    template <typename T> struct GrowArray
    {
        T *data;                           // +0x00 (allocated with a 0x10-byte header holding the capacity)
        u32 capacity;                      // +0x04
    };

    // the block of `capacity` elements (header word = capacity)
    template <typename T> T *allocateElements(u32 capacity)
    {
        u32 *const block = static_cast<u32 *>(allocate(capacity * originalSize<T>() + 0x10));
        block[0] = capacity;
        return reinterpret_cast<T *>(block + 4);
    }
    template <typename T> void releaseElements(T *data)
    {
        if (data)
            release(reinterpret_cast<u8 *>(data) - 0x10);
    }

    // the inlined growth of every array of the query: index >= capacity -> capacity + 8 + index elements, the old ones copied
    template <typename T> void reserveIndex(GrowArray<T> &a, u32 index)
    {
        const u32 capacity = a.capacity;
        if (capacity > index)
            return;
        const u32 grown = capacity + 8 + index;
        if (grown == capacity)
            return;
        T *fresh = nullptr;
        if (grown != 0)
        {
            fresh = allocateElements<T>(grown);
            if (a.data)
            {
                const u32 keep = grown <= capacity ? grown : capacity;
                for (u32 i = 0; i < keep; ++i)
                    fresh[i] = a.data[i];
            }
        }
        releaseElements(a.data);
        a.data = fresh;
        a.capacity = grown;
    }
    // the inlined "at least 8 elements" when the capacity is 0 (the first 8 kept)
    template <typename T> void ensureEight(GrowArray<T> &a)
    {
        T *const fresh = allocateElements<T>(8);
        if (a.data)
        {
            u32 keep = a.capacity;
            if (keep > 7)
                keep = 8;
            for (u32 i = 0; i < keep; ++i)
                fresh[i] = a.data[i];
        }
        releaseElements(a.data);
        a.data = fresh;
        a.capacity = 8;
    }

    // ---- the trees of the query (depth first, the children of a node follow each other in the array) ----------------------------------------------------------------
    struct TreeNode
    {
        i32 firstChild;                    // +0x00 (-1: none)
        i32 parent;                        // +0x04 (-1: the root)
        void *value;                       // +0x08 (0: the end marker)
    };
    SWG_ORIGINAL_LAYOUT(sizeof(TreeNode) == 0xc, "TreeNode");
    DPVS_ORIGINAL_SIZE(TreeNode, 0xc);
    struct Tree
    {
        GrowArray<TreeNode> nodes;         // +0x00
        i32 current;                       // +0x08
        i32 count;                         // +0x0c

        // the step of the depth-first walk (inlined everywhere): the first child, else the next node that has a value, else up to the parent; -> count at
        // the end.  Returns the change of depth (1 down, 0 sideways, -n up n levels -- the callers' counters)
        i32 advance();
        // one of its two halves: a child of the current node, then the end marker
        void push(void *value);
        void reset();                      // the inlined reset: current = count = 0, node 0 = {-1, -1, 0}
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Tree) == 0x10, "Tree");

    struct Span
    {
        i32 start;
        i32 count;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(Span) == 8, "Span");
    // the query's lists of objects by portal depth: a span per level into a flat item array
    struct SpanList
    {
        GrowArray<Span> spans;             // +0x00
        void **items;                      // +0x08 (plain allocation)
        u32 itemCapacity;                  // +0x0c
        i32 level;                         // +0x10 (-1)
        i32 itemCount;                     // +0x14
        u32 appendCount;                   // +0x18: the items appended since the reset (only written)
        void openLevel();                  // the inlined "next level": ++level, spans[level] = {itemCount, 0}
    };
    SWG_ORIGINAL_LAYOUT(sizeof(SpanList) == 0x1c, "SpanList");

    // an element of the portal path
    struct PathEntry
    {
        void *camera;                      // ImpCamera *
        void *portal;                      // ImpObject * (or the root marker)
        void *other;                       // the cell behind (ImpCell *) / an index
    };
    SWG_ORIGINAL_LAYOUT(sizeof(PathEntry) == 0xc, "PathEntry");
    DPVS_ORIGINAL_SIZE(PathEntry, 0xc);

    // ---- the 0x30-byte list of the query (+0x1a0): a hash table, a tree of cells and their records ---------------------------------------------------------------------
    // the typed entries (the key is a cell record {cell, portal, other, flag}; the value the times that (portal, other) pair occurs on the path from
    // the root of the list's tree to its current node); x64: the record's pointers whole (the original's 32-bit words hold them on x86)
    struct QueryEntry
    {
        i32 next;                          // +0x00
        void *cell;                        // +0x04
        void *portal;                      // +0x08
        void *other;                       // +0x0c
        u32 flag;                          // +0x10
        i32 count;                         // +0x14
    };
    SWG_ORIGINAL_LAYOUT(sizeof(QueryEntry) == 0x18, "QueryEntry");
    DPVS_ORIGINAL_SIZE(QueryEntry, 0x18);
    struct QueryTable
    {
        i32 *buckets;                      // +0x00
        QueryEntry *entries;               // +0x04 (allocated with a 0x10-byte header)
        i32 freeHead;                      // +0x08
        i32 capacity;                      // +0x0c
    };
    DPVS_ORIGINAL_SIZE(QueryTable, 0x10);
    // the hash of the table: the 32-bit words of the record's other and portal (x64: the low halves of the pointers, which only place the entries)
    inline u32 queryHash(const void *portal, const void *other)
    {
        return static_cast<u32>(reinterpret_cast<uptr>(other)) * 0x791u + static_cast<u32>(reinterpret_cast<uptr>(portal));
    }
    // a cell on the path of the list's current node (QueryList +0x08): its record's cell and flag
    struct PathCell
    {
        void *cell;
        u32 flag;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(PathCell) == 8, "PathCell");
    DPVS_ORIGINAL_SIZE(PathCell, 8);
    struct CellRecord
    {
        void *cell;                        // +0x00 ImpCell *
        void *portal;                      // +0x04
        void *other;                       // +0x08: the second key of the portal (a physical portal: the portal again)
        u32 flag;                          // +0x0c: the flags of the passage (1 a portal of type 3, 2 one with a cell behind it)
    };
    SWG_ORIGINAL_LAYOUT(sizeof(CellRecord) == 0x10, "CellRecord");
    DPVS_ORIGINAL_SIZE(CellRecord, 0x10);
    struct QueryList
    {
        i32 maxDepth;                      // +0x00 (the int argument of resolveVisibility)
        u32 pathCount;                     // +0x04
        PathCell *path;                    // +0x08 (released with a header)
        u32 pathCapacity;                  // +0x0c
        QueryTable *table;                 // +0x10
        Tree tree;                         // +0x14
        GrowArray<CellRecord> records;     // +0x24 (released with a header)
        i32 recordCount;                   // +0x2c
    };
    SWG_ORIGINAL_LAYOUT(sizeof(QueryList) == 0x30, "QueryList 0x30");
    DPVS_ORIGINAL_SIZE(QueryList, 0x30);

    // the state of the sorted sweep: the 0xc-byte block the query's holder (+0x19c) points to
    struct SweepState
    {
        DPVS::Commander *commander;        // +0x00: the commander of the running sweep (0 outside it)
        ImpCommanderHeader *header;        // +0x04: its implementation block
        i32 active;                        // +0x08: the regions of influence entered (0x40) and not left (0x41)
    };
    SWG_ORIGINAL_LAYOUT(sizeof(SweepState) == 0xc, "SweepState");
    DPVS_ORIGINAL_SIZE(SweepState, 0xc);

    struct Vector2f
    {
        float x;
        float y;
    };
    struct Vector2i
    {
        i32 x;
        i32 y;
    };
    struct EdgeIndex
    {
        i32 a;
        i32 b;
    };

    // the polygon buffer: a silhouette in screen space:
    // its vertices (floats, pixels), their fixed-point copy (28.4) and two edge lists: the edges of list 0 run one way, those of list 1 the other
    // (the winding of the scan conversion)
    struct PolygonBuffer
    {
        Vector2f *vertices;                // +0x00 (allocated with a 0x10-byte header)
        i32 vertexCapacity;                // +0x04
        Vector2i *fixed;                   // +0x08
        i32 fixedCapacity;                 // +0x0c
        struct EdgeList
        {
            EdgeIndex *data;               // (allocated with a 0x10-byte header)
            i32 capacity;
        } edges[2];                        // +0x10 / +0x18
        i32 vertexCount;                   // +0x20
        i32 edgeCount[2];                  // +0x24 / +0x28
        u32 depthTriangles[0x36];          // +0x2c .. +0x103: the depth triangles (floats, 9 each: three points {x, y, depth})
        u32 depthTriangleCount;            // +0x104
    };
    void polygonConstruct(PolygonBuffer *p);
    void polygonDestroy(PolygonBuffer *p);
    SWG_ORIGINAL_LAYOUT(sizeof(PolygonBuffer) == 0x108 && offsetof(PolygonBuffer, vertexCount) == 0x20 && offsetof(PolygonBuffer, depthTriangleCount) == 0x104, "PolygonBuffer 0x108");
    DPVS_ORIGINAL_SIZE(PolygonBuffer, 0x108);

    // the camera's query state -
    struct CameraQuery
    {
        Tree cameras;                      // +0x000: the cameras of the portal traversal (ImpCamera *; node 0 the application's camera)
        Tree portals;                      // +0x010: the portal of each camera (ImpObject *, or the root marker)
        GrowArray<PathEntry> stack;        // +0x020
        GrowArray<PathEntry> path;         // +0x028
        i32 pathLength;                    // +0x030
        i32 pathPortals;                   // +0x034
        SpanList masks;                    // +0x038: the clip plane mask of each visible object (per camera)
        SpanList objects;                  // +0x054: the visible objects (ImpObject *, per camera)
        SpanList regions;                  // +0x070: the regions of influence that touch the view (per camera)
        PolygonBuffer block;               // +0x08c (0x108 bytes; the polygon of a portal)
        i32 depthLimit;                    // +0x194 (the int argument of resolveVisibility)
        float quality;                     // +0x198 (the float argument)
        void **holder;                     // +0x19c
        QueryList *list;                   // +0x1a0
        ImpCamera *camera;                 // +0x1a4: the camera being processed
        DPVS::Commander *commander;        // +0x1a8
        u32 f1ac;                          // +0x1ac
        u32 flags;                         // +0x1b0 (Camera::setParameters; 3 by default)
        i32 width;                         // +0x1b4
        i32 height;                        // +0x1b8
        float aspectX;                     // +0x1bc
        float aspectY;                     // +0x1c0
        float costSum;                     // +0x1c4: the cost of the visible objects of the last query
        i32 visibleObjects;                // +0x1c8: the objects (type 1) this query found visible so far
        i32 averageVisibleObjects;         // +0x1cc: its average over the queries (0.9 x the average + 0.1 x the count; the count while below 20)
        float frameTime;                   // +0x1d0 (60)
        i32 frames;                        // +0x1d4
        float lastTime;                    // +0x1d8
        void *occluders;                   // +0x1dc: the occluder state (u32 words, DpvsCoverage.cpp)
        void *coverage;                    // +0x1e0: the coverage buffer
        float minimumCoverage[3];          // +0x1e4
        u8 usesThreshold;                  // +0x1f0: minimumCoverage[2] is below 1: a block with `threshold` pixels written counts as covered (view flag 0x1000)
        u8 usesMinimumSize;                // +0x1f1: minimumCoverage[0] and [1] are both set: an object with a smaller rectangle counts as hidden (view flag 0x2000)
        u8 parametersChanged;              // +0x1f2
        u8 resultsKept;                    // +0x1f3: the lists of the last query were kept (flags 0x10), so a query with flags 0x20 can emit them again
        u8 firstFrames;                    // +0x1f4
        u8 pad1f5[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(CameraQuery) == 0x1f8, "CameraQuery 0x1f8");
    DPVS_ORIGINAL_SIZE(CameraQuery, 0x1f8);
    SWG_ORIGINAL_LAYOUT(offsetof(CameraQuery, masks) == 0x38 && offsetof(CameraQuery, block) == 0x8c && offsetof(CameraQuery, depthLimit) == 0x194 &&
                            offsetof(CameraQuery, flags) == 0x1b0 && offsetof(CameraQuery, occluders) == 0x1dc && offsetof(CameraQuery, usesThreshold) == 0x1f0,
                        "CameraQuery fields");

    // the view of the camera being processed -
    struct QueryView
    {
        CameraQuery *query;                // +0x000
        u32 flags;                         // +0x004: 1 running, 2 camera set, 8 visiblePoint set, 0x400 occlusion, 0x800 portal plane, 0x1000 / 0x2000 coverage tests
        float coverage[2];                 // +0x008: the query's minimum coverage (a, b)
        ImpObject *object;                 // +0x010: the object being tested
        u32 f14;                           // +0x014
        u32 visiblePoint[3];               // +0x018: the visible point the last polygon test recorded (float bits: x, y, depth; set while flags & 8)
        u32 depthRange[2];                 // +0x024: the depth range of the object being tested (floats: nearest, farthest; viewDepth())
        float viewport[4];                 // +0x02c: the camera's viewport (+0x54: x0, x1, y0, y1)
        u32 planeMask;                     // +0x03c: (1 << planes) - 1
        float position[3];                 // +0x040: the camera's position in the cell
        float direction[3];                // +0x04c: its z axis
        ImpCamera *camera;                 // +0x058
        u32 cameraBit;                     // +0x05c: 1 << (id % 25)
        u8 orthographic;                   // +0x060
        u8 pad61[3];
        float combined[16];                // +0x064: the camera's cell-to-clip matrix
        float inverseCombined[16];         // +0x0a4
        float planes[8][4];                // +0x0e4: the clip planes in the cell (the 8th: a portal's plane)
    };
    SWG_ORIGINAL_LAYOUT(offsetof(QueryView, planeMask) == 0x3c && offsetof(QueryView, camera) == 0x58 && offsetof(QueryView, combined) == 0x64 &&
                            offsetof(QueryView, planes) == 0xe4 && sizeof(QueryView) == 0x164,
                        "QueryView");
    extern QueryView g_view;
    // the view's depth range of the object being tested (+0x24 .. +0x2b; MeshModel slot 2 narrows it)
    inline float *viewDepth() { return reinterpret_cast<float *>(&g_view.depthRange[0]); }

    // ---- the state of a running query ---------------------------------------------------------------------------------------------------------------------------------
    extern DPVS::Commander *g_commander;   // the commander of the running query
    extern ImpCamera *g_currentCamera;
    extern float g_portalWeight;           // the product of the portals' weights of the current camera (1.0)
    extern i32 g_frameNumber;
    extern u8 g_queryRunning;
    extern u8 g_firstFrames;
    extern u32 g_debugFlags;               // the library's debug drawing (0x20 camera axes, 0x40 viewports); 0 in the client
    extern u32 g_debugBuffers;             // the buffers command 99 shows (1, 2, 4, 8); 0 in the client
    extern u8 g_meshCacheBusy;

    // the frame counters (objects {vtable, count}): when the count would wrap the reset callback runs (slot 1)
    struct FrameCounter
    {
        void (*reset)();                   // the table's slot 1 (every object's stamps cleared, or nothing)
        u32 count;
        u32 next();                        // the inlined increment
    };
    extern FrameCounter g_objectFrame;     // the stamp of the objects
    extern FrameCounter g_queryFrame;

    // the root marker of the portal tree: the "portal" of the application's camera
    void *rootPortal();

    // the time stamp counter of the library (rdtsc as an x87 value); the replay test replaces it, as it patches the original
    double timeStampCounter();
    void setTimeStampCounter(double (*counter)());

    // the commander's implementation block of the running query
    ImpCommanderHeader *activeCommander();
    // sends a command to the application's commander (the virtual call through +0x2c of the block)
    void sendCommand(ImpCommanderHeader *c, int command);

    // ---- the x87 comparisons of the library (fcomp + fnstsw + test ah, ...) -------------------------------------------------------------------------------------------
    inline bool belowOrUnordered(double a, double b) { return !(a >= b); }          // test ah, 1 (C0)
    inline bool belowEqualOrUnordered(double a, double b) { return !(a > b); }       // test ah, 0x41 (C0 | C3)
    inline bool equalOrUnordered(double a, double b) { return !(a < b || a > b); }   // test ah, 0x40 (C3)
    // the float to int conversion of the library (from the bits, toward zero; the shifts masked as x86 masks them)
    inline i32 truncateBits(float f)
    {
        u32 bits;
        std::memcpy(&bits, &f, 4);
        const i32 exponent = static_cast<i32>((bits >> 23) & 0xff) - 0x7f;
        const u32 mantissa = ((bits | 0xff800000u) << 8) >> ((31 - exponent) & 31);
        const u32 sign = static_cast<u32>(static_cast<i32>(bits) >> 31);
        return static_cast<i32>(((mantissa ^ sign) - sign) & ~static_cast<u32>(exponent >> 31));
    }
    // fsqrt under the precision control
    inline double fsqrt(const X87::Rounder &q, double v) { return q.pc24() ? X87::sqrt24(v) : std::sqrt(v); }
    inline float asFloat(u32 bits)
    {
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    // the bit patterns of float constants the dll's code holds (asFloat(k...Bits) is the float)
    constexpr u32 kFloatMaxBits = 0x7f7fffffu;         // FLT_MAX: where a minimum starts
    constexpr u32 kFloatLowestBits = 0xff7fffffu;      // -FLT_MAX: where a maximum starts
    constexpr u32 kWriteCostWeightBits = 0x3e99999au;  // 0.3f: the share of ImpObject::writeCost in what an object costs (cost + 0.3 x writeCost)
    // the others by their value
    constexpr u32 kFloat0_6Bits = 0x3f19999au;             // 0.6f
    constexpr u32 kFloat1_2Bits = 0x3f99999au;             // 1.2f
    constexpr u32 kFloatThirdBits = 0x3eaaaaabu;           // 1.0f / 3.0f (0.33333334f)
    constexpr u32 kFloat0_2Bits = 0x3e4ccccdu;             // 0.2f
    constexpr u32 kFloat0_4Bits = 0x3ecccccdu;             // 0.4f
    constexpr u32 kFloat0_1Bits = 0x3dcccccdu;             // 0.1f
    constexpr u32 kFloat0_9Bits = 0x3f666666u;             // 0.9f
    constexpr u32 kFloat1_4Bits = 0x3fb33333u;             // 1.4f
    constexpr u32 kFloat1_9Bits = 0x3ff33333u;             // 1.9f
    constexpr u32 kFloat5Bits = 0x40a00000u;               // 5.0f
    constexpr u32 kFloatHalfPiBits = 0x3fc90fdbu;          // pi / 2 (1.5707964f)
    constexpr u32 kFloat0_99999Bits = 0x3f7fff58u;         // 0.99999f
    constexpr u32 kFloat0_04Bits = 0x3d23d70au;            // 0.04f
    constexpr u32 kFloat0_03Bits = 0x3cf5c28fu;            // 0.03f
    constexpr u32 kFloat0_01Bits = 0x3c23d70au;            // 0.01f
    constexpr u32 kFloat1em5Bits = 0x3727c5acu;            // 1e-5f
    constexpr u32 kFloat1em6Bits = 0x358637bdu;            // 1e-6f
    constexpr u32 kFloat1em10Bits = 0x2edbe6ffu;           // 1e-10f
    constexpr u32 kFloat1em20Bits = 0x1e3ce508u;           // 1e-20f
    inline u32 asBits(float f)
    {
        u32 b;
        std::memcpy(&b, &f, 4);
        return b;
    }

    // ---- the query (DpvsQuery.cpp) --------------------------------------------------------------------------------------------------------------------------------------
    void resolveCameraVisibility(CameraQuery *q, DPVS::Commander *commander, ImpCamera *camera, i32 depth, float quality);
    void clearQueryCameras(CameraQuery *q);
    void resetQueryState(CameraQuery *q);
    void transformPlanes(float (*out)[4], const float (*planes)[4], const Matrix3x4 &matrix, i32 count);
}

#endif
