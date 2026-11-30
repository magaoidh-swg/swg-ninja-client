// PathSearch.cpp -- see PathSearch.h.
// x87 note: the original runs under PC_53; cost and heuristic values are formed in extended precision and stored as floats only
// where the original stores them, so the arithmetic below is replayed in double with explicit float roundings.
#include "PathSearch.h"

#include "ExitChain.h"
#include "PathEdge.h"
#include "PathGraph.h"
#include "PathNode.h"
#include "PerformanceTimer.h"
#include "StlportSort.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// The original keeps the PathSearchNode pointers in the int node marks of PathNode (32-bit pointers).  x86 does exactly that;
// on x64 a pointer does not fit an int, so the mark holds a handle (index + 1) into a side table of search node pointers
// The search results are identical: only the store of the pointer differs.
SWG_ORIGINAL_LAYOUT(sizeof(void *) == 4,"PathSearch keeps PathSearchNode pointers in the int node marks: the 32-bit client layout");

namespace
{
    const float BIG_HEURISTIC = 1000000000.0f;   // exactly representable; the original returns the float10 constant 1e9
    float s_pathSearchTime = 0.0f;
}

// ----------------------------------------------------------------------------------------------------------------
// PathSearchNode (class PathSearchNode, sizeof 0x24, allocated from a MemoryBlockManager in the original)
// ----------------------------------------------------------------------------------------------------------------
class PathSearchNode
{
public:
    PathSearchNode(PathSearch *search, const PathGraph *graph, const PathNode *node);

    int getNeighborCount() { return m_graph->getEdgeCount(m_node->getIndex()); }
    PathSearchNode *getNeighbor(int whichNeighbor);

    const PathNode *getPathNode() const { return m_node; }
    int getPathNodeIndex() const { return m_node->getIndex(); }

    PathSearchNode *getParent() const { return m_parent; }
    void setParent(PathSearchNode *newParent) { m_parent = newParent; }

    float getCost() const { return m_cost; }
    float getTotal() const { return m_total; }
    // setCost with the unrounded value of the original: cost = (float)c, total = (float)(c + heuristic)
    void setCostAndTotal(double c)
    {
        m_cost = static_cast<float>(c);
        m_total = static_cast<float>(c + static_cast<double>(m_heuristic));
    }
    void setCostZero()
    {
        m_cost = 0.0f;
        m_total = m_heuristic;    // the total is a plain copy of the heuristic
    }

    bool isQueued() const { return m_queued; }
    void setQueued(bool queued) { m_queued = queued; }
    void setPathIndex(int index) { m_pathIndex = index; }
    int getPathIndex() const { return m_pathIndex; }

    PathSearchNode *getSearchNode(const PathNode *node);
    PathSearchNode *createSearchNode(const PathNode *node);

private:
    PathSearch *m_search;
    PathSearchNode *m_parent;
    const PathGraph *m_graph;
    const PathNode *m_node;
    bool m_queued;
    float m_cost;
    float m_heuristic;
    float m_total;
    int m_pathIndex;
};

// the store of a search node in a node mark (3): x86 the pointer itself; x64 a handle into a side table
namespace
{
    std::vector<PathSearchNode *> s_markTable;   // handle - 1 -> search node
    std::vector<int> s_markFree;                 // released handles

    PathSearchNode *nodeFromMark(int mark)
    {
        if (mark <= 0 || static_cast<size_t>(mark) > s_markTable.size())
            return nullptr;
        return s_markTable[static_cast<size_t>(mark) - 1];
    }
    int markFromNode(PathSearchNode *searchNode)
    {
        if (!s_markFree.empty())
        {
            const int handle = s_markFree.back();
            s_markFree.pop_back();
            s_markTable[static_cast<size_t>(handle) - 1] = searchNode;
            return handle;
        }
        s_markTable.push_back(searchNode);
        return static_cast<int>(s_markTable.size());
    }
    void releaseMark(int mark)
    {
        if (mark <= 0 || static_cast<size_t>(mark) > s_markTable.size())
            return;
        s_markTable[static_cast<size_t>(mark) - 1] = nullptr;
        s_markFree.push_back(mark);
    }
}

PathSearchNode::PathSearchNode(PathSearch *search, const PathGraph *graph, const PathNode *node)
    : m_search(search), m_parent(nullptr), m_graph(graph), m_node(node), m_queued(false), m_cost(FLT_MAX), m_heuristic(0.0f),
      m_total(FLT_MAX), m_pathIndex(-1)
{
    m_heuristic = static_cast<float>(m_search->calcHeuristic(m_node));
}

PathSearchNode *PathSearchNode::getNeighbor(int whichNeighbor)
{
    const int neighborIndex = const_cast<PathGraph *>(m_graph)->getEdge(m_node->getIndex(), whichNeighbor)->getIndexB();
    const PathNode *neighborNode = const_cast<PathGraph *>(m_graph)->getNode(neighborIndex);
    if (neighborNode != nullptr)
        return getSearchNode(neighborNode);
    return nullptr;
}

