// dpvs.dll: the visibility query's driver (Camera::resolveVisibility and what it runs per camera)
// DpvsQuery.cpp
//
#include "DpvsQuery.h"
#include "DpvsOcclusion.h"

#include "DpvsDatabase.h"
#include "DpvsLibrary.h"
#include "DpvsMath.h"
#include "DpvsVisibility.h"

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace dpvs
{
    QueryView g_view = {};
    DPVS::Commander *g_commander = nullptr;
    ImpCamera *g_currentCamera = nullptr;
    float g_portalWeight = 1.0f;
    i32 g_frameNumber = 0;
    u8 g_queryRunning = 0;
    u8 g_firstFrames = 0;
    u32 g_debugFlags = 0;
    u32 g_debugBuffers = 0;
    u8 g_meshCacheBusy = 0;

    u32 g_statisticsArea[0x7c] = {};           // the counters the query increments; nothing reads them
    i32 g_statisticsDepth = 0;
    namespace
    {
        u32 g_savedStatistics[0x7c];
        Statistics g_savedStats;
    }
    void saveStatistics()
    {
        std::memcpy(g_savedStatistics, g_statisticsArea, sizeof(g_savedStatistics));
        g_savedStats = g_stats;
    }
    void restoreStatistics()
    {
        std::memcpy(g_statisticsArea, g_savedStatistics, sizeof(g_savedStatistics));
        g_stats = g_savedStats;
    }

    namespace
    {
        // the frame stamps of every object cleared
        void resetObjectStamps();
        void resetNothing() {}

        // the root marker of the portal tree: a static of the original (only its address is used); registered so that a pointer to it normalises
        struct RootMarker
        {
            u8 bytes[0x40];
        } g_rootMarker;
        struct RootRegistration
        {
            RootRegistration()
            {
                registerOriginalRange(&g_rootMarker, sizeof(g_rootMarker), 0x61a45da0, "the root marker of the portal tree");
                registerOriginalRange(&g_view, sizeof(g_view), 0x61a42c64, "the view of the query");
            }
        } s_rootRegistration;

        double realTimeStampCounter()
        {
#if defined(_MSC_VER)
            // fild qword (the high half, as a 64-bit integer) * 2^32 + fild qword (the low half), the sum rounded to the precision control
            const unsigned long long t = __rdtsc();
            const X87::Rounder q;
            const X87::Ext high = q.e(static_cast<double>(static_cast<u32>(t >> 32))) * 4294967296.0;
            return (high + static_cast<double>(static_cast<u32>(t))).v;
#else
            return 0.0;
#endif
        }
        double (*g_timeStampCounter)() = &realTimeStampCounter;
    }

    FrameCounter g_objectFrame = {&resetObjectStamps, 1};
    FrameCounter g_queryFrame = {&resetNothing, 1};

    void *rootPortal() { return &g_rootMarker; }

    double timeStampCounter() { return g_timeStampCounter(); }
    void setTimeStampCounter(double (*counter)()) { g_timeStampCounter = counter ? counter : &realTimeStampCounter; }

    u32 FrameCounter::next()
    {
        u32 v = count;
        if (v == 0xffffffffu)
        {
            reset();
            v = 0;
        }
        count = v + 1;
        return count;
    }

    ImpCommanderHeader *activeCommander() { return g_commander ? commanderImplementation(g_commander) : nullptr; }

    void sendCommand(ImpCommanderHeader *c, int command) { c->commander->command(command); }

    // ---- the trees ------------------------------------------------------------------------------------------------------------------------------------------------------
    i32 Tree::advance()
    {
        TreeNode *const n = nodes.data;
        const i32 child = n[current].firstChild;
        if (child != -1 && n[child].value)
        {
            current = child;
            return 1;
        }
        i32 delta = 0;
        for (;;)
        {
            const i32 next = current + 1;
            if (n[next].value)
            {
                current = next;
                return delta;
            }
            const i32 parent = n[current].parent;
            --delta;
            current = parent;
            if (parent <= 0)
                break;
        }
        current = count;
        return delta;
    }

    void Tree::push(void *value)
    {
        const u32 at = static_cast<u32>(current);
        reserveIndex(nodes, at);
        if (nodes.data[at].firstChild == -1 && value)
            nodes.data[at].firstChild = count;
        const u32 slot = static_cast<u32>(count);
        reserveIndex(nodes, slot);
        TreeNode &n = nodes.data[slot];
        n.firstChild = -1;
        n.parent = count == current ? -1 : current;
        n.value = value;
        const u32 end = static_cast<u32>(++count);
        reserveIndex(nodes, end);
        nodes.data[end] = {-1, -1, nullptr};
    }

    void Tree::reset()
    {
        current = 0;
        count = 0;
        if (nodes.capacity == 0)
            ensureEight(nodes);
        nodes.data[0] = {-1, -1, nullptr};
    }

    void SpanList::openLevel()
    {
        const u32 at = static_cast<u32>(++level);
        reserveIndex(spans, at);
        spans.data[at].start = itemCount;
        spans.data[at].count = 0;
    }

    namespace
    {
        void resetObjectStamps()
        {
            for (ImpObject *o = firstObject(); o; o = o->globalNext)
            {
                o->occlusionWords[3] = 0;      // +0x84: objectFrame (DpvsOcclusion.h)
                o->occlusionWords[4] = 0;      // +0x88: objectLastFrame
                o->hiddenStamp = 0;
                o->dirtyTime = 0.0f;           // +0xbc
            }
        }

        // the view of the current camera
        void viewEnd(QueryView *v)
        {
            v->query = nullptr;
            v->camera = nullptr;
            v->object = nullptr;
            v->flags &= 0x80000000u;
        }

        void viewBegin(QueryView *v, CameraQuery *q)
        {
            const u32 kept = v->flags & 0x80000000u;
            v->flags = kept;
            v->query = q;
            v->f14 = 0;
            v->camera = nullptr;
            v->cameraBit = 0;
            v->orthographic = 0;
            std::memcpy(&v->coverage[0], &q->minimumCoverage[0], 4);
            std::memcpy(&v->coverage[1], &q->minimumCoverage[1], 4);
            if (q->flags & 1)
                v->flags = kept | 0x800;
            if (q->flags & 2)
                v->flags |= 0x400;
            if (q->usesThreshold)
                v->flags |= 0x1000;
            if (q->usesMinimumSize)
                v->flags |= 0x2000;
            v->flags |= 1;
        }

        void viewSetPlane(QueryView *v, i32 index, const float plane[4]) { std::memcpy(v->planes[index], plane, 16); }

        void viewSetCamera(QueryView *v, ImpCamera *camera)
        {
            v->camera = camera;
            std::memcpy(v->combined, camera->combined.m, sizeof(v->combined));
            std::memcpy(v->inverseCombined, camera->inverseCombined.m, sizeof(v->inverseCombined));
            v->position[0] = camera->cameraToCell.m[3];
            v->position[1] = camera->cameraToCell.m[7];
            v->position[2] = camera->cameraToCell.m[11];
            v->direction[0] = camera->cameraToCell.m[2];
            v->direction[1] = camera->cameraToCell.m[6];
            v->direction[2] = camera->cameraToCell.m[10];
            std::memcpy(v->viewport, camera->viewportPixels, sizeof(v->viewport));
            v->orthographic = static_cast<u8>((camera->flags >> 4) & 1);
            v->planeMask = (1u << (camera->planeCount & 0x1f)) - 1u;
            transformPlanes(v->planes, camera->planes, camera->cameraToCell, 7);
            u32 bit;
            if ((v->query->flags & 8) == 0)
                bit = static_cast<u32>(camera->id) % 25u;
            else
                bit = static_cast<u32>(camera->id) % 7u + 25u;
            v->cameraBit = 1u << (bit & 0x1f);
            v->flags |= 2;
        }

        // ---- the debug lines (commands 0x61 / 0x62; only with the library's debug flags, which the client never sets) ---------------------------------------------------
        void debugLine2d(u32 mask, const float a[2], const float b[2], const float color[4])
        {
            if (!g_commander)
                return;
            ImpCommanderHeader *const c = commanderImplementation(g_commander);
            c->line2d[0][0] = a[0];
            c->line2d[0][1] = a[1];
            c->line2d[1][0] = b[0];
            c->line2d[1][1] = b[1];
            std::memcpy(c->color, color, 16);
            c->debugMask = mask;
            g_commander->command(0x61);
        }
        void debugLine3d(u32 mask, const float a[3], const float b[3], const float color[4])
        {
            if (!g_commander)
                return;
            ImpCommanderHeader *const c = commanderImplementation(g_commander);
            std::memcpy(c->line3d[0], a, 12);
            std::memcpy(c->line3d[1], b, 12);
            std::memcpy(c->color, color, 16);
            c->debugMask = mask;
            g_commander->command(0x62);
        }

        // ---- the query list (+0x1a0) ------------------------------------------------------------------------------------------------------------------------------------
        void listSetDepth(QueryList *l, i32 depth) { l->maxDepth = depth; }

        // a record {cell, portal, other, flag} and a node for it in the list's tree
        void listPush(QueryList *l, void *portal, void *other, void *cell, u32 flag)
        {
            const u32 at = static_cast<u32>(l->recordCount);
            const u32 capacity = l->records.capacity;
            if (capacity <= at)
            {
                const u32 grown = capacity + 8 + at;
                if (grown != capacity)
                {
                    CellRecord *fresh = nullptr;
                    if (grown != 0)
                    {
                        u32 *const block = static_cast<u32 *>(allocate(grown * originalSize<CellRecord>() + 0x10));   // x86: (grown + 1) * 0x10
                        block[0] = grown;
                        fresh = reinterpret_cast<CellRecord *>(block + 4);
                        for (u32 i = 0; static_cast<i32>(i) < static_cast<i32>(grown); ++i)
                            fresh[i] = {nullptr, nullptr, nullptr, 0};
                        if (l->records.data)
                        {
                            const u32 keep = grown <= l->records.capacity ? grown : l->records.capacity;
                            for (u32 i = 0; i < keep; ++i)
                                fresh[i] = l->records.data[i];
                        }
                    }
                    releaseElements(l->records.data);
                    l->records.data = fresh;
                    l->records.capacity = grown;
                }
            }
            l->records.data[at] = {cell, portal, other, flag};
            const i32 index = l->recordCount;
            l->tree.push(reinterpret_cast<void *>(static_cast<uptr>(static_cast<u32>(index))));
            ++l->recordCount;
        }

        // the end of a level of the list's tree (a node without a record)
        void listPushEnd(QueryList *l) { l->tree.push(nullptr); }

        // ---- the trees of the query ----------------------------------------------------------------------------------------------------------------------------------
        void pushCamera(CameraQuery *q, ImpCamera *camera, void *portal)
        {
            q->cameras.push(camera);
            q->portals.push(portal);
        }
        void pushCell(CameraQuery *q, ImpCell *cell, void *portal, void *other, u32 flag) { listPush(q->list, portal, other, cell, flag); }
        void pushEnd(CameraQuery *q)
        {
            pushCamera(q, nullptr, nullptr);
            listPushEnd(q->list);
        }

        // the flags of the current camera's portal: whether it has a cell behind it (+0xc8) and whether Object::set(5) is on (bit 11)
        void portalFlags(CameraQuery *q, u8 *hasCell, u8 *property5)
        {
            *hasCell = 0;
            *property5 = 0;
            if (q->portals.current > 0)
            {
                ImpObject *const portal = static_cast<ImpObject *>(q->portals.nodes.data[q->portals.current].value);
                if (portal != rootPortal())
                {
                    if (reinterpret_cast<ImpPhysicalPortal *>(portal)->fc8)
                        *hasCell = 1;
                    if ((portal->flags >> 11) & 1)
                        *property5 = 1;
                }
            }
        }

        // the product of the weights (+0xd4) of the portals from the current camera up to the root
        double portalWeight(CameraQuery *q)
        {
            const X87::Rounder r;
            const i32 start = q->portals.current;
            X87::Ext w = r.e(1.0);
            i32 i = start;
            if (i < 1)
                return w.v;
            do
            {
                q->portals.current = i;
                ImpObject *const portal = static_cast<ImpObject *>(q->portals.nodes.data[i].value);
                if (portal != rootPortal())
                    w = w * static_cast<double>(reinterpret_cast<ImpPhysicalPortal *>(portal)->weight);
                i = q->portals.nodes.data[q->portals.current].parent;
            } while (i > 0);
            q->portals.current = start;
            return w.v;
        }

        // ---- the camera through a portal ---------------------------------------------------------------------------------------------------------------------------
        // may the path go through this portal?  (its record's pair not passed the list's depth times yet, its target cell not on the path when
        // flags bit 0 asks, and with a quality the product of the portals' weights at least the quality)
        bool portalAcceptable(CameraQuery *q, void *portalKey, void *otherKey, ImpCell *target, u32 flags)
        {
            if (!listAllowsPair(q->list, portalKey, otherKey))
                return false;
            if (!listAllowsCell(q->list, target, static_cast<u8>(flags)))
                return false;
            if (equalOrUnordered(q->quality, 0.0))
                return true;
            const float weight = static_cast<ImpPhysicalPortal *>(portalKey)->weight;
            const X87::Rounder r;
            return !belowOrUnordered((r.e(portalWeight(q)) * weight).v, q->quality);
        }

        // the camera for the cell behind the portal g_view.object: the current camera moved into the target cell (slot 1 of the portal's table)
        // looking through the portal's rectangle; its id the current camera's xor the portal's, a new frame stamp; pushed with the cell's record.  False when
        // the portal cannot be passed or leaves nothing of the view
        bool portalCamera(CameraQuery *q, ImpCamera *camera, PublicObject *cell)
        {
            ImpCamera *const current = g_view.camera;
            ImpObject *const portal = g_view.object;
            u32 flags = (portal->flags & 0x3800000u) == 0x1800000u ? 1u : 0u;
            if (reinterpret_cast<ImpPhysicalPortal *>(portal)->fc8)
                flags |= 2;
            ImpCell *const target = implementationOf<ImpCell>(cell);
            void *portalKey = nullptr;
            void *otherKey = nullptr;
            Matrix3x4 m;
            if (!portal->vtable->cameraThrough)
            {
                unimplemented(0x61a2849b, "slot 1 of a portal's table other than the physical portal's");
                return false;
            }
            if (!portal->vtable->cameraThrough(portal, &portalKey, &otherKey, &m, target))
                return false;
            if (!portalAcceptable(q, portalKey, otherKey, target, flags))
                return false;
            cameraSetMatrix(camera, m);
            camera->cell = cell;
            float rect[4] = {0, 0, 0, 0};
            if (!objectScreenRect(portal, rect))
                return false;
            if (!cameraLookThrough(camera, rect))
                return false;
            camera->id = current->id ^ reinterpret_cast<ImpPhysicalPortal *>(portal)->id;
            camera->objectStamp = g_objectFrame.next();
            pushCamera(q, camera, portal);
            pushCell(q, implementationOf<ImpCell>(camera->cell), portalKey, otherKey, flags);
            return true;
        }
    }

    // a visible portal (g_view.object): a camera for the cell behind it when the query passes portals (Camera::setParameters flags 0x400 off) and
    // the cell has Cell::set(0); the camera is freed when it cannot be used
    void portalVisible(CameraQuery *q, u32)
    {
        if (q->flags & 0x400)
            return;
        ImpObject *const o = g_view.object;
        PublicObject *cell = nullptr;
        if ((o->flags & 0x3800000u) == 0x2000000u)
        {
            if (q->flags & 4)
                return;
            unimplemented(0x61a2777f, "the camera of a virtual portal (type 4; the client creates none)");
            return;
        }
        cell = reinterpret_cast<ImpPhysicalPortal *>(o)->targetCell;
        if (!cell || !cellTest(cell, 0))
            return;
        ImpCamera *camera = static_cast<ImpCamera *>(allocate(originalSize<ImpCamera>()));
        if (camera)
            camera = copyCamera(camera, q->camera);
        if (!portalCamera(q, camera, cell) && camera)
        {
            camera->vtable->deletingDestructor(camera, 0);
            release(camera);
        }
    }

    namespace
    {

        // the commands -
        // the viewer of the commands that follow
        void setViewer(CameraQuery *q, ImpCamera *camera)
        {
            g_currentCamera = camera;
            ImpCommanderHeader *const c = activeCommander();
            c->viewer = &camera->self;
            sendCommand(c, 0x20);
            if ((q->flags & 0x20) == 0 && (g_debugFlags & 0x40))
            {
                const float color[4] = {asFloat(kFloat0_6Bits), asFloat(kFloat0_6Bits), asFloat(kFloat0_6Bits), asFloat(kFloat0_4Bits)};
                const float *const v = camera->viewportPixels;   // x0, x1, y0, y1
                const float p00[2] = {v[0], v[2]}, p10[2] = {v[1], v[2]}, p11[2] = {v[1], v[3]}, p01[2] = {v[0], v[3]};
                debugLine2d(0x40, p00, p10, color);
                debugLine2d(0x40, p10, p11, color);
                debugLine2d(0x40, p11, p01, color);
                debugLine2d(0x40, p01, p00, color);
            }
        }

        void sendPortal(void *portal)
        {
            ImpCommanderHeader *const c = activeCommander();
            c->instanceObject = portal;
            sendCommand(c, 0x51);
            c->instanceObject = nullptr;
        }

        // leaving the camera of stack[index] (Object::set(9): command 0x13, Object::set(4): command 0x11 with its depth)
        void leaveCamera(CameraQuery *q, ImpCommanderHeader *c, i32 index)
        {
            ImpObject *portal = static_cast<ImpObject *>(q->stack.data[index].portal);
            const u32 f = portal->flags;
            if (!((f >> 14) & 1) && !((f >> 13) & 1))
                return;
            if ((f >> 14) & 1)
            {
                c->instanceObject = portal;
                sendCommand(c, 0x13);
                c->instanceObject = nullptr;
            }
            setViewer(q, static_cast<ImpCamera *>(q->stack.data[index - 1].camera));
            portal = static_cast<ImpObject *>(q->stack.data[index].portal);
            if ((portal->flags >> 13) & 1)
            {
                c->instanceObject = portal;
                c->f24 = static_cast<i32>(reinterpret_cast<uptr>(q->stack.data[index].other));
                c->f28 = -1;
                sendCommand(c, 0x11);
                c->instanceObject = nullptr;
            }
        }

        // the path from the current camera up to the root (path[0] the root ... path[n-1] the current), the number of portals with a cell behind
        void buildPath(CameraQuery *q, i32 *withCells)
        {
            const i32 start = q->portals.current;
            q->pathLength = 0;
            *withCells = 0;
            for (i32 i = start; i >= 0; i = q->portals.nodes.data[q->portals.current].parent)
            {
                q->portals.current = i;
                ++q->pathLength;
            }
            i32 k = q->pathLength - 1;
            if (k >= 0)
            {
                i32 i = start;
                do
                {
                    q->portals.current = i;
                    q->cameras.current = i;
                    void *const portal = q->portals.nodes.data[q->portals.current].value;
                    void *const camera = q->cameras.nodes.data[i].value;
                    PublicObject *cell = nullptr;
                    if (i >= 1)
                        cell = reinterpret_cast<ImpPhysicalPortal *>(portal)->fc8;
                    reserveIndex(q->path, static_cast<u32>(k));
                    PathEntry &e = q->path.data[k];
                    e.camera = camera;
                    e.portal = portal;
                    e.other = cell ? implementationOf<ImpCell>(cell) : nullptr;
                    if (cell)
                        ++*withCells;
                    --k;
                    i = q->portals.nodes.data[q->portals.current].parent;
                } while (k >= 0);
            }
            q->portals.current = start;
            q->cameras.current = start;
        }

        void emitCommands(CameraQuery *q)
        {
            ImpCommanderHeader *const c = activeCommander();
            q->cameras.current = 0;
            q->portals.current = 0;
            reserveIndex(q->stack, 0);
            q->stack.data[0].camera = q->cameras.nodes.data[q->cameras.current].value;
            q->stack.data[0].portal = q->portals.nodes.data[q->portals.current].value;
            q->stack.data[0].other = reinterpret_cast<void *>(static_cast<uptr>(0xffffffffu));
            ImpCamera *camera = static_cast<ImpCamera *>(q->cameras.nodes.data[q->cameras.current].value);
            i32 depth = 1;
            if (!camera)
                return;
            c->viewer = &camera->self;
            sendCommand(c, 0x20);
            i32 a = -1, b = -1;
            float weight = 1.0f;
            const X87::Rounder r;
            float cost = 0.0f;
            for (i32 level = 0; level >= 0 && level <= q->objects.level; ++level)
            {
                ImpObject **itemsB = nullptr;
                i32 countB = 0;
                const Span &sb = q->objects.spans.data[level];
                if (sb.count > 0)
                {
                    itemsB = reinterpret_cast<ImpObject **>(q->objects.items) + sb.start;
                    countB = sb.count;
                }
                void **itemsC = nullptr;
                i32 countC = 0;
                const Span &sc = q->regions.spans.data[level];
                if (sc.count > 0)
                {
                    itemsC = q->regions.items + sc.start;
                    countC = sc.count;
                }
                void **itemsA = nullptr;
                const Span &sa = q->masks.spans.data[level];
                if (sa.count > 0)
                    itemsA = q->masks.items + sa.start;
                for (i32 i = 0; i < countB; ++i)
                {
                    ImpObject *const o = itemsB[i];
                    cost = static_cast<float>(r(r(r(static_cast<double>(o->writeCost) * static_cast<double>(0.3f)) + o->cost) + cost));
                    const u32 stamp = static_cast<u32>(reinterpret_cast<uptr>(itemsA[i]));
                    if (stamp != o->clipMask)
                        o->clipMask = stamp;
                }
                g_portalWeight = weight;
                g_currentCamera = camera;
                const float axis[3] = {camera->cameraToCell.m[2], camera->cameraToCell.m[6], camera->cameraToCell.m[10]};
                emitObjects(q->holder, g_commander, itemsB, itemsC, countB, countC, axis);
                q->cameras.advance();
                if (q->cameras.current >= q->cameras.count)
                    break;
                const i32 delta = q->portals.advance();
                weight = static_cast<float>(portalWeight(q));
                u8 hasCell = 0, property5 = 0;
                portalFlags(q, &hasCell, &property5);
                if (delta <= 0)
                {
                    const i32 n = 1 - delta;
                    for (i32 k = 0; k < n; ++k)
                        leaveCamera(q, c, depth - 1 - k);
                    depth -= n;
                }
                reserveIndex(q->stack, static_cast<u32>(depth));
                PathEntry *const entry = &q->stack.data[depth];
                entry->camera = q->cameras.nodes.data[q->cameras.current].value;
                entry->portal = q->portals.nodes.data[q->portals.current].value;
                entry->other = reinterpret_cast<void *>(static_cast<uptr>(static_cast<u32>(a)));
                ++depth;
                if ((static_cast<ImpObject *>(q->stack.data[depth - 1].portal)->flags >> 12) & 1)
                {
                    setViewer(q, static_cast<ImpCamera *>(q->stack.data[depth - 2].camera));
                    c->instanceObject = q->stack.data[depth - 1].portal;
                    sendCommand(c, 0x10);
                    c->instanceObject = nullptr;
                }
                camera = static_cast<ImpCamera *>(q->cameras.nodes.data[q->cameras.current].value);
                if (q->pathPortals > 0)
                {
                    const i32 n = 1 - delta;
                    for (i32 k = 0; k < n; ++k)
                    {
                        const i32 index = q->pathLength - k - 1;
                        if (!q->path.data[index].other)
                            continue;
                        --a;
                        --b;
                        c->f24 = b;
                        c->f28 = a;
                        ImpCamera *const previous = static_cast<ImpCamera *>(q->path.data[index - 1].camera);
                        previous->flags &= 0xfe;
                        setViewer(q, previous);
                        previous->flags |= 1;
                        sendPortal(q->path.data[index].portal);
                    }
                    c->f24 = a;
                    c->f28 = -1;
                }
                buildPath(q, &q->pathPortals);
                if (q->pathPortals == 0)
                {
                    c->f24 = -1;
                    c->f28 = -1;
                    a = 0;
                    b = 1;
                }
                else if (hasCell)
                {
                    if (q->pathPortals == 1)
                    {
                        c->f24 = -1;
                        c->f28 = 1;
                        a = 0;
                        b = 1;
                    }
                    c->f24 = a;
                    c->f28 = b;
                    const i32 index = q->pathLength - 1;
                    static_cast<ImpCamera *>(q->path.data[index - 1].camera)->flags &= 0xfe;
                    setViewer(q, static_cast<ImpCamera *>(q->path.data[index - 1].camera));
                    static_cast<ImpCamera *>(q->path.data[index - 1].camera)->flags |= 1;
                    sendPortal(q->path.data[index].portal);
                    ++a;
                    ++b;
                    c->f24 = a;
                    c->f28 = -1;
                }
                setViewer(q, camera);
                entry->other = reinterpret_cast<void *>(static_cast<uptr>(static_cast<u32>(a)));
            }
            if (depth >= 2)
            {
                const i32 n = -q->portals.advance();
                for (i32 k = 0; k < n; ++k)
                    leaveCamera(q, c, depth - 1 - k);
            }
            std::memcpy(&q->costSum, &cost, 4);
            c->viewer = nullptr;
        }

        // ---- the phases of the query of a camera -----------------------------------------------------------------------------------------------------------------------
        // the frame time, averaged over half a second
        void updateFrameTime(CameraQuery *q)
        {
            ++q->frames;
            const X87::Rounder r;
            const double now = g_services->getTime();
            const double elapsed = r(now - q->lastTime);
            if (belowEqualOrUnordered(elapsed, 0.5))
                return;
            const i32 frames = q->frames;
            q->frames = 0;
            q->frameTime = static_cast<float>(r(elapsed / static_cast<double>(frames)));
            q->lastTime = static_cast<float>(now);
        }

        void setDepthLimit(CameraQuery *q, i32 depth)
        {
            q->depthLimit = depth;
            listSetDepth(q->list, depth);
        }

        void beginFrame(CameraQuery *q, i32 depth)
        {
            if (q->flags & 2)
                coverageBeginFrame(q->coverage);
            clearQueryCameras(q);
            resetQueryState(q);
            setDepthLimit(q, depth);
            g_currentTime = g_services->getTime();
            updateFrameTime(q);
            g_frameNumber = static_cast<i32>(g_queryFrame.next());
            q->camera->objectStamp = g_objectFrame.next();
            meshCacheBeginFrame(g_meshCache);
        }

        // the first 20 frames of a camera (and with flag 8) are special
        void updateFirstFrames(CameraQuery *q)
        {
            if ((q->flags & 8) == 0 && q->camera->objectStamp >= 0x14)
                q->firstFrames = 0;
            else
                q->firstFrames = 1;
            g_firstFrames = q->firstFrames;
        }

        bool prepareCamera(CameraQuery *q)
        {
            if (!cameraPrepare(q->camera))
            {
                q->commander->command(1);
                if (q->flags & 2)
                    DPVS::Library::checkConsistency();
                return false;
            }
            if (q->flags & 2)
                occluderStateBegin(q->occluders, q->camera);
            return true;
        }

        // the debug display of the coverage buffer (command 99; only with the library's debug flags)
        void showBuffers(CameraQuery *q)
        {
            if (!(q->flags & 2) || !q->coverage)
                return;
            const u32 wanted = g_debugBuffers;
            static const u32 kMasks[4] = {1, 2, 4, 8};
            ImpCommanderHeader *const c = activeCommander();
            c->buffer = q->coverage;
            for (u32 m : kMasks)
                if (wanted & m)
                {
                    c->bufferMask = m;
                    sendCommand(c, 0x63);
                }
            c->buffer = nullptr;
        }

        void endFrame(CameraQuery *q, bool ran)
        {
            if (q->flags & 2)
            {
                if (ran)
                    occluderStateEnd(q->occluders);
                DPVS::Library::checkConsistency();
            }
            if (ran)
                showBuffers(q);
            meshCacheEndFrame();
            if (ran && (q->flags & 0x1000) == 0)
                emitCommands(q);
        }

        // a camera with a non-empty frustum and viewport in a cell with Cell::set(0)
        bool canResolve(CameraQuery *q)
        {
            const ImpCamera *const camera = q->camera;
            if (equalOrUnordered(camera->adjusted[0], camera->adjusted[1]))
                return false;
            if (equalOrUnordered(camera->adjusted[2], camera->adjusted[3]))
                return false;
            if (!belowOrUnordered(camera->adjusted[4], camera->adjusted[5]))
                return false;
            if (belowEqualOrUnordered(camera->adjusted[4], 0.0))
                return false;
            if (q->width == 0 || q->height == 0 || !camera->cell)
                return false;
            return cellTest(camera->cell, 0);
        }

        // the debug axes of the camera in the world (g_debugFlags & 0x20)
        void drawCameraAxes(ImpCamera *camera)
        {
            const X87::Rounder r;
            const ImpCell *const cell = implementationOf<ImpCell>(camera->cell);
            const float *const w = cell->cellToWorld.m;
            float m[12];
            std::memcpy(m, camera->cameraToCell.m, sizeof(m));
            for (int k = 0; k < 4; ++k)
            {
                const double x = m[k], y = m[4 + k], z = m[8 + k];
                m[k] = static_cast<float>(r(r(r(x * w[0]) + r(z * w[2])) + r(y * w[1])));
                m[4 + k] = static_cast<float>(r(r(r(z * w[6]) + r(y * w[5])) + r(x * w[4])));
                m[8 + k] = static_cast<float>(r(r(r(z * w[10]) + r(y * w[9])) + r(x * w[8])));
            }
            m[3] = static_cast<float>(r(static_cast<double>(m[3]) + w[3]));
            m[7] = static_cast<float>(r(static_cast<double>(m[7]) + w[7]));
            m[11] = static_cast<float>(r(static_cast<double>(m[11]) + w[11]));
            const float origin[3] = {m[3], m[7], m[11]};
            const double five = asFloat(kFloat5Bits);
            static const float kColors[3][4] = {{1.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}};
            for (int axis = 0; axis < 3; ++axis)
            {
                const float end[3] = {static_cast<float>(r(static_cast<float>(r(m[axis] * five)) + static_cast<double>(origin[0]))),
                                      static_cast<float>(r(static_cast<float>(r(m[4 + axis] * five)) + static_cast<double>(origin[1]))),
                                      static_cast<float>(r(static_cast<float>(r(m[8 + axis] * five)) + static_cast<double>(origin[2])))};
                debugLine3d(0x20, origin, end, kColors[axis]);
            }
        }

        // the portal traversal -- the database query of the camera's cell, then of every camera made for a portal it saw (depth first)
        void traverse(CameraQuery *q, float quality)
        {
            viewBegin(&g_view, q);
            void *const root = rootPortal();
            pushCamera(q, q->camera, root);
            pushCell(q, implementationOf<ImpCell>(q->camera->cell), root, root, 1);
            pushEnd(q);
            q->quality = quality;
            const bool occlusion = ((q->flags >> 1) & 1) != 0;
            reserveIndex(q->path, 0);
            q->path.data[0].camera = q->cameras.nodes.data[q->cameras.current].value;
            q->path.data[0].portal = nullptr;
            q->path.data[0].other = nullptr;
            q->pathPortals = 0;
            q->pathLength = -1;
            float weight = 1.0f;
            const X87::Rounder r;
            while (q->cameras.current < q->cameras.count)
            {
                ImpCamera *const camera = static_cast<ImpCamera *>(q->cameras.nodes.data[q->cameras.current].value);
                ImpObject *const portal = static_cast<ImpObject *>(q->portals.nodes.data[q->portals.current].value);
                q->camera = camera;
                q->masks.openLevel();
                q->objects.openLevel();
                q->regions.openLevel();
                if (g_debugFlags & 0x20)
                    drawCameraAxes(camera);
                if (portal == root || (portal->flags & 0x3800000u) != 0x2000000u || ((portal->flags >> 11) & 1) == 0)
                    camera->planeCount = 7;
                else
                {
                    // type 4 (a virtual portal, a mirror): the plane of its warp matrix (+0xe0 of the virtual portal) as the 8th clip plane, in the cell
                    // (with the object's matrix) and in the camera.  The library's VirtualPortal is not part of what the
                    // client imports (no VirtualPortal::create), so no object of type 4 exists here
                    unimplemented(0x61a27ee5, "the clip plane of a virtual portal (type 4; the client creates none)");
                    camera->planeCount = 7;
                }
                viewSetCamera(&g_view, camera);
                g_portalWeight = weight;
                g_currentCamera = camera;
                PublicObject *const cellHandle = camera->cell;
                ImpCell *const cell = implementationOf<ImpCell>(cellHandle);
                if (cell->flags & 2)
                {
                    ImpCommanderHeader *const c = commanderImplementation(q->commander);
                    c->cell = cellHandle;
                    sendCommand(c, 0x12);
                    c->cell = nullptr;
                }
                cellUpdate(cell);
                if (!databaseQuery(cell->database))
                {
                    void *const last = q->objects.items[q->objects.itemCount - 1];
                    ImpCommanderHeader *const c = activeCommander();
                    c->instanceObject = last;
                    sendCommand(c, 2);
                    c->instanceObject = nullptr;
                    clearQueryCameras(q);
                    resetQueryState(q);
                    break;
                }
                pushEnd(q);
                u8 hadCell = 0, hadProperty5 = 0;
                portalFlags(q, &hadCell, &hadProperty5);
                q->cameras.advance();
                if (q->cameras.current >= q->cameras.count)
                    break;
                const i32 delta = q->portals.advance();
                weight = static_cast<float>(portalWeight(q));
                if (occlusion)
                {
                    u8 hasCell = 0, property5 = 0;
                    portalFlags(q, &hasCell, &property5);
                    u8 keep = 1;
                    if (delta < -1 || ((delta == -1 || (delta == 0 && hasCell)) && hadCell))
                        keep = 0;
                    occlusionLevelChange(q, delta);
                    occlusionPortalBegin(q, keep, hasCell, property5);
                }
                listAdvance(q->list);
            }
            if (occlusion)
                coverageEndQuery(q->coverage, nullptr);
            viewEnd(&g_view);
        }

        void resolveCamera(CameraQuery *q, DPVS::Commander *commander, ImpCamera *camera, i32 depth, float quality)
        {
            q->camera = camera;
            q->visibleObjects = 0;
            q->commander = commander;
            g_commander = commander;
            beginFrame(q, depth);
            updateFirstFrames(q);
            const bool ran = prepareCamera(q);
            if (ran)
            {
                traverse(q, quality);
                q->camera = nullptr;
            }
            endFrame(q, ran);
            if (q->firstFrames == 0 && q->averageVisibleObjects >= 0x14)
            {
                const X87::Rounder r;
                const float smoothed = static_cast<float>(r(r.mul(static_cast<double>(q->averageVisibleObjects), static_cast<double>(asFloat(kFloat0_9Bits))) +
                                                            r.mul(static_cast<double>(q->visibleObjects), static_cast<double>(asFloat(kFloat0_1Bits)))));
                q->averageVisibleObjects = truncateBits(smoothed);
                return;
            }
            q->averageVisibleObjects = q->visibleObjects;
        }
    }

    // the cameras the traversal made (node 1 on) destroyed, both trees reset
    void clearQueryCameras(CameraQuery *q)
    {
        if (q->cameras.count > 1)
        {
            q->cameras.current = 1;
            do
            {
                ImpCamera *const camera = static_cast<ImpCamera *>(q->cameras.nodes.data[q->cameras.current].value);
                if (camera)
                {
                    camera->vtable->deletingDestructor(camera, 0);
                    release(camera);
                }
                q->cameras.advance();
            } while (q->cameras.current < q->cameras.count);
        }
        q->cameras.current = 0;
        q->cameras.count = 0;
        if (q->cameras.nodes.capacity == 0)
            ensureEight(q->cameras.nodes);
        q->cameras.nodes.data[0] = {-1, -1, nullptr};
        q->portals.current = 0;
        q->portals.count = 0;
        if (q->portals.nodes.capacity == 0)
            ensureEight(q->portals.nodes);
        q->portals.nodes.data[0] = {-1, -1, nullptr};
    }

    void resetQueryState(CameraQuery *q)
    {
        q->masks.itemCount = 0;
        q->masks.appendCount = 0;
        q->masks.level = -1;
        q->objects.level = -1;
        q->objects.itemCount = 0;
        q->objects.appendCount = 0;
        q->regions.level = -1;
        q->regions.itemCount = 0;
        q->regions.appendCount = 0;
        q->cameras.reset();
        q->portals.reset();
        resetQueryList(q->list);
    }

    void resolveCameraVisibility(CameraQuery *q, DPVS::Commander *commander, ImpCamera *camera, i32 depth, float quality)
    {
        ++statistic(kStatQueries);
        if ((q->flags & 0x20) && !q->resultsKept)
            return;
        g_queryRunning = 1;
        q->commander = commander;
        q->camera = camera;
        g_commander = commander;
        q->commander->command(0);
        if (canResolve(q))
        {
            if (q->flags & 0x20)
            {
                // the statistics are kept over a query of the previous frame's results (flag 0x20)
                saveStatistics();
                ++g_statisticsDepth;
                if ((q->flags & 0x1000) == 0 && g_commander)
                    emitCommands(q);
                --g_statisticsDepth;
                restoreStatistics();
            }
            else
            {
                resolveCamera(q, commander, camera, depth, quality);
                if (q->flags & 0x10)
                    q->resultsKept = 1;
                else
                {
                    q->resultsKept = 0;
                    clearQueryCameras(q);
                    resetQueryState(q);
                }
            }
        }
        q->commander->command(1);
        g_commander = nullptr;
        g_queryRunning = 0;
    }

    // planes moved by the inverse of a matrix (each renormalised)
    void transformPlanes(float (*out)[4], const float (*planes)[4], const Matrix3x4 &matrix, i32 count)
    {
        Matrix3x4 inv;
        inverse3x4(inv, matrix);
        const float *const m = inv.m;
        const X87::Rounder r;
        for (i32 i = 0; i < count; ++i)
        {
            const double x = planes[i][0], y = planes[i][1], z = planes[i][2];
            const float w = planes[i][3];
            const float a = static_cast<float>(r(r(r(m[8] * z) + r(y * m[4])) + r(x * m[0])));
            const float b = static_cast<float>(r(r(r(m[9] * z) + r(m[5] * y)) + r(m[1] * x)));
            // c's square is the x87 value times the stored float (fst / fmul dword) -- the same at the 24-bit precision control, not at 53 (the
            // view planes that the occlusion tests clip with depend on it)
            const double cE = r(r(r(m[10] * z) + r(m[6] * y)) + r(m[2] * x));
            const float c = static_cast<float>(cE);
            const float s = static_cast<float>(r(1.0 / fsqrt(r, r(r(r(cE * c) + r(static_cast<double>(b) * b)) + r(static_cast<double>(a) * a)))));
            const double squared = r(r(r(z * z) + r(y * y)) + r(x * x));
            double d = r(squared * w);
            d = r(d + r(m[11] * z));
            d = r(d + r(m[7] * y));
            d = r(d + r(m[3] * x));
            d = r(d * s);
            out[i][0] = static_cast<float>(r(static_cast<double>(s) * a));
            out[i][1] = static_cast<float>(r(static_cast<double>(s) * b));
            out[i][2] = static_cast<float>(r(static_cast<double>(s) * c));
            out[i][3] = static_cast<float>(d);
        }
    }
}

