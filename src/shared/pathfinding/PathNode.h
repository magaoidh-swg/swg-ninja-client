// PathNode.h -- a node of a path graph.
#ifndef SWG_SHARED_PATHFINDING_PATHNODE_H
#define SWG_SHARED_PATHFINDING_PATHNODE_H

#include "PathfindingEnums.h"
#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class PathGraph;

class PathNode
{
public:
    PathNode();
    explicit PathNode(const Vector &position_p);
    virtual ~PathNode();                         // scalar deleting form

    virtual void copy(const PathNode &P);

    PathGraph *getGraph() { return m_graph; }
    const PathGraph *getGraph() const { return m_graph; }
    void setGraph(PathGraph *graph) { m_graph = graph; }

    bool hasSubgraph() const;                    // BuildingCell, BuildingCellPart, CityBuilding

    int getIndex() const { return m_index; }
    void setIndex(int newIndex) { m_index = newIndex; }
    int getId() const { return m_id; }
    void setId(int newId) { m_id = newId; }
    int getKey() const { return m_key; }
    void setKey(int newKey) { m_key = newKey; }
    PathNodeType getType() const { return m_type; }
    void setType(PathNodeType newType) { m_type = newType; }
    int getPartId() const { return m_partId; }
    void setPartId(int newPart) { m_partId = newPart; }

    const Vector &getPosition_p() const { return m_position; }
    virtual void setPosition_p(const Vector &newPosition);
    float getRadius() const { return m_radius; }
    void setRadius(float newRadius) { m_radius = newRadius; }

    int getUserId() const { return m_userId; }
    void setUserId(int newId) const { m_userId = newId; }
    int getMark(int whichMark) const { return m_marks[whichMark]; }
    void setMark(int whichMark, int newValue) const { m_marks[whichMark] = newValue; }
    void clearMarks() const { m_marks[0] = m_marks[1] = m_marks[2] = m_marks[3] = -1; }

    void read_0000(Iff &iff);
    void write(Iff &iff) const;                  // UNIMPLEMENTED: the Iff is read-only
    bool isConcrete() const;

protected:
    PathGraph *m_graph;
    int m_index;
    int m_id;
    int m_key;
    PathNodeType m_type;
    int m_partId;
    Vector m_position;
    float m_radius;
    mutable int m_userId;
    mutable int m_marks[4];
};

SWG_ORIGINAL_LAYOUT(sizeof(PathNode) == 0x40, "PathNode layout recovered");

#endif
