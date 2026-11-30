// dpvs.dll: the visibility query's walk of a cell's database (the node tree front to back)
// DpvsTraversal.cpp
//
#include "DpvsVisibility.h"
#include "DpvsOcclusion.h"

#include "DpvsMath.h"

namespace dpvs
{
    namespace
    {
        using X87::Ext;

        // the box of a node for the tests: its tight box (objectsBox, kept) or its cell (+0x40)
        const float *nodeBox(const DatabaseNode *node) { return node->objectsBox ? static_cast<const float *>(node->objectsBox) : node->box; }

        // the priority queue -
        // the squared distance of a box from the camera position (0 inside), the float's bits as the key
        u32 distanceKey(const float box[6])
        {
            const X87::Rounder r;
            const float *const p = g_view.position;
            double d[3];
            for (int k = 0; k < 3; ++k)
            {
                if (belowOrUnordered(p[k], box[k]))
                    d[k] = (r.e(box[k]) - p[k]).v;
                else if (!belowEqualOrUnordered(p[k], box[k + 3]))
                    d[k] = (r.e(p[k]) - box[k + 3]).v;
                else
                    d[k] = 0.0;
            }
            const float key = ((r.e(d[2]) * d[2] + r.e(d[1]) * d[1]) + r.e(d[0]) * d[0]).toFloat();
            return asBits(key);
        }

        void swapEntries(HeapEntry &a, HeapEntry &b)
        {
            const HeapEntry t = a;
            a = b;
            b = t;
        }

        void siftDown(DatabaseHeap &h)
        {
            i32 i = 0;
            for (;;)
            {
                i32 child = 2 * i + 1;
                const i32 right = child + 1;
                if (right < h.count)
                {
                    if (!(h.data[right].key > h.data[child].key))
                        child = right;
                }
                else if (child >= h.count)
                    return;
                if (h.data[i].key <= h.data[child].key)
                    return;
                swapEntries(h.data[i], h.data[child]);
                i = child;
            }
        }

        void heapPush(const HeapEntry &e)
        {
            DatabaseHeap &h = g_databaseHeap;
            if (h.pending)
            {
                h.data[0] = e;
                siftDown(h);
                h.pending = 0;
                return;
            }
            if (h.count == h.capacity)
            {
                i32 grown = h.count + h.count;
                if (grown < 32)
                    grown = 32;
                if (h.capacity != grown)
                {
                    HeapEntry *fresh = nullptr;
                    if (grown > 0)
                    {
                        fresh = allocateElements<HeapEntry>(static_cast<u32>(grown));
                        if (h.data && h.capacity > 0)
                        {
                            const i32 keep = h.capacity > grown ? grown : h.capacity;
                            for (i32 k = 0; k < keep; ++k)
                                fresh[k] = h.data[k];
                        }
                    }
                    releaseElements(h.data);
                    h.data = fresh;
                    h.capacity = grown;
                }
            }
            i32 i = h.count++;
            h.data[i] = e;
            while (i > 0)
            {
                const i32 parent = ((i + 1) >> 1) - 1;
                if (h.data[parent].key <= h.data[i].key)
                    break;
                swapEntries(h.data[parent], h.data[i]);
                i = parent;
            }
        }

        void heapPop(HeapEntry &out)
        {
            DatabaseHeap &h = g_databaseHeap;
            if (h.pending)
            {
                --h.count;
                h.pending = 0;
                h.data[0] = h.data[h.count];
                if (h.count > 1)
                    siftDown(h);
            }
            out = h.data[0];
            h.pending = 1;
        }

        bool heapEmpty() { return g_databaseHeap.count == static_cast<i32>(g_databaseHeap.pending); }

        void pushNode(DatabaseNode *node, u32 mask)
        {
            HeapEntry e;
            e.item = node;
            e.flags = 0x80000000u | (mask & 0x7fffffffu);
            e.key = distanceKey(nodeBox(node));
            heapPush(e);
        }

        // ---- the box against the clip planes -------------------------------------------------------------------------------------------------------------------------
        // the inlined test: -1 outside a plane, else the planes of `mask` the box crosses
        i32 clipBox(const float box[6], u32 mask, u32 *crossing)
        {
            const X87::Rounder r;
            const float cx = ((r.e(box[3]) + box[0]) * 0.5).toFloat();
            const float cy = ((r.e(box[4]) + box[1]) * 0.5).toFloat();
            const float cz = ((r.e(box[5]) + box[2]) * 0.5).toFloat();
            const float hx = (r.e(box[3]) - cx).toFloat();
            const float hy = (r.e(box[4]) - cy).toFloat();
            const float hz = (r.e(box[5]) - cz).toFloat();
            *crossing = 0;
            for (u32 bit = 1, k = 0; bit <= mask; bit <<= 1, ++k)
            {
                if (!(mask & bit))
                    continue;
                const float *const p = g_view.planes[k];
                const Ext reach = (r.e(std::fabs(p[2])) * hz + r.e(std::fabs(p[1])) * hy) + r.e(std::fabs(p[0])) * hx;
                const Ext d = ((r.e(cz) * p[2] + r.e(cx) * p[0]) + r.e(cy) * p[1]) + p[3];
                if (belowOrUnordered((d + reach).v, 0.0))
                    return -1;
                if (belowOrUnordered((d - reach).v, 0.0))
                    *crossing |= bit;
            }
            return 0;
        }

        // ---- the walk -------------------------------------------------------------------------------------------------------------------------------------------------
        bool updateNode(DatabaseRoot *root, DatabaseNode *node);
        u8 occludeNode(DatabaseRoot *root, DatabaseNode *node, u32 mask);
        bool refineObject(DatabaseRoot *root, ImpObject *object, u32 mask);
        bool nearPlaneCheck(DatabaseRoot *root, ImpObject *object);
        void debugBox(u32 flag, const float box[6], const float color[4]);

