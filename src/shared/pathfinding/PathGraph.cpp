// PathGraph.cpp -- see PathGraph.h.
// x87 note: the original runs under PC_53; the distance tests keep the differences and their squares in registers and store a float
// only where the original does (the running minimum), so they are replayed in double here (sum order z, y, x as in the machine code).
#include "PathGraph.h"

#include "PathEdge.h"
#include "PathNode.h"

#include <cfloat>
#include <vector>

namespace
{
    // the squared distance as the machine code forms it: ((dz*dz) + (dy*dy)) + (dx*dx), every difference a double
    inline double distanceSquared(const Vector &a, const Vector &b)
    {
        const double dx = static_cast<double>(a.x) - b.x;
        const double dy = static_cast<double>(a.y) - b.y;
        const double dz = static_cast<double>(a.z) - b.z;
        return (dz * dz + dy * dy) + dx * dx;
    }

    // storage of setPartTags: two static stacks ("unprocessed", "processing")
    std::vector<PathNode *> &unprocessedStack()
    {
        static std::vector<PathNode *> s;
        return s;
    }
    std::vector<PathNode *> &processingStack()
    {
        static std::vector<PathNode *> s;
        return s;
    }
}

PathGraph::PathGraph(PathGraphType type) : m_type(type), m_partCount(-1), m_searchLock(false) {}

PathGraph::~PathGraph() {}

// edge = getEdge(node, edge); return getNode(edge->indexB)
PathNode *PathGraph::getNeighbor(int nodeIndex, int edgeIndex)
{
    PathEdge *edge = getEdge(nodeIndex, edgeIndex);
    return getNode(edge->getIndexB());
}

const PathNode *PathGraph::getNeighbor(int nodeIndex, int edgeIndex) const
{
    const PathEdge *edge = getEdge(nodeIndex, edgeIndex);
    return getNode(edge->getIndexB());
}

// empty in the release build
void PathGraph::drawDebugShapes(DebugShapeRenderer *) const {}

// first node that has outgoing edges, the given type and the given key
int PathGraph::findNode(PathNodeType type, int key) const
{
    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        const PathNode *node = getNode(i);
        if (getEdgeCount(i) == 0)
            continue;
        if (node != nullptr && node->getType() == type && node->getKey() == key)
            return i;
    }
    return -1;
}

// entrance nodes are cell portals, building entrances and city entrances
int PathGraph::findEntrance(int key) const
{
    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        const PathNode *node = getNode(i);
        if (node == nullptr)
            continue;
        if (getEdgeCount(i) == 0)
            continue;
        const PathNodeType type = node->getType();
        if (type == PNT_CellPortal || type == PNT_BuildingEntrance || type == PNT_CityEntrance)
        {
            if (node->getKey() == key)
                return i;
        }
    }
    return -1;
}

int PathGraph::findNearestNode(const Vector &position_p) const
{
    int minNode = -1;
    float minDist2 = FLT_MAX;    // REAL_MAX (holds 0x7f7fffff)
    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        const PathNode *node = getNode(i);
        if (node == nullptr)
            continue;
        if (getEdgeCount(i) == 0)
            continue;
        const double dist2 = distanceSquared(position_p, node->getPosition_p());
        if (dist2 < minDist2)
        {
            minNode = i;
            minDist2 = static_cast<float>(dist2);
        }
    }
    return minNode;
}

int PathGraph::findNearestNode(PathNodeType searchType, const Vector &position_p) const
{
    int minNode = -1;
    float minDist2 = FLT_MAX;
    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        const PathNode *node = getNode(i);
        if (node == nullptr)
            continue;
        if (getEdgeCount(i) == 0)
            continue;
        if (node->getType() != searchType)
            continue;
        const double dist2 = distanceSquared(position_p, node->getPosition_p());
        if (dist2 < minDist2)
        {
            minNode = i;
            minDist2 = static_cast<float>(dist2);
        }
    }
    return minNode;
}

void PathGraph::findNodesInRange(const Vector &position_p, float range, PathNodeList &results) const
{
    const float range2 = static_cast<float>(static_cast<double>(range) * range);
    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        const PathNode *node = getNode(i);
        if (node == nullptr)
            continue;
        if (getEdgeCount(i) == 0)
            continue;
        if (distanceSquared(position_p, node->getPosition_p()) < range2)
            results.push_back(const_cast<PathNode *>(node));
    }
}

int PathGraph::getNodeKey(int nodeIndex) const
{
    const PathNode *node = getNode(nodeIndex);
    return node ? node->getKey() : -1;
}

// the DEBUG_FATAL / DEBUG_WARNING checks are compiled out; the release build still stores the flag (+0xc)
void PathGraph::searchLock() const { m_searchLock = true; }
void PathGraph::searchUnlock() const { m_searchLock = false; }

// label the connected parts of the graph with consecutive part ids
void PathGraph::setPartTags()
{
    std::vector<PathNode *> &unprocessed = unprocessedStack();
    std::vector<PathNode *> &processing = processingStack();

    const int nodeCount = getNodeCount();
    for (int i = 0; i < nodeCount; ++i)
    {
        PathNode *node = getNode(i);
        node->setPartId(-1);
        // nodes without edges are ignored unless they are the only node of a cell graph
        const int edgeCount = getEdgeCount(node->getIndex());
        if (edgeCount > 0)
        {
            unprocessed.push_back(node);
        }
        else if (nodeCount == 1 && node->getType() == PNT_CellPortal)
        {
            unprocessed.push_back(node);
        }
    }

    int currentTag = 0;
    while (!unprocessed.empty())
    {
        PathNode *currentNode = unprocessed.back();
        unprocessed.pop_back();
        if (currentNode->getPartId() != -1)
            continue;

        processing.push_back(currentNode);
        while (!processing.empty())
        {
            PathNode *node = processing.back();
            processing.pop_back();
            if (node->getPartId() != -1)
                continue;
            node->setPartId(currentTag);
            const int edgeCount = getEdgeCount(node->getIndex());
            for (int i = 0; i < edgeCount; ++i)
                processing.push_back(getNode(getEdge(node->getIndex(), i)->getIndexB()));
        }
        ++currentTag;
    }
    m_partCount = currentTag;
}
