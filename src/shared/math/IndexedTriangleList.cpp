// IndexedTriangleList.cpp -- see IndexedTriangleList.h.
#include "IndexedTriangleList.h"

#include "Iff.h"
#include "Plane.h"
#include "X87Precision.h"

#include <cmath>
#include <stdexcept>

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }
}

Tag IndexedTriangleList::tagIDTL() { return TAG(I, D, T, L); }
Tag IndexedTriangleList::tag0000() { return TAG_STR("0000"); }
Tag IndexedTriangleList::tagVERT() { return TAG(V, E, R, T); }
Tag IndexedTriangleList::tagINDX() { return TAG(I, N, D, X); }

// flag 0, epsilon 0, two empty lists
IndexedTriangleList::IndexedTriangleList() : m_mergeVertices(false), m_epsilon(0.0f), m_vertices(), m_indices()
{
}

IndexedTriangleList::IndexedTriangleList(Iff &iff) : m_mergeVertices(false), m_epsilon(0.0f), m_vertices(), m_indices()
{
    load(iff);
}

void IndexedTriangleList::clear()
{
    m_vertices.clear();
    m_indices.clear();
}

void IndexedTriangleList::load(Iff &iff)
{
    clear();
    if (!iff.enterForm(tagIDTL()))
        throw std::runtime_error("IndexedTriangleList::load: expected FORM IDTL");
    if (iff.getCurrentName() == tag0000())
    {
        if (!iff.enterForm(tag0000()) || !iff.enterChunk(tagVERT()))
            throw std::runtime_error("IndexedTriangleList::load: expected FORM 0000 > VERT");
        const size_t vertexCount = iff.getChunkLengthLeft() / 12;
        m_vertices.resize(vertexCount);
        for (size_t i = 0; i < vertexCount; ++i)
        {
            m_vertices[i].x = iff.read_float();
            m_vertices[i].y = iff.read_float();
            m_vertices[i].z = iff.read_float();
        }
        iff.exitChunk();
        if (!iff.enterChunk(tagINDX()))
            throw std::runtime_error("IndexedTriangleList::load: expected chunk INDX");
        const size_t indexCount = iff.getChunkLengthLeft() / 4;
        m_indices.resize(indexCount);
        for (size_t i = 0; i < indexCount; ++i)
            m_indices[i] = iff.read_int32();
        iff.exitChunk();
        iff.exitForm();
    }
    iff.exitForm();
}

// Appends one index per input vertex.  Without merging every vertex is appended; with merging the first existing
// vertex that is equal (ordered ==) or within m_epsilon (sqrt of the squared distance, x87 order (z^2 + y^2) + x^2, tested as
// "not greater than" so a NaN counts as a match) is reused.
void IndexedTriangleList::addVertices(const Vector *vertices, int numberOfVertices, std::vector<int32_t> &outIndices)
{
    if (numberOfVertices <= 0)
        return;
    outIndices.reserve(static_cast<size_t>(numberOfVertices));
    if (!m_mergeVertices)
    {
        for (int i = 0; i < numberOfVertices; ++i)
        {
            outIndices.push_back(static_cast<int32_t>(m_vertices.size()));
            m_vertices.push_back(vertices[i]);
        }
        return;
    }
    for (int i = 0; i < numberOfVertices; ++i)
    {
        const Vector v = vertices[i];
        size_t j = 0;
        while (j < m_vertices.size())
        {
            const Vector &m = m_vertices[j];
            if (v.x == m.x && v.y == m.y && v.z == m.z)
                break;
            const double dx = d(v.x) - m.x, dy = d(v.y) - m.y, dz = d(v.z) - m.z;
            const double distance = std::sqrt((dz * dz + dy * dy) + dx * dx);
            if (!(distance > d(m_epsilon)))
                break;
            ++j;
        }
        if (j < m_vertices.size())
            outIndices.push_back(static_cast<int32_t>(j));
        else
        {
            outIndices.push_back(static_cast<int32_t>(m_vertices.size()));
            m_vertices.push_back(v);
        }
    }
}

void IndexedTriangleList::addTriangleList(const Vector *vertices, int numberOfVertices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    for (size_t i = 0; i < mapped.size(); ++i)
        m_indices.push_back(mapped[i]);
}

// even triangles (i, i+1, i+2), odd triangles (i, i+2, i+1)
void IndexedTriangleList::addTriangleStrip(const Vector *vertices, int numberOfVertices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    if (numberOfVertices < 3)
        return;
    const unsigned triangleCount = static_cast<unsigned>(numberOfVertices) - 2;
    for (unsigned i = 0; i < triangleCount; ++i)
    {
        m_indices.push_back(mapped[i]);
        if (i & 1)
        {
            m_indices.push_back(mapped[i + 2]);
            m_indices.push_back(mapped[i + 1]);
        }
        else
        {
            m_indices.push_back(mapped[i + 1]);
            m_indices.push_back(mapped[i + 2]);
        }
    }
}

void IndexedTriangleList::addTriangleFan(const Vector *vertices, int numberOfVertices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    if (numberOfVertices < 3)
        return;
    const unsigned triangleCount = static_cast<unsigned>(numberOfVertices) - 2;
    for (unsigned i = 0; i < triangleCount; ++i)
    {
        m_indices.push_back(mapped[0]);
        m_indices.push_back(mapped[i + 1]);
        m_indices.push_back(mapped[i + 2]);
    }
}

// indices refer to the caller's vertex array (and are remapped through the merge table)
void IndexedTriangleList::addIndexedTriangleList(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    for (unsigned i = 0; i < static_cast<unsigned>(numberOfIndices); ++i)
        m_indices.push_back(mapped[static_cast<unsigned>(indices[i])]);
}