        // the objects of the node's links
        i32 fillObjectCache(ImpObject **out, const DatabaseNode *node)
        {
            i32 n = 0;
            for (const DatabaseLink *l = node->links; l; l = l->nodeNext)
            {
                *out++ = l->object;
                ++n;
            }
            return n;
        }

        // 1 the node is not visible, 2 it was removed, 0 visible (its objects queued, *mask: the planes its box crosses)
        i32 testNode(DatabaseRoot *root, DatabaseNode *node, u32 *mask)
        {
            ++statistic(kStatNodesTested);
            if ((node->flags & kNodeChildren) == 0)
                ++statistic(kStatLeafNodesTested);
            if (*mask != 0)
            {
                ++statistic(kStatNodeClipTests);
                const u32 planes = *mask;
                u32 crossing = 0;
                if (clipBox(nodeBox(node), planes, &crossing) < 0)
                {
                    *mask = 0;
                    ++statistic(kStatNodesOutside);
                    return 1;
                }
                *mask = crossing;
            }
            u8 flags = node->flags;
            if ((flags & kNodeChildren) == 0 && node->links && (node->split & 1) == 0)
            {
                const DatabaseLink *l = node->links;
                while (l && handleOf(l->object)->databaseId == root->id)
                    l = l->nodeNext;
                if (!l)
                {
                    if (flags & 1)
                        node->flags = static_cast<u8>(flags & 0xfe);
                    node->split &= 0xfe;
                    return 1;
                }
            }
            if (!node->links && (flags & 2))
                ++statistic(0x61a45a58);
            else
            {
                const u8 visible = occludeNode(root, node, *mask);
                flags = node->flags;
                if (visible != (flags & 1))
                    node->flags = static_cast<u8>(((flags ^ visible) & 1) ^ flags);
                if (!visible)
                {
                    node->split &= 0xfe;
                    ++statistic(kStatNodesOccluded);
                    return 1;
                }
            }
            if ((node->flags & kNodeCachesInvalid) && !updateNode(root, node))
                return 2;
            ++statistic(kStatNodesVisible);
            i32 count = node->linkCount;
            if (count == 0)
                return 0;
            if (g_debugFlags & 4)
            {
                static const float kColor[4] = {asFloat(kFloat0_2Bits), 1.0f, asFloat(kFloat0_2Bits), 0.5f};
                debugBox(4, nodeBox(node), kColor);
            }
            ImpObject **cache = static_cast<ImpObject **>(node->objectCache);
            if (!cache)
            {
                cache = static_cast<ImpObject **>(allocate(static_cast<u32>(count) * originalSize<ImpObject *>()));   // x64 pointers (x86: 4)
                node->objectCache = cache;
                fillObjectCache(cache, node);
            }
            statistic(kStatNodeObjects) += static_cast<u32>(count);
            u8 queued = 0;
            if (*mask == 0)
            {
                for (; count > 0; --count, ++cache)
                {
                    ImpObject *const o = *cache;
                    if (handleOf(o)->databaseId == root->id)
                        continue;
                    handleOf(o)->databaseId = root->id;
                    o->flags &= 0x7fffffffu;
                    queued = 1;
                    HeapEntry e;
                    e.item = o;
                    e.flags = 0;
                    e.key = distanceKey(reinterpret_cast<const float *>(o->cellBox));
                    heapPush(e);
                    ++statistic(kStatObjectsVisited);
                }
            }
            else
            {
                const u32 bit = g_view.cameraBit;
                for (; count > 0; --count, ++cache)
                {
                    ImpObject *const o = *cache;
                    if (handleOf(o)->databaseId == root->id)
                        continue;
                    handleOf(o)->databaseId = root->id;
                    o->flags |= 0x80000000u;
                    ++statistic(kStatObjectsVisited);
                    const u32 planes = *mask;
                    queued = 1;
                    u32 crossing = 0;
                    bool culled = false;
                    if (planes != 0)
                    {
                        ++statistic(kStatObjectClipTests);
                        if (clipBox(reinterpret_cast<const float *>(o->cellBox), planes, &crossing) < 0)
                        {
                            ++statistic(kStatObjectsOutside);
                            culled = true;
                        }
                        else if (crossing != 0)
                        {
                            if (!refineObject(root, o, crossing))
                            {
                                ++statistic(kStatObjectsRefinedOut);
                                culled = true;
                            }
                            else if ((crossing & 0x80) && !nearPlaneCheck(root, o))
                                crossing &= 0xffffff7fu;
                        }
                    }
                    if (culled)
                    {
                        const u32 cleared = ~bit & o->databaseMask;
                        if (o->databaseMask != cleared)
                        {
                            ++g_stats.instanceVisibilityChanges;
                            o->databaseMask = cleared;
                        }
                        continue;
                    }
                    HeapEntry e;
                    e.item = o;
                    e.flags = crossing & 0x7fffffffu;
                    e.key = distanceKey(reinterpret_cast<const float *>(o->cellBox));
                    heapPush(e);
                    o->flags &= 0x7fffffffu;
                }
            }
            node->split = static_cast<u8>(((node->split ^ queued) & 1) ^ node->split);
            return 0;
        }

        void traverseNodes(DatabaseRoot *root, u32 mask)
        {
            pushNode(root->tree, mask);
            while (!heapEmpty())
            {
                HeapEntry top;
                heapPop(top);
                if ((top.flags & 0x80000000u) == 0)
                {
                    databaseInsertQueued(root, static_cast<ImpObject *>(top.item), top.flags & 0x7fffffffu);
                    continue;
                }
                DatabaseNode *const node = static_cast<DatabaseNode *>(top.item);
                u32 planes = top.flags & 0x7fffffffu;
                const i32 result = testNode(root, node, &planes);
                if (result == 2)
                    continue;
                if (node->flags & 2)
                    node->flags &= 0xfd;
                if (result != 0)
                    continue;
                DatabaseNode *const parent = node->parent;
                if (parent && (parent->flags & 2) != 2)
                    parent->flags |= 2;
                if (node->children[0])
                    pushNode(node->children[0], planes);
                if (node->children[1])
                    pushNode(node->children[1], planes);
            }
            g_view.object = nullptr;
            g_view.f14 = 0;
            g_view.flags &= 0xfffffff7u;
        }

