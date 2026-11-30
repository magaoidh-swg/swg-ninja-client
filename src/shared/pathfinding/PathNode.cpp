// PathNode.cpp -- see PathNode.h.
#include "PathNode.h"

#include "Fatal.h"
#include "Iff.h"

PathNode::PathNode()
    : m_graph(nullptr), m_index(-1), m_id(-1), m_key(-1), m_type(PNT_Invalid), m_partId(-1), m_position(Vector::zero),
      m_radius(0.0f), m_userId(-1)
{
    clearMarks();
}

PathNode::PathNode(const Vector &position_p)
    : m_graph(nullptr), m_index(-1), m_id(-1), m_key(-1), m_type(PNT_Invalid), m_partId(-1), m_position(position_p),
      m_radius(0.0f), m_userId(-1)
{
    clearMarks();
}

PathNode::~PathNode() {}

// copies everything except the graph, the index and the marks
void PathNode::copy(const PathNode &P)
{
    m_id = P.m_id;
    m_key = P.m_key;
    m_type = P.m_type;
    m_partId = P.m_partId;
    m_position = P.m_position;
    m_radius = P.m_radius;
    m_userId = P.m_userId;
}

void PathNode::setPosition_p(const Vector &newPosition)
{
    m_position = newPosition;
}

void PathNode::read_0000(Iff &iff)
{
    m_index = iff.read_int32();
    m_id = iff.read_int32();
    m_key = iff.read_int32();
    m_type = static_cast<PathNodeType>(iff.read_int32());
    m_position.x = iff.read_float();
    m_position.y = iff.read_float();
    m_position.z = iff.read_float();
    m_radius = iff.read_float();
}

// UNIMPLEMENTED: the Iff is read-only
void PathNode::write(Iff &) const
{
    Warning("UNIMPLEMENTED: PathNode::write: Iff writing is not part of the reconstruction");
}

bool PathNode::hasSubgraph() const
{
    return m_type == PNT_BuildingCell || m_type == PNT_BuildingCellPart || m_type == PNT_CityBuilding;
}

bool PathNode::isConcrete() const
{
    return !(m_type == PNT_BuildingEntrance || m_type == PNT_BuildingCell || m_type == PNT_BuildingPortal ||
             m_type == PNT_CityBuildingEntrance || m_type == PNT_CityBuilding || m_type == PNT_Invalid);
}