// ---- the exports ----------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
    template <typename T> dpvs::PublicObject *publicOf(const T *p) { return reinterpret_cast<dpvs::PublicObject *>(const_cast<T *>(p)); }

    // Camera::getCell; not in the client's header
    DPVS::Cell *cameraCell(const DPVS::Camera *camera)
    {
        dpvs::enter();
        DPVS::Cell *const cell = reinterpret_cast<DPVS::Cell *>(dpvs::cameraOf(publicOf(camera))->cell);
        dpvs::leave();
        return cell;
    }
}

void DPVS::Camera::resolveVisibility(Commander *commander, int depth, float quality) const
{
    using namespace dpvs;
    enter();
    if (commander && cameraCell(this) && depth >= 0)
    {
        g_meshCacheBusy = 1;
        // on the view
        g_view.query = nullptr;
        g_view.camera = nullptr;
        g_view.object = nullptr;
        g_view.flags &= 0x80000000u;
        if (belowEqualOrUnordered(quality, 0.0))
            quality = 0.0f;
        else if (!belowOrUnordered(quality, 1.0))
            quality = 1.0f;
        ImpCamera *const camera = cameraOf(publicOf(this));
        resolveCameraVisibility(camera->query, commander, camera, depth, quality);
        meshCacheEndFrame();
    }
    leave();
}

