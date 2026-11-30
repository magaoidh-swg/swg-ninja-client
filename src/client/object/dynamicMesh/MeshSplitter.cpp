// MeshSplitter.cpp -- see MeshSplitter.h.
//
// step by step (every comparison and every rounding as the machine code does it; X87Precision.h)
//  1. Two index lists (front, back) with room for the source's index count; the list of new vertices; the source vertex buffer locked read-only, the index
//     buffer locked read-only.
//  2. Per triangle: the signed distances of its corners to the plane (dot product of Vector + d).  The first two are stored as floats, the third
//     stays in the register for the counts (fst) and is stored for the rest.  A corner is in front above 0.001, behind below -0.001, on the plane otherwise.
//     - exactly two corners on the plane: their positions are one cut edge;
//     - no corner behind: the triangle goes to the front list as it is; no corner in front: to the back list;
//     else the edges whose two corners are both off the plane and on opposite sides (Plane::findIntersection) make new vertices (one or two)
//       one new vertex (the cut goes through a corner): (that corner, the corner farthest in front, new) to the front and (that corner, the remaining one,
//       new) to the back, cut edge (that corner, new); two new vertices: the two corners of the bigger part make (c0, n0, n1) and (c0, n0, c1), the lone
//       corner (lone, n0, n1), cut edge (n0, n1).  Every triangle is written, which keeps it facing along the corners' averaged normal.
//  3. With a jitter that is not the zero vector, every new vertex not moved yet draws one random offset inside +-jitter (y, x, z draws) and every new
//     vertex closer than sqrt(0.001) to it (itself included) moves by that offset and is marked, so coincident cut vertices stay together.
//  4. Each side's vertex buffer holds the source vertices its list uses (in source order) and then its new vertices (position, normal, texture
//     coordinates, colour 0 / 1 = PackedArgb::solidRed when the format has them); the lists are renumbered through a map old -> new.
//  5. A side with triangles becomes a PrimitiveData (which copies the buffer once more); the temporary buffers are deleted.
#include "MeshSplitter.h"

#include "Colors.h"
#include "Plane.h"
#include "Random.h"
#include "Shader.h"
#include "X87Precision.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/VertexBufferDescriptor.h"

