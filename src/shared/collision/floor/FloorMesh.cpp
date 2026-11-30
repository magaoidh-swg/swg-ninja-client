// FloorMesh.cpp -- construction, accessors, build-time helpers and file I/O of FloorMesh (see FloorMesh.h).  The queries live in
// FloorMeshQueries.cpp.
#include "FloorMesh.h"

#include "Appearance.h"
#include "BoxExtent.h"
#include "BoxTree.h"
#include "ConfigSharedCollision.h"
#include "DataResourceList.h"
#include "Extent.h"
#include "FloorManager.h"
#include "Fatal.h"
#include "Iff.h"
#include "MultiShape.h"
#include "SimpleExtent.h"
#include "Transform.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace
{
    const Tag TAG_VERT = TAG(V, E, R, T);
    const Tag TAG_TRIS = TAG(T, R, I, S);
    const Tag TAG_FLOR = TAG(F, L, O, R);
    const Tag TAG_PNOD = TAG(P, N, O, D);
    const Tag TAG_PEDG = TAG(P, E, D, G);
    const Tag TAG_BTRE = TAG(B, T, R, E);
    const Tag TAG_BEDG = TAG(B, E, D, G);
    const Tag TAG_PGRF = TAG(P, G, R, F);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");
    const Tag TAG_0004 = TAG_STR("0004");
    const Tag TAG_0005 = TAG_STR("0005");
    const Tag TAG_0006 = TAG_STR("0006");

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    Vector readVector(Iff &iff)
    {
        Vector v;
        v.x = iff.read_float();
        v.y = iff.read_float();
        v.z = iff.read_float();
        return v;
    }

    int findEdgeUndirected(const FloorTri &tri, int a, int b)
    {
        for (int i = 0; i < 3; ++i)
        {
            const int ia = tri.getCornerIndex(i);
            const int ib = tri.getCornerIndex(i + 1);
            if ((ia == a && ib == b) || (ia == b && ib == a))
                return i;
        }
        return -1;
    }

    void linkTris(FloorTri &triA, FloorTri &triB)
    {
        for (int iA = 0; iA < 3; ++iA)
        {
            const int a0 = triA.getCornerIndex(iA);
            const int a1 = triA.getCornerIndex(iA + 1);
            for (int iB = 0; iB < 3; ++iB)
            {
                const int b0 = triB.getCornerIndex(iB);
                const int b1 = triB.getCornerIndex(iB + 1);
                if (a0 == b1 && a1 == b0)
                {
                    triA.setNeighborIndex(iA, triB.getIndex());
                    triB.setNeighborIndex(iB, triA.getIndex());
                }
            }
        }
    }
}

FloorMesh::FloorMesh(const std::string &filename)
    : CollisionMesh(), DataResource(filename.c_str()), m_vertices(new VectorVector()), m_floorTris(new FloorTriVec()),
      m_crossableEdges(new FloorEdgeIdVec()), m_uncrossableEdges(new FloorEdgeIdVec()), m_wallBaseEdges(new FloorEdgeIdVec()),
      m_wallTopEdges(new FloorEdgeIdVec()), m_pathGraph(nullptr), m_appearance(nullptr), m_triMarkCounter(1000), m_objectFloor(false)
{
}

FloorMesh::FloorMesh(const VectorVector &vertices, const IntVector &indices)
    : CollisionMesh(), DataResource(""), m_vertices(new VectorVector()), m_floorTris(new FloorTriVec()),
      m_crossableEdges(new FloorEdgeIdVec()), m_uncrossableEdges(new FloorEdgeIdVec()), m_wallBaseEdges(new FloorEdgeIdVec()),
      m_wallTopEdges(new FloorEdgeIdVec()), m_pathGraph(nullptr), m_appearance(nullptr), m_triMarkCounter(1000), m_objectFloor(false)
{
    build(vertices, indices);
}

FloorMesh::~FloorMesh()
{
    delete m_vertices;
    m_vertices = nullptr;
    delete m_floorTris;
    m_floorTris = nullptr;
    delete m_crossableEdges;
    m_crossableEdges = nullptr;
    delete m_uncrossableEdges;
    m_uncrossableEdges = nullptr;
    delete m_wallBaseEdges;
    m_wallBaseEdges = nullptr;
    delete m_wallTopEdges;
    m_wallTopEdges = nullptr;
    delete m_pathGraph;
    m_pathGraph = nullptr;
    m_appearance = nullptr;
}

