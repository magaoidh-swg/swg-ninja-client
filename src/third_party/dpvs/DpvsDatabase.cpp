// dpvs.dll: a cell's spatial database (node tree, object links) and the library's random generator
// DpvsDatabase.cpp
//
#include "DpvsDatabase.h"

#include "DpvsLibrary.h"

#include "../../shared/foundation/X87Precision.h"

namespace dpvs
{
    RandomGenerator g_random;
    i32 g_nodeCount = 0;
    i32 g_linkCount = 0;

    // a pointer set of the database code, and the traversal heap (both reset)
    PointerSet g_databaseSet;
    DatabaseHeap g_databaseHeap = {nullptr, 0, 0, 0};

    namespace
    {

        struct StaticInitialisers
        {
            StaticInitialisers()
            {
                g_databaseSet.construct();         // the set, and its array zeroed
                g_random.seed(0xffffffffu);
            }
        } s_initialisers;
    }

    // ---- the generator ----------------------------------------------------------------------------------------------------------------------------------------------------

    void RandomGenerator::seed(u32 value)
    {
        u32 x = value ? value : 0xffffffffu;
        for (u32 &s : state)
        {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            s = x;
        }
        a = 0;
        b = 7;
        for (int i = 0; i < 9; ++i)
            next();
    }

    u32 RandomGenerator::next()
    {
        const u32 sum = state[a] + state[b];
        state[a] = (sum << 13) | (sum >> 19);
        const u32 r = state[a];
        const i32 na = a - 1;
        a = na + ((na >> 31) & 0xb);
        const i32 nb = b - 1;
        b = nb + ((nb >> 31) & 0xb);
        return r;
    }

    float RandomGenerator::nextUnit()
    {
        const u32 r = next();
        const u32 bits = (r & 0x7fffffu) | 0x3f800000u;
        float f;
        std::memcpy(&f, &bits, 4);
        const X87::Rounder q;
        return static_cast<float>(q(static_cast<double>(f) - 1.0));
    }

    // ---- nodes and links (shared with the traversal, DpvsDatabase.h) -------------------------------------------------------------------------------------------------
        // the parents up to the first one already marked get flag 8
        void markParents(DatabaseNode *node)
        {
            for (DatabaseNode *p = node->parent; p; p = node->parent)
            {
                if (p->flags & kNodeCostStale)
                    return;
                p->flags |= kNodeCostStale;
                node = p;
            }
        }

        // the compare with 0: equal or unordered returns
        void addCost(DatabaseNode *node, float cost)
        {
            if (!(cost < 0.0f || cost > 0.0f))
                return;
            const X87::Rounder q;
            node->ownCost = static_cast<float>(q(static_cast<double>(cost) + node->ownCost));
            node->subtreeCost = static_cast<float>(q(static_cast<double>(cost) + node->subtreeCost));
            markParents(node);
        }

        void invalidateCaches(DatabaseNode *node)
        {
            if (node->objectCache)
            {
                release(node->objectCache);
                node->objectCache = nullptr;
            }
            if (node->objectsBox)
            {
                release(node->objectsBox);
                node->objectsBox = nullptr;
            }
            node->flags |= kNodeCachesInvalid;
        }

        // the node to the end of the database's node list
        void appendNode(DatabaseRoot *root, DatabaseNode *node)
        {
            if (node->listPrevious)
                node->listPrevious->listNext = node->listNext;
            if (node->listNext)
                node->listNext->listPrevious = node->listPrevious;
            if (node == root->nodesHead)
                root->nodesHead = node->listNext;
            if (node == root->nodesTail)
                root->nodesTail = node->listPrevious;
            node->listPrevious = nullptr;
            node->listNext = nullptr;
            DatabaseNode *const tail = root->nodesTail;
            node->listPrevious = tail;
            node->listNext = nullptr;
            if (tail)
            {
                tail->listNext = node;
                root->nodesTail = node;
                return;
            }
            root->nodesHead = node;
            root->nodesTail = node;
        }

        void setCenter(DatabaseNode *node)
        {
            const X87::Rounder q;
            const float *const b = node->box;
            const double cx = q(q(static_cast<double>(b[3]) + b[0]) * 0.5);
            node->center[1] = static_cast<float>(q(q(static_cast<double>(b[4]) + b[1]) * 0.5));
            node->center[2] = static_cast<float>(q(q(static_cast<double>(b[5]) + b[2]) * 0.5));
            node->center[0] = static_cast<float>(cx);
        }

