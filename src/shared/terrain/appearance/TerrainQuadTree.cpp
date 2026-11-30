// TerrainQuadTree.cpp -- see TerrainQuadTree.h.
#include "TerrainQuadTree.h"

#include "Fatal.h"
#include "MemoryBlockManager.h"
#include "Rectangle2d.h"
#include "Report.h"
#include "Vector2d.h"
#include "ConfigSharedTerrain.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    MemoryBlockManager *s_nodeMemoryBlockManager = nullptr;
    int s_nodeMemoryBlockManagerUsers = 0;                    // the original installs / removes in every tree constructor / destructor, see the header
    bool s_useDistance2d = false;

    // one row per quadrant of the table: neighbours outside the parent quad, neighbours inside it, and the child of that neighbour
    struct Wombat
    {
        int outer[2];
        int inner[2];
        int child[2];
    };
    const Wombat s_wombats[4] =
    {
        { { 0, 3 }, { 2, 1 }, { 3, 1 } },
        { { 0, 1 }, { 2, 3 }, { 2, 0 } },
        { { 2, 1 }, { 0, 3 }, { 1, 3 } },
        { { 2, 3 }, { 0, 1 }, { 0, 2 } }
    };

    inline int roundTowardZero(double value) { return static_cast<int>(value); }    // _ftol
}

// the tables (and the iterator orders)
const int TerrainQuadTree::Node::REVERSE_DIRECTIONS[4] = { 2, 3, 0, 1 };
const int TerrainQuadTree::Node::OPPOSITE_QUADRANTS[4] = { 2, 3, 0, 1 };
const int TerrainQuadTree::Node::OPPOSITE_HALFQUADRANTS[8] = { 4, 5, 6, 7, 0, 1, 2, 3 };

const int TerrainQuadTree::IteratorConstants::ORDER_PRE[4] = { 0, 1, 2, 3 };
const int TerrainQuadTree::IteratorConstants::ORDER_ENE[4] = { 0, 3, 1, 2 };
const int TerrainQuadTree::IteratorConstants::ORDER_NNE[4] = { 0, 1, 3, 2 };
const int TerrainQuadTree::IteratorConstants::ORDER_NNW[4] = { 1, 0, 2, 3 };
const int TerrainQuadTree::IteratorConstants::ORDER_WNW[4] = { 1, 2, 0, 3 };
const int TerrainQuadTree::IteratorConstants::ORDER_WSW[4] = { 2, 1, 3, 0 };
const int TerrainQuadTree::IteratorConstants::ORDER_SSW[4] = { 2, 3, 1, 0 };
const int TerrainQuadTree::IteratorConstants::ORDER_SSE[4] = { 3, 2, 0, 1 };
const int TerrainQuadTree::IteratorConstants::ORDER_ESE[4] = { 3, 0, 2, 1 };
const int *const TerrainQuadTree::IteratorConstants::HALF_QUADRANT_ORDERS[8] =
{
    TerrainQuadTree::IteratorConstants::ORDER_ENE, TerrainQuadTree::IteratorConstants::ORDER_NNE, TerrainQuadTree::IteratorConstants::ORDER_NNW,
    TerrainQuadTree::IteratorConstants::ORDER_WNW, TerrainQuadTree::IteratorConstants::ORDER_WSW, TerrainQuadTree::IteratorConstants::ORDER_SSW,
    TerrainQuadTree::IteratorConstants::ORDER_SSE, TerrainQuadTree::IteratorConstants::ORDER_ESE
};

// =====================================================================================================================================
// Node: memory
// =====================================================================================================================================

// called from the tree constructor through the thunk: MemoryBlockManager("TerrainQuadTree::Node memoryBlockManager", false, 0x6c, 256, 8, 0)
void TerrainQuadTree::Node::install()
{
    if (s_nodeMemoryBlockManagerUsers++ == 0)
        s_nodeMemoryBlockManager = new MemoryBlockManager("TerrainQuadTree::Node memoryBlockManager", false, memoryBlockElementSize<TerrainQuadTree::Node>(0x6c), 256, 8, 0);
}

void TerrainQuadTree::Node::remove()
{
    if (s_nodeMemoryBlockManagerUsers > 0 && --s_nodeMemoryBlockManagerUsers == 0)
    {
        delete s_nodeMemoryBlockManager;
        s_nodeMemoryBlockManager = nullptr;
    }
}

