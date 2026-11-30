// MeshSplitter.h -- cuts the triangles of one drawable (a vertex buffer and its index buffer) along a plane into a front part (the side the plane normal
// points to) and a back part, as the original does for the pieces of a destroyed ship (DynamicMeshAppearance / DynamicDebrisObject).
//
#ifndef SWG_CLIENT_OBJECT_DYNAMICMESH_MESHSPLITTER_H
#define SWG_CLIENT_OBJECT_DYNAMICMESH_MESHSPLITTER_H

#include "AxialBox.h"
#include "Vector.h"

#include <cstdint>
#include <utility>
#include <vector>

class Plane;
class Shader;
class StaticIndexBuffer;
class StaticVertexBuffer;

namespace MeshSplitter
{
    typedef uint16_t Index;

    // one edge of the cut (two points on the plane): the debug display of DynamicMeshAppearance and the center of the cut
    typedef std::pair<Vector, Vector> Edge;           // 0x18 bytes
    typedef std::vector<Edge> EdgeList;

    // what a DynamicMeshAppearance::LocalShaderPrimitive draws (0xc bytes)
    class PrimitiveData
    {
    public:
        PrimitiveData(const Shader &shader, const StaticVertexBuffer &vertexBuffer, const std::vector<Index> &indices);
        ~PrimitiveData();
        void set(const Shader &shader, const StaticVertexBuffer &vertexBuffer, const std::vector<Index> &indices);

        const Shader *getShader() const { return m_shader; }
        StaticVertexBuffer *getVertexBuffer() const { return m_vertexBuffer; }
        StaticIndexBuffer *getIndexBuffer() const { return m_indexBuffer; }

    private:
        PrimitiveData(const PrimitiveData &);
        PrimitiveData &operator=(const PrimitiveData &);

        const Shader *m_shader;                       // +0 (ShaderTemplate::fetchShader of the source primitive's shader template)
        StaticVertexBuffer *m_vertexBuffer;           // +4
        StaticIndexBuffer *m_indexBuffer;             // +8
    };

    // The geometric part: everything up to the two temporary vertex buffers and the remapped index lists that then copies
    // into PrimitiveData objects.  The buffers belong to the caller (NULL when that side has no triangle).
    struct Geometry
    {
        Geometry() : frontVertexBuffer(0), backVertexBuffer(0) {}
        StaticVertexBuffer *frontVertexBuffer;
        StaticVertexBuffer *backVertexBuffer;
        std::vector<Index> frontIndices;
        std::vector<Index> backIndices;
    };
    void splitGeometry(const Vector &jitter, const Plane &plane, StaticVertexBuffer &vertexBuffer, StaticIndexBuffer &indexBuffer, Geometry &geometry,
                       EdgeList &edges);

    // `front` / `back` receive new PrimitiveData (NULL when that side has no triangle); the cut edges are appended to `edges`.  The random
    // offsets of the jitter come from the global generator (Random::random).
    void split(const Vector &jitter, const Plane &plane, const Shader &shader, StaticVertexBuffer &vertexBuffer, StaticIndexBuffer &indexBuffer,
               PrimitiveData *&front, PrimitiveData *&back, EdgeList &edges);

    AxialBox computeBox(const StaticVertexBuffer &vertexBuffer);

    // DynamicMeshAppearance.cpp: the average of the end points of every cut edge (zero without edges)
    Vector computeEdgeCenter(const EdgeList &edges);
}

#endif