// bounds of the vertices, grown by 2 above and 1 below, plus the owner appearance's box extent corners 0..3
void FloorMesh::calcBounds() const
{
    AxialBox bounds;
    for (int i = 0; i < getVertexCount(); ++i)
        bounds.add(getVertex(i));

    bounds.setMax(Vector(bounds.getMax().x, f(d(bounds.getMax().y) + 2.0), bounds.getMax().z));
    bounds.setMin(Vector(bounds.getMin().x, f(d(bounds.getMin().y) - 1.0), bounds.getMin().z));

    if (m_appearance)
    {
        const Extent *extent = m_appearance->getExtent();
        const BoxExtent *boxExtent = dynamic_cast<const BoxExtent *>(extent);
        if (boxExtent)
        {
            const AxialBox &box = boxExtent->getBox();
            bounds.add(box.getCorner(0));
            bounds.add(box.getCorner(1));
            bounds.add(box.getCorner(2));
            bounds.add(box.getCorner(3));
        }
    }

    m_extent->setShape(MultiShape(bounds));
    setBoundsDirty(false);
}

int FloorMesh::getVertexCount() const { return static_cast<int>(m_vertices->size()); }

// bounds checked: the STLport range error aborts
const Vector &FloorMesh::getVertex(int whichVertex) const { return m_vertices->at(static_cast<size_t>(whichVertex)); }

void FloorMesh::setVertex(int whichVertex, const Vector &newPoint) { m_vertices->at(static_cast<size_t>(whichVertex)) = newPoint; }

int FloorMesh::getTriCount() const { return static_cast<int>(m_floorTris->size()); }

const IndexedTri &FloorMesh::getIndexedTri(int whichTri) const { return m_floorTris->at(static_cast<size_t>(whichTri)); }

// only the three corner indices are assigned
void FloorMesh::setIndexedTri(int whichTri, const IndexedTri &newTri)
{
    IndexedTri &indexed = m_floorTris->at(static_cast<size_t>(whichTri));
    indexed = newTri;
}

Triangle3d FloorMesh::getTriangle(int whichTri) const
{
    const FloorTri &tri = getFloorTri(whichTri);
    const Vector &a = getVertex(tri.getCornerIndex(0));
    const Vector &b = getVertex(tri.getCornerIndex(1));
    const Vector &c = getVertex(tri.getCornerIndex(2));
    return Triangle3d(a, b, c);
}

const Transform &FloorMesh::getTransform_o2p() const { return Transform::identity; }

void FloorMesh::addTriangle(const Triangle3d &t)
{
    const int index = static_cast<int>(m_vertices->size());
    m_vertices->push_back(t.getCorner(0));
    m_vertices->push_back(t.getCorner(1));
    m_vertices->push_back(t.getCorner(2));
    addTriangle(index + 0, index + 1, index + 2);
}

// normal = (C - A) x (B - A), normalised
void FloorMesh::addTriangle(int iA, int iB, int iC)
{
    FloorTri tri;
    tri.setCornerIndex(0, iA);
    tri.setCornerIndex(1, iB);
    tri.setCornerIndex(2, iC);
    tri.setNeighborIndex(0, -1);
    tri.setNeighborIndex(1, -1);
    tri.setNeighborIndex(2, -1);

    const Vector a = getVertex(iA);
    const Vector b = getVertex(iB);
    const Vector c = getVertex(iC);
    // Every fsub / fmul is rounded to the precision control (24 bits inside CollisionWorld::update,
    // identity at 53): the edges are stored as floats; c.x - a.x is stored and also kept in its register, so the first product of the z
    // component (the last one formed) uses the register value
    const X87::Rounder q;
    const float e1x = (q.e(b.x) - a.x).toFloat(), e1y = (q.e(b.y) - a.y).toFloat(), e1z = (q.e(b.z) - a.z).toFloat();
    const float e2z = (q.e(c.z) - a.z).toFloat(), e2y = (q.e(c.y) - a.y).toFloat();
    const X87::Ext e2xRegister = q.e(c.x) - a.x;
    const float e2x = e2xRegister.toFloat();
    const X87::Ext nz = e2xRegister * e1y - q.e(e2y) * e1x;
    const X87::Ext ny = q.e(e2z) * e1x - q.e(e2x) * e1z;
    const X87::Ext nx = q.e(e2y) * e1z - q.e(e2z) * e1y;
    Vector normal(nx.toFloat(), ny.toFloat(), nz.toFloat());
    normal.normalize();
    tri.setNormal(normal);
    tri.setIndex(getTriCount());
    m_floorTris->push_back(tri);
}