        // the objects of the unbounded node (Object::set(7)) are visible to every camera
        void unboundedObjects(DatabaseRoot *root, u32 mask)
        {
            CameraQuery *const q = g_view.query;
            const u32 bit = g_view.cameraBit;
            i32 n = 0;
            for (DatabaseLink *l = root->unbounded->links; l; l = l->nodeNext)
            {
                ImpObject *const o = l->object;
                g_view.flags &= 0xfffffff7u;
                g_view.object = o;
                g_view.f14 = 0;
                const u32 set = o->databaseMask | bit;
                if (o->databaseMask != set)
                {
                    ++g_stats.instanceVisibilityChanges;
                    o->databaseMask = set;
                }
                objectVisible(q, mask);
                ++n;
            }
            g_view.object = nullptr;
            g_view.f14 = 0;
            g_view.flags &= 0xfffffff7u;
            statistic(kStatObjectsVisited) += static_cast<u32>(n);
            statistic(kStatObjectsVisible) += static_cast<u32>(n);
        }

        // ---- the upkeep of the tree ---------------------------------------------------------------------------------------------------------------------------------------
        bool collapseNode(DatabaseRoot *root, DatabaseNode *node);
        void collectObjects(PointerSet *set, DatabaseNode *node);
        bool chooseSplit(float *position, u8 *axis, float ratio, const float *box, const float *boxes, i32 count);
        void pushLinkDown(DatabaseRoot *root, DatabaseLink *link);

        // the link moved from its node to `node`
        void moveLink(DatabaseNode *node, DatabaseLink *link)
        {
            DatabaseNode *const from = link->node;
            if (node == from)
                return;
            ImpObject *const o = link->object;
            if (from->parent != node->parent)
            {
                const X87::Rounder r;
                addCost(from, (-r.e(o->cost) - r.e(o->writeCost) * static_cast<double>(0.3f)).toFloat());
                addCost(node, (r.e(o->writeCost) * static_cast<double>(0.3f) + o->cost).toFloat());
            }
            --from->linkCount;
            invalidateCaches(from);
            if (!link->nodePrevious)
                from->links = link->nodeNext;
            else
                link->nodePrevious->nodeNext = link->nodeNext;
            if (link->nodeNext)
                link->nodeNext->nodePrevious = link->nodePrevious;
            link->nodePrevious = nullptr;
            link->nodeNext = node->links;
            if (node->links)
                node->links->nodePrevious = link;
            link->node = node;
            node->links = link;
            invalidateCaches(node);
            ++node->linkCount;
            ++statistic(kStatLinksMoved);
        }

        // a leaf with 12 or more links split in two (a split position from the objects' boxes, or the middle of its longest axis)
        void splitNode(DatabaseRoot *root, DatabaseNode *node)
        {
            if ((node->flags & kNodeChildren) != 0 || node->linkCount <= 0xb)
                return;
            i32 depth = 0;
            for (DatabaseNode *p = node->parent; p; p = p->parent)
                ++depth;
            if (node->parent && depth > 94)
                return;
            const i32 links = node->linkCount;
            if (links < 2001)
            {
                float *const boxes = static_cast<float *>(g_temporary.push(links * 0x18));
                i32 n = 0;
                for (DatabaseLink *l = node->links; l; l = l->nodeNext)
                {
                    std::memcpy(boxes + 6 * n, l->object->cellBox, 0x18);
                    ++n;
                }
                float position = 0.0f;
                u8 axis = 0;
                const bool split = chooseSplit(&position, &axis, asFloat(kFloat1_2Bits), node->box, boxes, n);
                node->split = static_cast<u8>(((axis & 3) << 1) | (node->split & 0xf9));
                node->splitPosition = position;
                g_temporary.pop();
                if (!split)
                    return;
            }
            else
            {
                const float *const b = node->box;
                const X87::Rounder r;
                u32 axis = belowOrUnordered((r.e(b[3]) - b[0]).v, (r.e(b[4]) - b[1]).v) ? 1u : 0u;
                if (belowOrUnordered((r.e(b[axis + 3]) - b[axis]).v, (r.e(b[5]) - b[2]).v))
                    axis = 2;
                node->split = static_cast<u8>((static_cast<u8>(axis) << 1) | (node->split & 0xf9));
                const float middle = ((r.e(b[axis + 3]) + b[axis]) * 0.5).toFloat();
                node->splitPosition = middle;
                if (equalOrUnordered(middle, b[axis]))
                    return;
            }
            ++statistic(kStatNodeSplits);
            createNode(root, node, 0);
            createNode(root, node, 1);
        }

        // the links of an inner node moved down to the children their boxes fit
        void pushLinksDown(DatabaseRoot *root, DatabaseNode *node)
        {
            if ((node->flags & kNodeChildren) == 0)
                return;
            for (DatabaseLink *l = node->links; l;)
            {
                DatabaseLink *const next = l->nodeNext;
                pushLinkDown(root, l);
                l = next;
            }
        }

        // the min / max steps (the x87 compares: ties and unordered keep the side the original keeps)
        inline float lowerOf(float c, float o) { return belowOrUnordered(c, o) ? c : o; }
        inline float upperOf(float c, float o) { return belowEqualOrUnordered(c, o) ? o : c; }

