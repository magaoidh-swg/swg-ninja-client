// PositionVertexIndexer.h -- merges (nearly) identical vertex positions and hands out stable indices.
#ifndef SWG_SHARED_MATH_POSITIONVERTEXINDEXER_H
#define SWG_SHARED_MATH_POSITIONVERTEXINDEXER_H

#include "Vector.h"
#include <map>
#include <vector>

class PositionVertexIndexer
{
public:
    typedef std::vector<Vector> VectorVector;

    PositionVertexIndexer();
    ~PositionVertexIndexer();
    void reserve(int numberOfVertices);
    void setEpsilon(float epsilon);
    int  addVertex(const Vector &vertex);
    int  getNumberOfVertices() const;
    void clear();
    const Vector &getVertex(int index) const;
    // hand the vertex array to the caller (who owns it from now on) and start over with an empty one.
    VectorVector *releaseVertices();

private:
    PositionVertexIndexer(const PositionVertexIndexer &);
    PositionVertexIndexer &operator=(const PositionVertexIndexer &);

    float                                 m_epsilonSquared;
    VectorVector                         *m_vertices;
    std::map<int, std::vector<int> *>    *m_buckets;
};

#endif