void FloorMesh::deleteVertex(int) { Fatal("can't delete floor vertices yet..."); }
void FloorMesh::deleteVertices(const std::vector<int> &) { Fatal("can't delete floor vertices yet..."); }

// erase the triangle and renumber
void FloorMesh::deleteTri(int whichTriangle)
{
    m_floorTris->erase(m_floorTris->begin() + whichTriangle);
    assignIndices();
}

// mark-and-sweep delete
void FloorMesh::deleteTris(const std::vector<int> &triIndices)
{
    if (triIndices.empty())
        return;
    clearMarks(0);
    const int indexCount = static_cast<int>(triIndices.size());
    for (int iBad = 0; iBad < indexCount; ++iBad)
        getFloorTri(triIndices[static_cast<size_t>(iBad)]).setMark(1);

    FloorTriVec *goodTris = new FloorTriVec;
    for (int iTri = 0; iTri < getTriCount(); ++iTri)
    {
        const FloorTri &tri = getFloorTri(iTri);
        if (tri.getMark() != 1)
            goodTris->push_back(tri);
    }
    FloorTriVec *oldTris = m_floorTris;
    m_floorTris = goodTris;
    delete oldTris;
    assignIndices();
}

void FloorMesh::clear()
{
    CollisionMesh::clear();
    m_floorTris->clear();
    m_vertices->clear();
    m_crossableEdges->clear();
    m_uncrossableEdges->clear();
    m_wallBaseEdges->clear();
    m_wallTopEdges->clear();
}

void FloorMesh::assignIndices()
{
    for (int i = 0; i < getTriCount(); ++i)
        getFloorTri(i).setIndex(i);
}

void FloorMesh::clearMarks(int clearMarkValue)
{
    for (int i = 0; i < getTriCount(); ++i)
    {
        FloorTri &tri = getFloorTri(i);
        tri.setMark(clearMarkValue);
        tri.setEdgeMark(0, clearMarkValue);
        tri.setEdgeMark(1, clearMarkValue);
        tri.setEdgeMark(2, clearMarkValue);
    }
}

void FloorMesh::clearPortalEdges()
{
    for (int i = 0; i < getTriCount(); ++i)
    {
        FloorTri &tri = getFloorTri(i);
        tri.setPortalId(0, -1);
        tri.setPortalId(1, -1);
        tri.setPortalId(2, -1);
    }
}

// remember the owner appearance and grow the bounds by the corners of its box extent
void FloorMesh::setAppearance(const Appearance *appearance)
{
    m_appearance = appearance;
    if (m_appearance && m_extent)
    {
        const Extent *extent = appearance->getExtent();
        const BoxExtent *boxExtent = dynamic_cast<const BoxExtent *>(extent);
        if (boxExtent)
        {
            AxialBox bounds = m_extent->getShape().getAxialBox();
            const AxialBox box = boxExtent->getBox();
            bounds.add(box.getCorner(0));
            bounds.add(box.getCorner(1));
            bounds.add(box.getCorner(2));
            bounds.add(box.getCorner(3));
            m_extent->setShape(MultiShape(bounds));
        }
    }
}

void FloorMesh::build(const VectorVector &verts, const IntVector &indices)
{
    *m_vertices = verts;
    m_floorTris->clear();
    const int nTris = static_cast<int>(indices.size()) / 3;
    for (int i = 0; i < nTris; ++i)
    {
        const int a = indices[static_cast<size_t>(i) * 3 + 0];
        const int b = indices[static_cast<size_t>(i) * 3 + 1];
        const int c = indices[static_cast<size_t>(i) * 3 + 2];
        addTriangle(a, b, c);
    }
}