        // the node brought up to date (merged with small children, split, its tight box); false when it was removed
        bool updateNode(DatabaseRoot *root, DatabaseNode *node)
        {
            const u8 flags = node->flags;
            if ((flags & kNodeChildren) == 0 && node->parent && !node->links)
            {
                invalidateCaches(node->parent);
                destroyNode(root, node);
                return false;
            }
            if ((flags & kNodeChildren) == 0 && node->hasParent > 0)
            {
                --node->hasParent;
                return true;
            }
            node->hasParent = 0;
            if ((flags & kNodeCachesInvalid) == 0)
                invalidateCaches(node);
            ++statistic(kStatNodeUpdates);
            if ((node->flags & kNodeChildren) && node->linkCount < 12)
            {
                bool small = true;
                for (DatabaseNode *child : node->children)
                    if (child && ((child->flags & kNodeChildren) || child->linkCount >= 12))
                        small = false;
                if (small)
                {
                    PointerSet &s = g_databaseSet;
                    for (u32 k = 0; k < s.capacity; ++k)
                    {
                        s.buckets[k] = -1;
                        s.entries[k].next = static_cast<i32>(k + 1);
                    }
                    if (s.capacity != 0)
                        s.entries[s.capacity - 1].next = -1;
                    s.freeHead = 0;
                    s.count = 0;
                    collectObjects(&s, node);
                    for (DatabaseNode *child : node->children)
                        collectObjects(&s, child);
                    if (s.count < 12)
                        collapseNode(root, node);
                }
            }
            if (node->links)
            {
                splitNode(root, node);
                pushLinksDown(root, node);
            }
            if ((node->flags & kNodeChildren) == 0)
            {
                if (!node->objectsBox)
                {
                    float *const c = static_cast<float *>(allocate(0x18));
                    if (c)
                        std::memset(c, 0, 0x18);
                    node->objectsBox = c;
                }
                float *const c = static_cast<float *>(node->objectsBox);
                if (!node->links)
                    std::memcpy(c, node->box, 0x18);
                else
                {
                    std::memcpy(c, node->links->object->cellBox, 0x18);
                    for (DatabaseLink *l = node->links; l; l = l->nodeNext)
                    {
                        const float *const o = reinterpret_cast<const float *>(l->object->cellBox);
                        const float z = lowerOf(c[2], o[2]);
                        const float y = lowerOf(c[1], o[1]);
                        const float x = lowerOf(c[0], o[0]);
                        c[0] = x;
                        c[1] = y;
                        c[2] = z;
                        const float z1 = upperOf(c[5], o[5]);
                        const float y1 = upperOf(c[4], o[4]);
                        const float x1 = upperOf(c[3], o[3]);
                        c[3] = x1;
                        c[4] = y1;
                        c[5] = z1;
                    }
                    const float *const b = node->box;
                    const float z = belowEqualOrUnordered(c[2], b[2]) ? b[2] : c[2];
                    const float y = belowEqualOrUnordered(c[1], b[1]) ? b[1] : c[1];
                    const float x = belowEqualOrUnordered(c[0], b[0]) ? b[0] : c[0];
                    c[0] = x;
                    c[1] = y;
                    c[2] = z;
                    const float z1 = belowOrUnordered(c[5], b[5]) ? c[5] : b[5];
                    const float y1 = belowOrUnordered(c[4], b[4]) ? c[4] : b[4];
                    const float x1 = belowOrUnordered(c[3], b[3]) ? c[3] : b[3];
                    c[3] = x1;
                    c[4] = y1;
                    c[5] = z1;
                }
            }
            else if (node->objectsBox)
            {
                release(node->objectsBox);
                node->objectsBox = nullptr;
            }
            const float *const b = nodeBox(node);
            const X87::Rounder r;
            const float cx = ((r.e(b[3]) + b[0]) * 0.5).toFloat();
            const float cy = ((r.e(b[4]) + b[1]) * 0.5).toFloat();
            const float cz = ((r.e(b[5]) + b[2]) * 0.5).toFloat();
            node->center[1] = cy;
            node->center[2] = cz;
            node->center[0] = cx;
            appendNode(root, node);
            node->flags &= allBut(kNodeCachesInvalid);
            node->hasParent = 0;
            return true;
        }

        // the oldest nodes brought up to date while the time budget lasts (and at most nodeCount / 64 + 1 of them)
        void maintainDatabase(DatabaseRoot *root, double budget)
        {
            root->maintaining = 1;
            const X87::Rounder r;
            const double start = timeStampCounter();
            if (belowEqualOrUnordered(start, 0.0))
            {
                root->maintaining = 0;
                return;
            }
            i32 n = root->nodeCount >> 6;
            for (DatabaseNode *node = root->nodesHead; node && n >= 0;)
            {
                updateNode(root, node);
                --n;
                const double elapsed = (r.e(timeStampCounter()) - start).v;
                if (!belowOrUnordered(elapsed, budget))
                    break;
                node = root->nodesHead;
            }
            root->maintaining = 0;
        }

        // the root grown (a new root above it, the old root one of its children) until it contains the box
        void growRoot(DatabaseRoot *root, const float box[6])
        {
            for (;;)
            {
                DatabaseNode *const top = root->tree;
                const float *const b = top->box;
                if (!(box[0] < b[0] || b[3] < box[3] || box[1] < b[1] || b[4] < box[4] || box[2] < b[2] || b[5] < box[5]))
                    return;
                ++statistic(kStatRootGrowths);
                if ((top->flags & kNodeChildren) == 0)
                {
                    std::memcpy(top->box, box, 0x18);
                    return;
                }
                const X87::Rounder r;
                float n[6];
                std::memcpy(n, b, sizeof(n));
                // the extents are stored as floats first (the result differs at the 53-bit precision control otherwise)
                const float e0 = (r.e(n[3]) - n[0]).toFloat();
                const float e1 = (r.e(n[4]) - n[1]).toFloat();
                const float e2 = (r.e(n[5]) - n[2]).toFloat();
                i32 side;
                u8 axis;
                float split;
                if (!(b[0] <= box[0]))
                {
                    side = 1;
                    axis = 0;
                    split = n[0];
                    n[0] = (r.e(n[0]) - e0).toFloat();
                }
                else if (!(b[1] <= box[1]))
                {
                    side = 1;
                    axis = 1;
                    split = n[1];
                    n[1] = (r.e(n[1]) - e1).toFloat();
                }
                else if (!(b[2] <= box[2]))
                {
                    side = 1;
                    axis = 2;
                    split = n[2];
                    n[2] = (r.e(n[2]) - e2).toFloat();
                }
                else if (!(box[3] <= b[3]))
                {
                    side = 0;
                    axis = 0;
                    split = n[3];
                    n[3] = (r.e(n[3]) + e0).toFloat();
                }
                else if (!(box[4] <= b[4]))
                {
                    side = 0;
                    axis = 1;
                    split = n[4];
                    n[4] = (r.e(n[4]) + e1).toFloat();
                }
                else if (!(box[5] <= b[5]))
                {
                    side = 0;
                    axis = 2;
                    split = n[5];
                    n[5] = (r.e(n[5]) + e2).toFloat();
                }
                else
                    return;
                DatabaseNode *const fresh = createNode(root, nullptr, 0);
                fresh->children[side] = top;
                fresh->flags = static_cast<u8>(fresh->flags | (((1u << side) & 3u) << 5));
                std::memcpy(fresh->box, n, sizeof(n));
                fresh->split = static_cast<u8>((axis << 1) | (fresh->split & 0xf9));
                fresh->splitPosition = split;
                top->flags = static_cast<u8>((top->flags & 0x7f) | (side << 7));
                top->parent = fresh;
                while (top->links)
                    moveLink(fresh, top->links);
            }
        }