// the scissor of the viewer (its camera's viewport, truncated)
void DPVS::Commander::Viewer::getScissor(int &x0, int &y0, int &x1, int &y1) const
{
    using namespace dpvs;
    const ImpCamera *const camera = *reinterpret_cast<ImpCamera *const *>(this);
    x0 = truncateBits(camera->viewportPixels[0]);
    y0 = truncateBits(camera->viewportPixels[2]);
    x1 = truncateBits(camera->viewportPixels[1]);
    y1 = truncateBits(camera->viewportPixels[3]);
}

// ---- occlusion culling's part of the portal traversal -----------------------------------------------------------------------------------------------------------------
namespace dpvs
{
    // the occluder records written for a camera released (their bits cleared from every element); the number released
    i32 occluderReleaseCamera(OccluderState *o, ImpCamera *camera)
    {
        u32 lo = 0, hi = 0;
        i32 n = 0;
        for (OccluderRecord &r : o->records)
            if (r.camera == camera)
            {
                r.camera = nullptr;
                lo |= r.mask[0];
                hi |= r.mask[1];
                ++n;
            }
        const i32 count = (o->ty1 - o->ty0) * (o->tx1 - o->tx0);
        for (i32 i = 0; i < count; ++i)
        {
            o->elements[i].mask[0] &= ~lo;
            o->elements[i].mask[1] &= ~hi;
        }
        o->used[0] &= ~lo;
        o->used[1] &= ~hi;
        return n;
    }