#include <algorithm>
#include <cstring>
#include <map>

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    const float cs_onPlaneEpsilon = 0.001f;
    const float cs_negativeOnPlaneEpsilon = -0.001f;
    const float cs_third = 0.33333334f;
    const double cs_oneOverTwoTo31 = 4.656612873077393e-10;
    const float cs_coincidentDistanceSquared = 0.001f;

    typedef MeshSplitter::Index Index;

    // the 0x28 byte vertex of the split (zeroes every field)
    struct SplitVertex
    {
        SplitVertex() : position(0.0f, 0.0f, 0.0f), normal(0.0f, 0.0f, 0.0f), jittered(false), textureCoordinates() {}
        Vector position;                                           // +0
        Vector normal;                                             // +0xc
        bool jittered;                                             // +0x18
        std::vector<std::vector<float> > textureCoordinates;       // +0x1c
    };

    // a corner of the source triangle: the vertex data (the iterator) and its position / normal copied out (local_f4 / local_12c)
    struct Corner
    {
        const uint8_t *data;
        Vector position;
        Vector normal;
    };

    // `fadd [plane + 0xc]`: ((p.z * n.z + p.y * n.y) + p.x * n.x) + d, every operation rounded to the precision control
    double planeDistance(const X87::Rounder &r, const Plane &plane, const Vector &p)
    {
        const Vector &n = plane.getNormal();
        return r(r(r(r(D(p.z) * n.z) + r(D(p.y) * n.y)) + r(D(p.x) * n.x)) + plane.getD());
    }

    // fcomp 0.001; test ah, 0x41; jne: above 0.001
    bool inFront(double distance) { return distance > cs_onPlaneEpsilon; }
    // fcomp -0.001; test ah, 5; jp: below -0.001
    bool behind(double distance) { return distance < cs_negativeOnPlaneEpsilon; }
    // not below -0.001 (an unordered value is not on the plane) and not above 0.001
    bool onPlane(float distance) { return distance >= cs_negativeOnPlaneEpsilon && distance <= cs_onPlaneEpsilon; }
    // below -0.001 (or unordered), or above 0.001
    bool offPlane(float distance) { return !(distance >= cs_negativeOnPlaneEpsilon) || distance > cs_onPlaneEpsilon; }

    const Vector &readVector(const uint8_t *vertex, int offset) { return *reinterpret_cast<const Vector *>(vertex + offset); }

    // the normal and the texture coordinates of a new vertex between corners a and b at t (the position is already set)
    void interpolateVertex(SplitVertex &vertex, const VertexBufferFormat &format, const VertexBufferDescriptor &descriptor, const uint8_t *a,
                           const uint8_t *b, float t)
    {
        const X87::Rounder r;
        const Vector &na = readVector(a, descriptor.offsetNormal);
        const Vector &nb = readVector(b, descriptor.offsetNormal);
        vertex.normal = Vector(F(r(r(r(D(nb.x) - na.x) * t) + na.x)), F(r(r(r(D(nb.y) - na.y) * t) + na.y)), F(r(r(r(D(nb.z) - na.z) * t) + na.z)));
        vertex.normal.normalize();

        vertex.textureCoordinates.clear();                                                 // erase(begin, end)
        const int sets = format.getNumberOfTextureCoordinateSets();                        // (format >> 8) & 0xf
        vertex.textureCoordinates.resize(static_cast<size_t>(sets));
        for (int set = 0; set < sets; ++set)
        {
            std::vector<float> &coordinates = vertex.textureCoordinates[static_cast<size_t>(set)];
            const int dimension = format.getTextureCoordinateSetDimension(set);           // ((format >> (12 + 2 * set)) & 3) + 1
            coordinates.reserve(static_cast<size_t>(dimension));
            const float *const ta = reinterpret_cast<const float *>(a + descriptor.offsetTextureCoordinateSet[set]);
            const float *const tb = reinterpret_cast<const float *>(b + descriptor.offsetTextureCoordinateSet[set]);
            for (int i = 0; i < dimension; ++i)
                coordinates.push_back(F(r(r(r(D(tb[i]) - ta[i]) * t) + ta[i])));          // fld a; fld b; fsub st(1); fmul t; fadd st(1)
        }
    }

    void writeVertex(const SplitVertex &vertex, const VertexBufferDescriptor &descriptor, uint8_t *destination)
    {
        std::memcpy(destination + descriptor.offsetPosition, &vertex.position, sizeof(Vector));
        std::memcpy(destination + descriptor.offsetNormal, &vertex.normal, sizeof(Vector));
        for (size_t set = 0; set < vertex.textureCoordinates.size(); ++set)
        {
            const std::vector<float> &coordinates = vertex.textureCoordinates[set];
            for (size_t i = 0; i < coordinates.size(); ++i)
                std::memcpy(destination + descriptor.offsetTextureCoordinateSet[set] + static_cast<int>(i * 4), &coordinates[i], 4);
        }
    }

    // idxA, then idxC before idxB when the triangle (a, b, c) faces along the average of the three normals (the dot product is above 0)
    void addTriangle(const Vector &pa, const Vector &na, const Vector &pb, const Vector &nb, const Vector &pc, const Vector &nc, Index idxA, Index idxB,
                     Index idxC, std::vector<Index> &indices)
    {
        const X87::Rounder r;
        indices.push_back(idxA);
        const double sx = r(D(na.x) + nb.x);
        const double sy = r(D(na.y) + nb.y);
        const float tz = F(r(D(na.z) + nb.z));
        const float sumX = F(r(sx + nc.x));
        const double sumY = r(sy + nc.y);
        const double sumZ = r(D(tz) + nc.z);
        const float averageX = F(r(D(sumX) * cs_third));
        const float averageY = F(r(sumY * cs_third));
        const float averageZ = F(r(sumZ * cs_third));
        const double e1x = r(D(pb.x) - pa.x), e1y = r(D(pb.y) - pa.y), e1z = r(D(pb.z) - pa.z);
        const double e2x = r(D(pc.x) - pa.x);
        const float e2y = F(r(D(pc.y) - pa.y));
        const float e2z = F(r(D(pc.z) - pa.z));
        const float crossZ = F(r(r(e1y * e2x) - r(D(e2y) * e1x)));
        const float crossY = F(r(r(D(e2z) * e1x) - r(e1z * e2x)));
        const float crossX = F(r(r(D(e2y) * e1z) - r(D(e2z) * e1y)));
        const double facing = r(r(r(D(crossZ) * averageZ) + r(D(crossY) * averageY)) + r(D(averageX) * crossX));
        if (facing > 0.0)
        {
            indices.push_back(idxC);
            indices.push_back(idxB);
        }
        else
        {
            indices.push_back(idxB);
            indices.push_back(idxC);
        }
    }

    // the sorted unique copy of an index list (copy, sort, unique, erase)
    std::vector<Index> sortedUnique(const std::vector<Index> &indices)
    {
        std::vector<Index> result(indices);
        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        return result;
    }

    // lower_bound, then `found != end && *found <= value`
    bool contains(const std::vector<Index> &sorted, Index value)
    {
        const std::vector<Index>::const_iterator found = std::lower_bound(sorted.begin(), sorted.end(), value);
        return found != sorted.end() && *found <= value;
    }
}