// MemoryBlockManager::allocate(manager, false)
void *TerrainQuadTree::Node::operator new(size_t)
{
    if (!s_nodeMemoryBlockManager)
        Fatal("TerrainQuadTree::Node::operator new - the node memory block manager is not installed");
    return s_nodeMemoryBlockManager->allocate(false);
}

void TerrainQuadTree::Node::operator delete(void *pointer)
{
    if (pointer && s_nodeMemoryBlockManager)
        s_nodeMemoryBlockManager->free(pointer);
}

// =====================================================================================================================================
// Node: construction
// =====================================================================================================================================

// the world extent is the node's square in world space with y = 0 (the first chunk added fixes y); float math as the compiler emitted it
//   min = (float)x * minChunkWidth, (float)z * minChunkWidth (rounded to float); max = min + size * minChunkWidth (the product stays in the register)
TerrainQuadTree::Node::Node(int newX, int newZ, int newSize, float theMinChunkWidthInMeters)
    : m_x(static_cast<short>(newX)),
      m_z(static_cast<short>(newZ)),
      m_size(static_cast<short>(newSize)),
      m_childIndex(0),
      m_worldExtentInitialized(0),
      m_hasLargerNeighborFlags(0),
      m_selectedForRender(0),
      m_outsideBuildRange(0),
      m_minChunkWidthInMeters(theMinChunkWidthInMeters),
      m_chunk(nullptr),
      m_parent(nullptr),
      m_numberOfChunks(0),
      m_worldExtent()
{
    for (int i = 0; i < 4; ++i)
    {
        m_subNodes[i] = nullptr;
        m_neighbors[i] = nullptr;
    }
    const X87::Rounder rd;
    const float minX = static_cast<float>(rd(static_cast<double>(static_cast<int>(m_x)) * static_cast<double>(m_minChunkWidthInMeters)));
    const float minZ = static_cast<float>(rd(static_cast<double>(static_cast<int>(m_z)) * static_cast<double>(m_minChunkWidthInMeters)));
    const double sizeInMeters = rd(static_cast<double>(static_cast<int>(m_size)) * static_cast<double>(m_minChunkWidthInMeters));
    const float maxX = static_cast<float>(rd(static_cast<double>(minX) + sizeInMeters));
    const float maxZ = static_cast<float>(rd(sizeInMeters + static_cast<double>(minZ)));
    m_worldExtent.setBoxKeepSphere(AxialBox(Vector(minX, 0.0f, minZ), Vector(maxX, 0.0f, maxZ)));
    m_worldExtent.calculateCenterAndRadius();
}

// deletes the chunk (virtual deleting destructor, slot 0), then ~BoxExtent
TerrainQuadTree::Node::~Node()
{
    delete m_chunk;
    m_chunk = nullptr;
}

// =====================================================================================================================================
// Node: structure
// =====================================================================================================================================

void TerrainQuadTree::Node::destroyNode(Node *node)
{
    removeNode(node);
    if (node)
        delete node;
}

void TerrainQuadTree::Node::removeNode(Node *node)
{
    for (int i = 0; i < 4; ++i)
    {
        if (node->m_neighbors[i])
        {
            node->m_neighbors[i]->m_neighbors[REVERSE_DIRECTIONS[i]] = nullptr;
            node->m_neighbors[i] = nullptr;
        }
    }
    for (Node *p = this; p; p = p->m_parent)
        p->m_numberOfChunks -= node->m_numberOfChunks;
    m_subNodes[node->m_childIndex] = nullptr;
    node->m_numberOfChunks = 0;
    node->m_parent = nullptr;
}

void TerrainQuadTree::Node::addNode(Node *node, int quadrant)
{
    node->m_childIndex = static_cast<unsigned>(quadrant) & 3u;       // flags = (flags ^ quadrant) & 3 ^ flags
    node->m_parent = this;
    m_subNodes[quadrant] = node;

    const Wombat &wombat = s_wombats[quadrant];
    for (int i = 0; i < 2; ++i)
    {
        const int outer = wombat.outer[i];
        const int inner = wombat.inner[i];

        Node *outerNeighbor = m_neighbors[outer] ? m_neighbors[outer]->m_subNodes[wombat.child[i]] : nullptr;
        node->m_neighbors[outer] = outerNeighbor;
        if (outerNeighbor)
            outerNeighbor->m_neighbors[REVERSE_DIRECTIONS[outer]] = node;

        Node *innerNeighbor = m_subNodes[wombat.child[i]];
        node->m_neighbors[inner] = innerNeighbor;
        if (innerNeighbor)
            innerNeighbor->m_neighbors[REVERSE_DIRECTIONS[inner]] = node;
    }
}