        // a root without links and with one child replaced by the child
        void shrinkRoot(DatabaseRoot *root)
        {
            DatabaseNode *const top = root->tree;
            if (top->links)
                return;
            u8 children = top->children[0] ? 1 : 0;
            if (top->children[1])
                ++children;
            if (children != 1)
                return;
            DatabaseNode *child = nullptr;
            for (int k = 0; k < 2; ++k)
                if (top->children[k])
                {
                    child = top->children[k];
                    break;
                }
            destroyNode(root, top);
            child->parent = nullptr;
            root->tree = child;
        }
    }

    // the queries since the object was last seen
    i32 databaseAge(DatabaseHandle *handle, ImpObject *object)
    {
        if (!object)
            return 0;
        return static_cast<i32>(handle->root->id - handleOf(object)->databaseId);
    }

    // the links of an object whose box changed: kept, moved to the smallest node that contains the box, or the caches invalidated
    void databaseUpdateObject(DatabaseHandle *handle, ImpObject *object)
    {
        ++statistic(kStatObjectUpdates);
        if ((object->flags >> 19) & 1)
            return;
        const float *const o = reinterpret_cast<const float *>(object->cellBox);
        DatabaseLink *link = object->links;
        DatabaseNode *const first = link->node;
        DatabaseNode *const top = handle->root->tree;
        DatabaseNode *target = top;
        // the object's other links dropped, the first one moved to the target node
        const auto moveTo = [object](DatabaseNode *node) {
            ++statistic(kStatObjectsMoved);
            for (DatabaseLink *l = object->links->objectNext; l;)
            {
                DatabaseLink *const next = l->objectNext;
                destroyLink(l);
                l = next;
            }
            moveLink(node, object->links);
        };
        if (first != top)
        {
            for (DatabaseNode *n = first;;)
            {
                const float *const b = n->box;
                if (b[0] <= o[0] && o[3] <= b[3] && b[1] <= o[1] && o[4] <= b[4] && b[2] <= o[2] && o[5] <= b[5])
                {
                    target = n;
                    break;
                }
                n = n->parent;
                target = top;
                if (n == top)
                    break;
            }
            if (target != first)
            {
                moveTo(target);
                return;
            }
        }
        for (; link; link = link->objectNext)
        {
            const float *const b = link->node->box;
            if (b[3] < o[0] || o[3] < b[0] || b[4] < o[1] || o[4] < b[1] || b[5] < o[2] || o[5] < b[2])
            {
                invalidateCaches(target);
                moveTo(target);
                return;
            }
        }
        const float *const c = static_cast<const float *>(target->objectsBox);
        if (c && (target->flags & kNodeCachesInvalid) == 0 && (o[0] < c[0] || c[3] < o[3] || o[1] < c[1] || c[4] < o[4] || o[2] < c[2] || c[5] < o[5]))
            invalidateCaches(target);
    }

    // an object taken off the queue (its visibility parent first)
    void databaseInsertQueued(DatabaseRoot *root, ImpObject *object, u32 mask)
    {
        if (object->flags & 1)
        {
            ImpObject *const parent = object->parentLink ? object->parentLink->parent : nullptr;
            if (handleOf(parent)->databaseId != root->id)
                databaseInsertQueued(root, parent, root->planeMask);
        }
        if ((object->flags & 0x80000000u) == 0x80000000u && handleOf(object)->databaseId == root->id)
            return;
        object->flags |= 0x80000000u;
        handleOf(object)->databaseId = root->id;
        CameraQuery *const q = g_view.query;
        const u32 bit = g_view.cameraBit;
        g_view.flags &= 0xfffffff7u;
        g_view.object = object;
        g_view.f14 = 0;
        if ((g_view.flags & 0x400) == 0x400)
        {
            ++statistic(kStatObjectOcclusionTests);
            if (!objectTestVisible(q, (object->databaseMask & bit) != 0))
            {
                ++statistic(kStatObjectsHidden);
                const u32 cleared = ~bit & object->databaseMask;
                if (object->databaseMask != cleared)
                {
                    ++g_stats.instanceVisibilityChanges;
                    object->databaseMask = cleared;
                }
                return;
            }
            if (((g_view.object->flags >> 17) & 1) && !(mask & 0x80))
                occluderWrite(q->occluders);
        }
        else if (!objectTestVisible(q, true))
        {
            const u32 cleared = ~bit & object->databaseMask;
            if (object->databaseMask != cleared)
            {
                ++g_stats.instanceVisibilityChanges;
                object->databaseMask = cleared;
            }
            return;
        }
        const u32 set = object->databaseMask | bit;
        if (object->databaseMask != set)
        {
            ++g_stats.instanceVisibilityChanges;
            object->databaseMask = set;
        }
        objectVisible(q, mask);
        ++statistic(kStatObjectsVisible);
        if ((g_debugFlags & 0xe02) && (object->databaseMask & bit))
            unimplemented(0x61a043ad, "the debug drawing of the visible objects (the library's debug flags; never set by the client)");
    }