// ======================================================================================================================================

MeshSplitter::PrimitiveData::PrimitiveData(const Shader &shader, const StaticVertexBuffer &vertexBuffer, const std::vector<Index> &indices)
    : m_shader(0), m_vertexBuffer(0), m_indexBuffer(0)
{
    set(shader, vertexBuffer, indices);
}

MeshSplitter::PrimitiveData::~PrimitiveData()
{
    if (m_shader)
    {
        m_shader->release();
        m_shader = 0;
    }
    delete m_vertexBuffer;                                                                // vtable slot 0 with 1
    m_vertexBuffer = 0;
    delete m_indexBuffer;
    m_indexBuffer = 0;
}

void MeshSplitter::PrimitiveData::set(const Shader &shader, const StaticVertexBuffer &vertexBuffer, const std::vector<Index> &indices)
{
    if (m_shader)
    {
        m_shader->release();
        m_shader = 0;
    }
    m_shader = shader.getShaderTemplate().fetchShader();                                 // *(shader + 8), ShaderTemplate slot 8
    delete m_vertexBuffer;
    m_vertexBuffer = 0;
    delete m_indexBuffer;
    m_indexBuffer = 0;

    m_indexBuffer = new StaticIndexBuffer(static_cast<int>(indices.size()));
    const int numberOfVertices = vertexBuffer.getNumberOfVertices();                      // +0x18
    m_vertexBuffer = new StaticVertexBuffer(vertexBuffer.getFormat(), numberOfVertices);
    m_vertexBuffer->lock();                                                               // +0x20 = 0, lock(false)
    vertexBuffer.lockReadOnly();                                                          // +0x20 = 1, lock(true)
    {
        VertexBufferReadWriteIterator destination = m_vertexBuffer->begin();
        const VertexBufferReadIterator source = vertexBuffer.beginReadOnly();
        std::memcpy(destination.getDataPointer(), source.getDataPointer(),
                    static_cast<size_t>(m_vertexBuffer->getVertexDescriptor().vertexSize) * static_cast<size_t>(numberOfVertices));
    }
    m_vertexBuffer->unlock();
    vertexBuffer.unlock();

    m_indexBuffer->lock();                                                                // +0x14 = 0, lock(false)
    Index *destination = m_indexBuffer->begin();
    for (std::vector<Index>::const_iterator it = indices.begin(); it != indices.end(); ++it)
        *destination++ = *it;
    m_indexBuffer->unlock();
}

