// SimplePathGraph.cpp -- see SimplePathGraph.h.
#include "SimplePathGraph.h"

#include "Fatal.h"
#include "FloorLocator.h"
#include "Iff.h"
#include "StlportSort.h"
#include "Tag.h"

#include <cstdint>

namespace
{
    const Tag TAG_PGRF = TAG(P, G, R, F);
    const Tag TAG_PNOD = TAG(P, N, O, D);
    const Tag TAG_PEDG = TAG(P, E, D, G);
    const Tag TAG_ECNT = TAG(E, C, N, T);
    const Tag TAG_ESTR = TAG(E, S, T, R);
    const Tag TAG_META = TAG(M, E, T, A);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");

    // Reads an array of nodes (with PathNode::read_0000) or of edges (with PathEdge::read_0000):
    // chunk { int32 count; count records }; the vector is resized to the count (default constructed elements) first
    template <class T>
    void readArrayClass(Iff &iff, std::vector<T> &array, Tag tag, void (T::*reader)(Iff &))
    {
        iff.enterChunk(tag);
        const int count = iff.read_int32();
        array.resize(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i)
            (array[static_cast<size_t>(i)].*reader)(iff);
        iff.exitChunk();
    }

    // edge counts / edge starts: chunk { int32 count; count int32 values }, read in one block
    void readArrayStruct(Iff &iff, std::vector<int> &array, Tag tag)
    {
        iff.enterChunk(tag);
        const int count = iff.read_int32();
        array.resize(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i)
            array[static_cast<size_t>(i)] = iff.read_int32();
        iff.exitChunk();
    }

    bool edgeLess(const PathEdge &a, const PathEdge &b) { return a < b; }
}

SimplePathGraph::SimplePathGraph(PathGraphType type)
    : PathGraph(type), m_version(0), m_nodes(new NodeList()), m_edges(new EdgeList()), m_edgeCounts(new IndexList()),
      m_edgeStarts(new IndexList())
{
}

SimplePathGraph::SimplePathGraph(NodeList *nodes, EdgeList *edges, PathGraphType type)
    : PathGraph(type), m_version(0), m_nodes(nodes), m_edges(edges), m_edgeCounts(new IndexList()), m_edgeStarts(new IndexList())
{
    const int nodeCount = static_cast<int>(nodes->size());
    for (int i = 0; i < nodeCount; ++i)
    {
        (*nodes)[static_cast<size_t>(i)].setGraph(this);
        (*nodes)[static_cast<size_t>(i)].setIndex(i);
    }
    buildIndexTables();
}

SimplePathGraph::~SimplePathGraph()
{
    delete m_nodes;
    m_nodes = nullptr;
    delete m_edges;
    m_edges = nullptr;
    delete m_edgeCounts;
    m_edgeCounts = nullptr;
    delete m_edgeStarts;
    m_edgeStarts = nullptr;
}

void SimplePathGraph::clear()
{
    m_nodes->clear();
    m_edges->clear();
    m_edgeCounts->clear();
    m_edgeStarts->clear();
}

// sort the edges (STLport introsort, not stable), then count/start tables per node
void SimplePathGraph::buildIndexTables()
{
    if (!m_edges->empty())
        StlportSort::sort(m_edges->data(), m_edges->data() + m_edges->size(), edgeLess);

    m_edgeCounts->clear();
    m_edgeStarts->clear();
    m_edgeCounts->resize(m_nodes->size(), 0);
    m_edgeStarts->resize(m_nodes->size(), -1);

    const int edgeCount = static_cast<int>(m_edges->size());
    for (int i = 0; i < edgeCount; ++i)
    {
        const int node = (*m_edges)[static_cast<size_t>(i)].getIndexA();
        ++m_edgeCounts->at(static_cast<size_t>(node));
        if (m_edgeStarts->at(static_cast<size_t>(node)) == -1)
            m_edgeStarts->at(static_cast<size_t>(node)) = i;
    }
}

int SimplePathGraph::getNodeCount() const
{
    return static_cast<int>(m_nodes->size());
}

PathNode *SimplePathGraph::getNode(int nodeIndex)
{
    if (static_cast<unsigned int>(nodeIndex) < m_nodes->size())
        return &m_nodes->at(static_cast<size_t>(nodeIndex));
    return nullptr;
}