    // going up the portal tree (delta <= 0) releases the occluders written for the cameras left
    void occlusionLevelChange(CameraQuery *q, i32 delta)
    {
        if (delta >= 1)
            return;
        const i32 up = delta == 0 ? 1 : 1 - delta;
        for (i32 i = q->pathLength - up; i < q->pathLength; ++i)
            occluderReleaseCamera(static_cast<OccluderState *>(q->occluders), static_cast<ImpCamera *>(q->path.data[i].camera));
    }

    // the coverage buffer for the camera of the next portal: without portals with a cell on the path the depth test is off; the coverage of the
    // portals on the path is not reached by the client's queries (no trace takes that branch)
    void occlusionPortalBegin(CameraQuery *q, u8 keep, u8 hasCell, u8 property5)
    {
        buildPath(q, &q->pathPortals);
        if (q->pathPortals == 0)
        {
            coverageEndQuery(q->coverage, nullptr);
            return;
        }
        (void)keep;
        (void)hasCell;
        (void)property5;
        unimplemented(0x61a2827b, "the coverage of the portals on the path of a portal's camera");
    }

    // a long first frame: the visible objects found so far, camera by camera in the order of the traversal, offered as occluders at once (the
    // occluder state reset for the application's camera first)
    void occlusionFlush(CameraQuery *q)
    {
        ImpObject *const object = g_view.object;
        ImpCamera *const camera = g_view.camera;
        const i32 current = q->cameras.current;
        q->firstFrames = 1;
        g_firstFrames = 1;
        q->cameras.current = 0;
        i32 level = 0;
        occluderStateUpdate(static_cast<OccluderState *>(q->occluders), static_cast<ImpCamera *>(q->cameras.nodes.data[0].value));
        while (level >= 0 && level <= q->objects.level)
        {
            viewSetCamera(&g_view, static_cast<ImpCamera *>(q->cameras.nodes.data[q->cameras.current].value));
            const Span &span = q->objects.spans.data[level];
            for (i32 k = 0; k < span.count; ++k)
            {
                g_view.flags &= 0xfffffff7u;
                g_view.object = static_cast<ImpObject *>(q->objects.items[span.start + k]);
                g_view.f14 = 0;
                occluderWrite(q->occluders);
            }
            TreeNode *const nodes = q->cameras.nodes.data;
            const i32 child = nodes[q->cameras.current].firstChild;
            if (child != -1 && nodes[child].value != nullptr)
            {
                ++level;
                q->cameras.current = child;
                continue;
            }
            for (;;)
            {
                const i32 next = q->cameras.current + 1;
                if (nodes[next].value != nullptr)
                {
                    ++level;
                    q->cameras.current = next;
                    break;
                }
                const i32 parent = nodes[q->cameras.current].parent;
                q->cameras.current = parent;
                if (parent <= 0)
                {
                    ++level;
                    q->cameras.current = q->cameras.count;
                    break;
                }
            }
        }
        q->cameras.current = current;
        viewSetCamera(&g_view, camera);
        g_view.f14 = 0;
        g_view.object = object;
        g_view.flags &= 0xfffffff7u;
    }
}