// flag the edges named by vertex index pairs as crossable
void FloorMesh::addCrossableEdges(const IntVector &edgePairs)
{
    for (int iTri = 0; iTri < getTriCount(); ++iTri)
    {
        FloorTri &tri = getFloorTri(iTri);
        const int nPairs = static_cast<int>(edgePairs.size()) / 2;
        for (int iPair = 0; iPair < nPairs; ++iPair)
        {
            const int whichEdge = findEdgeUndirected(tri, edgePairs[static_cast<size_t>(iPair) * 2 + 0], edgePairs[static_cast<size_t>(iPair) * 2 + 1]);
            if (whichEdge != -1)
                tri.setEdgeType(whichEdge, FET_Crossable);
        }
    }
}

// the same for ramp (wall base) edges
void FloorMesh::addRampEdges(const IntVector &edgePairs)
{
    for (int iTri = 0; iTri < getTriCount(); ++iTri)
    {
        FloorTri &tri = getFloorTri(iTri);
        const int nPairs = static_cast<int>(edgePairs.size()) / 2;
        for (int iPair = 0; iPair < nPairs; ++iPair)
        {
            const int whichEdge = findEdgeUndirected(tri, edgePairs[static_cast<size_t>(iPair) * 2 + 0], edgePairs[static_cast<size_t>(iPair) * 2 + 1]);
            if (whichEdge != -1)
                tri.setEdgeType(whichEdge, FET_WallBase);
        }
    }
}

void FloorMesh::addFallthroughTris(const IntVector &triIDs)
{
    const int idCount = static_cast<int>(triIDs.size());
    for (int i = 0; i < idCount; ++i)
        getFloorTri(triIDs[static_cast<size_t>(i)]).setFallthrough(true);
}

// edges that have a neighbour become crossable
void FloorMesh::flagCrossableEdges()
{
    for (int iTri = 0; iTri < getTriCount(); ++iTri)
    {
        FloorTri &tri = getFloorTri(iTri);
        for (int iEdge = 0; iEdge < 3; ++iEdge)
        {
            if (tri.hasNeighbor(iEdge))
                tri.setEdgeType(iEdge, FET_Crossable);
        }
    }
}

// "FloorMesh::getFloorTri - tried to get an invalid tri" (a Fatal, after which the STLport range check runs)
FloorTri &FloorMesh::getFloorTri(int whichTri)
{
    if (whichTri < 0)
        Fatal("FloorMesh::getFloorTri - tried to get an invalid tri");
    if (whichTri >= getTriCount())
        Fatal("FloorMesh::getFloorTri - tried to get an invalid tri");
    return m_floorTris->at(static_cast<size_t>(whichTri));
}

const FloorTri &FloorMesh::getFloorTri(int whichTri) const
{
    if (whichTri < 0)
        Fatal("FloorMesh::getFloorTri - tried to get an invalid tri");
    if (whichTri >= getTriCount())
        Fatal("FloorMesh::getFloorTri - tried to get an invalid tri");
    return m_floorTris->at(static_cast<size_t>(whichTri));
}

const FloorEdgeIdVec &FloorMesh::getEdgeList(FloorEdgeType edgeType) const
{
    static const FloorEdgeIdVec dummy;
    switch (edgeType)
    {
    case FET_Crossable:
        return *m_crossableEdges;
    case FET_Uncrossable:
        return *m_uncrossableEdges;
    case FET_WallBase:
        return *m_wallBaseEdges;
    case FET_WallTop:
        return *m_wallTopEdges;
    default:
        return dummy;
    }
}

void FloorMesh::attachPathGraph(BaseClass *newGraph)
{
    if (m_pathGraph != newGraph)
    {
        delete m_pathGraph;
        m_pathGraph = newGraph;
    }
}

