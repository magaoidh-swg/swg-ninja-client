// PathEdge.cpp -- see PathEdge.h.
#include "PathEdge.h"

#include "Fatal.h"
#include "Iff.h"

PathEdge::PathEdge()
    : m_indexA(-1), m_indexB(-1), m_laneWidthRight(0.0f), m_laneWidthLeft(0.0f), m_userId(-1)
{
    clearMarks();
}

PathEdge::PathEdge(int indexA, int indexB)
    : m_indexA(indexA), m_indexB(indexB), m_laneWidthRight(0.0f), m_laneWidthLeft(0.0f), m_userId(-1)
{
    clearMarks();
}

// the scalar deleting destructor; the body only resets the vtable
PathEdge::~PathEdge() {}

// ordered by indexA, ties by indexB
bool PathEdge::operator<(const PathEdge &edge) const
{
    if (m_indexA == edge.m_indexA)
        return m_indexB < edge.m_indexB;
    return m_indexA < edge.m_indexA;
}

// four 32-bit values, in field order
void PathEdge::read_0000(Iff &iff)
{
    m_indexA = iff.read_int32();
    m_indexB = iff.read_int32();
    m_laneWidthRight = iff.read_float();
    m_laneWidthLeft = iff.read_float();
}

// UNIMPLEMENTED: the Iff is read-only
void PathEdge::write(Iff &) const
{
    Warning("UNIMPLEMENTED: PathEdge::write: Iff writing is not part of the reconstruction");
}