TerrainQuadTree::Node *TerrainQuadTree::Node::addChunk(ProceduralTerrainAppearance::Chunk *newChunk, int chunkSize)
{
    if (!m_worldExtentInitialized)
    {
        // the first chunk fixes the y range of the node's extent: min.y / max.y of the chunk, x / z stay the node's square
        const BoxExtent &chunkExtent = newChunk->getBoxExtent();
        const Vector oldMin = m_worldExtent.getMin();
        const Vector oldMax = m_worldExtent.getMax();
        m_worldExtent.setBoxKeepSphere(AxialBox(Vector(oldMin.x, chunkExtent.getMin().y, oldMin.z), Vector(oldMax.x, chunkExtent.getMax().y, oldMax.z)));
        m_worldExtent.calculateCenterAndRadius();
        m_worldExtentInitialized = 1;
    }
    else
        m_worldExtent.grow(newChunk->getBoxExtent());

    ++m_numberOfChunks;

    if (m_size == chunkSize)
    {
        m_chunk = newChunk;
        return this;
    }

    const int which = getQuadrant(newChunk->getChunkX(), newChunk->getChunkZ());
    if (!m_subNodes[which])
    {
        const int half = m_size / 2;
        const int x = (which == 2 || which == 1) ? static_cast<int>(m_x) : static_cast<int>(m_x) + half;
        const int z = (which == 2 || which == 3) ? static_cast<int>(m_z) : static_cast<int>(m_z) + half;
        Node *fresh = new Node(x, z, half, m_minChunkWidthInMeters);
        addNode(fresh, which);
    }
    return m_subNodes[which]->addChunk(newChunk, chunkSize);
}

// the parents' chunk counts are not updated here
int TerrainQuadTree::Node::internalRemoveSubNodes(bool deleteChunks)
{
    int removed = 0;
    for (int i = 0; i < 4; ++i)
    {
        Node *sub = m_subNodes[i];
        if (!sub)
            continue;
        if (sub->m_chunk)
        {
            if (deleteChunks)
                delete sub->m_chunk;
            ++removed;
            sub->m_chunk = nullptr;
        }
        removed += sub->internalRemoveSubNodes(deleteChunks);
        for (int j = 0; j < 4; ++j)
        {
            if (sub->m_neighbors[j])
            {
                sub->m_neighbors[j]->m_neighbors[REVERSE_DIRECTIONS[j]] = nullptr;
                sub->m_neighbors[j] = nullptr;
            }
        }
        delete sub;
        m_subNodes[i] = nullptr;
    }
    return removed;
}

int TerrainQuadTree::Node::removeSubNodes(bool deleteChunks)
{
    if (m_size == 1)
        return 0;
    const int removed = internalRemoveSubNodes(deleteChunks);
    for (Node *p = this; p; p = p->m_parent)
        p->m_numberOfChunks -= removed;
    return removed;
}

int TerrainQuadTree::Node::internalRemoveSubNodeChunks(bool deleteChunks, bool recurse) const
{
    int removed = 0;
    for (int i = 0; i < 4; ++i)
    {
        Node *sub = m_subNodes[i];
        if (!sub)
            continue;
        if (sub->m_chunk)
        {
            if (deleteChunks)
                delete sub->m_chunk;
            sub->m_chunk = nullptr;
            ++removed;
        }
        if (recurse)
            removed += sub->internalRemoveSubNodeChunks(deleteChunks, recurse);
    }
    return removed;
}

int TerrainQuadTree::Node::removeSubNodeChunks(bool deleteChunks, bool recurse)
{
    if (m_size == 1)
        return 0;
    const int removed = internalRemoveSubNodeChunks(deleteChunks, recurse);
    for (Node *p = this; p; p = p->m_parent)
        p->m_numberOfChunks -= removed;
    return removed;
}

// climbs (through findChunkNode) to the node that owns the chunk, deletes it if asked, and updates the counts
void TerrainQuadTree::Node::removeChunk(ProceduralTerrainAppearance::Chunk *aChunk, bool deleteChunk)
{
    Node *node = this;
    while (node->m_chunk != aChunk)
        node = node->findChunkNode(aChunk, 0, 0, 0);
    if (deleteChunk && node->m_chunk)
        delete node->m_chunk;
    node->m_chunk = nullptr;
    for (Node *p = node; p; p = p->m_parent)
        --p->m_numberOfChunks;
}