// drop the vertices no triangle uses and renumber the triangle corners
void FloorMesh::sweep()
{
    const int nVerts = getVertexCount();
    const int nTris = getTriCount();

    IntVector vertRefcount(static_cast<size_t>(nVerts), 0);
    for (int iTri = 0; iTri < nTris; ++iTri)
    {
        const FloorTri &tri = getFloorTri(iTri);
        ++vertRefcount[static_cast<size_t>(tri.getCornerIndex(0))];
        ++vertRefcount[static_cast<size_t>(tri.getCornerIndex(1))];
        ++vertRefcount[static_cast<size_t>(tri.getCornerIndex(2))];
    }

    IntVector vertRemap(static_cast<size_t>(nVerts));
    int nUsedVerts = 0;
    int cursor = 0;
    for (int iRemap = 0; iRemap < nVerts; ++iRemap)
    {
        if (vertRefcount[static_cast<size_t>(iRemap)] != 0)
        {
            ++nUsedVerts;
            vertRemap[static_cast<size_t>(iRemap)] = cursor;
            ++cursor;
        }
        else
        {
            vertRemap[static_cast<size_t>(iRemap)] = -1;
        }
    }

    for (int iVert = 0; iVert < nVerts; ++iVert)
    {
        const int newIndex = vertRemap[static_cast<size_t>(iVert)];
        if (newIndex == -1)
            continue;
        if (newIndex == iVert)
            continue;
        setVertex(newIndex, getVertex(iVert));
    }

    for (int iTri2 = 0; iTri2 < nTris; ++iTri2)
    {
        FloorTri &tri = getFloorTri(iTri2);
        const int iA = vertRemap[static_cast<size_t>(tri.getCornerIndex(0))];
        const int iB = vertRemap[static_cast<size_t>(tri.getCornerIndex(1))];
        const int iC = vertRemap[static_cast<size_t>(tri.getCornerIndex(2))];
        tri.setCornerIndex(0, iA);
        tri.setCornerIndex(1, iB);
        tri.setCornerIndex(2, iC);
    }

    m_vertices->resize(static_cast<size_t>(nUsedVerts));
}

// brute force O(n^2) adjacency
void FloorMesh::link()
{
    const int nTris = getTriCount();
    for (int a = 0; a < nTris - 1; ++a)
        for (int b = a + 1; b < nTris; ++b)
            linkTris(getFloorTri(a), getFloorTri(b));
}

void FloorMesh::compile()
{
    scrub();                    // CollisionMesh::scrub
    merge();                    // CollisionMesh::merge
    sweep();
    link();
    flagCrossableEdges();
    calcBounds();
    setPartTags();
    buildBoundaryEdgeList();
}

// UNIMPLEMENTED: the reconstruction's Iff is read-only
void FloorMesh::write(Iff &)
{
    Warning("UNIMPLEMENTED: FloorMesh::write: Iff writing is not part of the reconstruction");
}

void FloorMesh::read(Iff &iff)
{
    clear();

    int version = -1;
    iff.enterForm(TAG_FLOR);
    const Tag name = iff.getCurrentName();
    if (name == TAG_0000)
    {
        version = 0;
        read_0000(iff);
    }
    else if (name == TAG_0001)
    {
        version = 1;
        read_0001(iff);
    }
    else if (name == TAG_0002)
    {
        version = 2;
        read_0002(iff);
    }
    else if (name == TAG_0003)
    {
        version = 3;
        read_0003(iff);
    }
    else if (name == TAG_0004)
    {
        version = 4;
        read_0004(iff);
    }
    else if (name == TAG_0005)
    {
        version = 5;
        read_0005(iff);
    }
    else if (name == TAG_0006)
    {
        version = 6;
        read_0006(iff);
    }
    else
    {
        version = -1;
        Fatal("FloorMesh::Invalid version");
    }
    iff.exitForm();

    // floor versions 6 and earlier calculate their floor tri normals upside down
    if (version < 7)
    {
        const int triCount = getTriCount();
        for (int i = 0; i < triCount; ++i)
        {
            FloorTri &tri = getFloorTri(i);
            const Vector &n = tri.getNormal();
            tri.setNormal(Vector(-n.x, -n.y, -n.z));
        }
    }
    // the DataLint "triangle is not facing up" check at only reports

    calcBounds();
    calcHeightFuncs();
    if (version < 5)
        buildBoundaryEdgeList();
}

// vertices until the chunk is empty; triangles with the index first; edge types all uncrossable
void FloorMesh::read_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);

    iff.enterChunk(TAG_VERT);
    while (iff.getChunkLengthLeft() != 0)
        m_vertices->push_back(readVector(iff));
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    while (iff.getChunkLengthLeft() != 0)
    {
        FloorTri tri;
        tri.setIndex(iff.read_int32());
        tri.setCornerIndex(0, iff.read_int32());
        tri.setCornerIndex(1, iff.read_int32());
        tri.setCornerIndex(2, iff.read_int32());
        tri.setNeighborIndex(0, iff.read_int32());
        tri.setNeighborIndex(1, iff.read_int32());
        tri.setNeighborIndex(2, iff.read_int32());
        tri.setNormal(readVector(iff));
        tri.setEdgeType(0, FET_Uncrossable);
        tri.setEdgeType(1, FET_Uncrossable);
        tri.setEdgeType(2, FET_Uncrossable);
        tri.setFallthrough(false);
        m_floorTris->push_back(tri);
    }
    iff.exitChunk();

    iff.exitForm();
    // old floor meshes did not mark the linked edges as crossable
    flagCrossableEdges();
}

