// TerrainQuadTree.h -- the quad tree of terrain chunks (ProceduralTerrainAppearance chunks live on the nodes; the client selects the renderable ones).
//
//
// Node layout (static_assert below):
//   +0x00 short x, +0x02 short z, +0x04 short size (chunk space; size is a power of two)
//   +0x06 uint16 flags: bits 0..1 childIndex, bit 2 world extent initialised, bits 3..6 hasLargerNeighborFlags, bit 7 selectedForRender, bit 8 outsideBuildRange
//   +0x08 float minChunkWidthInMeters    +0x0c Chunk *chunk    +0x10 Node *subNodes[4]    +0x20 Node *parent    +0x24 Node *neighbors[4]
//   0x34 int numberOfChunks  +0x38 BoxExtent worldExtent (0x34)  sizeof 0x6c = the element size of the node block manager
// The nodes come from a MemoryBlockManager "TerrainQuadTree::Node memoryBlockManager" (private blocks of 256 elements); the original re-installs it in every TerrainQuadTree
// constructor and removes it in every destructor.  Here the manager is reference counted, so a second tree does not disturb the first one.
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_TERRAINQUADTREE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_TERRAINQUADTREE_H

#include "BoxExtent.h"
#include "ProceduralTerrainAppearance.h"
#include "Vector.h"

