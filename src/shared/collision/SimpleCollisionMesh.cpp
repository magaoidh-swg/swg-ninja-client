// SimpleCollisionMesh.cpp -- see SimpleCollisionMesh.h.
#include "SimpleCollisionMesh.h"

#include "Fatal.h"

#include <algorithm>
#include <stdexcept>

namespace
{
    bool s_useBuckets = true;    // 1 in the shipped image
}

void SimpleCollisionMesh::setUseBuckets(bool useBuckets)
{
    s_useBuckets = useBuckets;
}

bool SimpleCollisionMesh::getUseBuckets()
{
    return s_useBuckets;
}

SimpleCollisionMesh::SimpleCollisionMesh() : CollisionMesh(), m_mesh(new IndexedTriangleList()), m_buckets(nullptr)
{
    m_buckets = new CollisionBuckets(m_mesh);
}

SimpleCollisionMesh::SimpleCollisionMesh(IndexedTriangleList *mesh) : CollisionMesh(), m_mesh(mesh), m_buckets(nullptr)
{
    m_buckets = new CollisionBuckets(m_mesh);
}

SimpleCollisionMesh::~SimpleCollisionMesh()
{
    delete m_buckets;
    m_buckets = nullptr;
    delete m_mesh;
    m_mesh = nullptr;
}

// a new mesh around a copy of the triangle list
SimpleCollisionMesh *SimpleCollisionMesh::clone() const
{
    return new SimpleCollisionMesh(new IndexedTriangleList(*m_mesh));
}

int SimpleCollisionMesh::getVertexCount() const
{
    return static_cast<int>(m_mesh->getVertices().size());
}

// std::vector::at semantics (the original calls the CRT's out-of-range raiser)
const Vector &SimpleCollisionMesh::getVertex(int whichVertex) const
{
    const std::vector<Vector> &vertices = m_mesh->getVertices();
    if (static_cast<unsigned>(whichVertex) >= vertices.size())
        throw std::out_of_range("invalid vector<T> subscript");
    return vertices[static_cast<size_t>(whichVertex)];
}

void SimpleCollisionMesh::setVertex(int whichVertex, const Vector &newPoint)
{
    std::vector<Vector> &vertices = m_mesh->getVertices();
    if (static_cast<unsigned>(whichVertex) >= vertices.size())
        throw std::out_of_range("invalid vector<T> subscript");
    vertices[static_cast<size_t>(whichVertex)] = newPoint;
    setBoundsDirty(true);
}

int SimpleCollisionMesh::getTriCount() const
{
    return static_cast<int>(m_mesh->getIndices().size() / 3);
}

const IndexedTri &SimpleCollisionMesh::getIndexedTri(int whichTri) const
{
    const std::vector<int32_t> &indices = m_mesh->getIndices();
    if (static_cast<unsigned>(whichTri * 3) >= indices.size())
        throw std::out_of_range("invalid vector<T> subscript");
    return *reinterpret_cast<const IndexedTri *>(&indices[static_cast<size_t>(whichTri) * 3]);
}

void SimpleCollisionMesh::setIndexedTri(int whichTri, const IndexedTri &newTri)
{
    std::vector<int32_t> &indices = m_mesh->getIndices();
    if (static_cast<unsigned>(whichTri * 3 + 2) >= indices.size())
        throw std::out_of_range("invalid vector<T> subscript");
    for (int i = 0; i < 3; ++i)
        indices[static_cast<size_t>(whichTri) * 3 + i] = newTri.m_indices[i];
    setBoundsDirty(true);
}

Triangle3d SimpleCollisionMesh::getTriangle(int whichTri) const
{
    const IndexedTri &tri = getIndexedTri(whichTri);
    return Triangle3d(getVertex(tri.m_indices[0]), getVertex(tri.m_indices[1]), getVertex(tri.m_indices[2]));
}

void SimpleCollisionMesh::deleteVertex(int)
{
    Fatal("can't delete vertices yet...");
}

void SimpleCollisionMesh::deleteVertices(const std::vector<int> &)
{
    Fatal("can't delete vertices yet...");
}

// the three indices of the triangle are overwritten with -2 and then removed from the list
void SimpleCollisionMesh::deleteTri(int whichTri)
{
    std::vector<int32_t> &indices = m_mesh->getIndices();
    for (int i = 0; i < 3; ++i)
        indices.at(static_cast<size_t>(whichTri) * 3 + i) = -2;
    indices.erase(std::remove(indices.begin(), indices.end(), -2), indices.end());
    setBoundsDirty(true);
}

void SimpleCollisionMesh::deleteTris(const std::vector<int> &triIndices)
{
    std::vector<int32_t> &indices = m_mesh->getIndices();
    for (size_t t = 0; t < triIndices.size(); ++t)
        for (int i = 0; i < 3; ++i)
            indices.at(static_cast<size_t>(triIndices[t]) * 3 + i) = -2;
    indices.erase(std::remove(indices.begin(), indices.end(), -2), indices.end());
    setBoundsDirty(true);
}

bool SimpleCollisionMesh::intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    if (s_useBuckets)
        return m_buckets->intersect(begin, end, surfaceNormal, time);
    return CollisionMesh::intersect(begin, end, surfaceNormal, time);
}

void SimpleCollisionMesh::transform(const CollisionMesh *sourceMesh, const Transform &tform, float scale)
{
    CollisionMesh::transform(sourceMesh, tform, scale);
    setBoundsDirty(true);
}

// IndexedTriangleList::clear then load
void SimpleCollisionMesh::read(Iff &iff)
{
    m_mesh->clear();
    m_mesh->load(iff);
}

// IndexedTriangleList::write.  UNIMPLEMENTED: the Iff is read-only.
void SimpleCollisionMesh::write(Iff &) const
{
    Warning("UNIMPLEMENTED: SimpleCollisionMesh::write: Iff writing is not part of the reconstruction");
}

// takes ownership of a new triangle list
void SimpleCollisionMesh::setMesh(IndexedTriangleList *mesh)
{
    if (m_mesh != mesh)
    {
        delete m_buckets;
        delete m_mesh;
        m_mesh = mesh;
        m_buckets = new CollisionBuckets(m_mesh);
    }
    setBoundsDirty(true);
}

// copies the triangle list of another SimpleCollisionMesh (the original does a dynamic_cast and ignores other kinds)
void SimpleCollisionMesh::assignMesh(const CollisionMesh *source)
{
    const SimpleCollisionMesh *simple = dynamic_cast<const SimpleCollisionMesh *>(source);
    if (simple)
    {
        *m_mesh = *simple->getMesh();
        setBoundsDirty(true);
    }
}

const IndexedTriangleList *SimpleCollisionMesh::getMesh() const
{
    return m_mesh;
}

// rebuilds the CollisionBuckets from the (clean) bounds of the mesh
void SimpleCollisionMesh::finalizeData()
{
    m_buckets->destroy();
    const AxialBox box = getBoundingABox();
    m_buckets->build(box.getMin(), box.getMax());
}