        // a node (a child of parent on side `side`, or the tree's root)
        DatabaseNode *createNode(DatabaseRoot *root, DatabaseNode *parent, int side)
        {
            DatabaseNode *const node = static_cast<DatabaseNode *>(allocate(originalSize<DatabaseNode>()));
            if (node)
            {
                std::memset(&node->center, 0, sizeof(node->center));
                std::memset(&node->box, 0, sizeof(node->box));
            }
            std::memset(node, 0, sizeof(DatabaseNode));
            node->split = static_cast<u8>((node->split & 0xf9) | 1);
            node->objectsBox = nullptr;
            node->objectCache = nullptr;
            node->splitPosition = 0.0f;
            node->ownCost = 0.0f;
            node->subtreeCost = 0.0f;
            node->parent = parent;
            node->flags = static_cast<u8>((node->flags & kNodeChildren) | (static_cast<u8>(side) << 7) | (kNodeOwnCostStale | kNodeCostStale | kNodeCachesInvalid));
            node->hasParent = 1;
            node->listPrevious = nullptr;
            node->listNext = nullptr;
            if (!parent)
                node->hasParent = 0;
            else
            {
                parent->children[side] = node;
                parent->flags |= static_cast<u8>(((1u << (side & 0x1f)) & 3u) << 5);
                float box[6];
                std::memcpy(box, parent->box, sizeof(box));
                const int axis = (parent->split >> 1) & 3;
                if (side == 0)
                    box[axis + 3] = parent->splitPosition;
                else
                    box[axis] = parent->splitPosition;
                std::memcpy(node->box, box, sizeof(box));
            }
            setCenter(node);
            appendNode(root, node);
            if (!parent)
                root->tree = node;
            ++root->nodeCount;
            ++g_stats.nodesCreated;
            ++g_nodeCount;
            return node;
        }

        // a link of object into node
        DatabaseLink *createLink(DatabaseNode *node, ImpObject *object)
        {
            DatabaseLink *const link = static_cast<DatabaseLink *>(allocate(originalSize<DatabaseLink>()));
            link->node = node;
            link->object = object;
            link->nodePrevious = nullptr;
            link->nodeNext = node->links;
            if (node->links)
                node->links->nodePrevious = link;
            link->objectPrevious = nullptr;
            link->objectNext = object->links;
            if (object->links)
                object->links->objectPrevious = link;
            object->links = link;
            ++node->linkCount;
            node->links = link;
            invalidateCaches(node);
            const X87::Rounder q;
            addCost(node, static_cast<float>(q(q(static_cast<double>(object->writeCost) * static_cast<double>(0.3f)) + object->cost)));
            ++g_stats.linksCreated;
            ++g_linkCount;
            return link;
        }

        void destroyLink(DatabaseLink *link)
        {
            ImpObject *const object = link->object;
            DatabaseNode *const node = link->node;
            const X87::Rounder q;
            addCost(node, static_cast<float>(q(-static_cast<double>(object->cost) - q(static_cast<double>(object->writeCost) * static_cast<double>(0.3f)))));
            if (!link->nodePrevious)
                node->links = link->nodeNext;
            else
                link->nodePrevious->nodeNext = link->nodeNext;
            if (link->nodeNext)
                link->nodeNext->nodePrevious = link->nodePrevious;
            if (!link->objectPrevious)
                object->links = link->objectNext;
            else
                link->objectPrevious->objectNext = link->objectNext;
            if (link->objectNext)
                link->objectNext->objectPrevious = link->objectPrevious;
            --node->linkCount;
            invalidateCaches(node);
            release(link);
            --g_linkCount;
            ++g_stats.linksDestroyed;
        }

        void destroyNode(DatabaseRoot *root, DatabaseNode *node)
        {
            markParents(node);
            --root->nodeCount;
            --g_nodeCount;
            while (node->links)
                destroyLink(node->links);
            DatabaseNode *const parent = node->parent;
            if (!parent)
                root->tree = nullptr;
            else
            {
                const u32 side = node->flags >> 7;
                parent->children[side] = nullptr;
                parent->flags &= static_cast<u8>((~(1u << side) << 5) | 0x9fu);
                invalidateCaches(parent);
            }
            release(node->objectCache);
            if (node->listPrevious)
                node->listPrevious->listNext = node->listNext;
            if (node->listNext)
                node->listNext->listPrevious = node->listPrevious;
            if (node == root->nodesHead)
                root->nodesHead = node->listNext;
            if (node == root->nodesTail)
                root->nodesTail = node->listPrevious;
            void *const cache = node->objectsBox;
            node->listPrevious = nullptr;
            node->listNext = nullptr;
            if (cache)
                release(cache);
            release(node);
            ++g_stats.nodesDestroyed;
        }

