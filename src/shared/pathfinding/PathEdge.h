// PathEdge.h -- a directed edge of a path graph.
#ifndef SWG_SHARED_PATHFINDING_PATHEDGE_H
#define SWG_SHARED_PATHFINDING_PATHEDGE_H
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

class PathEdge
{
public:
    PathEdge();
    PathEdge(int indexA, int indexB);
    virtual ~PathEdge();                     // scalar deleting form

    bool operator<(const PathEdge &edge) const;
    bool operator==(const PathEdge &edge) const { return m_indexA == edge.m_indexA && m_indexB == edge.m_indexB; }

    int getIndexA() const { return m_indexA; }
    int getIndexB() const { return m_indexB; }
    void setIndexA(int newIndex) { m_indexA = newIndex; }
    void setIndexB(int newIndex) { m_indexB = newIndex; }
    float getLaneWidthRight() const { return m_laneWidthRight; }
    float getLaneWidthLeft() const { return m_laneWidthLeft; }

    void read_0000(Iff &iff);
    void write(Iff &iff) const;              // UNIMPLEMENTED: the reconstruction's Iff is read-only

    int getUserId() const { return m_userId; }
    void setUserId(int newId) const { m_userId = newId; }
    int getMark(int whichMark) const { return m_marks[whichMark]; }
    void setMark(int whichMark, int newValue) const { m_marks[whichMark] = newValue; }
    void clearMarks() const { m_marks[0] = m_marks[1] = m_marks[2] = m_marks[3] = -1; }

protected:
    int m_indexA;
    int m_indexB;
    float m_laneWidthRight;
    float m_laneWidthLeft;
    mutable int m_userId;
    mutable int m_marks[4];
};

SWG_ORIGINAL_LAYOUT(sizeof(PathEdge) == 0x28, "PathEdge layout recovered");

#endif
