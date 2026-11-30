// FloorTri.cpp -- see FloorTri.h.
#include "FloorTri.h"

#include "Fatal.h"
#include "Iff.h"

// IndexedTri sets the three corner indices to -1
ConnectedTri::ConnectedTri() : m_index(-1)
{
    m_indices[0] = -1;
    m_indices[1] = -1;
    m_indices[2] = -1;
    m_neighbors[0] = -1;
    m_neighbors[1] = -1;
    m_neighbors[2] = -1;
}

// IndexedTri::read_0000 first
void ConnectedTri::read_0000(Iff &iff)
{
    setCornerIndex(0, iff.read_int32());
    setCornerIndex(1, iff.read_int32());
    setCornerIndex(2, iff.read_int32());
    setIndex(iff.read_int32());
    setNeighborIndex(0, iff.read_int32());
    setNeighborIndex(1, iff.read_int32());
    setNeighborIndex(2, iff.read_int32());
}

// UNIMPLEMENTED: the Iff is read-only
void ConnectedTri::write(Iff &) const
{
    Warning("UNIMPLEMENTED: ConnectedTri::write: Iff writing is not part of the reconstruction");
}

FloorTri::FloorTri() : ConnectedTri(), m_normal(Vector::zero), m_fallthrough(false), m_partTag(-1), m_mark(0), m_heightFunc(Vector::zero)
{
    m_edgeTypes[0] = FET_Uncrossable;
    m_edgeTypes[1] = FET_Uncrossable;
    m_edgeTypes[2] = FET_Uncrossable;
    m_edgeMarks[0] = 0;
    m_edgeMarks[1] = 0;
    m_edgeMarks[2] = 0;
    m_portalIds[0] = -1;
    m_portalIds[1] = -1;
    m_portalIds[2] = -1;
}

namespace
{
    Vector readVector(Iff &iff)
    {
        Vector v;
        v.x = iff.read_float();
        v.y = iff.read_float();
        v.z = iff.read_float();
        return v;
    }
}

// connected tri, normal, three crossable flags (bool bytes), fallthrough
void FloorTri::read_0000(Iff &iff)
{
    ConnectedTri::read_0000(iff);
    setNormal(readVector(iff));
    setCrossable(0, iff.read_bool());
    setCrossable(1, iff.read_bool());
    setCrossable(2, iff.read_bool());
    setFallthrough(iff.read_bool());
}

// read_0000 plus part tag and the three portal ids
void FloorTri::read_0001(Iff &iff)
{
    ConnectedTri::read_0000(iff);
    setNormal(readVector(iff));
    setCrossable(0, iff.read_bool());
    setCrossable(1, iff.read_bool());
    setCrossable(2, iff.read_bool());
    setFallthrough(iff.read_bool());
    setPartTag(iff.read_int32());
    setPortalId(0, iff.read_int32());
    setPortalId(1, iff.read_int32());
    setPortalId(2, iff.read_int32());
}

// edge types are stored as raw bytes
void FloorTri::read_0002(Iff &iff)
{
    ConnectedTri::read_0000(iff);
    setNormal(readVector(iff));
    setEdgeType(0, static_cast<FloorEdgeType>(iff.read_uint8()));
    setEdgeType(1, static_cast<FloorEdgeType>(iff.read_uint8()));
    setEdgeType(2, static_cast<FloorEdgeType>(iff.read_uint8()));
    setFallthrough(iff.read_bool());
    setPartTag(iff.read_int32());
    setPortalId(0, iff.read_int32());
    setPortalId(1, iff.read_int32());
    setPortalId(2, iff.read_int32());
}

// UNIMPLEMENTED: the Iff is read-only
void FloorTri::write(Iff &) const
{
    Warning("UNIMPLEMENTED: FloorTri::write: Iff writing is not part of the reconstruction");
}