void IndexedTriangleList::addIndexedTriangleStrip(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    if (numberOfIndices < 3)
        return;
    const unsigned triangleCount = static_cast<unsigned>(numberOfIndices) - 2;
    for (unsigned i = 0; i < triangleCount; ++i)
    {
        m_indices.push_back(mapped[static_cast<unsigned>(indices[i])]);
        if (i & 1)
        {
            m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 2])]);
            m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 1])]);
        }
        else
        {
            m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 1])]);
            m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 2])]);
        }
    }
}

void IndexedTriangleList::addIndexedTriangleFan(const Vector *vertices, int numberOfVertices, const int *indices, int numberOfIndices)
{
    std::vector<int32_t> mapped;
    addVertices(vertices, numberOfVertices, mapped);
    if (numberOfIndices < 3)
        return;
    const unsigned triangleCount = static_cast<unsigned>(numberOfIndices) - 2;
    for (unsigned i = 0; i < triangleCount; ++i)
    {
        m_indices.push_back(mapped[static_cast<unsigned>(indices[0])]);
        m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 1])]);
        m_indices.push_back(mapped[static_cast<unsigned>(indices[i + 2])]);
    }
}

// a new object (0x10 bytes), then copy
IndexedTriangleList *IndexedTriangleList::clone() const
{
    IndexedTriangleList *result = new IndexedTriangleList();
    result->copy(*this);
    return result;
}

void IndexedTriangleList::copy(const IndexedTriangleList &other)
{
    m_mergeVertices = other.m_mergeVertices;
    m_epsilon = other.m_epsilon;
    if (&other != this)
    {
        m_vertices = other.m_vertices;
        m_indices = other.m_indices;
    }
}

bool IndexedTriangleList::collide(const Vector &start, const Vector &end, Vector &result) const
{
    return collide(start, end, m_indices, result);
}

// Per triangle (v0, v1, v2)
//   a = v0 - v2 (x, y stored as floats, z kept extended), n = a x (v1 - v0) with the (v1 - v0) differences extended, every n component
//   stored to a float and scaled by 100.0f (stored again; the z product's unrounded value is the one used in the facing test).
//   Facing: n.z*dir.z + n.y*dir.y + n.x*dir.x < 0 (a NaN or non-negative value skips the triangle); dir = end - start stored as floats.
//   The plane is {n*100, -((nx*v0.x + nz*v0.z) + ny*v0.y)} built in place; hit = plane.findDirectedIntersection(start, shortenedEnd,
//   out) && |start-out|^2 < |start-shortenedEnd|^2 (z difference of the second distance rounded to a float) && out.inPolygon(v0, v1,
//   v2); the nearest hit shortens the segment.  The intersection vector keeps its previous value between triangles (it is
//   initialised to zero once).
bool IndexedTriangleList::collide(const Vector &start, const Vector &end, const std::vector<int32_t> &indices, Vector &result) const
{
    const X87::Rounder q;
    Vector shortenedEnd(end);
    const float directionX = end.x - start.x;
    const float directionY = end.y - start.y;
    const float directionZ = end.z - start.z;
    Vector intersection(0.0f, 0.0f, 0.0f);
    bool found = false;

    const size_t triangleCount = indices.size() / 3;
    for (size_t t = 0; t < triangleCount; ++t)
    {
        const Vector &v0 = m_vertices[static_cast<size_t>(indices[t * 3 + 0])];
        const Vector &v1 = m_vertices[static_cast<size_t>(indices[t * 3 + 1])];
        const Vector &v2 = m_vertices[static_cast<size_t>(indices[t * 3 + 2])];

        const double x1 = q(d(v1.x) - v0.x);
        const double y1 = q(d(v1.y) - v0.y);
        const double z1 = q(d(v1.z) - v0.z);
        const float ax = f(q(d(v0.x) - v2.x));
        const float ay = f(q(d(v0.y) - v2.y));
        const double az = q(d(v0.z) - v2.z);

        const float nx = f(q(q(ay * z1) - q(az * y1)));
        const float ny = f(q(q(az * x1) - q(z1 * ax)));
        const float nz = f(q(q(y1 * ax) - q(ay * x1)));

        const float px = f(q(d(nx) * 100.0));
        const float py = f(q(d(ny) * 100.0));
        const double pzExtended = q(d(nz) * 100.0);
        const float pz = f(pzExtended);

        const double facing = q(q(q(pzExtended * directionZ) + q(d(py) * directionY)) + q(d(directionX) * px));
        if (!(facing < 0.0))
            continue;

        const float planeD = f(-q(q(q(d(px) * v0.x) + q(d(pz) * v0.z)) + q(d(py) * v0.y)));
        const Plane plane(Vector(px, py, pz), planeD);
        if (!plane.findDirectedIntersection(start, shortenedEnd, intersection))
            continue;

        const double ax2 = q(d(start.x) - intersection.x), ay2 = q(d(start.y) - intersection.y), az2 = q(d(start.z) - intersection.z);
        const double distanceToHit = q(q(q(az2 * az2) + q(ay2 * ay2)) + q(ax2 * ax2));
        const double bx = q(d(start.x) - shortenedEnd.x), by = q(d(start.y) - shortenedEnd.y);
        const float bz = f(q(d(start.z) - shortenedEnd.z));
        const double distanceToEnd = q(q(q(d(bz) * bz) + q(bx * bx)) + q(by * by));
        if (!(distanceToHit < distanceToEnd))
            continue;

        if (!intersection.inPolygon(v0, v1, v2))
            continue;

        result = intersection;
        found = true;
        shortenedEnd = intersection;
    }
    return found;
}