void FloorMesh::read_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);

    iff.enterChunk(TAG_VERT);
    while (iff.getChunkLengthLeft() != 0)
        m_vertices->push_back(readVector(iff));
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    while (iff.getChunkLengthLeft() != 0)
    {
        FloorTri tri;
        tri.setIndex(iff.read_int32());
        tri.setCornerIndex(0, iff.read_int32());
        tri.setCornerIndex(1, iff.read_int32());
        tri.setCornerIndex(2, iff.read_int32());
        tri.setNeighborIndex(0, iff.read_int32());
        tri.setNeighborIndex(1, iff.read_int32());
        tri.setNeighborIndex(2, iff.read_int32());
        tri.setNormal(readVector(iff));
        tri.setCrossable(0, iff.read_bool());
        tri.setCrossable(1, iff.read_bool());
        tri.setCrossable(2, iff.read_bool());
        tri.setFallthrough(iff.read_bool());
        m_floorTris->push_back(tri);
    }
    iff.exitChunk();

    iff.exitForm();
}

void FloorMesh::read_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);

    iff.enterChunk(TAG_VERT);
    while (iff.getChunkLengthLeft() != 0)
        m_vertices->push_back(readVector(iff));
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    while (iff.getChunkLengthLeft() != 0)
    {
        FloorTri tri;
        tri.read_0000(iff);
        m_floorTris->push_back(tri);
    }
    iff.exitChunk();

    iff.exitForm();
}

// triangles in the 0001 layout (part tag and portal ids)
void FloorMesh::read_0003(Iff &iff)
{
    iff.enterForm(TAG_0003);

    iff.enterChunk(TAG_VERT);
    while (iff.getChunkLengthLeft() != 0)
        m_vertices->push_back(readVector(iff));
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    {
        FloorTri tri;
        while (iff.getChunkLengthLeft() != 0)
        {
            tri.read_0001(iff);
            m_floorTris->push_back(tri);
        }
    }
    iff.exitChunk();

    iff.exitForm();
}

// as 0003 plus the old path information (two chunks outside a form), read by the path graph factory
void FloorMesh::read_0004(Iff &iff)
{
    iff.enterForm(TAG_0004);

    iff.enterChunk(TAG_VERT);
    while (iff.getChunkLengthLeft() != 0)
        m_vertices->push_back(readVector(iff));
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    {
        FloorTri tri;
        while (iff.getChunkLengthLeft() != 0)
        {
            tri.read_0001(iff);
            m_floorTris->push_back(tri);
        }
    }
    iff.exitChunk();

    FloorManager::ObjectFactory pathGraphFactory = FloorManager::getPathGraphFactory();
    if (pathGraphFactory)
    {
        // the factory knows how to build a path graph from the old data format
        BaseClass *pathGraph = pathGraphFactory(iff);
        attachPathGraph(pathGraph);
    }
    else
    {
        // a path graph to load but nothing to load it with: skip both chunks
        iff.enterChunk(TAG_PNOD);
        iff.exitChunk();
        iff.enterChunk(TAG_PEDG);
        iff.exitChunk();
    }

    iff.exitForm();
}

namespace
{
    // the BEDG chunk of versions 5 and 6: edge ids sorted into the boundary lists by the edge type of their triangle
    // (the trailing "crossable" byte is redundant with the edge type)
    void readBoundaryEdges(Iff &iff, FloorMesh &mesh, FloorEdgeIdVec &crossable, FloorEdgeIdVec &uncrossable, FloorEdgeIdVec &wallBase)
    {
        iff.enterChunk(TAG_BEDG);
        const int edgeCount = iff.read_int32();
        for (int i = 0; i < edgeCount; ++i)
        {
            const int triId = iff.read_int32();
            const int edgeId = iff.read_int32();
            const FloorEdgeId id(triId, edgeId);
            iff.read_bool();
            switch (mesh.getFloorTri(id.triId).getEdgeType(id.edgeId))
            {
            case FET_Crossable:
                crossable.push_back(id);
                break;
            case FET_Uncrossable:
                uncrossable.push_back(id);
                break;
            case FET_WallBase:
                wallBase.push_back(id);
                break;
            default:
                break;
            }
        }
        iff.exitChunk();
    }
}

