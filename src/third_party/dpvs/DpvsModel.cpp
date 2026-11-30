// dpvs.dll: the models (OBBModel, SphereModel, MeshModel), the mesh processing of MeshModel::create
// the derived data of a mesh and the mesh models' query slots 1, 2 and 8
// DpvsModel.cpp
//
#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"
#include "DpvsOcclusion.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    i32 g_meshMemory = 0;
    MeshCacheEntry *g_derivedHead = nullptr;     // the cache entries holding derived data (MeshCacheEntry::lruPrevious / lruNext), the newest first
    MeshCacheEntry *g_derivedTail = nullptr;
    i32 g_derivedBytes = 0;
    i32 g_derivedCount = 0;

    namespace
    {
        // ---- the vtables ------------------------------------------------------------------------------------------------------------------------------------------------
        void modelBaseDeletingDestructor(ImpModel *self, u32 flags);
        void obbDeletingDestructor(ImpModel *self, u32 flags);
        void sphereDeletingDestructor(ImpModel *self, u32 flags);
        void meshDeletingDestructor(ImpModel *self, u32 flags);
        bool slotTrue(ImpModel *, const void *) { return true; }
        bool slot2Box(ImpModel *self, void *argument) { return boxModelScreenRect(self, static_cast<float *>(argument)); }
        float costOne(ImpModel *) { return 1.0f; }
        void *geometryNone(ImpModel *) { return nullptr; }
        void countsNone(ImpModel *, ModelVertices *out)
        {
            out->vertices = nullptr;
            out->count = 0;
        }
        bool slot6Box(ImpModel *, void *argument) { return modelBoxSilhouette(static_cast<PolygonBuffer *>(argument)); }
        bool slot7False(ImpModel *, void *, float *, const Matrix3x4 *, ImpCamera *) { return false; }
        void updateNothing(ImpModel *) {}
        bool meshSlot1(ImpModel *self, const void *argument);
        bool meshSlot2(ImpModel *self, void *argument) { return meshScreenRectangle(self, argument); }
        float meshCost(ImpModel *self);
        void *meshGeometry(ImpModel *self) { return &reinterpret_cast<ImpMeshModel *>(self)->cache.geometry; }
        void meshCounts(ImpModel *self, ModelVertices *out)
        {
            const MeshGeometry &g = reinterpret_cast<ImpMeshModel *>(self)->cache.geometry;
            out->vertices = g.vertices;
            out->count = g.vertexCount;
        }
        // MeshModel slot 7, the silhouette of the mesh as an occluder (DpvsMeshSilhouette.cpp)
        bool meshSlot7(ImpModel *self, void *polygon, float *range, const Matrix3x4 *objectToCamera, ImpCamera *camera)
        {
            return meshOccluderSilhouette(self, static_cast<PolygonBuffer *>(polygon), range, *objectToCamera, camera);
        }
        // MeshModel slot 8, the model's box fitted to the mesh's vertices, fixed from then on (flags bit 2)
        void meshUpdate(ImpModel *self)
        {
            const MeshGeometry &g = reinterpret_cast<ImpMeshModel *>(self)->cache.geometry;
            Matrix3x4 box = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
            fitBox(box, g.vertices, g.vertexCount);
            self->obb = box;
            self->flags |= 4;
        }

        const ModelVtable kModelBaseVtable = {&modelBaseDeletingDestructor, &slotTrue, &slot2Box, &costOne, &geometryNone, &countsNone, &slot6Box, &slot7False, &updateNothing};
        const ModelVtable kObbVtable = {&obbDeletingDestructor, &slotTrue, &slot2Box, &costOne, &geometryNone, &countsNone, &slot6Box, &slot7False, &updateNothing};
        const ModelVtable kSphereVtable = {&sphereDeletingDestructor, &slotTrue, &slot2Box, &costOne, &geometryNone, &countsNone, &slot6Box, &slot7False, &updateNothing};
        const ModelVtable kMeshVtable = {&meshDeletingDestructor, &meshSlot1, &meshSlot2, &meshCost, &meshGeometry, &meshCounts, &slot6Box, &meshSlot7, &meshUpdate};
        DPVS_REGISTER_TABLE(kModelBaseVtable, 0x61a3920c);
        DPVS_REGISTER_TABLE(kObbVtable, 0x61a391c4);
        DPVS_REGISTER_TABLE(kSphereVtable, 0x61a391e8);
        DPVS_REGISTER_TABLE(kMeshVtable, 0x61a3919c);

        void cacheEntryBaseDeletingDestructor(void *self, u32 flags);
        void meshSecondaryDeletingDestructor(void *self, u32 flags);
        const MeshCacheEntryVtable kCacheEntryBaseVtable = {&cacheEntryBaseDeletingDestructor};
        const MeshCacheEntryVtable kMeshSecondaryVtable = {&meshSecondaryDeletingDestructor};
        DPVS_REGISTER_TABLE(kCacheEntryBaseVtable, 0x61a39374);
        DPVS_REGISTER_TABLE(kMeshSecondaryVtable, 0x61a39198);

        // ---- ImpModel ---------------------------------------------------------------------------------------------------------------------------------------------------

        void constructModelBase(ImpModel *self)
        {
            static const Matrix3x4 identity = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
            self->obb = identity;
            self->sphere[0] = self->sphere[1] = self->sphere[2] = self->sphere[3] = 0.0f;
            self->flags &= 0xf0;
            self->vtable = &kModelBaseVtable;
            ++g_counts.models;
        }

        void destroyModelBase(ImpModel *self)
        {
            self->vtable = &kModelBaseVtable;
            --g_counts.models;
        }

        void modelBaseDeletingDestructor(ImpModel *self, u32 flags)
        {
            destroyModelBase(self);
            if (flags & 1)
                std::free(self);
        }

        void obbDeletingDestructor(ImpModel *self, u32 flags)
        {
            self->vtable = &kObbVtable;
            destroyModelBase(self);
            if (flags & 1)
                std::free(self);
        }

        void sphereDeletingDestructor(ImpModel *self, u32 flags)
        {
            self->vtable = &kSphereVtable;
            destroyModelBase(self);
            if (flags & 1)
                std::free(self);
        }

        // the cost estimate of a mesh: triangles * 100 * max(scale, 1) + 23000
        double meshCostEstimate(i32 triangles, float scale)
        {
            const X87::Rounder q;
            if (!(scale > 1.0f))
                scale = 1.0f;
            const i32 hundred = static_cast<i32>(static_cast<u32>(triangles) * 100u);
            return q(q.mul(static_cast<double>(hundred), scale) + 23000.0);
        }

        float meshCost(ImpModel *self)
        {
            const MeshGeometry &g = reinterpret_cast<ImpMeshModel *>(self)->cache.geometry;
            return static_cast<float>(meshCostEstimate(g.triangleCount, 1.0f));
        }
    }

    // the body of Model::set
    void modelSet(ImpModel *self, int property, bool value)
    {
        if (property == 1)
            self->flags = static_cast<u8>(((self->flags ^ static_cast<u8>(value)) & 1) ^ self->flags);
        else if (property == 2)
            self->flags = static_cast<u8>(((static_cast<u8>(value) & 1) << 3) | (self->flags & 0xf7));
    }

    void constructObbModel(ImpModel *self, const Matrix3x4 &box)
    {
        constructModelBase(self);
        self->vtable = &kObbVtable;
        Matrix3x4 m = box;
        float sphere[4] = {0, 0, 0, 0};
        sphereOfBox(sphere, m);
        self->obb = m;
        self->flags |= 4;
        std::memcpy(self->sphere, sphere, sizeof(sphere));
    }

    void constructSphereModel(ImpModel *self, const float center[3], float radius)
    {
        constructModelBase(self);
        const X87::Rounder q;
        const double r = radius < 0 ? -static_cast<double>(radius) : static_cast<double>(radius);
        const float rf = static_cast<float>(r);
        self->vtable = &kSphereVtable;
        float box[6];
        box[0] = static_cast<float>(q(center[0] - r));
        box[1] = static_cast<float>(q(center[1] - r));
        box[2] = static_cast<float>(q(center[2] - r));
        box[3] = static_cast<float>(q(r + center[0]));
        box[4] = static_cast<float>(q(r + center[1]));
        box[5] = static_cast<float>(q(r + center[2]));
        fixDegenerateBox(box);
        Matrix3x4 m = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
        boxToMatrix(m, box);
        std::memcpy(&self->sphere[0], &center[0], 4);
        std::memcpy(&self->sphere[1], &center[1], 4);
        std::memcpy(&self->sphere[2], &center[2], 4);
        self->sphere[3] = rf;
        self->obb = m;
        self->flags |= 4;
    }

    // ---- the mesh geometry ---------------------------------------------------------------------------------------------------------------------------------------------

    void MeshGeometry::construct()
    {
        vertexCount = 0;
        vertices = nullptr;
        triangleCount = 0;
        triangles = nullptr;
        packed = 0;
        g_meshMemory += 0x14;
    }

    namespace
    {
        int bytesPerTriangle(const MeshGeometry &g)
        {
            if (!g.packed || g.vertexCount > 0x10000)
                return 0xc;
            int n = 6;
            if (g.vertexCount <= 0x400)
                n = 4;
            if (g.vertexCount <= 0x100)
                n = 3;
            if (g.vertexCount <= 0x20)
                n = 2;
            return n;
        }
    }

    void MeshGeometry::set(i32 newVertices, i32 newTriangles, const void *vertexData, const void *triangleData)
    {
        g_meshMemory -= triangleCount * bytesPerTriangle(*this);
        g_meshMemory += vertexCount * -12;
        if (vertices)
            release(reinterpret_cast<u8 *>(vertices) - 0x10);
        release(triangles);
        vertices = nullptr;
        triangles = nullptr;
        vertexCount = 0;
        triangleCount = 0;
        packed = 0;
        if (newTriangles <= 0)
            return;
        vertexCount = newVertices;
        triangleCount = newTriangles;
        u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>(newVertices * 12 + 0x10)));
        block[0] = static_cast<u32>(newVertices);
        float *const v = reinterpret_cast<float *>(reinterpret_cast<u8 *>(block) + 0x10);
        for (i32 i = 0; i < newVertices; ++i)
        {
            float *const p = v + 3 * i;
            p[0] = p[1] = p[2] = 0.0f;
        }
        vertices = v;
        triangles = allocate(static_cast<u32>(newTriangles * 12));
        std::memcpy(vertices, vertexData, static_cast<size_t>(vertexCount) * 12);
        std::memcpy(triangles, triangleData, static_cast<size_t>(triangleCount) * 12);
        g_meshMemory += (triangleCount + vertexCount) * 12;
    }

    // the triangle indices packed by the vertex count (5, 8, 10 or 16 bits per index)
    void MeshGeometry::pack()
    {
        if (packed)
            return;
        packed = 1;
        if (vertexCount > 0x10000)
            return;
        int n = bytesPerTriangle(*this);
        u8 *const out = static_cast<u8 *>(allocate(static_cast<u32>(((triangleCount * n + 3) >> 2) << 2)));
        const i32 *const t = static_cast<const i32 *>(triangles);
        if (n == 2)
        {
            for (i32 i = 0; i < triangleCount; ++i)
            {
                const u16 v = static_cast<u16>((((static_cast<u16>(t[3 * i + 2]) << 5) | static_cast<u16>(t[3 * i + 1])) << 5) | static_cast<u16>(t[3 * i]));
                std::memcpy(out + 2 * i, &v, 2);
            }
        }
        else if (n == 3)
        {
            for (i32 i = 0; i < triangleCount; ++i)
            {
                out[3 * i] = static_cast<u8>(t[3 * i]);
                out[3 * i + 1] = static_cast<u8>(t[3 * i + 1]);
                out[3 * i + 2] = static_cast<u8>(t[3 * i + 2]);
            }
        }
        else if (n == 4)
        {
            for (i32 i = 0; i < triangleCount; ++i)
            {
                const u32 v = (((static_cast<u32>(t[3 * i + 2]) << 10) | static_cast<u32>(t[3 * i + 1])) << 10) | static_cast<u32>(t[3 * i]);
                std::memcpy(out + 4 * i, &v, 4);
            }
        }
        else if (n == 6)
        {
            for (i32 i = 0; i < triangleCount; ++i)
            {
                const u16 a = static_cast<u16>(t[3 * i]), b = static_cast<u16>(t[3 * i + 1]), c = static_cast<u16>(t[3 * i + 2]);
                std::memcpy(out + 6 * i, &a, 2);
                std::memcpy(out + 6 * i + 2, &b, 2);
                std::memcpy(out + 6 * i + 4, &c, 2);
            }
        }
        release(triangles);
        triangles = out;
        g_meshMemory -= (0xc - n) * triangleCount;
    }

    // the packed triangle indices back to three ints each
    void MeshGeometry::unpack()
    {
        if (!packed)
            return;
        packed = 0;
        if (vertexCount > 0x10000)
            return;
        i32 *const out = static_cast<i32 *>(allocate(static_cast<u32>(triangleCount * 12)));
        const int n = vertexCount > 0x400 ? 6 : vertexCount > 0x100 ? 4 : vertexCount > 0x20 ? 3 : 2;
        const u8 *const in = static_cast<const u8 *>(triangles);
        for (i32 i = 0; i < triangleCount; ++i)
        {
            i32 *const t = out + 3 * i;
            if (n == 2)
            {
                u16 v;
                std::memcpy(&v, in + 2 * i, 2);
                t[0] = v & 0x1f;
                t[1] = (v >> 5) & 0x1f;
                t[2] = (v >> 10) & 0x1f;
            }
            else if (n == 3)
            {
                t[0] = in[3 * i];
                t[1] = in[3 * i + 1];
                t[2] = in[3 * i + 2];
            }
            else if (n == 4)
            {
                u32 v;
                std::memcpy(&v, in + 4 * i, 4);
                t[0] = static_cast<i32>(v & 0x3ff);
                t[1] = static_cast<i32>((v >> 10) & 0x3ff);
                t[2] = static_cast<i32>((v >> 20) & 0x3ff);
            }
            else
            {
                u16 a, b, c;
                std::memcpy(&a, in + 6 * i, 2);
                std::memcpy(&b, in + 6 * i + 2, 2);
                std::memcpy(&c, in + 6 * i + 4, 2);
                t[0] = a;
                t[1] = b;
                t[2] = c;
            }
        }
        release(triangles);
        triangles = out;
        g_meshMemory += (0xc - n) * triangleCount;
    }

    void MeshGeometry::clear()
    {
        set(0, 0, nullptr, nullptr);
        g_meshMemory -= 0x14;
    }

    // ---- the mesh cache ---------------------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        // the processing state of the mesh cache (MeshCache +0x14 .. +0x87)
        struct IndexArray
        {
            u32 *data;                     // allocated with a 0x10-byte header
            i32 capacity;
            void resize(i32 n)
            {
                if (capacity == n)
                    return;
                if (data)
                    release(reinterpret_cast<u8 *>(data) - 0x10);
                data = nullptr;
                capacity = 0;
                if (n > 0)
                {
                    u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>(n * 4 + 0x10)));
                    block[0] = static_cast<u32>(n);
                    data = block + 4;
                    capacity = n;
                }
            }
            void free()
            {
                if (data)
                    release(reinterpret_cast<u8 *>(data) - 0x10);
                data = nullptr;
                capacity = 0;
            }
        };
        // the edge table of the derived data: a chained hash of the directed edges {next, from, to, edge index} still waiting
        // for the triangle on their other side; the entries in a block with a 0x10-byte header (the capacity), a free list through `next`
        struct EdgeEntry
        {
            i32 next;
            u32 from;
            u32 to;
            i32 edge;
        };
        SWG_ORIGINAL_LAYOUT(sizeof(EdgeEntry) == 0x10, "EdgeEntry");
        struct EdgeTable
        {
            i32 *buckets;                  // +0x00
            EdgeEntry *entries;            // +0x04
            i32 freeHead;                  // +0x08 (-1: full)
            i32 capacity;                  // +0x0c (a power of two)
        };
        SWG_ORIGINAL_LAYOUT(sizeof(EdgeTable) == 0x10, "EdgeTable");
        SWG_PORTABLE_LAYOUT(sizeof(EdgeTable) <= 0x10 * kMemoryScale, "EdgeTable fits its block (allocate(0x10))");

        struct MeshCacheState
        {
            i32 usedBytes;                 // +0x00
            i32 budget;                    // +0x04
            MeshCacheBlock *newest;        // +0x08
            MeshCacheBlock *oldest;        // +0x0c
            i32 entries;                   // +0x10
            u32 cacheFrame;                // +0x14: the cache's frame counter
            u32 markCapacity;              // +0x18: the vertices the marks cover
            u32 markStamp;                 // +0x1c: the current stamp of the vertex marks
            IndexArray vertexMarks;        // +0x20: a {stamp, new index} pair of u16 per vertex
            void *silhouetteScratch;       // +0x28: the block a silhouette is written into (allocated without a header)
            u32 silhouetteScratchBytes;    // +0x2c
            EdgeTable *edges;              // +0x30: the edge table of the derived data (freed by the destructor)
            i32 *triangles;                // +0x34: the welded triangles (temporary)
            i32 triangleCapacity;          // +0x38
            i32 triangleCount;             // +0x3c
            u32 **triangleBuckets;         // +0x40
            i32 triangleBucketCount;       // +0x44
            IndexArray triangleChain;      // +0x48
            float *vertices;               // +0x50: the welded vertices (temporary)
            i32 vertexCapacity;            // +0x54
            i32 vertexCount;               // +0x58
            u32 **vertexBuckets;           // +0x5c
            i32 vertexBucketCount;         // +0x60
            IndexArray vertexChain;        // +0x64
            // the plane welding of the derived data, the same kind of chained hash as the vertices' (+0x50 .. +0x6b)
            float *planes;                 // +0x6c: the planes of the running computation (a temporary block, left behind as the original leaves it)
            i32 planeCapacity;             // +0x70
            i32 planeCount;                // +0x74
            u32 **planeBuckets;            // +0x78
            i32 planeBucketCount;          // +0x7c
            IndexArray planeChain;         // +0x80
        };
        SWG_ORIGINAL_LAYOUT(sizeof(MeshCacheState) == 0x88, "the mesh cache");
        SWG_PORTABLE_LAYOUT(sizeof(MeshCacheState) <= 0x88 * kMemoryScale, "the mesh cache fits its block (allocate(0x88))");
        MeshCacheState &state(MeshCache *c) { return *reinterpret_cast<MeshCacheState *>(c); }

        inline u32 bitsOf(float f)
        {
            u32 b;
            std::memcpy(&b, &f, 4);
            return b;
        }
        // the vertex compare of the welding: equal or unordered on every axis
        inline bool sameVertex(const float *a, const float *b)
        {
            for (int k = 0; k < 3; ++k)
                if (a[k] < b[k] || a[k] > b[k])
                    return false;
            return true;
        }
        // the hash size of the welding: the next power of two above n - 1 (1 when n - 1 is 0)
        inline i32 nextPowerOfTwo(i32 n)
        {
            u32 v = static_cast<u32>(n - 1);
            int index = 31;
            if (v != 0)
                while ((v >> index) == 0)
                    --index;
            return static_cast<i32>(1u << ((index + 1) & 31));
        }

        // the triangles (i, j, k ints) sorted lexicographically, quicksort with the median of three, insertion sort below 16
        inline bool less(const i32 *a, const i32 *b)
        {
            if (a[0] != b[0])
                return a[0] < b[0];
            if (a[1] != b[1])
                return a[1] < b[1];
            return a[2] < b[2];
        }
        inline void swap3(i32 *a, i32 *b)
        {
            for (int k = 0; k < 3; ++k)
            {
                const i32 t = a[k];
                a[k] = b[k];
                b[k] = t;
            }
        }
        void sortTriangles(i32 *t, u32 first, u32 end)
        {
            while (static_cast<i32>(end - first) > 15)
            {
                const u32 last = end - 2;
                const u32 middle = (first + end) >> 1;
                u32 low = last, high = first;
                // the order of first and end - 2
                if (!less(&t[3 * last], &t[3 * first]))
                {
                    low = first;
                    high = last;
                }
                // the median of the three
                u32 pivot = middle;
                if (less(&t[3 * middle], &t[3 * low]))
                    pivot = low;
                if (less(&t[3 * high], &t[3 * pivot]))
                    pivot = high;
                // the pivot to end - 1
                i32 *const back = &t[3 * (end - 1)];
                swap3(back, &t[3 * pivot]);
                const i32 p0 = back[0], p1 = back[1], p2 = back[2];
                const i32 pv[3] = {p0, p1, p2};
                i32 i = static_cast<i32>(first) - 1;
                i32 j = static_cast<i32>(end) - 1;
                if (i < j)
                {
                    for (;;)
                    {
                        do
                            ++i;
                        while (less(&t[3 * i], pv));
                        do
                            --j;
                        while (less(pv, &t[3 * j]));
                        swap3(&t[3 * i], &t[3 * j]);
                        if (j <= i)
                            break;
                    }
                }
                // undo the last swap, the pivot into place
                swap3(&t[3 * j], &t[3 * i]);
                swap3(&t[3 * i], back);
                if (static_cast<i32>(i - first) > 1)
                    sortTriangles(t, first, static_cast<u32>(i));
                if (static_cast<i32>(end) - i - 1 < 2)
                    return;
                first = static_cast<u32>(i + 1);
            }
            // insertion sort
            i32 *const base = &t[3 * first];
            const i32 n = static_cast<i32>(end - first);
            for (i32 k = 1; k < n; ++k)
            {
                const i32 v[3] = {base[3 * k], base[3 * k + 1], base[3 * k + 2]};
                if (!less(v, &base[3 * (k - 1)]))
                    continue;
                i32 m = k;
                do
                {
                    const i32 *const p = &base[3 * (m - 1)];
                    if (!less(v, p))
                        break;
                    base[3 * m] = p[0];
                    base[3 * m + 1] = p[1];
                    base[3 * m + 2] = p[2];
                    --m;
                } while (m != 0);
                base[3 * m] = v[0];
                base[3 * m + 1] = v[1];
                base[3 * m + 2] = v[2];
            }
        }

        // the hash chains of the welding: on x86 the chain slots and the buckets (which follow the slots in the same array) hold 32-bit pointers, as the
        // original's; on x64 they hold the slot's index + 1 (0: none), so the same array sizes hold them and no pointer is truncated
        inline u32 *chainHead(u32 **buckets, u32 *chain, u32 bucket)
        {
            const u32 v = reinterpret_cast<u32 *>(buckets)[bucket];
            return v ? chain + (v - 1) : nullptr;
        }
        inline void setChainHead(u32 **buckets, u32 *chain, u32 bucket, u32 *slot)
        {
            reinterpret_cast<u32 *>(buckets)[bucket] = slot ? static_cast<u32>(slot - chain) + 1 : 0;
        }
        inline u32 *chainNext(u32 *chain, const u32 *slot)
        {
            return *slot ? chain + (*slot - 1) : nullptr;
        }
        inline void setChainNext(u32 *chain, u32 *slot, u32 *next)
        {
            *slot = next ? static_cast<u32>(next - chain) + 1 : 0;
        }

        // the welding

        // the welding of MeshModel::create -- equal vertices (bitwise hash, compare equal-or-unordered) merged, triangles with two equal corners and
        // duplicates (after rotating the smallest index first) dropped, the triangles sorted; the result into the geometry
        void weld(MeshCache *cache, MeshGeometry *out, const float *vertices, i32 vertexCount, const i32 *triangles, i32 triangleCount)
        {
            MeshCacheState &s = state(cache);
            i32 vertexCapacity = triangleCount * 3;
            if (vertexCount < vertexCapacity)
                vertexCapacity = vertexCount;
            if (vertexCapacity == 0)
                vertexCapacity = 1;
            float *const weldedVertices = static_cast<float *>(g_temporary.push(vertexCapacity * 12));
            i32 *const weldedTriangles = static_cast<i32 *>(g_temporary.push((triangleCount < 2 ? 1 : triangleCount) * 12));
            if (triangleCount < 1)
            {
                s.triangleCapacity = 0;
                s.triangleBucketCount = 0;
                s.triangleChain.resize(0);
            }
            else
            {
                s.triangleCapacity = triangleCount;
                s.triangleBucketCount = nextPowerOfTwo((triangleCount * 3) >> 2);
                if (s.triangleBucketCount == 0)
                    s.triangleBucketCount = 1;
                const i32 n = s.triangleBucketCount + s.triangleCapacity;
                if (s.triangleChain.capacity < n)
                    s.triangleChain.resize((n * 5) >> 2);
                u32 **const buckets = reinterpret_cast<u32 **>(s.triangleChain.data + s.triangleCapacity);
                s.triangleBuckets = buckets;
                for (i32 k = 0; k < (s.triangleBucketCount & 0x3fffffff); ++k)
                    setChainHead(buckets, s.triangleChain.data, static_cast<u32>(k), nullptr);
            }
            s.triangles = weldedTriangles;
            s.triangleCount = 0;
            if (vertexCapacity < 1)
            {
                s.vertexCapacity = 0;
                s.vertexBucketCount = 0;
                s.vertexChain.resize(0);
            }
            else
            {
                s.vertexCapacity = vertexCapacity;
                s.vertexBucketCount = nextPowerOfTwo((vertexCapacity * 3) >> 2);
                if (s.vertexBucketCount == 0)
                    s.vertexBucketCount = 1;
                const i32 n = s.vertexBucketCount + s.vertexCapacity;
                if (s.vertexChain.capacity < n)
                    s.vertexChain.resize((n * 5) >> 2);
                u32 **const buckets = reinterpret_cast<u32 **>(s.vertexChain.data + s.vertexCapacity);
                s.vertexBuckets = buckets;
                for (i32 k = 0; k < (s.vertexBucketCount & 0x3fffffff); ++k)
                    setChainHead(buckets, s.vertexChain.data, static_cast<u32>(k), nullptr);
            }
            s.vertices = weldedVertices;
            s.vertexCount = 0;
            i32 *const remap = static_cast<i32 *>(g_temporary.push(vertexCount * 4));
            for (i32 k = 0; k < vertexCount; ++k)
                remap[k] = -1;
            for (i32 t = 0; t < triangleCount; ++t)
            {
                const i32 *const tri = &triangles[3 * t];
                const float *const a = &vertices[3 * tri[0]];
                const float *const b = &vertices[3 * tri[1]];
                const float *const c = &vertices[3 * tri[2]];
                if (sameVertex(a, b) || sameVertex(a, c) || sameVertex(b, c))
                    continue;
                u32 ids[3] = {0, 0, 0};
                for (int corner = 0; corner < 3; ++corner)
                {
                    const i32 index = tri[corner];
                    u32 id = static_cast<u32>(remap[index]);
                    if (id == 0xffffffffu)
                    {
                        const float *const p = &vertices[3 * index];
                        const u32 h = bitsOf(p[1]) * 0xb + bitsOf(p[2]) * static_cast<u32>(-0x11) + bitsOf(p[0]);
                        const u32 bucket = ((((h >> 10) ^ h) >> 12) ^ h) & static_cast<u32>(s.vertexBucketCount - 1);
                        u32 *const first = chainHead(s.vertexBuckets, s.vertexChain.data, bucket);
                        bool found = false;
                        for (u32 *e = first; e; e = chainNext(s.vertexChain.data, e))
                        {
                            const u32 k = static_cast<u32>((reinterpret_cast<u8 *>(e) - reinterpret_cast<u8 *>(s.vertexChain.data)) >> 2);
                            if (sameVertex(&s.vertices[3 * k], p))
                            {
                                id = k;
                                found = true;
                                break;
                            }
                        }
                        if (!found)
                        {
                            u32 *const slot = s.vertexChain.data + s.vertexCount;
                            setChainNext(s.vertexChain.data, slot, first);
                            setChainHead(s.vertexBuckets, s.vertexChain.data, bucket, slot);
                            float *const q = &s.vertices[3 * s.vertexCount];
                            q[0] = p[0];
                            q[1] = p[1];
                            q[2] = p[2];
                            id = static_cast<u32>(s.vertexCount++);
                        }
                        remap[index] = static_cast<i32>(id);
                    }
                    ids[corner] = id;
                }
                u32 i0 = ids[0], i1 = ids[1], i2 = ids[2];
                if (static_cast<i32>(ids[1]) < static_cast<i32>(ids[0]) && static_cast<i32>(ids[1]) < static_cast<i32>(ids[2]))
                {
                    i0 = ids[1];
                    i1 = ids[2];
                    i2 = ids[0];
                }
                else if (static_cast<i32>(ids[2]) < static_cast<i32>(ids[0]) && static_cast<i32>(ids[2]) < static_cast<i32>(ids[1]))
                {
                    i0 = ids[2];
                    i1 = ids[0];
                    i2 = ids[1];
                }
                const u32 bucket = PointerSet::hash(i0) & static_cast<u32>(s.triangleBucketCount - 1);
                u32 *const first = chainHead(s.triangleBuckets, s.triangleChain.data, bucket);
                bool duplicate = false;
                for (u32 *e = first; e; e = chainNext(s.triangleChain.data, e))
                {
                    const i32 k = static_cast<i32>((reinterpret_cast<u8 *>(e) - reinterpret_cast<u8 *>(s.triangleChain.data)) >> 2);
                    const u32 *const o = reinterpret_cast<const u32 *>(&s.triangles[3 * k]);
                    if (o[0] == i0 && o[1] == i1 && o[2] == i2)
                    {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate)
                    continue;
                u32 *const slot = s.triangleChain.data + s.triangleCount;
                setChainNext(s.triangleChain.data, slot, first);
                setChainHead(s.triangleBuckets, s.triangleChain.data, bucket, slot);
                u32 *const o = reinterpret_cast<u32 *>(&s.triangles[3 * s.triangleCount]);
                o[0] = i0;
                o[1] = i1;
                o[2] = i2;
                ++s.triangleCount;
            }
            g_temporary.pop();
            i32 outVertices = s.vertexCount;
            i32 outTriangles = s.triangleCount;
            if (outTriangles == 0)
            {
                weldedTriangles[0] = weldedTriangles[1] = weldedTriangles[2] = 0;
                static const float zero[3] = {0, 0, 0};
                const float *const p = triangleCount == 0 ? zero : &vertices[3 * triangles[0]];
                std::memcpy(weldedVertices, p, 12);
                outVertices = 1;
                outTriangles = 1;
            }
            else
                sortTriangles(weldedTriangles, 0, static_cast<u32>(outTriangles));
            out->set(outVertices, outTriangles, weldedVertices, weldedTriangles);
            g_temporary.pop();
            g_temporary.pop();
        }

        // the release of an edge table
        void freeEdgeTable(EdgeTable *t)
        {
            if (!t)
                return;
            release(t->buckets);
            if (t->entries)
                release(reinterpret_cast<u8 *>(t->entries) - 0x10);
            release(t);
        }

        // the list of the cache entries holding derived data (newest .. oldest; MeshCacheEntry flags bit 1) -
        // out of the list
        void unlinkEntry(MeshCacheEntry *e)
        {
            if (!(e->flags & kMeshEntryInDerivedList))
                return;
            if (e->lruPrevious)
                e->lruPrevious->lruNext = e->lruNext;
            else
                g_derivedHead = e->lruNext;
            if (e->lruNext)
                e->lruNext->lruPrevious = e->lruPrevious;
            else
                g_derivedTail = e->lruPrevious;
            e->flags &= allBut(kMeshEntryInDerivedList);
            e->lruPrevious = nullptr;
            e->lruNext = nullptr;
        }

        // moves the entry to the front of the list (already at the front: nothing)
        void touchEntry(MeshCacheEntry *e)
        {
            if (e->flags & kMeshEntryInDerivedList)
            {
                if (g_derivedHead == e)
                    return;
                if (e->lruPrevious)
                    e->lruPrevious->lruNext = e->lruNext;
                else
                    g_derivedHead = e->lruNext;
                if (e->lruNext)
                    e->lruNext->lruPrevious = e->lruPrevious;
                else
                    g_derivedTail = e->lruPrevious;
            }
            e->flags |= kMeshEntryInDerivedList;
            e->lruPrevious = nullptr;
            e->lruNext = g_derivedHead;
            if (g_derivedHead)
                g_derivedHead->lruPrevious = e;
            else
                g_derivedTail = e;
            g_derivedHead = e;
        }

        // the size the original counts for derived data (its own 0x1c-byte block and the storage of planes, edges, triangle planes)
        i32 derivedSize(const MeshCacheEntry *e)
        {
            const MeshDerived *const d = static_cast<const MeshDerived *>(e->derived);
            if (!d)
                return 0;
            return (e->geometry.triangleCount + (d->edgeCount + d->planeCount * 2) * 4) * 2 + 0x1c;
        }

        // the derived data dropped (its cache blocks first; then its storage, and the block)
        void dropDerived(MeshCacheEntry *e)
        {
            if (!e->derived)
                return;
            MeshCache *const cache = g_meshCache;
            while (e->derived && static_cast<MeshDerived *>(e->derived)->blocks)
                cache->evict(static_cast<MeshDerived *>(e->derived)->blocks);
            g_derivedBytes -= derivedSize(e);
            --g_derivedCount;
            statistic(kStatDerivedBytes) = static_cast<u32>(g_derivedBytes);
            statistic(kStatDerivedCount) = static_cast<u32>(g_derivedCount);
            if (MeshDerived *const d = static_cast<MeshDerived *>(e->derived))
            {
                release(d->storage);
                release(d);
            }
            e->derived = nullptr;
        }

        // ---- the edge table ---------------------------------------------------------------------------------------------------------------------------------
        inline u32 edgeHash(u32 from, u32 to) { return from + (from >> 12) + to * 0xad; }

        // the entries of a table of `capacity`: the block with its header, every entry's keys zeroed and its link -1, the buckets -1
        EdgeEntry *allocateEdgeEntries(i32 capacity, i32 **buckets)
        {
            u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>((capacity + 1) * static_cast<i32>(sizeof(EdgeEntry)))));
            block[0] = static_cast<u32>(capacity);
            EdgeEntry *const entries = reinterpret_cast<EdgeEntry *>(reinterpret_cast<u8 *>(block) + 0x10);
            for (i32 k = 0; k < capacity; ++k)
            {
                entries[k].from = 0;
                entries[k].to = 0;
            }
            *buckets = static_cast<i32 *>(allocate(static_cast<u32>(capacity * 4)));
            for (i32 k = 0; k < capacity; ++k)
            {
                entries[k].next = -1;
                (*buckets)[k] = -1;
            }
            return entries;
        }

        // an empty table of 4 (the rehash of the old entries is inlined there for a table that had some: a new one has none)
        EdgeTable *constructEdgeTable(EdgeTable *t)
        {
            t->buckets = nullptr;
            t->entries = nullptr;
            t->freeHead = -1;
            t->capacity = 0;
            i32 *buckets = nullptr;
            EdgeEntry *const entries = allocateEdgeEntries(4, &buckets);
            for (i32 k = 0; k < 4; ++k)
                entries[k].next = k + 1;
            entries[3].next = -1;
            t->freeHead = 0;
            t->entries = entries;
            t->buckets = buckets;
            t->capacity = 4;
            return t;
        }

        // the table doubled (at least 4): the entries rehashed bucket by bucket, chain by chain, into the front of the new block
        void growEdgeTable(EdgeTable *t)
        {
            i32 capacity = t->capacity * 2;
            if (static_cast<u32>(capacity) < 4u)
                capacity = 4;
            i32 *buckets = nullptr;
            EdgeEntry *const entries = allocateEdgeEntries(capacity, &buckets);
            i32 count = 0;
            if (t->capacity != 0)
            {
                for (i32 b = 0; b < t->capacity; ++b)
                    for (i32 k = t->buckets[b]; k != -1; k = t->entries[k].next)
                    {
                        const EdgeEntry &old = t->entries[k];
                        const u32 h = edgeHash(old.from, old.to) & static_cast<u32>(capacity - 1);
                        EdgeEntry &e = entries[count];
                        e.from = old.from;
                        e.to = old.to;
                        e.edge = old.edge;
                        e.next = buckets[h];
                        buckets[h] = count++;
                    }
                release(t->buckets);
                if (t->entries)
                    release(reinterpret_cast<u8 *>(t->entries) - 0x10);
            }
            for (i32 k = count; k < capacity; ++k)
                entries[k].next = k + 1;
            entries[capacity - 1].next = -1;
            t->entries = entries;
            t->capacity = capacity;
            t->freeHead = count;
            t->buckets = buckets;
        }

        // ---- the edges [first, end) sorted by the pair of their planes (larger << 16 | smaller), quicksort, insertion sort below 16 ----
        inline u32 edgeKey(const MeshEdge &e)
        {
            const u32 a = e.p0, b = e.p1;
            return a >= b ? ((a << 16) | b) : ((b << 16) | a);
        }
        inline void swapEdges(MeshEdge &a, MeshEdge &b)
        {
            const MeshEdge t = a;
            a = b;
            b = t;
        }
        void sortEdges(MeshEdge *e, i32 first, i32 end)
        {
            while (end - first > 15)
            {
                i32 low = first, high = end - 2;
                i32 middle = static_cast<i32>(static_cast<u32>(first + end) >> 1);
                if (edgeKey(e[first]) > edgeKey(e[end - 2]))
                {
                    low = end - 2;
                    high = first;
                }
                if (edgeKey(e[low]) > edgeKey(e[middle]))
                    middle = low;
                if (edgeKey(e[middle]) > edgeKey(e[high]))
                    middle = high;
                swapEdges(e[middle], e[end - 1]);
                const u32 pivot = edgeKey(e[end - 1]);
                i32 i = first - 1;
                i32 j = end - 1;
                if (i < j)
                {
                    do
                    {
                        do
                            ++i;
                        while (edgeKey(e[i]) < pivot);
                        do
                            --j;
                        while (edgeKey(e[j]) > pivot);
                        swapEdges(e[i], e[j]);
                    } while (i < j);
                }
                const MeshEdge t = e[j];
                e[j] = e[i];
                e[i] = e[end - 1];
                e[end - 1] = t;
                if (i - first > 1)
                    sortEdges(e, first, i);
                if (end - i - 1 <= 1)
                    return;
                first = i + 1;
            }
            MeshEdge *const base = e + first;
            const i32 n = end - first;
            for (i32 k = 1; k < n; ++k)
            {
                if (!(edgeKey(base[k - 1]) > edgeKey(base[k])))
                    continue;
                const MeshEdge v = base[k];
                const u32 key = edgeKey(v);
                i32 m = k;
                do
                {
                    if (!(edgeKey(base[m - 1]) > key))
                        break;
                    base[m] = base[m - 1];
                    --m;
                } while (m != 0);
                base[m] = v;
            }
        }

        // ---- the derived data of a mesh ----
        // The plane of every triangle (welded to distinct planes when the entry asks for it, flags bit 2: a bitwise hash, equal-or-unordered compare), the edges
        // (each pair of directed edges a, b / b, a of two triangles one edge; the edge table pairs them), with the planes on their two sides; with flags bit 3
        // the edges between coplanar triangles (the same plane, or normals within 0.99999 and the other triangle's corners within 1e-6 of the edge's length of
        // each plane) dropped; the edges sorted by their planes.  Meshes of more than 0xffff triangles or vertices get none.
        void computeDerived(MeshCache *cache, MeshCacheEntry *e)
        {
            MeshCacheState &s = state(cache);
            touchEntry(e);
            MeshGeometry &g = e->geometry;
            if (g.triangleCount > 0xffff || g.vertexCount > 0xffff)
                return;
            ++statistic(kStatDerivedComputed);
            const i32 T = g.triangleCount;
            if (g.packed)
                g.unpack();
            const i32 *const triangles = static_cast<const i32 *>(g.triangles);
            const float *const vertices = g.vertices;
            i32 edgeCount = 0;
            float *const planes = static_cast<float *>(g_temporary.push(T * 16));
            u16 *const trianglePlanes = static_cast<u16 *>(g_temporary.push(T * 2));
            MeshEdge *const edges = static_cast<MeshEdge *>(g_temporary.push(T * 3 * static_cast<i32>(sizeof(MeshEdge))));
            i32 *const triangleEdges = static_cast<i32 *>(g_temporary.push(T * 0xc));
            const auto triangleVertex = [&](i32 t, i32 c) { return vertices + 3 * triangles[3 * t + c]; };
            i32 planeCount;
            if (e->flags & kMeshEntryWeldPlanes)
            {
                if (T > 0)
                {
                    s.planeCapacity = T;
                    s.planeBucketCount = nextPowerOfTwo((T * 3) >> 2);
                    if (s.planeBucketCount == 0)
                        s.planeBucketCount = 1;
                    const i32 n = s.planeBucketCount + s.planeCapacity;
                    if (s.planeChain.capacity < n)
                        s.planeChain.resize((n * 5) >> 2);
                    u32 **const buckets = reinterpret_cast<u32 **>(s.planeChain.data + s.planeCapacity);
                    s.planeBuckets = buckets;
                    for (i32 k = 0; k < (s.planeBucketCount & 0x3fffffff); ++k)
                        setChainHead(buckets, s.planeChain.data, static_cast<u32>(k), nullptr);
                }
                else
                {
                    s.planeCapacity = 0;
                    s.planeBucketCount = 0;
                    s.planeChain.resize(0);
                }
                s.planes = planes;
                s.planeCount = 0;
                for (i32 t = 0; t < T; ++t)
                {
                    float p[4];
                    planeOfTriangle(p, triangleVertex(t, 0), triangleVertex(t, 1), triangleVertex(t, 2));
                    const u32 h = bitsOf(p[3]) * 7 - bitsOf(p[2]) * 0x11 + bitsOf(p[0]) + bitsOf(p[1]);
                    const u32 bucket = ((((h >> 10) ^ h) >> 12) ^ h) & static_cast<u32>(s.planeBucketCount - 1);
                    u32 *const first = chainHead(s.planeBuckets, s.planeChain.data, bucket);
                    i32 index = -1;
                    for (u32 *slot = first; slot; slot = chainNext(s.planeChain.data, slot))
                    {
                        const i32 k = static_cast<i32>(slot - s.planeChain.data);
                        const float *const q = s.planes + 4 * k;
                        if (equalOrUnordered(q[0], p[0]) && equalOrUnordered(q[1], p[1]) && equalOrUnordered(q[2], p[2]) && equalOrUnordered(q[3], p[3]))
                        {
                            index = k;
                            break;
                        }
                    }
                    if (index < 0)
                    {
                        u32 *const slot = s.planeChain.data + s.planeCount;
                        setChainNext(s.planeChain.data, slot, first);
                        setChainHead(s.planeBuckets, s.planeChain.data, bucket, slot);
                        std::memcpy(s.planes + 4 * s.planeCount, p, 16);
                        index = s.planeCount++;
                    }
                    trianglePlanes[t] = static_cast<u16>(index);
                }
                planeCount = s.planeCount;
                if (planeCount == T)
                    e->flags &= allBut(kMeshEntryWeldPlanes | kMeshEntryDropCoplanarEdges);
            }
            else
            {
                planeCount = T;
                for (i32 t = 0; t < T; ++t)
                {
                    trianglePlanes[t] = static_cast<u16>(t);
                    planeOfTriangle(planes + 4 * t, triangleVertex(t, 0), triangleVertex(t, 1), triangleVertex(t, 2));
                }
            }
            if (!s.edges)
            {
                EdgeTable *const t = static_cast<EdgeTable *>(allocate(0x10));
                s.edges = t ? constructEdgeTable(t) : nullptr;
            }
            EdgeTable *const table = s.edges;
            for (i32 t = 0; t < T; ++t)
                for (i32 c = 0; c < 3; ++c)
                {
                    const u32 a = static_cast<u32>(triangles[3 * t + c]);
                    const u32 b = static_cast<u32>(c == 2 ? triangles[3 * t] : triangles[3 * t + c + 1]);
                    // the other triangle's edge b -> a, waiting in the table: paired, out of the table
                    const u32 h = edgeHash(b, a) & static_cast<u32>(table->capacity - 1);
                    i32 previous = -1;
                    i32 k = table->buckets[h];
                    while (k != -1 && !(table->entries[k].from == b && table->entries[k].to == a))
                    {
                        previous = k;
                        k = table->entries[k].next;
                    }
                    if (k != -1)
                    {
                        triangleEdges[3 * t + c] = table->entries[k].edge;
                        if (previous == -1)
                            table->buckets[h] = table->entries[k].next;
                        else
                            table->entries[previous].next = table->entries[k].next;
                        table->entries[k].next = table->freeHead;
                        table->freeHead = k;
                        continue;
                    }
                    // a new edge a -> b
                    if (table->freeHead == -1)
                        growEdgeTable(table);
                    const i32 slot = table->freeHead;
                    EdgeEntry &entry = table->entries[slot];
                    table->freeHead = entry.next;
                    const u32 bucket = edgeHash(a, b) & static_cast<u32>(table->capacity - 1);
                    entry.to = b;
                    entry.from = a;
                    entry.edge = edgeCount;
                    entry.next = table->buckets[bucket];
                    table->buckets[bucket] = slot;
                    triangleEdges[3 * t + c] = edgeCount;
                    MeshEdge &out = edges[edgeCount++];
                    out.v0 = static_cast<u16>(a);
                    out.v1 = static_cast<u16>(b);
                    out.p0 = 0xffff;
                    out.p1 = 0xffff;
                }
            // the edges left unpaired back to the free list (each bucket's chain spliced onto it)
            for (u32 b = 0; b < static_cast<u32>(table->capacity); ++b)
            {
                const i32 head = table->buckets[b];
                if (head == -1)
                    continue;
                i32 last = head;
                while (table->entries[last].next != -1)
                    last = table->entries[last].next;
                table->entries[last].next = table->freeHead;
                table->freeHead = head;
                table->buckets[b] = -1;
            }
            i32 outCount = edgeCount;
            if (e->flags & kMeshEntryDropCoplanarEdges)
            {
                for (i32 t = 0; t < T; ++t)
                    for (i32 c = 0; c < 3; ++c)
                    {
                        MeshEdge &edge = edges[triangleEdges[3 * t + c]];
                        if (edge.p0 == 0xffff)
                            edge.p0 = static_cast<u16>(t);
                        else
                            edge.p1 = static_cast<u16>(t);
                    }
                const X87::Rounder r;
                outCount = 0;
                for (i32 k = 0; k < edgeCount; ++k)
                {
                    const u32 t0 = edges[k].p0;
                    const u32 t1 = edges[k].p1;
                    bool keep = true;
                    if (t1 != 0xffff)
                    {
                        const u32 plane0 = trianglePlanes[t0];
                        const u32 plane1 = trianglePlanes[t1];
                        if (plane0 == plane1)
                            keep = false;
                        else
                        {
                            const float *const P0 = planes + 4 * plane0;
                            const float *const P1 = planes + 4 * plane1;
                            const X87::Ext dot = (r.e(P0[2]) * P1[2] + r.e(P1[0]) * P0[0]) + r.e(P0[1]) * P1[1];
                            if (!belowOrUnordered(dot.v, static_cast<double>(asFloat(kFloat0_99999Bits))))
                            {
                                const float *const V0 = vertices + 3 * edges[k].v0;
                                const float *const V1 = vertices + 3 * edges[k].v1;
                                const X87::Ext dx = r.e(V0[0]) - V1[0];
                                const X87::Ext dy = r.e(V0[1]) - V1[1];
                                const X87::Ext dz = r.e(V0[2]) - V1[2];
                                const float tolerance = (r.sqrt((dz * dz + dy * dy) + dx * dx) * static_cast<double>(asFloat(kFloat1em6Bits))).toFloat();
                                keep = false;
                                for (i32 c = 0; c < 3 && !keep; ++c)
                                {
                                    const float *const A = triangleVertex(static_cast<i32>(t1), c);
                                    const X87::Ext d1 = ((r.e(A[2]) * P0[2] + r.e(A[1]) * P0[1]) + r.e(P0[0]) * A[0]) + P0[3];
                                    if (!belowEqualOrUnordered(std::fabs(d1.v), tolerance))
                                    {
                                        keep = true;
                                        break;
                                    }
                                    const float *const B = triangleVertex(static_cast<i32>(t0), c);
                                    const X87::Ext d2 = ((r.e(B[1]) * P1[1] + r.e(B[2]) * P1[2]) + r.e(P1[0]) * B[0]) + P1[3];
                                    if (!belowEqualOrUnordered(std::fabs(d2.v), tolerance))
                                        keep = true;
                                }
                            }
                        }
                    }
                    if (!keep)
                        continue;
                    MeshEdge &out = edges[outCount++];
                    out.v0 = edges[k].v0;
                    out.v1 = edges[k].v1;
                    out.p0 = trianglePlanes[t0];
                    out.p1 = t1 == 0xffff ? static_cast<u16>(0xffff) : trianglePlanes[t1];
                }
                if (outCount == edgeCount)
                    e->flags &= allBut(kMeshEntryDropCoplanarEdges);
            }
            else
            {
                for (i32 t = 0; t < T; ++t)
                {
                    const u16 plane = trianglePlanes[t];
                    for (i32 c = 0; c < 3; ++c)
                    {
                        MeshEdge &edge = edges[triangleEdges[3 * t + c]];
                        if (edge.p0 == 0xffff)
                            edge.p0 = plane;
                        else
                            edge.p1 = plane;
                    }
                }
            }
            sortEdges(edges, 0, outCount);
            MeshDerived *d = static_cast<MeshDerived *>(allocate(originalSize<MeshDerived>()));
            if (d)
            {
                d->edgeCount = 0;
                d->planeCount = 0;
                d->planes = nullptr;
                d->edges = nullptr;
                d->blocks = nullptr;
                d->trianglePlanes = nullptr;
                d->storage = nullptr;
            }
            e->derived = d;
            u8 *const storage = static_cast<u8 *>(allocate(static_cast<u32>((T + (outCount + planeCount * 2) * 4) * 2)));
            d->storage = storage;
            d->planeCount = planeCount;
            d->edgeCount = outCount;
            d->planes = reinterpret_cast<float *>(storage);
            d->edges = reinterpret_cast<MeshEdge *>(storage + planeCount * 16);
            d->trianglePlanes = reinterpret_cast<u16 *>(storage + planeCount * 16 + outCount * 8);
            std::memcpy(d->planes, planes, static_cast<size_t>(planeCount) * 16);
            std::memcpy(d->edges, edges, static_cast<size_t>(outCount) * 8);
            std::memcpy(d->trianglePlanes, trianglePlanes, static_cast<size_t>(T) * 2);
            g_derivedBytes += derivedSize(e);
            ++g_derivedCount;
            statistic(kStatDerivedCount) = static_cast<u32>(g_derivedCount);
            statistic(kStatDerivedBytes) = static_cast<u32>(g_derivedBytes);
            g.pack();
            g_temporary.pop();
            g_temporary.pop();
            g_temporary.pop();
            g_temporary.pop();
        }

        // MeshModel slot 1, the back-face test of a mesh: true when the point (the camera's position, w = 1, or its direction, w = 0, in the
        // object) is in front of (>= 0, or unordered) one of the mesh's planes (a planar mesh, entry flags bit 0: the first plane); true without derived data
        bool meshSlot1(ImpModel *self, const void *argument)
        {
            MeshCacheEntry *const e = &reinterpret_cast<ImpMeshModel *>(self)->cache;
            if (!e->derived)
                computeDerived(g_meshCache, e);
            else
                touchEntry(e);
            const MeshDerived *const d = static_cast<const MeshDerived *>(e->derived);
            if (!d)
                return true;
            const i32 n = (e->flags & kMeshEntryPlanar) ? 1 : d->planeCount;
            const float *const v = static_cast<const float *>(argument);
            const X87::Rounder r;
            for (i32 k = 0; k < n; ++k)
            {
                const float *const p = d->planes + 4 * k;
                const X87::Ext distance = ((r.e(p[0]) * v[0] + r.e(p[1]) * v[1]) + r.e(p[3]) * v[3]) + r.e(p[2]) * v[2];
                if (!belowOrUnordered(distance.v, 0.0))
                    return true;
            }
            return false;
        }
    }

    void MeshCache::construct() { std::memset(this, 0, sizeof(MeshCacheState)); }   // 0x88 bytes on x86 (MeshCacheState: the real layout)

    void MeshCache::setBudget(i32 bytes)
    {
        budget = bytes;
        evictOverBudget();
    }

    void MeshCache::evictOverBudget()
    {
        while (budget < usedBytes)
            evict(oldest);
    }

    // a block of a mesh's cached query data freed: out of its mesh's list and the cache's, its sizes off the cache's count
    void MeshCache::evict(MeshCacheBlock *block)
    {
        if (!block)
            return;
        ++statistic(kStatSilhouetteBlocksEvicted);
        if (block->ownerPrevious)
            block->ownerPrevious->ownerNext = block->ownerNext;
        else
            static_cast<MeshDerived *>(block->owner->derived)->blocks = block->ownerNext;
        if (block->ownerNext)
            block->ownerNext->ownerPrevious = block->ownerPrevious;
        if (block->previous)
            block->previous->next = block->next;
        else
            newest = block->next;
        if (block->next)
            block->next->previous = block->previous;
        else
            oldest = block->previous;
        --entries;
        usedBytes += (-15 - block->otherEdgeCount - block->silhouetteEdgeCount) * 4;
        if (block->data)
            release(static_cast<u8 *>(block->data) - 0x10);
        release(block);
    }

    namespace
    {
        void clearState(MeshCacheState &s)
        {
            release(s.silhouetteScratch);
            s.silhouetteScratch = nullptr;
            s.silhouetteScratchBytes = 0;
            if (s.vertexMarks.capacity != 0)
            {
                if (s.vertexMarks.data)
                    release(reinterpret_cast<u8 *>(s.vertexMarks.data) - 0x10);
                s.vertexMarks.data = nullptr;
                s.vertexMarks.capacity = 0;
            }
            s.markCapacity = 0;
            s.triangleCapacity = 0;
            s.triangleBucketCount = 0;
            if (s.triangleChain.capacity != 0)
                s.triangleChain.free();
            s.triangles = nullptr;
            s.triangleCount = 0;
            s.vertexCapacity = 0;
            s.vertexBucketCount = 0;
            s.vertexChain.resize(0);
            s.vertices = nullptr;
            s.vertexCount = 0;
            // the plane welding table (+0x6c)
            s.planeCapacity = 0;
            s.planeBucketCount = 0;
            if (s.planeChain.capacity != 0)
            {
                if (s.planeChain.data)
                    release(reinterpret_cast<u8 *>(s.planeChain.data) - 0x10);
                s.planeChain.data = nullptr;
                s.planeChain.capacity = 0;
            }
            s.planeCount = 0;
            s.planes = nullptr;
            freeEdgeTable(s.edges);
            s.edges = nullptr;
        }
    }

    void MeshCache::destroy()
    {
        MeshCacheState &s = state(this);
        // budget 0 (everything evicted), the budget back, the processing state cleared
        const i32 keep = budget;
        setBudget(0);
        setBudget(keep);
        clearState(s);
        freeEdgeTable(s.edges);
        // the entries still holding derived data leave the list (their data stays with them)
        while (g_derivedHead)
            unlinkEntry(g_derivedHead);
        if (s.planeChain.data)
            release(reinterpret_cast<u8 *>(s.planeChain.data) - 0x10);
        if (s.vertexChain.data)
            release(reinterpret_cast<u8 *>(s.vertexChain.data) - 0x10);
        if (s.triangleChain.data)
            release(reinterpret_cast<u8 *>(s.triangleChain.data) - 0x10);
        release(s.silhouetteScratch);
        if (s.vertexMarks.data)
            release(reinterpret_cast<u8 *>(s.vertexMarks.data) - 0x10);
    }

    void createMeshCache()
    {
        MeshCache *const c = static_cast<MeshCache *>(allocate(0x88));
        if (c)
        {
            c->construct();
            g_meshCache = c;
            return;
        }
        g_meshCache = nullptr;
    }

    void destroyMeshCache()
    {
        MeshCache *const c = g_meshCache;
        if (c)
        {
            c->destroy();
            release(c);
        }
        g_meshCache = nullptr;
    }

    // ---- the mesh cache entry (the second base of ImpMeshModel) ------------------------------------------------------------------------------------------------------------
    namespace
    {
        void clearEntry(MeshCacheEntry *e)
        {
            dropDerived(e);
            e->geometry.set(0, 0, nullptr, nullptr);
            e->flags &= allBut(kMeshEntryPlanar);
        }

        void constructEntry(MeshCacheEntry *e)
        {
            e->geometry.construct();
            e->derived = nullptr;
            e->lruPrevious = nullptr;
            e->lruNext = nullptr;
            e->flags = static_cast<u8>((e->flags & 0xfc) | (kMeshEntryWeldPlanes | kMeshEntryDropCoplanarEdges));
            e->vtable = &kCacheEntryBaseVtable;
        }

        void destroyEntry(MeshCacheEntry *e)
        {
            e->vtable = &kCacheEntryBaseVtable;
            clearEntry(e);
            unlinkEntry(e);
            e->geometry.clear();
        }

        void cacheEntryBaseDeletingDestructor(void *self, u32 flags)
        {
            destroyEntry(static_cast<MeshCacheEntry *>(self));
            if (flags & 1)
                std::free(self);
        }

        // Are all vertices on the plane of the first triangle (within 1e-5 of its first edge) and every triangle's normal within 0.9999 of its normal?
        bool isPlanar(MeshCacheEntry *e)
        {
            const X87::Rounder q;
            MeshGeometry &g = e->geometry;
            const i32 triangles = g.triangleCount;
            if (triangles <= 1)
                return true;
            if (g.packed)
                g.unpack();
            const i32 *const t = static_cast<const i32 *>(g.triangles);
            const float *const v = g.vertices;
            const float *const v0 = &v[3 * t[0]];
            const float *const v1 = &v[3 * t[1]];
            const float *const v2 = &v[3 * t[2]];
            float plane[4];
            planeOfTriangle(plane, v0, v1, v2);
            const double ex = q(static_cast<double>(v0[0]) - v1[0]);
            const double ey = q(static_cast<double>(v0[1]) - v1[1]);
            const double ez = q(static_cast<double>(v0[2]) - v1[2]);
            const double length = q.sqrt(q.e(q(q(q(ez * ez) + q(ey * ey)) + q(ex * ex)))).v;
            const float tolerance = static_cast<float>(q(length * static_cast<double>(1e-05f)));
            for (i32 k = g.vertexCount - 1; k >= 0; --k)
            {
                const float *const p = &v[3 * k];
                const double d = q(q(q(q(static_cast<double>(plane[2]) * p[2]) + q(static_cast<double>(plane[0]) * p[0])) + q(static_cast<double>(plane[1]) * p[1])) + plane[3]);
                if ((d < 0 ? -d : d) > tolerance)
                    return false;
            }
            // the reference normal (the first triangle's, normalised unless its square length is zero or unordered)
            const double ax = q(static_cast<double>(v2[0]) - v0[0]);
            const double ay = q(static_cast<double>(v2[1]) - v0[1]);
            const double az = q(static_cast<double>(v2[2]) - v0[2]);
            const float bx = static_cast<float>(q(static_cast<double>(v1[0]) - v0[0]));
            const float by = static_cast<float>(q(static_cast<double>(v1[1]) - v0[1]));
            const double bz = q(static_cast<double>(v1[2]) - v0[2]);
            float nx = static_cast<float>(q(q(by * az) - q(bz * ay)));
            float ny = static_cast<float>(q(q(bz * ax) - q(az * bx)));
            double nz = q(q(ay * bx) - q(by * ax));
            {
                const double l2 = q(q(q(nz * nz) + q(static_cast<double>(ny) * ny)) + q(static_cast<double>(nx) * nx));
                if (l2 < 0.0 || l2 > 0.0)
                {
                    const double inverse = q(1.0 / q.sqrt(q.e(l2)).v);
                    nx = static_cast<float>(q(static_cast<double>(nx) * inverse));
                    ny = static_cast<float>(q(static_cast<double>(ny) * inverse));
                    nz = q(nz * inverse);
                }
            }
            for (i32 k = triangles - 1; k > 0; --k)
            {
                const i32 *const tri = &t[3 * k];
                const float *const p0 = &v[3 * tri[0]];
                const float *const p1 = &v[3 * tri[1]];
                const float *const p2 = &v[3 * tri[2]];
                const float cx2 = static_cast<float>(q(static_cast<double>(p2[0]) - p0[0]));
                const float cy2 = static_cast<float>(q(static_cast<double>(p2[1]) - p0[1]));
                const float cz2 = static_cast<float>(q(static_cast<double>(p2[2]) - p0[2]));
                const float cx1 = static_cast<float>(q(static_cast<double>(p1[0]) - p0[0]));
                const float cy1 = static_cast<float>(q(static_cast<double>(p1[1]) - p0[1]));
                const float cz1 = static_cast<float>(q(static_cast<double>(p1[2]) - p0[2]));
                double x = q(q(static_cast<double>(cy1) * cz2) - q(static_cast<double>(cz1) * cy2));
                double y = q(q(static_cast<double>(cz1) * cx2) - q(static_cast<double>(cz2) * cx1));
                double z = q(q(static_cast<double>(cy2) * cx1) - q(static_cast<double>(cy1) * cx2));
                const double l2 = q(q(q(z * z) + q(y * y)) + q(x * x));
                if (l2 < 0.0 || l2 > 0.0)
                {
                    const double inverse = q(1.0 / q.sqrt(q.e(l2)).v);
                    x = q(x * inverse);
                    y = q(y * inverse);
                    z = q(z * inverse);
                }
                const double dot = q(q(q(z * nz) + q(y * ny)) + q(x * nx));
                if (!(dot >= static_cast<double>(0.9999f)))
                    return false;
            }
            return true;
        }

        void setEntryMesh(MeshCacheEntry *e, const float *vertices, i32 vertexCount, const i32 *triangles, i32 triangleCount)
        {
            clearEntry(e);
            if (!vertices || !triangles)
                return;
            weld(g_meshCache, &e->geometry, vertices, vertexCount, triangles, triangleCount);
            const u8 planar = isPlanar(e) ? 1 : 0;
            e->flags = static_cast<u8>(((e->flags ^ planar) & 1) ^ e->flags);
            e->geometry.pack();
        }

        void destroyMesh(ImpMeshModel *self)
        {
            self->model.vtable = &kMeshVtable;
            self->cache.vtable = &kMeshSecondaryVtable;
            --g_counts.meshModels;
            destroyEntry(&self->cache);
            destroyModelBase(&self->model);
        }

        void meshDeletingDestructor(ImpModel *self, u32 flags)
        {
            destroyMesh(reinterpret_cast<ImpMeshModel *>(self));
            if (flags & 1)
                std::free(self);
        }

        void meshSecondaryDeletingDestructor(void *self, u32 flags)
        {
            meshDeletingDestructor(reinterpret_cast<ImpModel *>(static_cast<u8 *>(self) - offsetof(ImpMeshModel, cache)), flags);
        }
    }

    void constructMeshModel(ImpMeshModel *self, const float *vertices, const i32 *triangles, i32 vertexCount, i32 triangleCount, bool backfaceCulling)
    {
        constructModelBase(&self->model);
        constructEntry(&self->cache);
        self->model.vtable = &kMeshVtable;
        self->cache.vtable = &kMeshSecondaryVtable;
        ++g_counts.meshModels;
        if (!backfaceCulling)
        {
            i32 *const flipped = static_cast<i32 *>(g_temporary.push(triangleCount * 12));
            for (i32 i = 0; i < triangleCount; ++i)
            {
                flipped[3 * i] = triangles[3 * i + 1];
                flipped[3 * i + 1] = triangles[3 * i];
                flipped[3 * i + 2] = triangles[3 * i + 2];
            }
            setEntryMesh(&self->cache, vertices, vertexCount, flipped, triangleCount);
            g_temporary.pop();
        }
        else
            setEntryMesh(&self->cache, vertices, vertexCount, triangles, triangleCount);
        Matrix3x4 m = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
        float box[6] = {0, 0, 0, 0, 0, 0};
        float sphere[4] = {0, 0, 0, 0};
        sphereAndBoxOfPoints(sphere, box, self->cache.geometry.vertices, self->cache.geometry.vertexCount);
        boxToMatrix(m, box);
        std::memcpy(self->model.sphere, sphere, sizeof(sphere));
        self->model.obb = m;
        const u8 b = static_cast<u8>(self->model.flags & 0xfb);
        self->model.flags = static_cast<u8>((((self->cache.flags ^ b) & 1) ^ b) | 2);
    }
    // ---- the frames of the visibility query --------------------------------------------------------------------------------------------------------------------

    // the cache's frame: blocks unused for 200 frames evicted, now and then the derived data of the oldest entry dropped, every 1024 frames the
    // processing state released
    void meshCacheBeginFrame(MeshCache *cache)
    {
        i32 &frame = reinterpret_cast<i32 &>(state(cache).cacheFrame);
        ++frame;
        statistic(kStatMeshCacheBytes) = static_cast<u32>(cache->usedBytes);
        statistic(kStatDerivedBytes) = static_cast<u32>(g_derivedBytes);
        statistic(kStatDerivedCount) = static_cast<u32>(g_derivedCount);
        while (cache->oldest && frame - cache->oldest->frame >= 200)
            cache->evict(cache->oldest);
        while ((g_random.next() & 0xf) == 0 && g_derivedTail)
        {
            dropDerived(g_derivedTail);
            unlinkEntry(g_derivedTail);
        }
        if ((frame & 0x3ff) == 0xcf)
            clearState(state(cache));
    }

    void meshCacheEndFrame()
    {
        if (g_meshCacheBusy)
            g_meshCacheBusy = 0;
    }

    // ---- the silhouettes of the meshes (MeshModel slot 7's part in the mesh cache) ---------------------------------------------------------------------------------
    // The processing state's words +0x14 .. +0x2f serve them: +0x14 the cache's frame, +0x18 the capacity and +0x1c the stamp of the vertex marks (+0x20: a
    // {stamp, new index} pair of u16 per vertex), +0x28 / +0x2c the scratch block the silhouette is written into and its size (allocated without a header).
    namespace
    {
        using X87::Ext;

        // the inlined "derived data present, else made"
        void ensureDerived(MeshCacheEntry *e)
        {
            if (!e->derived)
                computeDerived(g_meshCache, e);
            else
                touchEntry(e);
        }

        inline u32 floatBits(float f)
        {
            u32 b;
            std::memcpy(&b, &f, 4);
            return b;
        }

        // the scratch block of the silhouette at least `bytes` long (the inlined growth: 11/8 of the request + 0x10, the old
        // block released first)
        void reserveScratch(MeshCacheState &s, u32 bytes)
        {
            if (bytes <= s.silhouetteScratchBytes)
                return;
            release(s.silhouetteScratch);
            s.silhouetteScratchBytes = ((bytes * 11u) >> 3) + 0x10u;
            s.silhouetteScratch = allocate(s.silhouetteScratchBytes);
        }

        // a new stamp for the vertex marks (+0x20) of the entry's mesh; the marks are reset (and grown to 5/4 of the vertices + 0x20) when the
        // mesh has more vertices than they cover or the stamp has reached 0xffff
        void newVertexStamp(MeshCacheState &s, const MeshCacheEntry *e)
        {
            const i32 vertices = e->geometry.vertexCount;
            if (vertices > static_cast<i32>(s.markCapacity) || s.markStamp == 0xffffu)
            {
                const i32 capacity = ((vertices * 5) >> 2) + 0x20;
                s.markCapacity = static_cast<u32>(capacity);
                s.vertexMarks.resize(capacity);
                s.markStamp = 0;
                u16 *const marks = reinterpret_cast<u16 *>(s.vertexMarks.data);
                for (i32 k = 0; k < static_cast<i32>(s.markCapacity); ++k)
                {
                    marks[2 * k] = 0;
                    marks[2 * k + 1] = 0;
                }
            }
            ++s.markStamp;
        }

        // the vertex `v` of the mesh under the current stamp: its new index (copied to *cursor the first time)
        inline u32 markVertex(u16 *marks, u32 stamp, u32 v, const float *vertices, float *&cursor, i32 &count)
        {
            if (marks[2 * v] != stamp)
            {
                marks[2 * v] = static_cast<u16>(stamp);
                marks[2 * v + 1] = static_cast<u16>(count);
                std::memcpy(cursor, vertices + 3 * v, 12);
                cursor += 3;
                ++count;
            }
            return marks[2 * v + 1];
        }

        // the entry's block whose eye is nearest to `eye` among those within their radius (the squared distance, compared with the radius squared
        // and the nearest so far as a float); counts the blocks looked at
        MeshCacheBlock *nearestBlock(const MeshCacheEntry *e, const float eye[4])
        {
            const X87::Rounder r;
            const float ex = eye[0], ey = eye[1], ez = eye[2];
            float best = asFloat(kFloatMaxBits);
            MeshCacheBlock *found = nullptr;
            u32 visited = 0;
            for (MeshCacheBlock *b = static_cast<const MeshDerived *>(e->derived)->blocks; b; b = b->ownerNext)
            {
                ++visited;
                const Ext dx = r.e(b->eye[0]) - ex;
                const Ext dy = r.e(b->eye[1]) - ey;
                const Ext dz = r.e(b->eye[2]) - ez;
                const Ext d2 = (dz * dz + dy * dy) + dx * dx;
                const Ext r2 = r.e(b->radius) * b->radius;
                if (!belowEqualOrUnordered(d2.v, r2.v))
                    continue;
                if (!belowOrUnordered(d2.v, best))
                    continue;
                best = d2.toFloat();
                found = b;
            }
            statistic(kStatSilhouetteBlocksSearched) += visited;
            return found;
        }

        // the distances of `eye` (4 floats) to `count` planes: (p0 e0 + p1 e1) + (p2 e2 + p3 e3), stored as floats
        void planeDistances(float *out, const float *planes, const float eye[4], i32 count)
        {
            const X87::Rounder r;
            for (i32 k = 0; k < count; ++k)
            {
                const float *const p = planes + 4 * k;
                out[k] = ((r.e(p[0]) * eye[0] + r.e(p[1]) * eye[1]) + (r.e(p[2]) * eye[2] + r.e(p[3]) * eye[3])).toFloat();
            }
        }

        // the edge records: {the distance (float bits, compared as unsigned), edge index | orientation << 31}
        struct EdgeRecord
        {
            u32 key;
            u32 word;
        };
        SWG_ORIGINAL_LAYOUT(sizeof(EdgeRecord) == 8, "EdgeRecord");
        inline void swapRecords(EdgeRecord &a, EdgeRecord &b)
        {
            const EdgeRecord t = a;
            a = b;
            b = t;
        }
        // the insertion sort of below 16 records
        void insertionSortRecords(EdgeRecord *base, i32 n)
        {
            for (i32 k = 1; k < n; ++k)
            {
                if (base[k - 1].key <= base[k].key)
                    continue;
                const EdgeRecord v = base[k];
                i32 m = k;
                do
                {
                    base[m] = base[m - 1];
                    --m;
                } while (m != 0 && base[m - 1].key > v.key);
                base[m] = v;
            }
        }
        // the median of three of [first, end) moved to end - 1
        u32 medianToBack(EdgeRecord *r, i32 first, i32 end)
        {
            const i32 middle = static_cast<i32>(static_cast<u32>(end + first) >> 1);
            i32 low = first, high = end - 2;
            if (r[first].key > r[end - 2].key)
            {
                low = end - 2;
                high = first;
            }
            i32 m = middle;
            if (r[low].key > r[m].key)
                m = low;
            if (r[m].key > r[high].key)
                m = high;
            swapRecords(r[m], r[end - 1]);
            return r[end - 1].key;
        }
        // the pivot into place after the scans: the last exchange undone, the pivot at i
        inline void placePivot(EdgeRecord *r, i32 i, i32 j, i32 end)
        {
            const EdgeRecord t = r[j];
            r[j] = r[i];
            r[i] = r[end - 1];
            r[end - 1] = t;
        }

        // the records [first, end) sorted by their distance (quicksort, the median of three, insertion sort below 16)
        void sortRecords(EdgeRecord *r, i32 first, i32 end)
        {
            while (end - first > 15)
            {
                const u32 pivot = medianToBack(r, first, end);
                i32 i = first - 1, j = end - 1;
                if (i < j)
                    for (;;)
                    {
                        do
                            ++i;
                        while (r[i].key < pivot);
                        do
                            --j;
                        while (r[j].key > pivot);
                        swapRecords(r[i], r[j]);
                        if (!(i < j))
                            break;
                    }
                placePivot(r, i, j, end);
                if (i - first > 1)
                    sortRecords(r, first, i);
                if (end - i - 1 <= 1)
                    return;
                first = i + 1;
            }
            insertionSortRecords(r + first, end - first);
        }

        // the records [first, end) partly sorted so that the `k` nearest come first in order (the quicksort of that only goes on to the
        // right part while it starts at or before k; bounded scans)
        void selectRecords(EdgeRecord *r, i32 k, i32 first, i32 end)
        {
            if (first > k)
                return;
            for (;;)
            {
                const i32 n = end - first;
                if (n <= 1)
                    return;
                if (n <= 15)
                {
                    insertionSortRecords(r + first, n);
                    return;
                }
                const u32 pivot = medianToBack(r, first, end);
                i32 i = first - 1, j = end - 1;
                if (i < j)
                    for (;;)
                    {
                        do
                            ++i;
                        while (i < j && r[i].key <= pivot);
                        do
                            --j;
                        while (i < j && r[j].key > pivot);
                        swapRecords(r[i], r[j]);
                        if (!(i < j))
                            break;
                    }
                placePivot(r, i, j, end);
                selectRecords(r, k, first, i);
                first = i + 1;
                if (first > k)
                    return;
            }
        }

        // a new silhouette block of the entry's mesh for `eye`, at the front of the entry's blocks and of the cache.  Every edge is classified by
        // the distances of the eye to its planes: a silhouette edge (planes on opposite sides, or an open edge whose plane faces the eye) goes into the first
        // list with its orientation, the others from the end into the second; each with the smaller distance of its planes.  The silhouette edges are sorted by
        // it; of the others only the nearest (as many as the silhouette edges + 1, and the ties of the last) are kept, sorted, and the distance of the last kept
        // one is the block's radius.  The level of an edge is its distance / radius * 32765 (0x7ffe beyond the radius for a silhouette edge): while the eye
        // stays within that level's distance of the block's eye the edge keeps its side.
        MeshCacheBlock *newSilhouetteBlock(MeshCache *cache, MeshCacheEntry *e, const float eye[4])
        {
            MeshCacheState &s = state(cache);
            ++statistic(kStatSilhouetteBlocksCreated);
            MeshDerived *const d = static_cast<MeshDerived *>(e->derived);
            MeshCacheBlock *const b = static_cast<MeshCacheBlock *>(allocate(originalSize<MeshCacheBlock>()));
            if (b)
                std::memset(b, 0, sizeof(MeshCacheBlock));
            b->owner = e;
            b->frame = static_cast<i32>(s.cacheFrame);
            ++cache->entries;
            b->ownerPrevious = nullptr;
            b->ownerNext = d->blocks;
            if (d->blocks)
                d->blocks->ownerPrevious = b;
            static_cast<MeshDerived *>(e->derived)->blocks = b;
            b->previous = nullptr;
            b->next = cache->newest;
            if (cache->newest)
                cache->newest->previous = b;
            else
                cache->oldest = b;
            cache->newest = b;

            const i32 planeCount = d->planeCount;
            const MeshEdge *const edges = d->edges;
            const float *const planes = d->planes;
            const i32 edgeCount = d->edgeCount;
            float *const distances = static_cast<float *>(g_temporary.push(planeCount * 4));
            EdgeRecord *const records = static_cast<EdgeRecord *>(g_temporary.push(edgeCount * 8 + 8));
            planeDistances(distances, planes, eye, planeCount);
            i32 front = 0, back = 0;
            EdgeRecord *frontCursor = records;
            EdgeRecord *backCursor = records + edgeCount - 1;
            for (i32 k = 0; k < edgeCount; ++k)
            {
                const MeshEdge &edge = edges[k];
                const float d0 = distances[edge.p0];
                bool silhouette = true;
                bool reversed = false;
                float value;
                if (edge.p1 == 0xffff)
                {
                    if (belowOrUnordered(d0, 0.0))
                        silhouette = false;
                    value = std::fabs(d0);
                }
                else
                {
                    const X87::Rounder r;
                    const float d1 = distances[edge.p1];
                    if (!belowEqualOrUnordered((r.e(d1) * d0).v, 0.0))
                        silhouette = false;
                    else if (belowOrUnordered(d0, 0.0))
                        reversed = true;
                    const float a0 = std::fabs(d0);
                    const float a1 = std::fabs(d1);
                    value = belowOrUnordered(a0, a1) ? a0 : a1;
                }
                if (silhouette)
                {
                    frontCursor->key = floatBits(value);
                    frontCursor->word = (reversed ? 0x80000000u : 0u) | (static_cast<u32>(k) & 0x7fffffffu);
                    ++frontCursor;
                    ++front;
                }
                else
                {
                    backCursor->key = floatBits(value);
                    backCursor->word = static_cast<u32>(k) & 0x7fffffffu;
                    --backCursor;
                    ++back;
                }
            }
            sortRecords(records, 0, front);
            EdgeRecord *const others = records + (edgeCount - back);
            i32 kept = front + 1 < back ? front + 1 : back;
            float radius = 0.0f;
            if (kept != 0)
            {
                selectRecords(others, kept, 0, back);
                i32 i = kept;
                if (kept < back)
                {
                    const u32 last = others[kept - 1].key;
                    while (others[i].key <= last)
                        if (++i >= back)
                            break;
                }
                radius = asFloat(others[i - 1].key);
                kept = i;
            }
            b->otherEdgeCount = kept;
            b->silhouetteEdgeCount = front;
            b->eye[0] = eye[0];
            b->eye[1] = eye[1];
            b->eye[2] = eye[2];
            b->radius = radius;
            const i32 total = kept + front;
            u32 *const block = static_cast<u32 *>(allocate(static_cast<u32>((total + 2) * 4 + 0x10)));
            block[0] = static_cast<u32>(total + 2);
            u32 *const data = block + 4;
            b->data = data;
            const X87::Rounder r;
            const Ext scale = equalOrUnordered(radius, 0.0) ? r.e(0.0) : r.e(1.0) / radius;
            const auto store = [](u32 &w, u32 level, u32 word) {
                w = ((w ^ level) & 0x7fffu) ^ w;
                w = (w & 0xffffu) | (word << 16);
            };
            for (i32 k = 0; k < front; ++k)
            {
                const Ext v = scale * asFloat(records[k].key);
                u32 level = 0x7ffe;
                if (belowEqualOrUnordered(v.v, 1.0))
                    level = static_cast<u32>(truncateBits((v * 32765.0).toFloat()));
                store(data[k], level, records[k].word);
                data[k] = ((records[k].word >> 16) & 0x8000u) | (data[k] & 0xffff7fffu);
            }
            for (i32 k = 0; k < kept; ++k)
            {
                const u32 level = static_cast<u32>(truncateBits(((scale * asFloat(others[k].key)) * 32765.0).toFloat()));
                u32 &w = data[front + 1 + k];
                store(w, level, others[k].word);
                w &= 0xffff7fffu;
            }
            // the end markers: 0x7fff in the low bits, the high half of the first word (the original's code; bit 15 is left as the memory had it)
            data[front] |= 0x7fffu;
            data[front] = (data[0] & 0xffff0000u) | (data[front] & 0xffffu);
            data[total + 1] |= 0x7fffu;
            data[total + 1] = (data[0] & 0xffff0000u) | (data[total + 1] & 0xffffu);
            cache->usedBytes += (b->otherEdgeCount + b->silhouetteEdgeCount) * 4 + 0x3c;
            g_temporary.pop();
            g_temporary.pop();
            return b;
        }

        // the silhouette from the planes without a block: the side of every plane, the edges between planes of different sides (and the open
        // edges whose plane faces the eye), oriented by the first plane's side; their vertices copied in the order the edges reach them
        void directSilhouette(MeshCacheState &s, MeshSilhouette *out, MeshCacheEntry *e, const float eye[4])
        {
            const MeshDerived *const d = static_cast<const MeshDerived *>(e->derived);
            const i32 vertexCount = e->geometry.vertexCount;
            const i32 words = (d->planeCount + 0x1f) >> 5;
            reserveScratch(s, static_cast<u32>((words + vertexCount * 3 + d->edgeCount * 2) * 4));
            EdgeIndex *const edgesOut = static_cast<EdgeIndex *>(s.silhouetteScratch);
            float *const verticesOut = reinterpret_cast<float *>(edgesOut + d->edgeCount);
            u32 *const sides = reinterpret_cast<u32 *>(verticesOut + vertexCount * 3);
            for (i32 k = 0; k < words; ++k)
                sides[k] = 0;
            const X87::Rounder r;
            for (i32 k = 0; k < d->planeCount; ++k)
            {
                const float *const p = d->planes + 4 * k;
                const Ext distance = ((r.e(p[0]) * eye[0] + r.e(p[2]) * eye[2]) + r.e(p[1]) * eye[1]) + p[3];
                if (!belowOrUnordered(distance.v, 0.0))
                    sides[k >> 5] |= 1u << (k & 0x1f);
            }
            newVertexStamp(s, e);
            const u32 stamp = s.markStamp;
            u16 *const marks = reinterpret_cast<u16 *>(s.vertexMarks.data);
            const float *const vertices = e->geometry.vertices;
            float *cursor = verticesOut;
            i32 count = 0;
            i32 edgeCount = 0;
            const auto side = [&](u32 plane) { return ((sides[plane >> 5] >> (plane & 0x1f)) & 1u) != 0; };
            for (i32 k = 0; k < d->edgeCount; ++k)
            {
                const MeshEdge &edge = d->edges[k];
                const bool front = side(edge.p0);
                if (edge.p1 == 0xffff)
                {
                    if (!front)
                        continue;
                }
                else if (front == side(edge.p1))
                    continue;
                u32 a = edge.v0;
                markVertex(marks, stamp, a, vertices, cursor, count);
                u32 b = edge.v1;
                markVertex(marks, stamp, b, vertices, cursor, count);
                if (!front)
                {
                    const u32 t = a;
                    a = b;
                    b = t;
                }
                edgesOut[edgeCount].a = marks[2 * a + 1];
                edgesOut[edgeCount].b = marks[2 * b + 1];
                ++edgeCount;
            }
            out->vertexCount = count;
            out->edges = edgesOut;
            out->vertices = verticesOut;
            out->edgeCount = edgeCount;
        }

        // the side of a plane of a block's edge: ((p2 e2 + p1 e1) + p0 e0) + p3 >= 0
        inline bool planeFaces(const float *p, const float eye[4])
        {
            const X87::Rounder r;
            const Ext distance = ((r.e(p[2]) * eye[2] + r.e(p[1]) * eye[1]) + r.e(p[0]) * eye[0]) + p[3];
            return !belowOrUnordered(distance.v, 0.0);
        }
        // a block's edge tested against the eye: false when it is no silhouette edge; else `reversed` = the eye is behind its first plane
        inline bool testEdge(const MeshEdge &edge, const float *planes, const float eye[4], bool &reversed)
        {
            const bool front = planeFaces(planes + 4 * edge.p0, eye);
            if (edge.p1 == 0xffff)
            {
                if (!front)
                    return false;
            }
            else if (front == planeFaces(planes + 4 * edge.p1, eye))
                return false;
            reversed = !front;
            return true;
        }
    }

    // the inlined "derived data present, else made"
    void meshEnsureDerived(MeshCacheEntry *e) { ensureDerived(e); }

    // the silhouette of the entry's mesh seen from `eye`.  A cached block whose eye is near enough is used (now and then, 1 in 128, rebuilt instead
    // -- unless the cache is over its budget and its oldest block was used in the last two frames); else a mesh of fewer than 0x40 edges, or any mesh while the
    // cache thrashes like that, gets the silhouette from its planes, the others a new block.  From a block: the edges of the first
    // list whose level is beyond the eye's distance from the block's eye are taken as they are, the others (and the second list's edges up to that level)
    // tested against the planes.  The vertices of the edges are copied after the edges in the order the edges use them, the edges renumbered.
    void meshCacheSilhouette(MeshCache *cache, MeshCacheEntry *e, MeshSilhouette *out, const float eye[4])
    {
        MeshCacheState &s = state(cache);
        ++statistic(kStatMeshSilhouettes);
        out->edges = nullptr;
        out->vertices = nullptr;
        out->edgeCount = 0;
        out->vertexCount = 0;
        ensureDerived(e);
        const MeshDerived *d = static_cast<const MeshDerived *>(e->derived);
        if (!d || d->edgeCount >= 0xffff)
            return;
        const auto thrashing = [&]() {
            return cache->usedBytes > cache->budget && cache->oldest && static_cast<u32>(static_cast<i32>(s.cacheFrame) - cache->oldest->frame) <= 2u;
        };
        MeshCacheBlock *b = nearestBlock(e, eye);
        bool use = false;
        if (b)
            use = thrashing() || (g_random.next() & 0x7f) != 0;
        if (use)
        {
            ++statistic(0x61a45994);
            b->frame = static_cast<i32>(s.cacheFrame);
            if (b != cache->newest)
            {
                if (b->previous)
                    b->previous->next = b->next;
                else
                    cache->newest = b->next;
                if (b->next)
                    b->next->previous = b->previous;
                else
                    cache->oldest = b->previous;
                b->previous = nullptr;
                b->next = cache->newest;
                if (cache->newest)
                    cache->newest->previous = b;
                else
                    cache->oldest = b;
                cache->newest = b;
            }
            MeshDerived *const owner = static_cast<MeshDerived *>(b->owner->derived);
            if (b != owner->blocks)
            {
                if (b->ownerPrevious)
                    b->ownerPrevious->ownerNext = b->ownerNext;
                else
                    owner->blocks = b->ownerNext;
                if (b->ownerNext)
                    b->ownerNext->ownerPrevious = b->ownerPrevious;
                b->ownerPrevious = nullptr;
                b->ownerNext = static_cast<MeshDerived *>(b->owner->derived)->blocks;
                if (b->ownerNext)
                    b->ownerNext->ownerPrevious = b;
                static_cast<MeshDerived *>(b->owner->derived)->blocks = b;
            }
        }
        else
        {
            if (static_cast<const MeshDerived *>(e->derived)->edgeCount < 0x40 || thrashing())
            {
                if (thrashing())
                    ++statistic(0x61a4599c);
                ++statistic(0x61a45994);
                directSilhouette(s, out, e, eye);
                return;
            }
            cache->evictOverBudget();
            ensureDerived(e);
            if (!e->derived)
                return;
            b = newSilhouetteBlock(cache, e, eye);
        }
        MeshCacheEntry *const owner = b->owner;
        const MeshDerived *const od = static_cast<const MeshDerived *>(owner->derived);
        const X87::Rounder r;
        const Ext dx = r.e(eye[0]) - b->eye[0];
        const Ext dy = r.e(eye[1]) - b->eye[1];
        const Ext dz = r.e(eye[2]) - b->eye[2];
        const Ext distance = r.sqrt((dz * dz + dy * dy) + dx * dx);
        const Ext inverse = equalOrUnordered(b->radius, 0.0) ? r.e(0.0) : r.e(1.0) / b->radius;
        const u32 level = static_cast<u32>(truncateBits(((inverse * distance.v) * 32765.0).toFloat()));
        reserveScratch(s, static_cast<u32>((b->silhouetteEdgeCount + b->otherEdgeCount + 1) << 5));
        const MeshEdge *const edges = od->edges;
        const float *const planes = od->planes;
        EdgeIndex *const start = static_cast<EdgeIndex *>(s.silhouetteScratch);
        EdgeIndex *cursor = start;
        const u32 *const data = static_cast<const u32 *>(b->data);
        const auto emit = [&](const MeshEdge &edge, bool reversed) {
            cursor->a = reversed ? edge.v1 : edge.v0;
            cursor->b = reversed ? edge.v0 : edge.v1;
            ++cursor;
        };
        if (b->silhouetteEdgeCount != 0)
            for (const u32 *q = data; (*q & 0x7fffu) != 0x7fffu; ++q)
            {
                const u32 word = *q;
                const MeshEdge &edge = edges[word >> 16];
                bool reversed = ((word >> 15) & 1u) != 0;
                if ((word & 0x7fffu) <= level && !testEdge(edge, planes, eye, reversed))
                    continue;
                emit(edge, reversed);
            }
        if (b->otherEdgeCount != 0)
            for (const u32 *q = data + b->silhouetteEdgeCount + 1; (*q & 0x7fffu) <= level; ++q)
            {
                const MeshEdge &edge = edges[*q >> 16];
                bool reversed = false;
                if (!testEdge(edge, planes, eye, reversed))
                    continue;
                emit(edge, reversed);
            }
        const i32 edgeCount = static_cast<i32>(cursor - start);
        float *const verticesOut = reinterpret_cast<float *>(start + edgeCount + 1);
        i32 vertexCount = 0;
        if (edgeCount != 0)
        {
            newVertexStamp(s, owner);
            const u32 stamp = s.markStamp;
            u16 *const marks = reinterpret_cast<u16 *>(s.vertexMarks.data);
            const float *const vertices = owner->geometry.vertices;
            float *vertexCursor = verticesOut;
            i32 *const indices = reinterpret_cast<i32 *>(start);
            for (i32 k = 0; k < 2 * edgeCount; ++k)
                indices[k] = static_cast<i32>(markVertex(marks, stamp, static_cast<u32>(indices[k]), vertices, vertexCursor, vertexCount));
        }
        out->edges = start;
        out->vertices = verticesOut;
        out->edgeCount = edgeCount;
        out->vertexCount = vertexCount;
    }
}