// ======================================================================================================================================

void MeshSplitter::splitGeometry(const Vector &jitter, const Plane &plane, StaticVertexBuffer &vertexBuffer, StaticIndexBuffer &indexBuffer, Geometry &geometry,
                                 EdgeList &edges)
{
    const X87::Rounder r;
    std::vector<Index> &frontIndices = geometry.frontIndices;
    std::vector<Index> &backIndices = geometry.backIndices;
    frontIndices.clear();
    backIndices.clear();
    std::vector<SplitVertex> newVertices;                                                // local_78

    const int numberOfIndices = indexBuffer.getNumberOfIndices();                         // +8
    const int numberOfVertices = vertexBuffer.getNumberOfVertices();                      // +0x18 (local_b8)
    frontIndices.reserve(static_cast<size_t>(numberOfIndices));
    backIndices.reserve(static_cast<size_t>(numberOfIndices));

    vertexBuffer.lockReadOnly();
    const VertexBufferFormat format = vertexBuffer.getFormat();
    const VertexBufferDescriptor &descriptor = vertexBuffer.getVertexDescriptor();
    const uint8_t *const vertexData = static_cast<const uint8_t *>(vertexBuffer.beginReadOnly().getDataPointer());
    indexBuffer.lockReadOnly();
    const Index *const indexData = indexBuffer.beginReadOnly();                           // +0x10

    for (int i = 0; i < numberOfIndices; i += 3)
    {
        const Index index[3] = { indexData[i], indexData[i + 1], indexData[i + 2] };
        Corner corner[3];
        for (int k = 0; k < 3; ++k)
        {
            corner[k].data = vertexData + static_cast<int>(descriptor.vertexSize) * static_cast<int>(index[k]);   // movsx: the size is signed
            corner[k].position = readVector(corner[k].data, descriptor.offsetPosition);
            corner[k].normal = readVector(corner[k].data, descriptor.offsetNormal);
        }

        const float distance0 = F(planeDistance(r, plane, corner[0].position));
        const float distance1 = F(planeDistance(r, plane, corner[1].position));
        const double distance2Register = planeDistance(r, plane, corner[2].position);
        const float distance2 = F(distance2Register);                                    // fst
        const float distance[3] = { distance0, distance1, distance2 };

        const int numberInFront = (inFront(distance2Register) ? 1 : 0) + (inFront(distance1) ? 1 : 0) + (inFront(distance0) ? 1 : 0);
        const int numberBehind = (behind(distance2Register) ? 1 : 0) + (behind(distance1) ? 1 : 0) + (behind(distance0) ? 1 : 0);
        const int numberOnPlane = 3 - numberBehind - numberInFront;

        if (numberOnPlane == 2)
        {
            Vector onPlanePositions[2];                                                   // zeroes both
            int found = 0;
            for (int k = 0; k < 3 && found < 2; ++k)
                if (onPlane(distance[k]))
                    onPlanePositions[found++] = corner[k].position;
            edges.push_back(Edge(onPlanePositions[0], onPlanePositions[1]));
        }

        if (numberOnPlane + numberInFront == 3)
        {
            frontIndices.push_back(index[0]);
            frontIndices.push_back(index[1]);
            frontIndices.push_back(index[2]);
            continue;
        }
        if (numberOnPlane + numberBehind == 3)
        {
            backIndices.push_back(index[0]);
            backIndices.push_back(index[1]);
            backIndices.push_back(index[2]);
            continue;
        }

        // the corner farthest in front (the first of equal ones; 0 when none is above 0)
        int farthest = 0;
        float farthestDistance = 0.0f;
        for (int k = 0; k < 3; ++k)
            if (farthestDistance < distance[k])
            {
                farthest = k;
                farthestDistance = distance[k];
            }

        // the cut vertices on the edges (0, 1), (1, 2), (2, 0); `opposite` is the corner that is not on that edge
        static const int cs_edges[3][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 } };   // local_1c8 .. local_1a8
        SplitVertex cut[3];                                                               // local_2b8
        int opposite[2] = { -1, -1 };
        int numberOfCuts = 0;
        for (int e = 0; e < 3; ++e)
        {
            const int a = cs_edges[e][0];
            const int b = cs_edges[e][1];
            float t = 0.0f;
            if (offPlane(distance[a]) && offPlane(distance[b]) && plane.findIntersection(corner[a].position, corner[b].position, cut[numberOfCuts].position, t))
            {
                opposite[numberOfCuts] = cs_edges[e][2];
                interpolateVertex(cut[numberOfCuts], format, descriptor, corner[a].data, corner[b].data, t);
                ++numberOfCuts;
            }
        }

        const int firstNewIndexValue = static_cast<int>(newVertices.size()) + numberOfVertices;
        for (int c = 0; c < numberOfCuts; ++c)
            newVertices.push_back(cut[c]);
        const Index newIndex0 = static_cast<Index>(firstNewIndexValue);                   // the 16 bit sums
        const Index newIndex1 = static_cast<Index>(firstNewIndexValue + 1);

        if (numberOfCuts == 1)
        {
            const int through = opposite[0];
            int remaining = 0;
            if (farthest == 0 || through == 0)
            {
                if (farthest == 1 || through == 1)
                {
                    if (farthest != 2 && through != 2)
                        remaining = 2;
                }
                else
                    remaining = 1;
            }
            addTriangle(corner[through].position, corner[through].normal, corner[farthest].position, corner[farthest].normal, cut[0].position, cut[0].normal,
                        index[through], index[farthest], newIndex0, frontIndices);
            addTriangle(corner[through].position, corner[through].normal, corner[remaining].position, corner[remaining].normal, cut[0].position, cut[0].normal,
                        index[through], index[remaining], newIndex0, backIndices);
            edges.push_back(Edge(corner[through].position, cut[0].position));
        }
        else if (numberOfCuts == 2)
        {
            int lone = 0;
            if (opposite[0] == 0 || opposite[1] == 0)
            {
                lone = 1;
                if (opposite[0] == 1 || opposite[1] == 1)
                    lone = 2;
            }
            const bool pairInFront = farthest == opposite[0] || farthest == opposite[1];
            std::vector<Index> &pairList = pairInFront ? frontIndices : backIndices;
            std::vector<Index> &loneList = pairInFront ? backIndices : frontIndices;
            const int c0 = opposite[0];
            const int c1 = opposite[1];
            addTriangle(corner[c0].position, corner[c0].normal, cut[0].position, cut[0].normal, cut[1].position, cut[1].normal, index[c0], newIndex0, newIndex1,
                        pairList);
            addTriangle(corner[c0].position, corner[c0].normal, cut[0].position, cut[0].normal, corner[c1].position, corner[c1].normal, index[c0], newIndex0,
                        index[c1], pairList);
            addTriangle(corner[lone].position, corner[lone].normal, cut[0].position, cut[0].normal, cut[1].position, cut[1].normal, index[lone], newIndex0,
                        newIndex1, loneList);
            edges.push_back(Edge(cut[0].position, cut[1].position));
        }
    }

    indexBuffer.unlock();
    vertexBuffer.unlock();

    // 3. the jitter (test ah, 0x44; jp: any component that is not equal to the zero vector's)
    if (!(jitter.x == Vector::zero.x && jitter.y == Vector::zero.y && jitter.z == Vector::zero.z))
    {
        for (size_t v = 0; v < newVertices.size(); ++v)
        {
            if (newVertices[v].jittered)
                continue;
            const float negativeY = -jitter.y;                                            // fchs; fstp
            const float negativeZ = -jitter.z;
            const int drawY = Random::random();
            const float offsetY = F(r(r(r.mul(static_cast<double>(drawY), r(D(jitter.y) - negativeY)) * cs_oneOverTwoTo31) + negativeY));
            const float negativeX = -jitter.x;
            const int drawX = Random::random();
            const float offsetX = F(r(r(r.mul(static_cast<double>(drawX), r(D(jitter.x) - negativeX)) * cs_oneOverTwoTo31) + negativeX));
            const int drawZ = Random::random();
            const float offsetZ = F(r(r(r.mul(static_cast<double>(drawZ), r(D(jitter.z) - negativeZ)) * cs_oneOverTwoTo31) + negativeZ));
            const Vector center = newVertices[v].position;
            for (size_t w = 0; w < newVertices.size(); ++w)
            {
                Vector &p = newVertices[w].position;
                const double dx = r(D(p.x) - center.x);
                const double dy = r(D(p.y) - center.y);
                const double dz = r(D(p.z) - center.z);
                if (r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)) < cs_coincidentDistanceSquared)
                {
                    newVertices[w].jittered = true;
                    p.x = F(r(D(offsetX) + p.x));
                    p.y = F(r(D(offsetY) + p.y));
                    p.z = F(r(D(offsetZ) + p.z));
                }
            }
        }
    }

    // 4. the vertex buffers of the two sides
    const std::vector<Index> frontUsed = sortedUnique(frontIndices);
    const std::vector<Index> backUsed = sortedUnique(backIndices);
    StaticVertexBuffer *const front = frontUsed.empty() ? 0 : new StaticVertexBuffer(format, static_cast<int>(frontUsed.size()));
    StaticVertexBuffer *const back = backUsed.empty() ? 0 : new StaticVertexBuffer(format, static_cast<int>(backUsed.size()));
    std::map<Index, Index> frontMap;
    std::map<Index, Index> backMap;

    if (front)
        front->lock();
    if (back)
        back->lock();
    vertexBuffer.lockReadOnly();
    {
        const int vertexSize = descriptor.vertexSize;
        uint8_t *frontDestination = front ? static_cast<uint8_t *>(front->begin().getDataPointer()) : 0;
        uint8_t *backDestination = back ? static_cast<uint8_t *>(back->begin().getDataPointer()) : 0;
        const uint8_t *source = static_cast<const uint8_t *>(vertexBuffer.beginReadOnly().getDataPointer());
        Index frontNext = 0;
        Index backNext = 0;
        unsigned int sourceIndex = 0;
        for (; static_cast<int>(sourceIndex & 0xffffu) < numberOfVertices; ++sourceIndex, source += vertexSize)
        {
            const Index value = static_cast<Index>(sourceIndex);
            if (front && contains(frontUsed, value))
            {
                std::memcpy(frontDestination, source, static_cast<size_t>(vertexSize));
                frontDestination += vertexSize;
                frontMap.insert(std::make_pair(value, frontNext++));
            }
            if (back && contains(backUsed, value))
            {
                std::memcpy(backDestination, source, static_cast<size_t>(vertexSize));
                backDestination += vertexSize;
                backMap.insert(std::make_pair(value, backNext++));
            }
        }

        const bool hasColor0 = format.hasColor0();                                        // (format >> 3) & 1
        const bool hasColor1 = format.hasColor1();                                        // (format >> 4) & 1
        const uint32_t red = PackedArgb::solidRed.getArgb();
        for (size_t v = 0; v < newVertices.size(); ++v, ++sourceIndex)
        {
            const Index value = static_cast<Index>(sourceIndex);
            if (front && contains(frontUsed, value))
            {
                writeVertex(newVertices[v], descriptor, frontDestination);
                if (hasColor0)
                    std::memcpy(frontDestination + descriptor.offsetColor0, &red, 4);
                if (hasColor1)
                    std::memcpy(frontDestination + descriptor.offsetColor1, &red, 4);
                frontDestination += vertexSize;
                frontMap.insert(std::make_pair(value, frontNext++));
            }
            if (back && contains(backUsed, value))
            {
                writeVertex(newVertices[v], descriptor, backDestination);
                if (hasColor0)
                    std::memcpy(backDestination + descriptor.offsetColor0, &red, 4);
                if (hasColor1)
                    std::memcpy(backDestination + descriptor.offsetColor1, &red, 4);
                backDestination += vertexSize;
                backMap.insert(std::make_pair(value, backNext++));
            }
        }
    }
    vertexBuffer.unlock();
    if (front)
        front->unlock();
    if (back)
        back->unlock();

    // the lists renumbered (find; the value of the node at +0x12)
    for (std::vector<Index>::iterator it = frontIndices.begin(); it != frontIndices.end(); ++it)
        *it = frontMap.find(*it)->second;
    for (std::vector<Index>::iterator it = backIndices.begin(); it != backIndices.end(); ++it)
        *it = backMap.find(*it)->second;

    geometry.frontVertexBuffer = front;
    geometry.backVertexBuffer = back;
}