    // the tail of databaseInsert: an object inserted while the database is being walked by a query (its handle already carries
    // the walk's stamp): an unbounded one is visible at once, any other is queued with the walk's plane mask (+0x20)
    void databaseInsertActive(DatabaseRoot *root, ImpObject *object)
    {
        if ((object->flags >> 19) & 1)
        {
            g_view.flags &= 0xfffffff7u;
            g_view.object = object;
            g_view.f14 = 0;
            const u32 set = object->databaseMask | g_view.cameraBit;
            if (object->databaseMask != set)
            {
                ++g_stats.instanceVisibilityChanges;
                object->databaseMask = set;
            }
            objectVisible(g_view.query, root->planeMask);
            return;
        }
        HeapEntry e;
        e.item = object;
        e.flags = root->planeMask & 0x7fffffffu;
        e.key = distanceKey(reinterpret_cast<const float *>(object->cellBox));
        heapPush(e);
    }

    // the query of a cell's database for the current camera
    bool databaseQuery(DatabaseHandle *handle)
    {
        DatabaseRoot *const root = handle->root;
        ++statistic(kStatDatabaseQueries);
        ++root->id;
        if ((g_random.next() & 0x1ff) == 0)
            resetDatabaseGlobals();
        u32 mask = g_view.planeMask;
        if ((g_view.flags & 0x800) != 0x800)
            mask = 0;
        mask &= 0xfffffffdu;
        root->planeMask = mask;
        const double start = timeStampCounter();
        root->active = 1;
        unboundedObjects(root, mask);
        DatabaseNode *const top = root->tree;
        if (top->flags & kNodeCachesInvalid)
        {
            if (!top->links)
                shrinkRoot(root);
            else
            {
                float box[6] = {0, 0, 0, 0, 0, 0};
                const float *const first = reinterpret_cast<const float *>(top->links->object->cellBox);
                std::memcpy(box, first, sizeof(box));
                for (DatabaseLink *l = top->links; l; l = l->nodeNext)
                {
                    const float *const o = reinterpret_cast<const float *>(l->object->cellBox);
                    const float z = belowOrUnordered(box[2], o[2]) ? box[2] : o[2];
                    const float y = belowOrUnordered(box[1], o[1]) ? box[1] : o[1];
                    const float x = belowOrUnordered(box[0], o[0]) ? box[0] : o[0];
                    box[0] = x;
                    box[1] = y;
                    box[2] = z;
                    const float z1 = belowEqualOrUnordered(box[5], o[5]) ? o[5] : box[5];
                    const float y1 = belowEqualOrUnordered(box[4], o[4]) ? o[4] : box[4];
                    const float x1 = belowEqualOrUnordered(box[3], o[3]) ? o[3] : box[3];
                    box[3] = x1;
                    box[4] = y1;
                    box[5] = z1;
                }
                const float *const b = top->box;
                const X87::Rounder r;
                if (!equalOrUnordered((((r.e(b[5]) - b[2]) * (r.e(b[4]) - b[1])) * (r.e(b[3]) - b[0])).v, 0.0))
                {
                    const float z = belowOrUnordered(box[2], b[2]) ? box[2] : b[2];
                    const float y = belowOrUnordered(box[1], b[1]) ? box[1] : b[1];
                    const float x = belowOrUnordered(box[0], b[0]) ? box[0] : b[0];
                    box[0] = x;
                    box[1] = y;
                    box[2] = z;
                    const float z1 = belowEqualOrUnordered(box[5], b[5]) ? b[5] : box[5];
                    const float y1 = belowEqualOrUnordered(box[4], b[4]) ? b[4] : box[4];
                    const float x1 = belowEqualOrUnordered(box[3], b[3]) ? b[3] : box[3];
                    box[3] = x1;
                    box[4] = y1;
                    box[5] = z1;
                }
                growRoot(root, box);
            }
        }
        traverseNodes(root, mask);
        root->active = 0;
        const X87::Rounder r;
        const double budget = ((r.e(timeStampCounter()) - start) * 0.025).v;
        maintainDatabase(root, budget);
        return true;
    }

    // the refined plane test of an object -
    namespace
    {
        // an object whose box crosses the planes of `mask`: visible when its sample point projects into the view (|x|, |y|, |z| <= 1 after the
        // division by w, compared as bits), else when its model box (moved into the cell) is in front of every plane of `mask` (then bit 2 asks for
        // a new sample point).  The portal plane (0x80) always takes the box test.  The database root is not used.
        bool refineObject(DatabaseRoot *, ImpObject *o, u32 mask)
        {
            if ((mask & 0x80) == 0)
            {
                if (o->flags & kObjectNewSamplePoint)
                    objectSamplePointUpdate(o);
                const X87::Rounder r;
                const float *const c = g_view.combined;
                const float *const p = objectSamplePoint(o);
                const Ext w = ((r.e(c[12]) * p[0] + r.e(c[14]) * p[2]) + r.e(c[13]) * p[1]) + c[15];
                if (!belowEqualOrUnordered(w.v, 0.0))
                {
                    const Ext inverse = 1.0 / w;
                    const float x = ((((r.e(c[0]) * p[0] + r.e(c[2]) * p[2]) + r.e(c[1]) * p[1]) + c[3]) * inverse).toFloat();
                    const float y = ((((r.e(c[4]) * p[0] + r.e(c[6]) * p[2]) + r.e(c[5]) * p[1]) + c[7]) * inverse).toFloat();
                    const float z = ((((r.e(c[8]) * p[0] + r.e(c[10]) * p[2]) + r.e(c[9]) * p[1]) + c[11]) * inverse).toFloat();
                    if ((asBits(x) & 0x7fffffffu) <= 0x3f800000u && (asBits(y) & 0x7fffffffu) <= 0x3f800000u && (asBits(z) & 0x7fffffffu) <= 0x3f800000u)
                        return true;
                }
            }
            ++statistic(kStatObjectBoxTests);
            const bool inFront = boxInFrontOfPlanes(*modelBox(o->model), o->objectToCell, g_view.planes, mask);
            if (inFront)
                o->flags |= kObjectNewSamplePoint;
            return inFront;
        }
    }

