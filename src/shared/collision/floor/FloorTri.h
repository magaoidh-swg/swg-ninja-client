// FloorTri.h -- ConnectedTri / FloorTri: the triangle records of a floor mesh (.flr).
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORTRI_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORTRI_H

#include "FloorEnums.h"
#include "Triangle3d.h"
#include "Vector.h"

class Iff;

inline int getCornerIndexOf(const IndexedTri &t, int whichCorner) { return t.m_indices[whichCorner % 3]; }

class ConnectedTri : public IndexedTri
{
public:
    ConnectedTri();

    int getCornerIndex(int whichCorner) const { return m_indices[whichCorner % 3]; }
    void setCornerIndex(int whichCorner, int newIndex) { m_indices[whichCorner % 3] = newIndex; }

    int getIndex() const { return m_index; }
    void setIndex(int newIndex) { m_index = newIndex; }

    bool hasNeighbor(int whichEdge) const { return getNeighborIndex(whichEdge) != -1; }
    int getNeighborIndex(int whichEdge) const { return m_neighbors[whichEdge % 3]; }
    void setNeighborIndex(int whichEdge, int newIndex) { m_neighbors[whichEdge % 3] = newIndex; }

    void read_0000(Iff &iff);                         // corners (3 ints), index, neighbours (3 ints)
    void write(Iff &iff) const;                       // UNIMPLEMENTED: the reconstruction's Iff is read-only

protected:
    int m_index;
    int m_neighbors[3];
};

class FloorTri : public ConnectedTri
{
public:
    FloorTri();
    ~FloorTri() {}

    const Vector &getNormal() const { return m_normal; }
    void setNormal(const Vector &newNormal) { m_normal = newNormal; }

    bool isFallthrough() const { return m_fallthrough; }
    void setFallthrough(bool fallthrough) { m_fallthrough = fallthrough; }

    // a portal edge is always crossable
    bool isCrossable(int whichEdge) const
    {
        if (m_portalIds[whichEdge % 3] == -1)
            return m_edgeTypes[whichEdge % 3] == FET_Crossable;
        return true;
    }
    void setCrossable(int whichEdge, bool crossable) { m_edgeTypes[whichEdge % 3] = crossable ? FET_Crossable : FET_Uncrossable; }

    FloorEdgeType getEdgeType(int whichEdge) const
    {
        if (m_portalIds[whichEdge % 3] == -1)
            return m_edgeTypes[whichEdge % 3];
        return FET_Crossable;
    }
    void setEdgeType(int whichEdge, FloorEdgeType newType) { m_edgeTypes[whichEdge % 3] = newType; }

    int getPartTag() const { return m_partTag; }
    void setPartTag(int newTag) { m_partTag = newTag; }

    int getPortalId(int whichEdge) const { return m_portalIds[whichEdge]; }
    void setPortalId(int whichEdge, int newId) { m_portalIds[whichEdge] = newId; }

    void read_0000(Iff &iff);
    void read_0001(Iff &iff);
    void read_0002(Iff &iff);
    void write(Iff &iff) const;                       // UNIMPLEMENTED: read-only Iff

    void setHeightFunc(const Vector &func) { m_heightFunc = func; }
    const Vector &getHeightFunc() const { return m_heightFunc; }
    // the original returns the extended precision value of z * f.z + x * f.x + f.y (summed in that order)
    double getHeightAt(float x, float z) const
    {
        return static_cast<double>(z) * static_cast<double>(m_heightFunc.z) + static_cast<double>(x) * static_cast<double>(m_heightFunc.x) +
               static_cast<double>(m_heightFunc.y);
    }

    int getMark() const { return m_mark; }
    void setMark(int newMark) const { m_mark = newMark; }
    int getEdgeMark(int whichEdge) const { return m_edgeMarks[whichEdge]; }
    void setEdgeMark(int whichEdge, int newMark) const { m_edgeMarks[whichEdge] = newMark; }

    static int getOnDiskSize_0001() { return 60; }
    static int getOnDiskSize_0002() { return 60; }

protected:
    Vector m_normal;
    FloorEdgeType m_edgeTypes[3];
    bool m_fallthrough;
    int m_partTag;
    mutable int m_mark;
    mutable int m_edgeMarks[3];
    int m_portalIds[3];
    Vector m_heightFunc;
};

static_assert(sizeof(ConnectedTri) == 0x1c, "ConnectedTri layout recovered");
static_assert(sizeof(FloorTri) == 0x64, "FloorTri layout recovered from / the 100 byte stride of FloorMesh");

#endif