        void destroyTree(DatabaseRoot *root, DatabaseNode *node)
        {
            if (!node)
                return;
            if (node->flags & kNodeChildren)
                for (DatabaseNode *child : node->children)
                    if (child)
                        destroyTree(root, child);
            destroyNode(root, node);
        }

        void resetDatabaseGlobals()
        {
            PointerSet &s = g_databaseSet;
            if (s.buckets != s.inlineBuckets)
                release(s.buckets);
            if (s.entries != s.inlineEntries && s.entries)
                release(reinterpret_cast<u8 *>(s.entries) - 0x10);
            s.buckets = nullptr;
            s.entries = nullptr;
            s.capacity = 0;
            s.count = 0;
            s.freeHead = -1;
            s.rehash(8);
            if (g_databaseHeap.capacity)
            {
                if (g_databaseHeap.data)
                    release(reinterpret_cast<u8 *>(g_databaseHeap.data) - 0x10);
                g_databaseHeap.data = nullptr;
                g_databaseHeap.capacity = 0;
            }
            g_databaseHeap.count = 0;
            g_databaseHeap.pending = 0;
        }

    void constructDatabase(DatabaseHandle *self)
    {
        DatabaseRoot *const root = static_cast<DatabaseRoot *>(allocate(originalSize<DatabaseRoot>()));
        if (!root)
        {
            self->root = nullptr;
            return;
        }
        root->objectCount = 0;
        root->id = (g_random.next() & 0xff) + 1;
        root->nodeCount = 0;
        root->tree = nullptr;
        root->nodesHead = nullptr;
        root->nodesTail = nullptr;
        root->maintaining = 0;
        root->active = 0;
        root->planeMask = 0;
        createNode(root, nullptr, 0);
        DatabaseNode *const unbounded = static_cast<DatabaseNode *>(allocate(originalSize<DatabaseNode>()));
        if (unbounded)
        {
            std::memset(&unbounded->center, 0, sizeof(unbounded->center));
            std::memset(&unbounded->box, 0, sizeof(unbounded->box));
        }
        root->unbounded = unbounded;
        std::memset(unbounded, 0, sizeof(DatabaseNode));
        unbounded->hasParent = 0;
        unbounded->flags = static_cast<u8>((unbounded->flags & kNodeChildren) | (kNodeOwnCostStale | kNodeCostStale | kNodeCachesInvalid));
        unbounded->split = static_cast<u8>((unbounded->split & 0xf9) | 1);
        setCenter(unbounded);
        ++root->nodeCount;
        ++g_nodeCount;
        DPVS::Library::checkConsistency();
        self->root = root;
    }

    void destroyDatabase(DatabaseHandle *self)
    {
        DatabaseRoot *const root = self->root;
        if (!root)
            return;
        DPVS::Library::checkConsistency();
        destroyTree(root, root->tree);
        destroyNode(root, root->unbounded);
        resetDatabaseGlobals();
        release(root);
    }

    void databaseInsert(DatabaseHandle *self, ImpObject *object)
    {
        DatabaseRoot *const root = self->root;
        ++root->objectCount;
        DatabaseNode *node;
        if (!((object->flags >> 19) & 1))
        {
            if (object->databaseMask != 0)
            {
                ++g_stats.instanceVisibilityChanges;
                object->databaseMask = 0;
            }
            handleOf(object)->databaseId = root->id;
            object->flags &= 0x7fffffffu;
            node = root->tree;
        }
        else
        {
            if (object->databaseMask != 0xffffffffu)
            {
                ++g_stats.instanceVisibilityChanges;
                object->databaseMask = 0xffffffffu;
            }
            handleOf(object)->databaseId = root->id;
            object->flags &= 0x7fffffffu;
            node = root->unbounded;
        }
        createLink(node, object);
        if (root->active)
            databaseInsertActive(root, object);
        ++g_stats.instanceInserts;
    }

    void databaseRemove(DatabaseHandle *self, ImpObject *object)
    {
        DatabaseRoot *const root = self->root;
        if (!object || !object->links)
            return;
        do
            destroyLink(object->links);
        while (object->links);
        object->flags |= 0x80000000u;
        handleOf(object)->databaseId = root->id;
        --root->objectCount;
        ++g_stats.instanceRemoves;
    }
}