// a search node already stored in mark 3 is released first; the new one is stored there and remembered as visited
PathSearchNode *PathSearchNode::createSearchNode(const PathNode *node)
{
    PathSearchNode *oldNode = nullptr;
    const int mark = node->getMark(3);
    if (mark != -1)
        oldNode = nodeFromMark(mark);
    delete oldNode;
    if (mark != -1)
        releaseMark(mark);

    PathSearchNode *searchNode = new PathSearchNode(m_search, m_graph, node);
    node->setMark(3, markFromNode(searchNode));
    m_search->m_visitedNodes->push_back(node);
    return searchNode;
}

// mark 3 of -1 or 0 means "no search node yet"
PathSearchNode *PathSearchNode::getSearchNode(const PathNode *node)
{
    const int mark = node->getMark(3);
    if (mark == -1 || mark == 0)
        return createSearchNode(node);
    return nodeFromMark(mark);
}

// ----------------------------------------------------------------------------------------------------------------
// the open list: an STLport binary heap ordered by total cost (smallest on top)
// ----------------------------------------------------------------------------------------------------------------
namespace
{
    bool pathSearchGreater(PathSearchNode *a, PathSearchNode *b) { return a->getTotal() > b->getTotal(); }
}

class PathSearchQueue
{
public:
    // push_back + push_heap, then queued = true
    void push(PathSearchNode *node)
    {
        m_nodes.push_back(node);
        StlportSort::pushHeap(m_nodes.data(), static_cast<ptrdiff_t>(m_nodes.size()) - 1, 0, m_nodes.back(), pathSearchGreater);
        node->setQueued(true);
    }

    // front, pop_heap, pop_back, queued = false
    PathSearchNode *pop()
    {
        PathSearchNode *node = m_nodes.front();
        StlportSort::popHeap(m_nodes.data(), m_nodes.data() + m_nodes.size(), pathSearchGreater);
        m_nodes.pop_back();
        node->setQueued(false);
        return node;
    }

    // a node whose total dropped while queued is sifted up from its current slot; an unqueued node is pushed
    void update(PathSearchNode *node)
    {
        if (node->isQueued())
        {
            for (size_t i = 0; i < m_nodes.size(); ++i)
            {
                if (m_nodes[i] == node)
                {
                    StlportSort::pushHeap(m_nodes.data(), static_cast<ptrdiff_t>(i), 0, m_nodes[i], pathSearchGreater);
                    return;
                }
            }
        }
        else
        {
            push(node);
        }
    }

    void clear() { m_nodes.clear(); }
    bool empty() const { return m_nodes.empty(); }

private:
    std::vector<PathSearchNode *> m_nodes;
};

// ----------------------------------------------------------------------------------------------------------------
// PathSearch
// ----------------------------------------------------------------------------------------------------------------

// the block manager is not reproduced: the allocator is not observable
void PathSearch::install() {}

float PathSearch::getSearchTime() { return s_pathSearchTime; }

PathSearch::PathSearch()
    : m_graph(nullptr), m_start(nullptr), m_goal(nullptr), m_multiGoal(false), m_goals(new NodeList()), m_queue(new PathSearchQueue()),
      m_path(new IndexList()), m_visitedNodes(new NodeList())
{
    m_path->reserve(20);
    m_visitedNodes->reserve(20);
}

PathSearch::~PathSearch()
{
    delete m_goals;
    m_goals = nullptr;
    delete m_queue;
    m_queue = nullptr;
    delete m_path;
    m_path = nullptr;
    delete m_visitedNodes;
    m_visitedNodes = nullptr;
}

PathSearchNode *PathSearch::search()
{
    PathSearchNode *startNode = new PathSearchNode(this, m_graph, m_start);   // not registered in a node mark, like the original
    startNode->setCostZero();
    startNode->setPathIndex(0);
    m_queue->push(startNode);

    while (!m_queue->empty())
    {
        PathSearchNode *node = m_queue->pop();
        if (atGoal(node))
            return node;

        const int neighborCount = node->getNeighborCount();
        for (int i = 0; i < neighborCount; ++i)
        {
            PathSearchNode *neighbor = node->getNeighbor(i);
            if (neighbor != nullptr)
            {
                const double newCost = costBetween(node->getPathNode(), neighbor->getPathNode()) + static_cast<double>(node->getCost());
                if (newCost < static_cast<double>(neighbor->getCost()))
                {
                    neighbor->setCostAndTotal(newCost);
                    neighbor->setParent(node);
                    neighbor->setPathIndex(node->getPathIndex() + 1);
                    m_queue->update(neighbor);
                }
            }
        }
    }
    return nullptr;
}