void FloorMesh::read_0005(Iff &iff)
{
    iff.enterForm(TAG_0005);

    iff.enterChunk(TAG_VERT);
    {
        m_vertices->clear();
        m_vertices->reserve(iff.getChunkLengthTotal() / sizeof(Vector));
        while (iff.getChunkLengthLeft() != 0)
            m_vertices->push_back(readVector(iff));
    }
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    {
        m_floorTris->clear();
        m_floorTris->reserve(iff.getChunkLengthTotal() / static_cast<size_t>(FloorTri::getOnDiskSize_0001()));
        FloorTri tri;
        while (iff.getChunkLengthLeft() != 0)
        {
            tri.read_0001(iff);
            m_floorTris->push_back(tri);
        }
    }
    iff.exitChunk();

    if (iff.getCurrentName() == TAG_BTRE)
    {
        m_boxTree = new BoxTree();
        m_boxTree->read(iff);
    }

    if (iff.getCurrentName() == TAG_BEDG)
        readBoundaryEdges(iff, *this, *m_crossableEdges, *m_uncrossableEdges, *m_wallBaseEdges);

    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PGRF)
    {
        FloorManager::ObjectFactory pathGraphFactory = FloorManager::getPathGraphFactory();
        if (pathGraphFactory && FloorManager::isServerSide())
        {
            BaseClass *pathGraph = pathGraphFactory(iff);
            attachPathGraph(pathGraph);
        }
        else
        {
            // no factory (or a client): skip the whole path graph form
            iff.enterForm();
            iff.exitForm();
        }
    }

    iff.exitForm();
}

void FloorMesh::read_0006(Iff &iff)
{
    iff.enterForm(TAG_0006);

    iff.enterChunk(TAG_VERT);
    {
        const int vertexCount = iff.read_int32();
        m_vertices->clear();
        m_vertices->reserve(static_cast<size_t>(vertexCount));
        for (int i = 0; i < vertexCount; ++i)
            m_vertices->push_back(readVector(iff));
    }
    iff.exitChunk();

    iff.enterChunk(TAG_TRIS);
    {
        const int triCount = iff.read_int32();
        m_floorTris->clear();
        m_floorTris->reserve(static_cast<size_t>(triCount));
        FloorTri tri;
        for (int i = 0; i < triCount; ++i)
        {
            tri.read_0002(iff);
            m_floorTris->push_back(tri);
        }
    }
    iff.exitChunk();

    if (iff.getCurrentName() == TAG_BTRE)
    {
        m_boxTree = new BoxTree();
        m_boxTree->read(iff);
    }

    if (iff.getCurrentName() == TAG_BEDG)
        readBoundaryEdges(iff, *this, *m_crossableEdges, *m_uncrossableEdges, *m_wallBaseEdges);

    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_PGRF)
    {
        FloorManager::ObjectFactory pathGraphFactory = FloorManager::getPathGraphFactory();
        if (pathGraphFactory && FloorManager::isServerSide())
        {
            BaseClass *pathGraph = pathGraphFactory(iff);
            attachPathGraph(pathGraph);
        }
        else
        {
            iff.enterForm();
            iff.exitForm();
        }
    }

    iff.exitForm();
}

// DataResource::load -> read
void FloorMesh::load(Iff &iff) { read(iff); }

Tag FloorMesh::getId() const { return TAG_FLOR; }

FloorMesh *FloorMesh::create(const std::string &filename) { return new FloorMesh(filename); }

// FloorMeshList::release
void FloorMesh::release() const { DataResourceList<FloorMesh>::release(*this); }

void FloorMesh::install() { DataResourceList<FloorMesh>::registerTemplate(TAG_FLOR, FloorMesh::create); }

void FloorMesh::remove() { DataResourceList<FloorMesh>::remove(); }

void FloorMesh::finalizeData() {}