    // ---- the node occlusion test, and what is not reconstructed (logged when reached) -------------------------------------------------------------------------------
    namespace
    {
        u8 occludeNode(DatabaseRoot *, DatabaseNode *node, u32 mask) { return nodeVisible(node, mask); }
        bool nearPlaneCheck(DatabaseRoot *, ImpObject *)
        {
            unimplemented(0x61a038a0, "the near plane check of an object");
            return true;
        }
        void debugBox(u32, const float *, const float *) { unimplemented(0x61a076c0, "the debug box (the library's debug flags; never set by the client)"); }
    }

    // ---- the merges and splits of the tree (checked by the world traces) --------------------------------------------------------------------------------------
    namespace
    {
        // the objects of a node's links into the set (the inlined insert grows a full set before it looks the value up)
        void collectObjects(PointerSet *set, DatabaseNode *node)
        {
            if (!node)
                return;
            for (DatabaseLink *l = node->links; l; l = l->nodeNext)
            {
                if (set->freeHead == -1)
                    set->rehash(set->capacity * 2);
                set->insert(reinterpret_cast<uptr>(l->object));
            }
        }

        // a subtree's objects
        void collectTree(PointerSet *set, DatabaseNode *node)
        {
            collectObjects(set, node);
            for (DatabaseNode *child : node->children)
                if (child)
                    collectTree(set, child);
        }

        // the children's subtrees removed, their objects linked to the node (each once)
        bool collapseNode(DatabaseRoot *root, DatabaseNode *node)
        {
            PointerSet s;
            s.construct();
            for (DatabaseNode *child : node->children)
                if (child)
                {
                    collectTree(&s, child);
                    destroyTree(root, child);
                }
            const i32 n = s.count;
            if (n != 0)
            {
                uptr *const list = n > 0 ? static_cast<uptr *>(allocate(static_cast<u32>(n) * originalSize<uptr>())) : nullptr;
                s.copyValues(list);
                for (i32 k = 0; k < n; ++k)
                    createLink(node, reinterpret_cast<ImpObject *>(list[k]));
                release(list);
            }
            if (s.buckets != s.inlineBuckets && s.buckets)
            {
                release(s.buckets);
                if (s.entries)
                    release(reinterpret_cast<u8 *>(s.entries) - 0x10);
            }
            return true;
        }

        // the 8-byte entries of the split search: a box side's coordinate on the axis and 0 (a minimum) / 1 (a maximum)
        struct SplitEntry
        {
            float key;
            u32 side;
        };
        void swapSplit(SplitEntry &a, SplitEntry &b)
        {
            const SplitEntry t = a;
            a = b;
            b = t;
        }

        // the entries [first, end) sorted by key (a quicksort with the median of three, insertion sort below 16)
        void sortSplit(SplitEntry *e, i32 first, i32 end)
        {
            while (end - first > 15)
            {
                i32 high = end - 2;
                i32 middle = static_cast<i32>(static_cast<u32>(first + end) >> 1);
                i32 low = first;
                if (e[high].key < e[first].key)
                {
                    low = high;
                    high = first;
                }
                if (e[middle].key < e[low].key)
                    middle = low;
                if (e[high].key < e[middle].key)
                    middle = high;
                swapSplit(e[end - 1], e[middle]);
                const float pivot = e[end - 1].key;
                i32 i = first - 1;
                i32 j = end - 1;
                if (i < j)
                {
                    do
                    {
                        do
                            ++i;
                        while (e[i].key < pivot);
                        do
                            --j;
                        while (pivot < e[j].key);
                        swapSplit(e[i], e[j]);
                    } while (i < j);
                }
                const SplitEntry t = e[j];
                e[j] = e[i];
                e[i] = e[end - 1];
                e[end - 1] = t;
                if (i - first > 1)
                    sortSplit(e, first, i);
                if (end - i - 1 < 2)
                    return;
                first = i + 1;
            }
            SplitEntry *const base = e + first;
            const i32 n = end - first;
            for (i32 k = 1; k < n; ++k)
            {
                if (!(base[k].key < base[k - 1].key))
                    continue;
                const SplitEntry v = base[k];
                i32 m = k;
                do
                {
                    if (base[m - 1].key <= v.key)
                        break;
                    base[m] = base[m - 1];
                    --m;
                } while (m != 0);
                base[m] = v;
            }
        }

        // the half surface of a box (xy + (x + y) z), the cost measure of the split search
        // (the right box's z extent is stored as a float first, the left box's stays in the register: equal at 24 bits)
        X87::Ext halfSurface(const X87::Rounder &r, const float b[6], bool storedZ)
        {
            const X87::Ext x = r.e(b[3]) - b[0];
            const X87::Ext y = r.e(b[4]) - b[1];
            X87::Ext z = r.e(b[5]) - b[2];
            if (storedZ)
                z = r.e(z.toFloat());
            return (y + x) * z + y * x;
        }

