// dpvs.dll: a cell's spatial database (the node tree, the object links), the library's random generator
// DpvsDatabase.h
//
#ifndef SWG_THIRD_PARTY_DPVS_DPVSDATABASE_H
#define SWG_THIRD_PARTY_DPVS_DPVSDATABASE_H

#include "DpvsObjects.h"

namespace dpvs
{
    // the generator: a lagged additive generator over 11 words (seeded by the static initialiser with -1)
    struct RandomGenerator
    {
        i32 a;                             // +0x00
        i32 b;                             // +0x04
        u32 state[11];                     // +0x08
        void seed(u32 value);
        u32 next();
        float nextUnit();                  // [0, 1) from the 23 low bits
    };
    extern RandomGenerator g_random;

    // ---- the node tree ---------------------------------------------------------------------------------------------------------------------------------------------------
    struct DatabaseNode;
    struct DatabaseLink
    {
        ImpObject *object;                 // +0x00
        DatabaseLink *nodeNext;            // +0x04: the node's links
        DatabaseLink *nodePrevious;        // +0x08
        DatabaseNode *node;                // +0x0c
        DatabaseLink *objectNext;          // +0x10: the object's links (ImpObject::links)
        DatabaseLink *objectPrevious;      // +0x14
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DatabaseLink) == 0x18, "DatabaseLink");
    DPVS_ORIGINAL_SIZE(DatabaseLink, 0x18);

    struct DatabaseNode
    {
        u8 flags;                          // +0x00: 0x80 the side in the parent, kNode... below (0x60, 0x10, 0x08, 0x04), 0x01 visible at its last occlusion test
        u8 split;                          // +0x01: 1, the split axis in bits 1-2
        u8 hasParent;                      // +0x02
        u8 f03;
        DatabaseNode *children[2];         // +0x04
        DatabaseLink *links;               // +0x0c
        void *objectCache;                 // +0x10: the node's objects as an array (ImpObject *), made by the walk; null until needed
        i32 linkCount;                     // +0x14
        float splitPosition;               // +0x18
        void *objectsBox;                  // +0x1c: a leaf's box around its objects, within `box` (6 floats); null: `box` is used
        DatabaseNode *parent;              // +0x20
        float ownCost;                     // +0x24: 30000 + the cost of the node's own objects (cost + 0.3 x writeCost each)
        float subtreeCost;                 // 0x28: ownCost + the subtreeCost of the children (sums both again when marked stale)
        float center[3];                   // +0x2c
        DatabaseNode *listPrevious;        // +0x38: the database's node list
        DatabaseNode *listNext;            // +0x3c
        float box[6];                      // +0x40: min, max
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DatabaseNode) == 0x58, "DatabaseNode");
    DPVS_ORIGINAL_SIZE(DatabaseNode, 0x58);
    // DatabaseNode::flags
    constexpr u8 kNodeOwnCostStale = 0x04;     // ownCost has to be summed again from the node's links
    constexpr u8 kNodeCostStale = 0x08;        // a cost changed below the node (marks the parents): subtreeCost has to be summed again
    constexpr u8 kNodeCachesInvalid = 0x10;    // objectCache and objectsBox were dropped; the node's update clears it
    constexpr u8 kNodeChildren = 0x60;         // the children present (0x20 children[0], 0x40 children[1])

    struct DatabaseRoot
    {
        u32 id;                            // +0x00: (random & 0xff) + 1; the objects in this database carry it in their handle's +4
        i32 objectCount;                   // +0x04
        DatabaseNode *tree;                // +0x08
        DatabaseNode *unbounded;           // +0x0c: the node of the objects with Object::set(7)
        i32 nodeCount;                     // +0x10
        DatabaseNode *nodesHead;           // +0x14
        DatabaseNode *nodesTail;           // +0x18
        u8 maintaining;                    // 0x1c: 1 inside (only written)
        u8 pad1d[3];
        u32 planeMask;                     // 0x20: the clip plane mask of the walk under way, given to the objects inserted during it
        u8 active;                         // +0x24
        u8 pad25[3];
    };
    SWG_ORIGINAL_LAYOUT(sizeof(DatabaseRoot) == 0x28, "DatabaseRoot");
    DPVS_ORIGINAL_SIZE(DatabaseRoot, 0x28);

    struct DatabaseHandle
    {
        DatabaseRoot *root;                // the 4-byte object a cell allocates
    };
    DPVS_ORIGINAL_SIZE(DatabaseHandle, 4);

    // the nodes and links (DpvsDatabase.cpp; shared with the traversal of the visibility query, DpvsTraversal.cpp)
    void markParents(DatabaseNode *node);
    void addCost(DatabaseNode *node, float cost);
    void invalidateCaches(DatabaseNode *node);
    void appendNode(DatabaseRoot *root, DatabaseNode *node);
    void setCenter(DatabaseNode *node);
    DatabaseNode *createNode(DatabaseRoot *root, DatabaseNode *parent, int side);
    DatabaseLink *createLink(DatabaseNode *node, ImpObject *object);
    void destroyLink(DatabaseLink *link);
    void destroyNode(DatabaseRoot *root, DatabaseNode *node);
    void destroyTree(DatabaseRoot *root, DatabaseNode *node);
    void resetDatabaseGlobals();

    // the priority queue of the traversal (entries {item, plane mask | 0x80000000 for a node, key}); the top is removed lazily (`pending`)
    struct HeapEntry
    {
        void *item;
        u32 flags;
        u32 key;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(HeapEntry) == 0xc, "HeapEntry");
    DPVS_ORIGINAL_SIZE(HeapEntry, 0xc);
    struct DatabaseHeap
    {
        HeapEntry *data;                   // allocated with a 0x10-byte header
        i32 capacity;
        i32 count;
        u8 pending;                        // the top has been handed out and is removed by the next push / pop
    };
    extern DatabaseHeap g_databaseHeap;
    extern PointerSet g_databaseSet;

    void constructDatabase(DatabaseHandle *self);
    void destroyDatabase(DatabaseHandle *self);
    void databaseInsert(DatabaseHandle *self, ImpObject *object);
    void databaseRemove(DatabaseHandle *self, ImpObject *object);
    void databaseInsertActive(DatabaseRoot *root, ImpObject *object); // the tail of while a query walks the database (DpvsTraversal.cpp)

    extern i32 g_nodeCount;
    extern i32 g_linkCount;
}

#endif
