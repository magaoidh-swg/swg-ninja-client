// PathGraph.h -- abstract path graph (nodes + outgoing edges per node), the base of SimplePathGraph.
#ifndef SWG_SHARED_PATHFINDING_PATHGRAPH_H
#define SWG_SHARED_PATHFINDING_PATHGRAPH_H

#include "BaseClass.h"
#include "PathfindingEnums.h"
#include "Vector.h"

#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class DebugShapeRenderer;
class PathEdge;
class PathNode;

typedef std::vector<PathNode *> PathNodeList;

class PathGraph : public BaseClass
{
public:
    explicit PathGraph(PathGraphType type = PGT_None);
    virtual ~PathGraph();

    virtual PathGraphType getType() const { return m_type; }
    virtual void setType(PathGraphType newType) { m_type = newType; }

    virtual int getNodeCount() const = 0;
    virtual PathNode *getNode(int nodeIndex) = 0;
    virtual const PathNode *getNode(int nodeIndex) const = 0;

    virtual int getEdgeCount(int nodeIndex) const = 0;
    virtual PathEdge *getEdge(int nodeIndex, int edgeIndex) = 0;
    virtual const PathEdge *getEdge(int nodeIndex, int edgeIndex) const = 0;

    virtual PathNode *getNeighbor(int nodeIndex, int edgeIndex);
    virtual const PathNode *getNeighbor(int nodeIndex, int edgeIndex) const;

    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;

    virtual int findNode(PathNodeType type, int key) const;
    virtual int findEntrance(int entranceKey) const;
    virtual int findNearestNode(const Vector &position_p) const;
    virtual int findNearestNode(PathNodeType type, const Vector &position_p) const;
    virtual void findNodesInRange(const Vector &position_p, float range, PathNodeList &results) const;
    virtual int getNodeKey(int nodeIndex) const;

    virtual void searchLock() const;
    virtual void searchUnlock() const;

    virtual void setPartTags();
    virtual int getPartCount() const { return m_partCount; }

protected:
    PathGraphType m_type;
    int m_partCount;
    mutable bool m_searchLock;
};

SWG_ORIGINAL_LAYOUT(sizeof(PathGraph) == 0x10, "PathGraph layout recovered");

#endif
