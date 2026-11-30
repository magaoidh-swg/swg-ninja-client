// dpvs.dll: ImpCamera (the implementation of DPVS::Camera) and the construction / destruction of its
// visibility query state
// DpvsCamera.cpp
//
#include "DpvsQuery.h"
#include "DpvsVisibility.h"

#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsMath.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    namespace
    {
        ImpCamera *g_cameras = nullptr;
        i32 g_cameraCounter = 0;

        void cameraDeletingDestructor(ImpCamera *self, u32 flags);
        const CameraVtable kImpCameraVtable = {&cameraDeletingDestructor};
        DPVS_REGISTER_TABLE(kImpCameraVtable, 0x61a39188);

        // ---- the query state's parts ----------------------------------------------------------------------------------------------------------------------------------

        // the table doubled (at least 4): the entries rehashed bucket by bucket, chain by chain, into the front of the new block
        void growTable(QueryTable *t)
        {
            u32 capacity = static_cast<u32>(t->capacity) << 1;
            if (capacity < 4)
                capacity = 4;
            QueryEntry *const entries = allocateElements<QueryEntry>(capacity);
            for (u32 k = 0; k < capacity; ++k)
            {
                QueryEntry &e = entries[k];
                e.cell = e.portal = e.other = nullptr;
                e.flag = 0;
            }
            i32 *const buckets = static_cast<i32 *>(allocate(capacity * 4));
            for (u32 k = 0; k < capacity; ++k)
            {
                entries[k].next = -1;
                buckets[k] = -1;
            }
            u32 n = 0;
            if (t->capacity != 0)
            {
                for (i32 b = 0; b < t->capacity; ++b)
                    for (i32 i = t->buckets[b]; i != -1; i = t->entries[i].next)
                    {
                        const QueryEntry &old = t->entries[i];
                        QueryEntry &e = entries[n];
                        const u32 h = queryHash(old.portal, old.other) & (capacity - 1);
                        e.cell = old.cell;
                        e.portal = old.portal;
                        e.other = old.other;
                        e.flag = old.flag;
                        e.count = old.count;
                        e.next = buckets[h];
                        buckets[h] = static_cast<i32>(n);
                        ++n;
                    }
                release(t->buckets);
                releaseElements(t->entries);
            }
            for (u32 k = n; static_cast<i32>(k) < static_cast<i32>(capacity); ++k)
                entries[k].next = static_cast<i32>(k + 1);
            entries[capacity - 1].next = -1;
            t->capacity = static_cast<i32>(capacity);
            t->entries = entries;
            t->freeHead = static_cast<i32>(n);
            t->buckets = buckets;
        }

        // the table emptied: every bucket's chain onto the free list
        void clearTable(QueryTable *t)
        {
            for (u32 b = 0; b < static_cast<u32>(t->capacity); ++b)
            {
                const i32 first = t->buckets[b];
                if (first == -1)
                    continue;
                i32 tail = first;
                for (i32 n = t->entries[first].next; n != -1; n = t->entries[n].next)
                    tail = n;
                t->entries[tail].next = t->freeHead;
                t->freeHead = first;
                t->buckets[b] = -1;
            }
        }

        // a record's (portal, other) pair with its count (the table grown when full, inlined)
        void tableInsert(QueryTable *t, const CellRecord &key, i32 count)
        {
            if (t->freeHead == -1)
                growTable(t);
            const i32 slot = t->freeHead;
            QueryEntry &e = t->entries[slot];
            t->freeHead = e.next;
            const u32 h = queryHash(key.portal, key.other) & static_cast<u32>(t->capacity - 1);
            e.cell = key.cell;
            e.portal = key.portal;
            e.other = key.other;
            e.flag = key.flag;
            e.count = count;
            e.next = t->buckets[h];
            t->buckets[h] = slot;
        }

        void resetList(QueryList *l)
        {
            clearTable(l->table);
            l->pathCount = 0;
            l->maxDepth = 1;
            l->tree.reset();
            l->recordCount = 1;
        }

        void constructList(QueryList *l)
        {
            l->maxDepth = 0;
            l->pathCount = 0;
            l->path = nullptr;
            l->pathCapacity = 0;
            QueryTable *t = static_cast<QueryTable *>(allocate(originalSize<QueryTable>()));
            if (t)
            {
                t->buckets = nullptr;
                t->entries = nullptr;
                t->freeHead = -1;
                t->capacity = 0;
                growTable(t);
            }
            l->table = t;
            l->tree.nodes.data = nullptr;
            l->tree.nodes.capacity = 0;
            l->tree.current = 0;
            l->tree.count = 0;
            ensureEight(l->tree.nodes);
            l->tree.nodes.data[0] = {-1, -1, nullptr};
            l->records.data = nullptr;
            l->records.capacity = 0;
            l->recordCount = 1;
            resetList(l);
        }

        void destroyList(QueryList *l)
        {
            QueryTable *const t = l->table;
            if (t)
            {
                release(t->buckets);
                releaseElements(t->entries);
                release(t);
            }
            releaseElements(l->records.data);
            releaseElements(l->tree.nodes.data);
            releaseElements(l->path);
        }

        // the query's polygon buffer (+0x8c, 0x108 bytes) (DpvsCoverage.cpp)
        void constructQueryBlock(PolygonBuffer *b) { polygonConstruct(b); }
        void destroyQueryBlock(PolygonBuffer *b) { polygonDestroy(b); }

        void clearSpanList(SpanList &s)
        {
            s.spans.data = nullptr;
            s.spans.capacity = 0;
            s.items = nullptr;
            s.itemCapacity = 0;
            s.level = 0;
            s.itemCount = 0;
            s.appendCount = 0;
        }

        void constructQuery(CameraQuery *q)
        {
            q->cameras.nodes.data = nullptr;
            q->cameras.nodes.capacity = 0;
            q->cameras.current = 0;
            q->cameras.count = 0;
            ensureEight(q->cameras.nodes);
            q->cameras.nodes.data[0] = {-1, -1, nullptr};
            q->portals.nodes.data = nullptr;
            q->portals.nodes.capacity = 0;
            q->portals.current = 0;
            q->portals.count = 0;
            ensureEight(q->portals.nodes);
            q->portals.nodes.data[0] = {-1, -1, nullptr};
            q->stack.data = nullptr;
            q->stack.capacity = 0;
            q->path.data = nullptr;
            q->path.capacity = 0;
            q->pathLength = 0;
            q->pathPortals = 0;
            clearSpanList(q->masks);
            clearSpanList(q->objects);
            clearSpanList(q->regions);
            q->masks.level = -1;
            q->objects.level = -1;
            q->regions.level = -1;
            constructQueryBlock(&q->block);
            q->depthLimit = 1;
            q->quality = 0.0f;
            void **holder = static_cast<void **>(allocate(originalSize<void *>()));
            if (holder)
            {
                // the state of the sorted sweep (SweepState; 0xc bytes on x86)
                SweepState *const o = static_cast<SweepState *>(allocate(originalSize<SweepState>()));
                if (o)
                {
                    o->commander = nullptr;
                    o->header = nullptr;
                    o->active = 0;
                    *holder = o;
                }
                else
                    *holder = nullptr;
            }
            q->holder = holder;
            QueryList *list = static_cast<QueryList *>(allocate(originalSize<QueryList>()));
            if (list)
                constructList(list);
            q->list = list;
            q->camera = nullptr;
            q->commander = nullptr;
            q->f1ac = 0;
            q->flags = 3;
            q->width = 0;
            q->height = 0;
            q->aspectX = 1.0f;
            q->aspectY = 1.0f;
            q->costSum = 0;
            q->visibleObjects = 0;
            q->averageVisibleObjects = 0;
            q->frameTime = 60.0f;
            q->frames = 0;
            q->lastTime = g_services->getTime();
            q->occluders = nullptr;
            q->coverage = nullptr;
            q->minimumCoverage[0] = 0.0f;
            q->minimumCoverage[1] = 0.0f;
            q->minimumCoverage[2] = 1.0f;
            q->usesThreshold = 0;
            q->usesMinimumSize = 0;
            q->parametersChanged = 0;
            q->resultsKept = 0;
            q->firstFrames = 0;
            resetQueryState(q);
        }

        void destroyQuery(CameraQuery *q)
        {
            clearQueryCameras(q);
            if (void *const occluders = q->occluders)
                destroyOccluderState(occluders);
            if (void *const coverage = q->coverage)
                destroyCoverageBuffer(coverage);
            if (QueryList *const list = q->list)
            {
                destroyList(list);
                release(list);
            }
            if (void **const holder = q->holder)
            {
                if (*holder)
                    release(*holder);
                *holder = nullptr;
                release(holder);
            }
            destroyQueryBlock(&q->block);
            release(q->regions.items);
            releaseElements(q->regions.spans.data);
            release(q->objects.items);
            releaseElements(q->objects.spans.data);
            release(q->masks.items);
            releaseElements(q->masks.spans.data);
            releaseElements(q->path.data);
            releaseElements(q->stack.data);
            releaseElements(q->portals.nodes.data);
            releaseElements(q->cameras.nodes.data);
        }

        void setMinimumCoverage(CameraQuery *q, float a, float b, float c)
        {
            q->usesThreshold = 0;
            q->usesMinimumSize = 0;
            q->minimumCoverage[0] = a;
            q->minimumCoverage[1] = b;
            q->minimumCoverage[2] = c;
            if (void *const coverage = q->coverage)
            {
                const X87::Rounder r;
                const float scaled = static_cast<float>(r(static_cast<double>(c) * 64.0));
                setCoverageThreshold(coverage, static_cast<u32>(truncateBits(scaled)));
            }
            q->usesMinimumSize = ((a < 0.0f || a > 0.0f) && (b < 0.0f || b > 0.0f)) ? 1 : 0;
            q->usesThreshold = (c < 1.0f || c != c) ? 1 : 0;
        }

        // true when nothing changed
        bool setQueryParameters(CameraQuery *q, i32 width, i32 height, u32 flags, float aspectX, float aspectY)
        {
            setMinimumCoverage(q, q->minimumCoverage[0], q->minimumCoverage[1], q->minimumCoverage[2]);
            u32 f = flags;
            if (flags & 2)
                f = flags | 1;
            bool same = false;
            bool keepBuffers = false;
            if (q->width == width && q->height == height)
            {
                same = true;
                if (q->aspectX == aspectX && q->aspectY == aspectY)
                {
                    if (q->flags == f)
                        return true;
                    if (((q->flags ^ f) & 2) == 0)
                        keepBuffers = true;
                }
            }
            q->flags = f;
            q->width = width;
            q->height = height;
            q->aspectX = aspectX;
            q->aspectY = aspectY;
            if (!keepBuffers)
            {
                if (void *const occluders = q->occluders)
                    destroyOccluderState(occluders);
                if (void *const coverage = q->coverage)
                    destroyCoverageBuffer(coverage);
                q->occluders = nullptr;
                q->coverage = nullptr;
                if ((q->flags & 2) && width > 0 && height > 0)
                {
                    q->coverage = createCoverageBuffer(q->width, q->height, q->aspectX, q->aspectY);
                    q->occluders = createOccluderState(q->coverage);
                }
            }
            q->parametersChanged = 1;
            return same;
        }

        // ---- the camera ----------------------------------------------------------------------------------------------------------------------------------------------

        void updateJittered(ImpCamera *self)
        {
            self->jittered = self->projection;
            const i32 width = static_cast<i32>(self->query->width);
            const i32 height = static_cast<i32>(self->query->height);
            if (width == 0 || height == 0)
                return;
            const X87::Rounder q;
            const double dx = q(q(static_cast<double>(self->pixelCenter[0]) + self->pixelCenter[0]) / static_cast<double>(width));
            const float dy = static_cast<float>(q(q(static_cast<double>(self->pixelCenter[1]) + self->pixelCenter[1]) / static_cast<double>(height)));
            float *const j = self->jittered.m;
            for (int c = 0; c < 4; ++c)
            {
                j[c] = static_cast<float>(q(j[c] - q(dx * j[12 + c])));
                j[4 + c] = static_cast<float>(q(j[4 + c] - q(static_cast<double>(dy) * j[12 + c])));
            }
        }

        void updateCombined(ImpCamera *self)
        {
            float *const m = self->combined.m;
            std::memcpy(m, self->cellToCamera.m, sizeof(self->cellToCamera.m));
            m[12] = 0.0f;
            m[13] = 0.0f;
            m[14] = 0.0f;
            m[15] = 1.0f;
            const float *const p = self->projection.m;
            const X87::Rounder q;
            for (int c = 0; c < 4; ++c)
            {
                const double a = m[c], b = m[4 + c], cc = m[8 + c], d = m[12 + c];
                m[c] = static_cast<float>(q(q(q(q(a * p[0]) + q(b * p[1])) + q(d * p[3])) + q(cc * p[2])));
                m[4 + c] = static_cast<float>(q(q(q(q(b * p[5]) + q(d * p[7])) + q(cc * p[6])) + q(a * p[4])));
                m[8 + c] = static_cast<float>(q(q(q(q(a * p[8]) + q(b * p[9])) + q(d * p[11])) + q(cc * p[10])));
                m[12 + c] = static_cast<float>(q(q(q(q(a * p[12]) + q(b * p[13])) + q(d * p[15])) + q(cc * p[14])));
            }
            flushTiny(m, 16);
            inverseOf4x4(self->inverseCombined, self->combined);
            flushTiny(self->inverseCombined.m, 16);
        }

        void applyFrustum(ImpCamera *self, const u32 frustum[7])
        {
            float *const f = self->adjusted;
            std::memcpy(f, frustum, sizeof(self->adjusted));
            const X87::Rounder q;
            const bool orthographic = (self->flags & 0x10) != 0;
            const i32 width = static_cast<i32>(self->query->width);
            if (width > 0)
            {
                const i32 height = static_cast<i32>(self->query->height);
                if (height > 0)
                {
                    const double inverseWidth = q(1.0 / static_cast<double>(width));
                    const float inverseHeight = static_cast<float>(q(1.0 / static_cast<double>(height)));
                    double dy;
                    if (orthographic)
                    {
                        const double dx = q(inverseWidth * self->pixelCenter[0]);
                        f[0] = static_cast<float>(q(dx + f[0]));
                        f[1] = static_cast<float>(q(dx + f[1]));
                        dy = q(static_cast<double>(inverseHeight) * self->pixelCenter[1]);
                    }
                    else
                    {
                        const double dx = q(q(static_cast<double>(self->pixelCenter[0]) * f[4]) * inverseWidth);
                        f[0] = static_cast<float>(q(dx + f[0]));
                        f[1] = static_cast<float>(q(dx + f[1]));
                        dy = q(q(static_cast<double>(self->pixelCenter[1]) * f[4]) * inverseHeight);
                    }
                    f[2] = static_cast<float>(q(dy + f[2]));
                    f[3] = static_cast<float>(q(dy + f[3]));
                }
            }
            const double a = q(1.0 / q(static_cast<double>(f[1]) - f[0]));
            const float b = static_cast<float>(q(1.0 / q(static_cast<double>(f[2]) - f[3])));
            const float c = static_cast<float>(q(1.0 / q(static_cast<double>(f[5]) - f[4])));
            const float near2 = static_cast<float>(q(static_cast<double>(f[4]) + f[4]));
            float *const p = self->projection.m;
            if (orthographic)
            {
                p[0] = static_cast<float>(q(a + a));
                p[1] = 0.0f;
                p[2] = 0.0f;
                p[3] = static_cast<float>(-q(q(static_cast<double>(f[1]) + f[0]) * a));
                p[4] = 0.0f;
                p[5] = static_cast<float>(q(static_cast<double>(b) + b));
                p[6] = 0.0f;
                p[7] = static_cast<float>(-q(q(static_cast<double>(f[2]) + f[3]) * b));
                p[8] = 0.0f;
                p[9] = 0.0f;
                p[10] = static_cast<float>(q(static_cast<double>(c) + c));
                p[11] = static_cast<float>(-q(q(static_cast<double>(f[4]) + f[5]) * c));
                p[12] = 0.0f;
                p[13] = 0.0f;
                p[14] = 0.0f;
                p[15] = 1.0f;
            }
            else
            {
                p[0] = static_cast<float>(q(near2 * a));
                p[1] = 0.0f;
                p[2] = static_cast<float>(-q(q(static_cast<double>(f[1]) + f[0]) * a));
                p[3] = 0.0f;
                p[4] = 0.0f;
                p[5] = static_cast<float>(q(static_cast<double>(near2) * b));
                p[6] = static_cast<float>(-q(q(static_cast<double>(f[2]) + f[3]) * b));
                p[7] = 0.0f;
                p[8] = 0.0f;
                p[9] = 0.0f;
                p[10] = static_cast<float>(q(q(static_cast<double>(f[4]) + f[5]) * c));
                p[11] = static_cast<float>(-q(q(static_cast<double>(near2) * f[5]) * c));
                p[12] = 0.0f;
                p[13] = 0.0f;
                p[14] = 1.0f;
                p[15] = 0.0f;
            }
            // the clip planes: the extent of the frustum box (below or unordered picks the first)
            const float xMin = (f[0] < f[1] || f[0] != f[0] || f[1] != f[1]) ? f[0] : f[1];
            const float xMax = (f[0] < f[1] || f[0] != f[0] || f[1] != f[1]) ? f[1] : f[0];
            const float yMin = (f[3] < f[2] || f[3] != f[3] || f[2] != f[2]) ? f[3] : f[2];
            const float yMax = (f[3] < f[2] || f[3] != f[3] || f[2] != f[2]) ? f[2] : f[3];
            const float zMin = (f[4] < f[5] || f[4] != f[4] || f[5] != f[5]) ? f[4] : f[5];
            const float zMax = (f[4] < f[5] || f[4] != f[4] || f[5] != f[5]) ? f[5] : f[4];
            float(*const plane)[4] = self->planes;
            plane[0][0] = 0.0f;
            plane[0][1] = 0.0f;
            plane[0][2] = 1.0f;
            plane[0][3] = 0.0f;
            plane[1][0] = 0.0f;
            plane[1][1] = 0.0f;
            plane[1][2] = 1.0f;
            plane[1][3] = -zMin;
            plane[2][0] = 0.0f;
            plane[2][1] = 0.0f;
            plane[2][2] = -1.0f;
            plane[2][3] = zMax;
            if (orthographic)
            {
                plane[3][0] = 1.0f;
                plane[3][1] = 0.0f;
                plane[3][2] = 0.0f;
                plane[3][3] = -xMin;
                plane[4][0] = -1.0f;
                plane[4][1] = 0.0f;
                plane[4][2] = 0.0f;
                plane[4][3] = xMax;
                plane[5][0] = 0.0f;
                plane[5][1] = -1.0f;
                plane[5][2] = 0.0f;
                plane[5][3] = yMax;
                plane[6][0] = 0.0f;
                plane[6][1] = 1.0f;
                plane[6][2] = 0.0f;
                plane[6][3] = -yMin;
            }
            else
            {
                plane[3][0] = zMin;
                plane[3][1] = 0.0f;
                plane[3][2] = -xMin;
                plane[3][3] = 0.0f;
                plane[4][0] = -zMin;
                plane[4][1] = 0.0f;
                plane[4][2] = xMax;
                plane[4][3] = 0.0f;
                plane[5][0] = 0.0f;
                plane[5][1] = -zMin;
                plane[5][2] = yMax;
                plane[5][3] = 0.0f;
                plane[6][0] = 0.0f;
                plane[6][1] = zMin;
                plane[6][2] = -yMin;
                plane[6][3] = 0.0f;
            }
            updateCombined(self);
            updateJittered(self);
        }

        void destroyCamera(ImpCamera *self)
        {
            self->vtable = &kImpCameraVtable;
            if (self->flags & 2)
            {
                cameraSetCell(self, nullptr);
                CameraQuery *const query = self->query;
                if (query)
                {
                    destroyQuery(query);
                    release(query);
                }
                self->query = nullptr;
            }
            --g_counts.cameras;
            if (self->next)
                self->next->previous = self->previous;
            if (self->previous)
                self->previous->next = self->next;
            else
                g_cameras = self->next;
            --g_counts.cameraIds;
        }

        void cameraDeletingDestructor(ImpCamera *self, u32 flags)
        {
            destroyCamera(self);
            if (flags & 1)
                std::free(self);
        }
    }

    void constructCamera(ImpCamera *self)
    {
        std::memset(self->frustum, 0, sizeof(self->frustum));       // Frustum::Frustum
        std::memset(self->viewport, 0, sizeof(self->viewport));
        self->previous = nullptr;
        self->next = nullptr;
        std::memset(self->adjusted, 0, sizeof(self->adjusted));     // Frustum::Frustum
        std::memset(self->viewportPixels, 0, sizeof(self->viewportPixels));
        std::memset(self->planes, 0, sizeof(self->planes));
        std::memset(self->f0e4, 0, sizeof(self->f0e4));
        self->pixelCenter[0] = 0.5f;
        self->pixelCenter[1] = 0.5f;
        self->planeCount = 0;
        static const Matrix3x4 identity3 = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0}};
        static const Matrix4x4f identity4 = {{1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0, 1.0f}};
        self->cameraToCell = identity3;
        self->cellToCamera = identity3;
        self->combined = identity4;
        self->inverseCombined = identity4;
        self->projection = identity4;
        self->jittered = identity4;
        self->id = ++g_cameraCounter;
        self->objectStamp = 0;
        self->cell = nullptr;
        self->self = nullptr;
        ++g_counts.cameraIds;
        self->handle = nullptr;
        CameraQuery *query = static_cast<CameraQuery *>(allocate(originalSize<CameraQuery>()));
        if (query)
            constructQuery(query);
        self->query = query;
        self->flags = static_cast<u8>((self->flags & 0xe2) | 2);
        self->vtable = &kImpCameraVtable;
        ++g_counts.cameras;
        if (g_cameras)
            g_cameras->previous = self;
        self->next = g_cameras;
        g_cameras = self;
        self->self = self;
        updateJittered(self);
    }

    ImpCamera *cameraOf(PublicObject *handle) { return *reinterpret_cast<ImpCamera **>(reinterpret_cast<u8 *>(handle) + sizeof(PublicObject)); }

    void attachCameraHandle(ImpCamera *self, PublicObject *handle) { self->handle = handle; }

    void destroyCameraImplementation(ImpCamera *self) { self->vtable->deletingDestructor(self, 0); }

    void cameraSetCell(ImpCamera *self, PublicObject *cell)
    {
        PublicObject *const old = self->cell;
        if (cell == old)
            return;
        self->cell = cell;
        if (old)
            implementationOf<ImpCell>(old)->cameras.remove(reinterpret_cast<uptr>(self->handle));
        if (self->cell)
            implementationOf<ImpCell>(self->cell)->cameras.insert(reinterpret_cast<uptr>(self->handle));
    }

    // the stores of Camera::setPixelCenter
    void cameraSetPixelCenter(ImpCamera *self, float x, float y)
    {
        self->pixelCenter[0] = x;
        self->pixelCenter[1] = y;
        updateJittered(self);
    }

    void cameraSetParameters(ImpCamera *self, i32 width, i32 height, u32 flags, float aspectX, float aspectY)
    {
        if (setQueryParameters(self->query, width, height, flags, aspectX, aspectY))
            return;
        const i32 w = static_cast<i32>(self->query->width);
        const i32 h = static_cast<i32>(self->query->height);
        self->viewportPixels[0] = 0.0f;
        self->viewportPixels[2] = 0.0f;
        self->viewportPixels[1] = static_cast<float>(w);
        self->viewportPixels[3] = static_cast<float>(h);
        std::memcpy(self->viewport, self->viewportPixels, sizeof(self->viewport));
        self->flags |= 4;
    }

    void cameraSetFrustum(ImpCamera *self, const u32 frustum[7], bool type)
    {
        std::memcpy(self->frustum, frustum, sizeof(self->frustum));
        self->flags = static_cast<u8>(((type ? 1u : 0u) << 4) | (self->flags & 0xef));
        applyFrustum(self, self->frustum);
    }

    namespace
    {
        // a pixel position to the normalised device range of the current viewport (x: -1 .. 1, y: 1 .. -1)
        void toDevice(const ImpCamera *self, float p[2])
        {
            const X87::Rounder r;
            const float *const v = self->viewportPixels;
            const X87::Ext x = ((r.e(p[0]) - v[0]) / (r.e(v[1]) - v[0])) - 0.5;
            p[0] = (x + x).toFloat();
            p[1] = ((((r.e(p[1]) - v[2]) / (r.e(v[3]) - v[2])) - 0.5) * -2.0).toFloat();
        }

        // the viewport `v` rounded out to whole pixels and clipped to the pixel viewport; the frustum of that part of the screen
        bool clippedFrustum(ImpCamera *self, float out[7], const float v[4])
        {
            float p[4];
            std::memcpy(p, self->viewportPixels, sizeof(p));
            const float c3 = static_cast<float>(ceilingOfFloat(&v[3]));
            const float f2 = static_cast<float>(floorOfFloat(&v[2]));
            const float c1 = static_cast<float>(ceilingOfFloat(&v[1]));
            const float f0 = static_cast<float>(floorOfFloat(&v[0]));
            if (belowEqualOrUnordered(p[0], f0))
                p[0] = f0;
            p[1] = belowOrUnordered(p[1], c1) ? p[1] : c1;
            if (belowEqualOrUnordered(p[1], p[0]))
                return false;
            p[2] = belowEqualOrUnordered(p[2], f2) ? f2 : p[2];
            p[3] = belowOrUnordered(p[3], c3) ? p[3] : c3;
            if (belowEqualOrUnordered(p[3], p[2]))
                return false;
            float a[2] = {p[0], p[2]};
            float b[2] = {p[1], p[3]};
            toDevice(self, a);
            toDevice(self, b);
            std::memcpy(self->viewportPixels, p, sizeof(p));
            const X87::Rounder r;
            const float *const f = self->adjusted;
            const X87::Ext halfWidth = (r.e(f[1]) - f[0]) * 0.5;
            const float halfHeight = ((r.e(f[2]) - f[3]) * 0.5).toFloat();
            const X87::Ext centreX = (r.e(f[1]) + f[0]) * 0.5;
            out[4] = f[4];
            out[5] = f[5];
            const float centreY = ((r.e(f[3]) + f[2]) * 0.5).toFloat();
            out[0] = ((r.e(a[0]) * halfWidth) + centreX).toFloat();
            out[2] = ((r.e(a[1]) * halfHeight) + centreY).toFloat();
            out[1] = ((r.e(b[0]) * halfWidth) + centreX).toFloat();
            out[3] = ((r.e(b[1]) * halfHeight) + centreY).toFloat();
            return true;
        }
    }

    // the camera made ready for a query (its application frustum and viewport clipped to the pixel grid); false when nothing is left
    bool cameraPrepare(ImpCamera *self)
    {
        self->flags &= 0xfb;
        CameraQuery *const q = self->query;
        std::memcpy(self->adjusted, self->frustum, sizeof(self->adjusted));
        const i32 w = q->width;
        const i32 h = q->height;
        self->viewportPixels[0] = 0.0f;
        self->viewportPixels[2] = 0.0f;
        self->viewportPixels[1] = static_cast<float>(w);
        self->viewportPixels[3] = static_cast<float>(h);
        float v[4];
        std::memcpy(v, self->viewport, sizeof(v));
        const float *const p = self->viewportPixels;
        if (belowEqualOrUnordered(v[0], p[0]))
            v[0] = p[0];
        v[1] = belowOrUnordered(v[1], p[1]) ? v[1] : p[1];
        if (belowEqualOrUnordered(v[1], v[0]))
            return false;
        v[2] = belowEqualOrUnordered(v[2], p[2]) ? p[2] : v[2];
        v[3] = belowOrUnordered(v[3], p[3]) ? v[3] : p[3];
        if (belowEqualOrUnordered(v[3], v[2]))
            return false;
        const bool changed = !(equalOrUnordered(v[0], p[0]) && equalOrUnordered(v[1], p[1]) && equalOrUnordered(v[2], p[2]) && equalOrUnordered(v[3], p[3]));
        self->flags = static_cast<u8>(((changed ? 1u : 0u) << 3) | (self->flags & 0xf7));
        float frustum[7] = {0, 0, 0, 0, 0, 0, 0};       // Frustum::Frustum
        if (!clippedFrustum(self, frustum, v))
            return false;
        u32 bits[7];
        std::memcpy(bits, frustum, sizeof(bits));
        applyFrustum(self, bits);
        return true;
    }

    // the query list's reset; also
    void resetQueryList(QueryList *list) { resetList(list); }

    // a camera for a portal, made from the current one: its frusta, viewports, pixel centre, plane count, matrices, cell, handle and
    // query copied (the query not owned), an id 13 higher, the planes zeroed and then copied; into the list of every camera
    ImpCamera *copyCamera(ImpCamera *self, const ImpCamera *from)
    {
        std::memcpy(self->frustum, from->frustum, sizeof(self->frustum));
        std::memcpy(self->viewport, from->viewport, sizeof(self->viewport));
        self->previous = nullptr;
        self->next = nullptr;
        std::memcpy(self->adjusted, from->adjusted, sizeof(self->adjusted));
        std::memcpy(self->viewportPixels, from->viewportPixels, sizeof(self->viewportPixels));
        std::memset(self->planes, 0, sizeof(self->planes));
        std::memset(self->f0e4, 0, sizeof(self->f0e4));
        self->pixelCenter[0] = from->pixelCenter[0];
        self->pixelCenter[1] = from->pixelCenter[1];
        self->planeCount = from->planeCount;
        self->cameraToCell = from->cameraToCell;
        self->cellToCamera = from->cellToCamera;
        self->combined = from->combined;
        self->inverseCombined = from->inverseCombined;
        self->projection = from->projection;
        self->jittered = from->jittered;
        self->id = from->id + 13;
        self->objectStamp = from->objectStamp;
        self->cell = from->cell;
        self->self = nullptr;
        ++g_counts.cameraIds;
        self->handle = from->handle;
        self->query = from->query;
        // bit 0 from the source, bit 1 (owns the query) clear, bits 2, 3, 4 from the source, bits 5 .. 7 as the memory had them
        u8 f = static_cast<u8>((self->flags & 0xfc) ^ (from->flags & 1));
        f = static_cast<u8>(((f ^ from->flags) & 4) ^ f);
        f = static_cast<u8>(((f ^ from->flags) & 8) ^ f);
        f = static_cast<u8>(((f ^ from->flags) & 0x10) ^ f);
        self->flags = f;
        self->vtable = &kImpCameraVtable;
        ++g_counts.cameras;
        if (g_cameras)
            g_cameras->previous = self;
        self->next = g_cameras;
        g_cameras = self;
        std::memcpy(self->planes, from->planes, sizeof(self->planes));
        std::memcpy(self->f0e4, from->f0e4, sizeof(self->f0e4));
        self->self = self;
        return self;
    }

    // the frustum of a pixel rectangle on the camera: false when nothing is left
    bool cameraLookThrough(ImpCamera *self, const float rect[4])
    {
        float frustum[7] = {0, 0, 0, 0, 0, 0, 0};
        if (!clippedFrustum(self, frustum, rect))
            return false;
        u32 bits[7];
        std::memcpy(bits, frustum, sizeof(bits));
        applyFrustum(self, bits);
        return true;
    }

    // the list's tree one step on (depth first); the table recounted for the path from the new node up to the root (each (portal
    // other) pair the times it occurs, the root marker's records left out) and the path's cells listed {cell, flag}
    void listAdvance(QueryList *l)
    {
        l->tree.advance();
        const i32 current = l->tree.current;
        QueryTable *const t = l->table;
        clearTable(t);
        l->pathCount = 0;
        if (current < 0)
        {
            l->tree.current = current;
            return;
        }
        void *const root = rootPortal();
        for (i32 node = current; node >= 0; node = l->tree.nodes.data[node].parent)
        {
            l->tree.current = node;
            const CellRecord &record = l->records.data[static_cast<u32>(reinterpret_cast<uptr>(l->tree.nodes.data[node].value))];
            if (record.portal != root)
            {
                const u32 h = queryHash(record.portal, record.other) & static_cast<u32>(t->capacity - 1);
                i32 previous = -1;
                i32 k = t->buckets[h];
                while (k != -1 && !(t->entries[k].portal == record.portal && t->entries[k].other == record.other))
                {
                    previous = k;
                    k = t->entries[k].next;
                }
                i32 count = 1;
                if (k != -1)
                {
                    // the pair once more: its entry out of the table, back in with the count + 1
                    count = t->entries[k].count + 1;
                    if (previous == -1)
                        t->buckets[h] = t->entries[k].next;
                    else
                        t->entries[previous].next = t->entries[k].next;
                    t->entries[k].next = t->freeHead;
                    t->freeHead = k;
                }
                tableInsert(t, record, count);
            }
            const u32 at = l->pathCount;
            if (l->pathCapacity <= at)
            {
                const u32 grown = l->pathCapacity + at + 8;
                if (grown != l->pathCapacity)
                {
                    PathCell *fresh = nullptr;
                    if (grown != 0)
                    {
                        fresh = allocateElements<PathCell>(grown);
                        if (l->path)
                        {
                            const u32 keep = l->pathCapacity < grown ? l->pathCapacity : grown;
                            for (u32 i = 0; i < keep; ++i)
                                fresh[i] = l->path[i];
                        }
                    }
                    releaseElements(l->path);
                    l->path = fresh;
                    l->pathCapacity = grown;
                }
            }
            l->path[at].cell = record.cell;
            l->path[at].flag = record.flag;
            ++l->pathCount;
        }
        l->tree.current = current;
    }

    // may the pair (portal, other) be passed once more?  (the list's depth 0: never; else while it occurs fewer times than the depth)
    bool listAllowsPair(const QueryList *l, const void *portal, const void *other)
    {
        const i32 depth = l->maxDepth;
        if (depth == 0)
            return false;
        const QueryTable *const t = l->table;
        const u32 h = queryHash(portal, other) & static_cast<u32>(t->capacity - 1);
        for (i32 k = t->buckets[h]; k != -1; k = t->entries[k].next)
            if (t->entries[k].portal == portal && t->entries[k].other == other)
                return t->entries[k].count < depth;
        return true;
    }

    // With flags bit 0: is the cell not on the path yet?  (the walk stops at the first path cell without bit 0 of its flag)
    bool listAllowsCell(const QueryList *l, const void *cell, u8 flags)
    {
        if (!(flags & 1))
            return true;
        for (u32 i = 0; static_cast<i32>(i) < static_cast<i32>(l->pathCount); ++i)
        {
            if (!(l->path[i].flag & 1))
                return true;
            if (l->path[i].cell == cell)
                return false;
        }
        return true;
    }

    // the body of Camera::setObjectMinimumCoverage
    void cameraSetObjectMinimumCoverage(ImpCamera *self, float a, float b, float c) { setMinimumCoverage(self->query, a, b, c); }

    void cameraSetMatrix(ImpCamera *self, const Matrix3x4 &m)
    {
        self->cameraToCell = m;
        flushTiny(self->cameraToCell.m, 12);
        inverse3x4(self->cellToCamera, self->cameraToCell);
        flushTiny(self->cellToCamera.m, 12);
        updateCombined(self);
    }
}