const PathNode *SimplePathGraph::getNode(int nodeIndex) const
{
    if (static_cast<unsigned int>(nodeIndex) < m_nodes->size())
        return &m_nodes->at(static_cast<size_t>(nodeIndex));
    return nullptr;
}

int SimplePathGraph::getEdgeCount(int nodeIndex) const
{
    return m_edgeCounts->at(static_cast<size_t>(nodeIndex));
}

PathEdge *SimplePathGraph::getEdge(int nodeIndex, int edgeIndex)
{
    return &m_edges->at(static_cast<size_t>(m_edgeStarts->at(static_cast<size_t>(nodeIndex)) + edgeIndex));
}

const PathEdge *SimplePathGraph::getEdge(int nodeIndex, int edgeIndex) const
{
    return &m_edges->at(static_cast<size_t>(m_edgeStarts->at(static_cast<size_t>(nodeIndex)) + edgeIndex));
}

void SimplePathGraph::read(Iff &iff)
{
    clear();

    iff.enterForm(TAG_PGRF);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
    {
        m_version = 0;
        read_0000(iff);
    }
    else if (version == TAG_0001)
    {
        m_version = 1;
        read_0001(iff);
    }
    else
    {
        Fatal("SimplePathGraph::read - Invalid version");
    }
    iff.exitForm();

    // the graph type is not saved by version 0: patch it up from the type of the first node
    if (getNodeCount() > 0)
    {
        const PathNodeType type = getNode(0)->getType();
        if (type == PNT_CellPortal || type == PNT_CellWaypoint || type == PNT_CellPOI)
            setType(PGT_Cell);
        else if (type == PNT_BuildingEntrance || type == PNT_BuildingCell || type == PNT_BuildingPortal || type == PNT_BuildingCellPart)
            setType(PGT_Building);
        else if (type == PNT_CityBuildingEntrance || type == PNT_CityWaypoint || type == PNT_CityPOI || type == PNT_CityBuilding ||
                 type == PNT_CityEntrance)
            setType(PGT_City);
        else
            setType(PGT_None);
    }

    const int nodeCount = static_cast<int>(m_nodes->size());
    for (int i = 0; i < nodeCount; ++i)
        (*m_nodes)[static_cast<size_t>(i)].setGraph(this);
}

// version 4 floor meshes stored the path information as FloorLocators (PNOD) and int pairs (PEDG)
void SimplePathGraph::read_old(Iff &iff)
{
    clear();

    iff.enterChunk(TAG_PNOD);
    {
        FloorLocator loc;
        while (iff.getChunkLengthLeft() != 0)
        {
            loc.read_0000(iff);
            m_nodes->push_back(PathNode(loc.getPosition_p()));
        }
    }
    iff.exitChunk();

    iff.enterChunk(TAG_PEDG);
    while (iff.getChunkLengthLeft() != 0)
    {
        const int a = iff.read_int32();
        const int b = iff.read_int32();
        m_edges->push_back(PathEdge(a, b));
        m_edges->push_back(PathEdge(b, a));
    }
    iff.exitChunk();

    buildIndexTables();
}

void SimplePathGraph::read_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    readArrayClass(iff, *m_nodes, TAG_PNOD, &PathNode::read_0000);
    readArrayClass(iff, *m_edges, TAG_PEDG, &PathEdge::read_0000);
    readArrayStruct(iff, *m_edgeCounts, TAG_ECNT);
    readArrayStruct(iff, *m_edgeStarts, TAG_ESTR);
    iff.exitForm();
}

void SimplePathGraph::read_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_META);
    setType(static_cast<PathGraphType>(iff.read_int32()));
    iff.exitChunk();
    readArrayClass(iff, *m_nodes, TAG_PNOD, &PathNode::read_0000);
    readArrayClass(iff, *m_edges, TAG_PEDG, &PathEdge::read_0000);
    readArrayStruct(iff, *m_edgeCounts, TAG_ECNT);
    readArrayStruct(iff, *m_edgeStarts, TAG_ESTR);
    iff.exitForm();
}

// UNIMPLEMENTED: the Iff is read-only
void SimplePathGraph::write(Iff &) const
{
    Warning("UNIMPLEMENTED: SimplePathGraph::write: Iff writing is not part of the reconstruction");
}
