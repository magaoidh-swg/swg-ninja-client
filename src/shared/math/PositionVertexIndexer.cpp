// PositionVertexIndexer.cpp -- see PositionVertexIndexer.h.
#include "PositionVertexIndexer.h"

PositionVertexIndexer::PositionVertexIndexer()
    : m_epsilonSquared(0.0f), m_vertices(new VectorVector()), m_buckets(new std::map<int, std::vector<int> *>()) {}

PositionVertexIndexer::~PositionVertexIndexer()
{
    clear();
    delete m_vertices;
    delete m_buckets;
}

void PositionVertexIndexer::reserve(int numberOfVertices)
{
    m_vertices->reserve(static_cast<size_t>(numberOfVertices));
}

void PositionVertexIndexer::setEpsilon(float epsilon) { m_epsilonSquared = epsilon * epsilon; }

int PositionVertexIndexer::addVertex(const Vector &v)
{
    const int newIndex = getNumberOfVertices();
    const int key = static_cast<int>(v.x) / 2;     // __ftol, then signed divide by two

    std::map<int, std::vector<int> *>::iterator found = m_buckets->find(key);
    std::vector<int> *bucket;
    if (found == m_buckets->end())
    {
        bucket = new std::vector<int>();
        (*m_buckets)[key] = bucket;
    }
    else
    {
        bucket = found->second;
        for (size_t i = 0; i < bucket->size(); ++i)
        {
            const int index = (*bucket)[i];
            const Vector &p = (*m_vertices)[static_cast<size_t>(index)];
            if (v.x == p.x && v.y == p.y && v.z == p.z)
                return index;
            // The differences, squares and sum stay in x87 registers: (dz*dz + dy*dy) + dx*dx, compared with the
            // float epsilon^2 by "test ah,0x41 / jne", which also accepts an unordered (NaN) distance.
            const double dx = static_cast<double>(v.x) - p.x;
            const double dy = static_cast<double>(v.y) - p.y;
            const double dz = static_cast<double>(v.z) - p.z;
            const double distanceSquared = (dz * dz + dy * dy) + dx * dx;
            if (!(distanceSquared > static_cast<double>(m_epsilonSquared)))
                return index;
        }
    }
    m_vertices->push_back(v);
    bucket->push_back(newIndex);
    return newIndex;
}

int PositionVertexIndexer::getNumberOfVertices() const { return static_cast<int>(m_vertices->size()); }

// empties the vertex array and frees every bucket
void PositionVertexIndexer::clear()
{
    m_vertices->clear();
    for (std::map<int, std::vector<int> *>::iterator it = m_buckets->begin(); it != m_buckets->end(); ++it)
        delete it->second;
    m_buckets->clear();
}

const Vector &PositionVertexIndexer::getVertex(int index) const { return (*m_vertices)[static_cast<size_t>(index)]; }

PositionVertexIndexer::VectorVector *PositionVertexIndexer::releaseVertices()
{
    VectorVector *old = m_vertices;
    m_vertices = new VectorVector();
    clear();
    return old;
}