bool PathSearch::search(const PathGraph *graph, int startIndex, int goalIndex)
{
    PerformanceTimer timer;
    timer.start();

    m_graph = graph;
    m_start = const_cast<PathGraph *>(graph)->getNode(startIndex);
    m_goal = const_cast<PathGraph *>(graph)->getNode(goalIndex);
    m_multiGoal = false;

    if (m_start == nullptr || m_goal == nullptr)
        return false;

    m_path->clear();

    PathSearchNode *endNode = search();
    const bool buildOk = buildPath(endNode);
    cleanup();

    timer.stop();
    s_pathSearchTime = timer.getElapsedTime() + s_pathSearchTime;
    return buildOk;
}

bool PathSearch::search(const PathGraph *graph, int startIndex, const IndexList &goalIndices)
{
    PerformanceTimer timer;
    timer.start();

    m_graph = graph;
    m_start = const_cast<PathGraph *>(graph)->getNode(startIndex);
    m_multiGoal = true;

    const size_t goalCount = goalIndices.size();
    if (goalCount == 0 || m_start == nullptr)
        return false;

    m_goals->assign(goalCount, nullptr);
    for (size_t i = 0; i < goalCount; ++i)
        (*m_goals)[i] = const_cast<PathGraph *>(graph)->getNode(goalIndices[i]);

    PathSearchNode *endNode = search();
    const bool buildOk = buildPath(endNode);
    cleanup();

    timer.stop();
    s_pathSearchTime = timer.getElapsedTime() + s_pathSearchTime;
    return buildOk;
}

bool PathSearch::buildPath(PathSearchNode *endNode)
{
    if (endNode == nullptr)
    {
        m_path->clear();
        return false;
    }

    const int pathLength = endNode->getPathIndex() + 1;
    m_path->assign(static_cast<size_t>(pathLength), 0);

    for (PathSearchNode *cursor = endNode; cursor != nullptr; cursor = cursor->getParent())
        m_path->at(static_cast<size_t>(cursor->getPathIndex())) = cursor->getPathNodeIndex();
    return true;
}

// release every search node created through a node mark and reset the marks
void PathSearch::cleanup()
{
    const size_t visitedCount = m_visitedNodes->size();
    for (size_t i = 0; i < visitedCount; ++i)
    {
        const PathNode *visitedNode = (*m_visitedNodes)[i];
        const int mark = visitedNode->getMark(3);
        if (mark != -1)
        {
            delete nodeFromMark(mark);
            releaseMark(mark);
        }
        visitedNode->clearMarks();
    }
    m_queue->clear();
    m_goals->clear();
    m_visitedNodes->clear();
    m_multiGoal = false;
}

double PathSearch::costBetween(const PathNode *A, const PathNode *B) const
{
    if (m_graph->getType() == PGT_Building)
    {
        if (A->getType() == PNT_BuildingCell)
            return BIG_HEURISTIC;
        if (B->getType() == PNT_BuildingCell)
            return BIG_HEURISTIC;
        return 1.0;
    }
    const double dx = static_cast<double>(A->getPosition_p().x) - static_cast<double>(B->getPosition_p().x);
    const double dz = static_cast<double>(A->getPosition_p().z) - static_cast<double>(B->getPosition_p().z);
    return std::sqrt(dx * dx + dz * dz);
}

double PathSearch::calcHeuristic(const PathNode *A) const
{
    if (m_graph != nullptr)
    {
        if (!m_multiGoal)
            return calcHeuristic(A, m_goal);

        float minHeuristic = FLT_MAX;
        int minGoal = -1;
        const int goalCount = static_cast<int>(m_goals->size());
        for (int i = 0; i < goalCount; ++i)
        {
            const double heuristic = calcHeuristic(A, (*m_goals)[static_cast<size_t>(i)]);
            if (heuristic < static_cast<double>(minHeuristic))
            {
                minHeuristic = static_cast<float>(heuristic);
                minGoal = i;
            }
        }
        if (minGoal != -1)
            return minHeuristic;
    }
    return BIG_HEURISTIC;
}

double PathSearch::calcHeuristic(const PathNode *A, const PathNode *goal) const
{
    if (m_graph->getType() == PGT_Building)
    {
        // exporters up to version 2.136 attached edges to cell 0 (the outside); those get a huge heuristic.  The original tests
        // the search's own goal here (not the argument) and would fault on a null goal; a null goal simply does not match here.
        if (m_goal != nullptr && m_goal->getType() == PNT_BuildingCell && m_goal->getKey() == 0)
            return BIG_HEURISTIC;
        if (A->getType() == PNT_BuildingCell && A->getKey() == 0)
            return BIG_HEURISTIC;
        return 0.0;
    }
    return costBetween(A, goal) * 3.0;
}

bool PathSearch::atGoal(PathSearchNode *searchNode) const
{
    if (searchNode == nullptr)
        return false;
    if (!m_multiGoal)
        return m_goal != nullptr && m_goal == searchNode->getPathNode();

    const PathNode *pathNode = searchNode->getPathNode();
    if (pathNode == nullptr)
        return false;
    return std::find(m_goals->begin(), m_goals->end(), pathNode) != m_goals->end();
}
