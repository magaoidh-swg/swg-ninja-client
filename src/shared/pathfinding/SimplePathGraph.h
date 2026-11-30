// SimplePathGraph.h -- concrete path graph: node vector, edge vector sorted by (indexA, indexB) and per-node edge counts / starts.
#ifndef SWG_SHARED_PATHFINDING_SIMPLEPATHGRAPH_H
#define SWG_SHARED_PATHFINDING_SIMPLEPATHGRAPH_H

#include "PathEdge.h"
#include "PathGraph.h"
#include "PathNode.h"

#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

class SimplePathGraph : public PathGraph
{
public:
    typedef std::vector<PathEdge> EdgeList;
    typedef std::vector<PathNode> NodeList;
    typedef std::vector<int> IndexList;

    explicit SimplePathGraph(PathGraphType type = PGT_None);
    SimplePathGraph(NodeList *nodes, EdgeList *edges, PathGraphType type = PGT_None);
    virtual ~SimplePathGraph();

    void clear();

    virtual int getNodeCount() const;
    virtual PathNode *getNode(int nodeIndex);
    virtual const PathNode *getNode(int nodeIndex) const;
    virtual int getEdgeCount(int nodeIndex) const;
    virtual PathEdge *getEdge(int nodeIndex, int edgeIndex);
    virtual const PathEdge *getEdge(int nodeIndex, int edgeIndex) const;

    virtual void read(Iff &iff);
    virtual void write(Iff &iff) const;                                               // UNIMPLEMENTED: read-only Iff

    virtual const NodeList &getNodes() const { return *m_nodes; }
    virtual const EdgeList &getEdges() const { return *m_edges; }

    int getVersion() const { return m_version; }
    void read_old(Iff &iff);

protected:
    void buildIndexTables();
    void read_0000(Iff &iff);
    void read_0001(Iff &iff);

    int m_version;
    NodeList *m_nodes;
    EdgeList *m_edges;
    IndexList *m_edgeCounts;
    IndexList *m_edgeStarts;

private:
    SimplePathGraph(const SimplePathGraph &);
    SimplePathGraph &operator=(const SimplePathGraph &);
};

SWG_ORIGINAL_LAYOUT(sizeof(SimplePathGraph) == 0x24, "SimplePathGraph layout recovered");

#endif