void TerrainQuadTree::Node::pruneTree()
{
    if (m_numberOfChunks == 0)
    {
        removeSubNodes(false);
        return;
    }
    for (int i = 0; i < 4; ++i)
    {
        Node *sub = m_subNodes[i];
        if (!sub)
            continue;
        if (sub->m_numberOfChunks == 0)
            sub->removeSubNodes(false);
        else
            sub->pruneTree();
    }
}

// =====================================================================================================================================
// Node: queries
// =====================================================================================================================================

// with a chunk the coordinates come from the chunk and the size is (int)(chunkWidth / minChunkWidth)
TerrainQuadTree::Node *TerrainQuadTree::Node::findChunkNode(const ProceduralTerrainAppearance::Chunk *aChunk, int ax, int az, int chunkSize)
{
    if (aChunk)
    {
        const X87::Rounder rd;
        ax = aChunk->getChunkX();
        az = aChunk->getChunkZ();
        chunkSize = roundTowardZero(rd(static_cast<double>(aChunk->getChunkWidthInMeters()) / static_cast<double>(m_minChunkWidthInMeters)));
    }
    if (!nodeEncloses(ax, az))
        return nullptr;
    for (Node *node = this; node;)
    {
        if (node->m_size == chunkSize && node->m_x == ax && node->m_z == az)
            return node;
        node = node->m_subNodes[node->getQuadrant(ax, az)];
    }
    return nullptr;
}

TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderablePeerNeighbor(const Node *otherNode, int dir)
{
    const int size = otherNode->m_size;
    const int offsets[4][2] = { { 0, size }, { -size, 0 }, { 0, -size }, { size, 0 } };
    Node *neighbor = findFirstRenderableNode(static_cast<int>(otherNode->m_x) + offsets[dir][0], static_cast<int>(otherNode->m_z) + offsets[dir][1]);
    if (neighbor && neighbor->nodeEncloses(otherNode->m_x, otherNode->m_z))
        neighbor = nullptr;
    return neighbor;
}

TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderableLowerNeighbor(const Node *otherNode, int dir)
{
    const int size = otherNode->m_size;
    const int half = size / 2;
    const int offsets[4][2][2] =
    {
        { { half, size }, { 0, size } },
        { { -half, half }, { -half, 0 } },
        { { 0, -half }, { half, -half } },
        { { size, 0 }, { size, half } }
    };
    Node *first = findFirstRenderableNode(static_cast<int>(otherNode->m_x) + offsets[dir][0][0], static_cast<int>(otherNode->m_z) + offsets[dir][0][1]);
    if (first && first->nodeEncloses(otherNode->m_x, otherNode->m_z))
        first = nullptr;
    Node *second = findFirstRenderableNode(static_cast<int>(otherNode->m_x) + offsets[dir][1][0], static_cast<int>(otherNode->m_z) + offsets[dir][1][1]);
    if (second && second->nodeEncloses(otherNode->m_x, otherNode->m_z))
        second = nullptr;
    if (first && (second == nullptr || first->m_size < second->m_size))
        return first;
    return second;
}

TerrainQuadTree::Node *TerrainQuadTree::Node::findNode(int ax, int az, int asize)
{
    if (!nodeEncloses(ax, az))
        return nullptr;
    Node *node = this;
    while (node && node->m_size != asize)
        node = node->m_subNodes[node->getQuadrant(ax, az)];
    return node;
}

// the chunk-space cell of the position: ftol(coordinate (minus one chunk width when negative) * (1 / minChunkWidth)).  The reciprocal stays in the
// register for x (extended) and is the float copy for z (the compiler stored it with fst).
static void findCellOfPosition(const Vector &position, float minChunkWidth, int &ax, int &az)
{
    const X87::Rounder rd;
    const double reciprocalExtended = rd(1.0 / static_cast<double>(minChunkWidth));
    const double reciprocalStored = static_cast<double>(static_cast<float>(reciprocalExtended));
    double x = static_cast<double>(position.x);
    if (position.x < 0.0f)
        x = rd(x - static_cast<double>(minChunkWidth));
    ax = roundTowardZero(rd(x * reciprocalExtended));
    double z = static_cast<double>(position.z);
    if (position.z < 0.0f)
        z = rd(z - static_cast<double>(minChunkWidth));
    az = roundTowardZero(rd(z * reciprocalStored));
}

const TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderableNode(const Vector &position) const
{
    int ax, az;
    findCellOfPosition(position, m_minChunkWidthInMeters, ax, az);
    return findFirstRenderableNode(ax, az);
}

TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderableNode(const Vector &position)
{
    int ax, az;
    findCellOfPosition(position, m_minChunkWidthInMeters, ax, az);
    return findFirstRenderableNode(ax, az);
}

// walk down the quadrant that holds the cell; the first node selected for render is the answer when it encloses the cell
const TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderableNode(int ax, int az) const
{
    for (const Node *node = this; node;)
    {
        if (node->m_selectedForRender)
            return node->nodeEncloses(ax, az) ? node : nullptr;
        node = node->m_subNodes[node->getQuadrant(ax, az)];
    }
    return nullptr;
}

TerrainQuadTree::Node *TerrainQuadTree::Node::findFirstRenderableNode(int ax, int az)
{
    return const_cast<Node *>(static_cast<const Node *>(this)->findFirstRenderableNode(ax, az));
}

bool TerrainQuadTree::Node::hasChunk(const ProceduralTerrainAppearance::Chunk *aChunk, int ax, int az, int chunkSize)
{
    return findChunkNode(aChunk, ax, az, chunkSize) != nullptr;
}

bool TerrainQuadTree::Node::nodeEncloses(int ax, int az) const
{
    return m_x <= ax && ax < static_cast<int>(m_x) + static_cast<int>(m_size) && m_z <= az && az < static_cast<int>(m_z) + static_cast<int>(m_size);
}

// relative to the centre of the node (x - nodeX - half, z - nodeZ - half)
int TerrainQuadTree::Node::getQuadrant(int ax, int az) const
{
    const int half = static_cast<int>(m_size) / 2;
    const int dx = (ax - m_x) - half;
    const int dz = (az - m_z) - half;
    if (dx < 0)
        return dz < 0 ? SOUTHWEST : NORTHWEST;
    return dz < 0 ? SOUTHEAST : NORTHEAST;
}

// relative to the centre of the world extent's sphere (extent + 8 .. center x at node + 0x40, z at node + 0x48)
int TerrainQuadTree::Node::getQuadrant(const Vector &v) const
{
    const Vector &center = m_worldExtent.getSphere().getCenter();
    const bool south = (v.z - center.z) < 0.0f;
    if (0.0f <= (v.x - center.x))
        return south ? SOUTHEAST : NORTHEAST;
    return south ? SOUTHWEST : NORTHWEST;
}

int TerrainQuadTree::Node::getHalfQuadrant(int ax, int az) const
{
    const int half = static_cast<int>(m_size) / 2;
    const int dz = (az - m_z) - half;
    const int dx = (ax - m_x) - half;
    if (-1 < dx)
    {
        if (dz < 0)
            return (-dz <= dx) ? ESE : SSE;
        return (dx <= dz) ? NNE : ENE;
    }
    if (dz < 0)
        return (dz <= dx) ? SSW : WSW;
    return (-dz == dx || -dx < dz) ? WNW : NNW;
}

int TerrainQuadTree::Node::getHalfQuadrant(const Vector &v) const
{
    const Vector &center = m_worldExtent.getSphere().getCenter();
    const float dz = v.z - center.z;
    const float dx = v.x - center.x;
    if (0.0f <= dx)
    {
        if (0.0f <= dz)
            return (dz < dx) ? ENE : NNE;
        return (dx < -dz) ? SSE : ESE;
    }
    if (0.0f <= dz)
        return (dz < -dx) ? NNW : WNW;
    return (dx < dz) ? WSW : SSW;
}