        // the split of a node's box that costs least (each axis, every box side inside the middle 98 %), false when no split beats the unsplit
        // node (count * its half surface * 1.9) or keeps at most count * ratio objects on both sides
        bool chooseSplit(float *position, u8 *axis, float ratio, const float *box, const float *boxes, i32 count)
        {
            if (count <= 0)
                return false;
            const X87::Rounder r;
            const float n = static_cast<float>(count);
            const float limit = (r.e(n) * ratio).toFloat();
            *axis = 0;
            *position = box[0];
            const i32 maximum = floorOfFloat(&limit);
            float best;
            {
                const X87::Ext x = r.e(box[3]) - box[0];
                const X87::Ext y = r.e(box[4]) - box[1];
                const X87::Ext z = r.e(box[5]) - box[2];
                best = ((((y + x) * z) + y * x) * n * static_cast<double>(asFloat(kFloat1_9Bits))).toFloat();
            }
            const i32 entries = count * 2;
            SplitEntry *const e = static_cast<SplitEntry *>(g_temporary.push(count * 0x10));
            bool found = false;
            for (u32 k = 0; k < 3; ++k)
            {
                const X87::Ext extent = r.e(box[3 + k]) - box[k];
                if (belowEqualOrUnordered(extent.v, static_cast<double>(asFloat(kFloat1em10Bits))))
                    continue;
                const X87::Ext margin = extent * static_cast<double>(asFloat(kFloat0_01Bits));
                const float low = (margin + box[k]).toFloat();
                const float high = (r.e(box[3 + k]) - margin).toFloat();
                for (i32 j = 0; j < count; ++j)
                {
                    e[2 * j].key = boxes[6 * j + k];
                    e[2 * j].side = 0;
                    e[2 * j + 1].key = boxes[6 * j + 3 + k];
                    e[2 * j + 1].side = 1;
                }
                sortSplit(e, 0, entries);
                float left[6], right[6];
                std::memcpy(left, box, sizeof(left));
                std::memcpy(right, box, sizeof(right));
                i32 inLeft = 0, inRight = count;
                for (i32 i = 0; i < entries; ++i)
                {
                    float split;
                    if (i == entries - 1)
                        split = e[i].key;
                    else
                        split = ((r.e(e[i + 1].key) + e[i].key) * 0.5).toFloat();
                    if (!belowEqualOrUnordered(split, low) && belowOrUnordered(split, high))
                    {
                        left[3 + k] = split;
                        right[k] = split;
                        if (inRight + inLeft <= maximum)
                        {
                            const X87::Ext a = halfSurface(r, left, false) * static_cast<double>(inLeft);
                            const X87::Ext b = halfSurface(r, right, true) * static_cast<double>(inRight);
                            const X87::Ext sum = b + a;
                            const float cost = (sum + sum).toFloat();
                            if (belowEqualOrUnordered(cost, best))
                            {
                                *axis = static_cast<u8>(k);
                                best = cost;
                                *position = split;
                                found = true;
                            }
                        }
                    }
                    if (e[i].side == 0)
                        ++inLeft;
                    else
                        --inRight;
                }
            }
            g_temporary.pop();
            return found;
        }
    }

    // ---- an object against a node's box (checked by the world traces) -----------------------------------------------------------------------------------------------
    namespace
    {
        using X87::Ext;

        // does a model's box (moved by the object's matrix) touch an axis-aligned box?  (DpvsGeometry.cpp)
        bool modelBoxTouches(const Matrix3x4 &modelBoxMatrix, const Matrix3x4 &objectToCell, const float *box)
        {
            return modelBoxTouchesBox(modelBoxMatrix, objectToCell, box);
        }
        // does an object touch a box (its own box first; inside: yes; else its model box)
        bool objectTouches(ImpObject *o, const float box[6])
        {
            if (o->flags & 8)
                objectBoundsExact(o);
            const float *const ob = reinterpret_cast<const float *>(o->cellBox);
            if (!(ob[0] < box[3]) || !(ob[1] < box[4]) || !(ob[2] < box[5]))
                return false;
            if (!(ob[3] > box[0]) || !(ob[4] > box[1]) || !(ob[5] > box[2]))
                return false;
            if (box[0] <= ob[0] && ob[3] <= box[3] && box[1] <= ob[1] && ob[4] <= box[4] && box[2] <= ob[2] && ob[5] <= box[5])
                return true;
            return modelBoxTouches(*modelBox(o->model), o->objectToCell, box);
        }

        // a link of an inner node moved down to the child (or both children) its object's box reaches; an object reaching both stays above while it
        // has many links (16), or with Object::set(...) bit 8 the children's halves are tested against the object's model
        void pushLinkDown(DatabaseRoot *root, DatabaseLink *link)
        {
            DatabaseNode *const node = link->node;
            const float split = node->splitPosition;
            ImpObject *const o = link->object;
            const u32 axis = (node->split >> 1) & 3;
            const float *const ob = reinterpret_cast<const float *>(o->cellBox);
            u32 sides = ob[axis] <= split ? 1u : 0u;
            if (split < ob[3 + axis])
                sides |= 2;
            const auto linkCount = [o]() {
                i32 n = 0;
                for (DatabaseLink *l = o->links; l; l = l->objectNext)
                    ++n;
                return n;
            };
            if (sides == 3)
            {
                bool counted = true;
                if ((o->flags >> 8) & 1)
                {
                    float left[6], right[6];
                    std::memcpy(left, node->box, sizeof(left));
                    std::memcpy(right, node->box, sizeof(right));
                    left[3 + axis] = split;
                    right[axis] = split;
                    if (!objectTouches(o, left))
                        sides = 2;
                    if (!objectTouches(o, right))
                        sides &= 0xfffffffdu;
                    if (sides == 0)
                    {
                        if (objectTouches(o, node->box))
                            return;
                        if (o->links && linkCount() >= 2)
                            destroyLink(link);
                        return;
                    }
                    counted = sides == 3;
                }
                if (counted && o->links && linkCount() > 0xf)
                    return;
            }
            for (int side = 0; side < 2; ++side)
            {
                if (!(sides & (1u << side)))
                    continue;
                DatabaseNode *child = node->children[side];
                if (!child)
                    child = createNode(root, node, side);
                if (!link)
                    createLink(child, o);
                else
                {
                    moveLink(child, link);
                    link = nullptr;
                }
            }
        }
    }
}