#include <cstddef>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class TerrainQuadTree
{
public:
    class Node
    {
    public:
        static void install();
        static void remove();
        static void *operator new(size_t size);
        static void *operator new(size_t size, void *placement)
        {
            (void)size;
            return placement;
        }
        static void operator delete(void *pointer);
        static void operator delete(void *, void *) {}

        // neighbours (holds the reverse directions 2, 3, 0, 1)
        enum { NORTH = 0, WEST = 1, SOUTH = 2, EAST = 3, NUM_NEIGHBORS = 4 };
        // quadrants
        enum { NORTHEAST = 0, NORTHWEST = 1, SOUTHWEST = 2, SOUTHEAST = 3 };
        // half quadrants
        enum { ENE = 0, NNE = 1, NNW = 2, WNW = 3, WSW = 4, SSW = 5, SSE = 6, ESE = 7 };
        enum { MAX_SIZE = 1 << 14 };

        static const int REVERSE_DIRECTIONS[4];
        static const int OPPOSITE_QUADRANTS[4];
        static const int OPPOSITE_HALFQUADRANTS[8];

        Node(int newX, int newZ, int newSize, float theMinChunkWidthInMeters);
        ~Node();

        void destroyNode(Node *node);
        void removeNode(Node *node);
        void addNode(Node *node, int quadrant);
        Node *addChunk(ProceduralTerrainAppearance::Chunk *newChunk, int chunkSize);

        int removeSubNodes(bool deleteChunks);
        int removeSubNodeChunks(bool deleteChunks, bool recurse = true);
        void removeChunk(ProceduralTerrainAppearance::Chunk *aChunk, bool deleteChunk);
        void pruneTree();

        Node *findChunkNode(const ProceduralTerrainAppearance::Chunk *aChunk, int ax, int az, int chunkSize);
        bool hasChunk(const ProceduralTerrainAppearance::Chunk *aChunk, int ax, int az, int chunkSize);
        Node *findFirstRenderableLowerNeighbor(const Node *otherNode, int dir);
        Node *findFirstRenderablePeerNeighbor(const Node *otherNode, int dir);
        Node *findNode(int ax, int az, int asize);

        const Node *findFirstRenderableNode(const Vector &position) const;
        Node *findFirstRenderableNode(const Vector &position);
        const Node *findFirstRenderableNode(int ax, int az) const;
        Node *findFirstRenderableNode(int ax, int az);

        bool nodeEncloses(int ax, int az) const;
        int getQuadrant(int ax, int az) const;
        int getQuadrant(const Vector &v) const;
        int getHalfQuadrant(int ax, int az) const;
        int getHalfQuadrant(const Vector &v) const;

        // The squared distance from a position to the node's world extent.  The original returns it in the x87 register (extended precision); distanceSquaredExtended is that value.
        float getDistanceSquared(const Vector &v) const;
        double getDistanceSquaredExtended(const Vector &position) const;

        const Node *getNeighbor(int index) const { return m_neighbors[index]; }
        Node *getNeighbor(int index) { return m_neighbors[index]; }

        // ---- trivial inline members (no standalone functions in the original) ----
        const BoxExtent &getBoxExtent() const { return m_worldExtent; }
        bool isBoxExtentInitialized() const { return m_worldExtentInitialized; }
        const ProceduralTerrainAppearance::Chunk *getChunk() const { return m_chunk; }
        ProceduralTerrainAppearance::Chunk *getChunk() { return m_chunk; }
        int getX() const { return m_x; }
        int getZ() const { return m_z; }
        int getSize() const { return m_size; }
        int getNumberOfChunks() const { return m_numberOfChunks; }
        unsigned getChildIndex() const { return m_childIndex; }
        Node *getParent() { return m_parent; }
        const Node *getParent() const { return m_parent; }
        Node *getSubNode(int which) const { return m_subNodes[which]; }
        bool isSelectedForRender() const { return m_selectedForRender; }
        void setSelectedForRender(bool selected) { m_selectedForRender = selected; }
        bool getHasLargerNeighbor(int direction) const { return 0 != (m_hasLargerNeighborFlags & (1u << direction)); }
        void setHasLargerNeighbor(int direction, bool hasLargerNeighbor);
        void clearHasLargerNeighbors() { m_hasLargerNeighborFlags = 0; }
        bool getHasAnyLargerNeighbors() const { return m_hasLargerNeighborFlags != 0; }
        unsigned getHasLargerNeighbors() const { return m_hasLargerNeighborFlags; }
        bool isOutsideBuildRange() const { return m_outsideBuildRange; }
        void setOutsideBuildRange(bool outsideBuildRange) { m_outsideBuildRange = outsideBuildRange; }
        float getMinChunkWidthInMeters() const { return m_minChunkWidthInMeters; }

    private:
        Node();
        Node(const Node &);
        Node &operator=(const Node &);

        int internalRemoveSubNodes(bool deleteChunks);
        int internalRemoveSubNodeChunks(bool deleteChunks, bool recurse) const;

        short m_x;                                  // +0x00
        short m_z;                                  // +0x02
        short m_size;                               // +0x04
        unsigned short m_childIndex : 2;            // +0x06 bits 0..1
        unsigned short m_worldExtentInitialized : 1;   // bit 2
        unsigned short m_hasLargerNeighborFlags : 4;   // bits 3..6
        unsigned short m_selectedForRender : 1;     // bit 7
        unsigned short m_outsideBuildRange : 1;     // bit 8
        float m_minChunkWidthInMeters;              // +0x08
        ProceduralTerrainAppearance::Chunk *m_chunk;   // +0x0c
        Node *m_subNodes[4];                        // +0x10
        Node *m_parent;                             // +0x20
        Node *m_neighbors[4];                       // +0x24
        int m_numberOfChunks;                       // +0x34
        BoxExtent m_worldExtent;                    // +0x38
    };

    // The iterator stack (getIterator stores s[0] = 0, s[1] = top node, depth = 1: 65 words).  The traversal orders are the tables.
    class IteratorConstants
    {
    public:
        static const int ORDER_PRE[4];
        static const int ORDER_ENE[4];
        static const int ORDER_NNE[4];
        static const int ORDER_NNW[4];
        static const int ORDER_WNW[4];
        static const int ORDER_WSW[4];
        static const int ORDER_SSW[4];
        static const int ORDER_SSE[4];
        static const int ORDER_ESE[4];
        static const int *const HALF_QUADRANT_ORDERS[8];
    };

    template <class T>
    class IteratorTemplate
    {
    public:
        explicit IteratorTemplate(T node) : depth(1)
        {
            s[0] = nullptr;
            s[1] = node;
        }
        void reset(T node)
        {
            s[1] = node;
            depth = 1;
        }
        void push(T node) { s[++depth] = node; }
        T advance() { return s[--depth]; }
        bool isEmpty() const { return depth == 0; }
        T getCurNode() { return s[depth]; }
        T descend(const int *theOrder = IteratorConstants::ORDER_PRE)
        {
            T node = s[depth--];
            for (int i = 3; i >= 0; --i)
            {
                const int index = theOrder[i];
                if (node->getSubNode(index))
                    push(node->getSubNode(index));
            }
            return s[depth];
        }
        T descendOneChild(int index)
        {
            T node = s[depth--];
            if (node->getSubNode(index))
                push(node->getSubNode(index));
            return getCurNode();
        }

    private:
        IteratorTemplate();
        enum { maxDepth = 64 };
        T s[maxDepth];
        int depth;
    };
    typedef IteratorTemplate<Node *> Iterator;
    typedef IteratorTemplate<const Node *> ConstIterator;

public:
    static void setUseDistance2d(bool useDistance2d);
    static bool getUseDistance2d();

    TerrainQuadTree(int maxsize, float theMinChunkWidthInMeters);
    ~TerrainQuadTree();

    Node *getTopNode() { return m_nodes; }
    const Node *getTopNode() const { return m_nodes; }
    Iterator getIterator() const { return Iterator(m_nodes); }
    Node *addChunk(ProceduralTerrainAppearance::Chunk *chunk, int chunkSize);
    void removeChunk(ProceduralTerrainAppearance::Chunk *chunk, bool deleteChunk);
    int getNumberOfChunks() const;
    void pruneTree();
    ProceduralTerrainAppearance::Chunk *findChunk(int ax, int az, int chunkSize) const;
    Node *findChunkNode(int ax, int az, int chunkSize) const;
    bool hasChunk(int ax, int az, int chunkSize) const;

private:
    TerrainQuadTree();
    TerrainQuadTree(const TerrainQuadTree &);
    TerrainQuadTree &operator=(const TerrainQuadTree &);

    Node *m_nodes;     // +0
};

SWG_ORIGINAL_LAYOUT(sizeof(TerrainQuadTree::Node) == 0x6c, "TerrainQuadTree::Node is 0x6c bytes (the node block manager element size)");

#endif