// 2D (x / z only) or 3D squared distance from the position to the node's world extent, extended precision
double TerrainQuadTree::Node::getDistanceSquaredExtended(const Vector &position) const
{
    const X87::Rounder rd;
    const Vector &vmin = m_worldExtent.getMin();
    const Vector &vmax = m_worldExtent.getMax();
    if (s_useDistance2d)
    {
        const Rectangle2d rectangle(vmin.x, vmin.z, vmax.x, vmax.z);
        if (rectangle.isWithin(Vector2d(position.x, position.z)))
            return 0.0;
        const float cornerX = position.x < rectangle.x0 ? rectangle.x0 : (position.x <= rectangle.x1 ? position.x : rectangle.x1);
        const float cornerZ = position.z < rectangle.y0 ? rectangle.y0 : (position.z <= rectangle.y1 ? position.z : rectangle.y1);
        const float dx = static_cast<float>(rd(static_cast<double>(position.x) - static_cast<double>(cornerX)));
        const double dz = rd(static_cast<double>(position.z) - static_cast<double>(cornerZ));
        return rd(rd(dz * dz) + rd(static_cast<double>(dx) * static_cast<double>(dx)));
    }

    const bool initialized = m_worldExtentInitialized != 0;
    if (vmin.x <= position.x && position.x <= vmax.x && vmin.z <= position.z && position.z <= vmax.z && (!initialized || (vmin.y <= position.y && position.y <= vmax.y)))
        return 0.0;

    const float cornerZ = position.z < vmin.z ? vmin.z : (position.z <= vmax.z ? position.z : vmax.z);
    float cornerY;
    if (position.y < vmin.y || !initialized)
        cornerY = vmin.y;
    else
        cornerY = position.y <= vmax.y ? position.y : vmax.y;
    const float cornerX = position.x < vmin.x ? vmin.x : (position.x <= vmax.x ? position.x : vmax.x);

    const float dx = static_cast<float>(rd(static_cast<double>(position.x) - static_cast<double>(cornerX)));
    const float dy = static_cast<float>(rd(static_cast<double>(position.y) - static_cast<double>(cornerY)));
    const double dz = rd(static_cast<double>(position.z) - static_cast<double>(cornerZ));
    return rd(rd(rd(dz * dz) + rd(static_cast<double>(dy) * static_cast<double>(dy))) + rd(static_cast<double>(dx) * static_cast<double>(dx)));
}

float TerrainQuadTree::Node::getDistanceSquared(const Vector &v) const { return static_cast<float>(getDistanceSquaredExtended(v)); }

void TerrainQuadTree::Node::setHasLargerNeighbor(int direction, bool hasLargerNeighbor)
{
    if (hasLargerNeighbor)
        m_hasLargerNeighborFlags |= (1u << direction);
    else
        m_hasLargerNeighborFlags &= ~(1u << direction);
}

// =====================================================================================================================================
// TerrainQuadTree
// =====================================================================================================================================

void TerrainQuadTree::setUseDistance2d(bool useDistance2d) { s_useDistance2d = useDistance2d; }
bool TerrainQuadTree::getUseDistance2d() { return s_useDistance2d; }

// install the node manager, optionally report, create the top node at (-size / 2, -size / 2)
TerrainQuadTree::TerrainQuadTree(int maxsize, float theMinChunkWidthInMeters) : m_nodes(nullptr)
{
    Node::install();
    if (ConfigSharedTerrain::getDebugReportLogPrint())
    {
        Report::setFlags(3);
        Report::printf("TerrainQuadTree creating at position %d,%d, size=%d\n", -(maxsize / 2), -(maxsize / 2), maxsize);
    }
    const short corner = static_cast<short>(-(maxsize / 2));
    m_nodes = new Node(corner, corner, static_cast<short>(maxsize), theMinChunkWidthInMeters);
}

// removeSubNodes(true) on the top node, delete it, remove the node manager
TerrainQuadTree::~TerrainQuadTree()
{
    m_nodes->removeSubNodes(true);
    delete m_nodes;
    m_nodes = nullptr;
    Node::remove();
}

TerrainQuadTree::Node *TerrainQuadTree::addChunk(ProceduralTerrainAppearance::Chunk *chunk, int chunkSize) { return m_nodes->addChunk(chunk, chunkSize); }
void TerrainQuadTree::removeChunk(ProceduralTerrainAppearance::Chunk *chunk, bool deleteChunk) { m_nodes->removeChunk(chunk, deleteChunk); }
// mov eax, [ecx]; mov eax, [eax + 0x34]
int TerrainQuadTree::getNumberOfChunks() const { return m_nodes->getNumberOfChunks(); }
void TerrainQuadTree::pruneTree() { m_nodes->pruneTree(); }

ProceduralTerrainAppearance::Chunk *TerrainQuadTree::findChunk(int ax, int az, int chunkSize) const
{
    Node *node = m_nodes->findChunkNode(nullptr, ax, az, chunkSize);
    return node ? node->getChunk() : nullptr;
}

TerrainQuadTree::Node *TerrainQuadTree::findChunkNode(int ax, int az, int chunkSize) const { return m_nodes->findChunkNode(nullptr, ax, az, chunkSize); }
bool TerrainQuadTree::hasChunk(int ax, int az, int chunkSize) const { return m_nodes->hasChunk(nullptr, ax, az, chunkSize); }