void MeshSplitter::split(const Vector &jitter, const Plane &plane, const Shader &shader, StaticVertexBuffer &vertexBuffer, StaticIndexBuffer &indexBuffer,
                         PrimitiveData *&front, PrimitiveData *&back, EdgeList &edges)
{
    Geometry geometry;
    splitGeometry(jitter, plane, vertexBuffer, indexBuffer, geometry, edges);
    if (!geometry.frontIndices.empty())
        front = new PrimitiveData(shader, *geometry.frontVertexBuffer, geometry.frontIndices);   // 0xc bytes in the original
    if (!geometry.backIndices.empty())
        back = new PrimitiveData(shader, *geometry.backVertexBuffer, geometry.backIndices);
    delete geometry.frontVertexBuffer;                                                    // vtable slot 0 with 1
    delete geometry.backVertexBuffer;
}

// AxialBox::add of every position
AxialBox MeshSplitter::computeBox(const StaticVertexBuffer &vertexBuffer)
{
    AxialBox box;
    vertexBuffer.lockReadOnly();
    const VertexBufferDescriptor &descriptor = vertexBuffer.getVertexDescriptor();
    const uint8_t *data = static_cast<const uint8_t *>(vertexBuffer.beginReadOnly().getDataPointer());
    const uint8_t *const end = static_cast<const uint8_t *>(vertexBuffer.endReadOnly().getDataPointer());   // rebuilt every step
    for (; data != end; data += descriptor.vertexSize)
        box.add(readVector(data, descriptor.offsetPosition));
    vertexBuffer.unlock();
    return box;
}

// sx := (sx + a.x) + b.x (in the register), likewise y, z is stored between its two adds; then times 1 / (2 * count)
Vector MeshSplitter::computeEdgeCenter(const EdgeList &edges)
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (!edges.empty())
    {
        const X87::Rounder r;
        for (EdgeList::const_iterator it = edges.begin(); it != edges.end(); ++it)
        {
            const double sx = r(D(x) + it->first.x);
            const double sy = r(D(y) + it->first.y);
            z = F(r(D(z) + it->first.z));
            x = F(r(sx + it->second.x));
            y = F(r(sy + it->second.y));
            z = F(r(D(z) + it->second.z));
        }
        // the count: (end - begin) / 0x18 by the 0x2aaaaaab multiply, doubled, loaded as a qword (fild qword: exact), then fdivr 1.0
        const double inverse = r(1.0 / static_cast<double>(static_cast<int64_t>(edges.size()) * 2));
        x = F(r(D(x) * inverse));
        y = F(r(D(y) * inverse));
        z = F(r(D(z) * inverse));
    }
    return Vector(x, y, z);
}
