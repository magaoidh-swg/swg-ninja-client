// CollisionBuckets.cpp -- see CollisionBuckets.h.
// x87 note: the original runs under PC_53 and converts with __ftol (truncation); the arithmetic is replayed in double
// and rounded to float where the asm stores a float.
#include "CollisionBuckets.h"
#include "Ftol.h"

#include "Bresenham.h"
#include "Intersect3d.h"
#include "TriangleTests.h"

#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }

    // __ftol: truncating conversion to a 64 bit integer; callers use the low 32 bits (src/shared/math/Ftol.h)
    inline int ftol(double v) { return SharedMath::ftolLow32(v); }

    // NodeChooser: collects the grid points inside [0, dimension)
    class NodeChooser : public Bresenham::PointSetter3d
    {
    public:
        NodeChooser(int dx, int dy, int dz) : m_results(), m_dx(dx), m_dy(dy), m_dz(dz) {}
        std::vector<Bresenham::Point3D> m_results;

    private:
        virtual void realSet(const Bresenham::Point3D &p)
        {
            if (p.x < m_dx && p.y < m_dy && p.z < m_dz && -1 < p.x && -1 < p.y && -1 < p.z)
                m_results.push_back(p);
        }
        int m_dx, m_dy, m_dz;
    };

    inline unsigned bucketCount(float span)
    {
        // span > 100 ? span / 100 : span / 10, truncated, plus one (constants)
        return static_cast<unsigned>(ftol(static_cast<double>(span) / (span > 100.0f ? 100.0 : 10.0))) + 1u;
    }
}

// bounds start out as the default AxialBox
CollisionBuckets::CollisionBuckets(const IndexedTriangleList *list)
    : m_list(list), m_bounds(), m_spanOfBounds(), m_sizeOfNode(), m_bucketsAlongX(0), m_bucketsAlongY(0), m_bucketsAlongZ(0), m_nodeMatrix(nullptr)
{
}

CollisionBuckets::~CollisionBuckets()
{
    destroy();
}

void CollisionBuckets::build(const Vector &minimumBounds, const Vector &maximumBounds)
{
    if (m_nodeMatrix)
        return;

    const std::vector<Vector> &vertices = m_list->getVertices();
    const std::vector<int32_t> &indices = m_list->getIndices();

    m_bounds.setMin(minimumBounds);
    m_bounds.setMax(maximumBounds);
    m_spanOfBounds = Vector(f(static_cast<double>(m_bounds.getMax().x) - m_bounds.getMin().x), f(static_cast<double>(m_bounds.getMax().y) - m_bounds.getMin().y),
                            f(static_cast<double>(m_bounds.getMax().z) - m_bounds.getMin().z));
    m_bucketsAlongX = bucketCount(m_spanOfBounds.x);
    m_bucketsAlongY = bucketCount(m_spanOfBounds.y);
    m_bucketsAlongZ = bucketCount(m_spanOfBounds.z);
    m_sizeOfNode = Vector(f(static_cast<double>(m_spanOfBounds.x) / static_cast<double>(m_bucketsAlongX)), f(static_cast<double>(m_spanOfBounds.y) / static_cast<double>(m_bucketsAlongY)),
                          f(static_cast<double>(m_spanOfBounds.z) / static_cast<double>(m_bucketsAlongZ)));

    m_nodeMatrix = new NodeMatrix();
    m_nodeMatrix->resize(m_bucketsAlongX);
    for (unsigned xx = 0; xx < m_bucketsAlongX; ++xx)
    {
        (*m_nodeMatrix)[xx].resize(m_bucketsAlongY);
        for (unsigned yy = 0; yy < m_bucketsAlongY; ++yy)
            (*m_nodeMatrix)[xx][yy].resize(m_bucketsAlongZ, nullptr);
    }

    const unsigned numberOfFaces = static_cast<unsigned>(indices.size() / 3);
    for (unsigned i = 0, index = 0; i < numberOfFaces; ++i)
    {
        const int index1 = indices[index++];
        const int index2 = indices[index++];
        const int index3 = indices[index++];
        const Vector &point1 = vertices.at(static_cast<size_t>(index1));
        const Vector &point2 = vertices.at(static_cast<size_t>(index2));
        const Vector &point3 = vertices.at(static_cast<size_t>(index3));
        for (unsigned xx = 0; xx < m_bucketsAlongX; ++xx)
        {
            for (unsigned yy = 0; yy < m_bucketsAlongY; ++yy)
            {
                for (unsigned zz = 0; zz < m_bucketsAlongZ; ++zz)
                {
                    // float(xx) * size + min (the x and y products stay in extended precision, the z product is stored first)
                    const float xxf = static_cast<float>(xx), yyf = static_cast<float>(yy);
                    const double a = static_cast<double>(xxf) * m_sizeOfNode.x;
                    const double b = static_cast<double>(yyf) * m_sizeOfNode.y;
                    const float c = f(static_cast<double>(zz) * m_sizeOfNode.z);
                    const Vector minimumNodeBounds(f(a + minimumBounds.x), f(b + minimumBounds.y), f(static_cast<double>(c) + minimumBounds.z));
                    const Vector maximumNodeBounds(f(static_cast<double>(minimumNodeBounds.x) + m_sizeOfNode.x), f(static_cast<double>(minimumNodeBounds.y) + m_sizeOfNode.y),
                                                   f(static_cast<double>(minimumNodeBounds.z) + m_sizeOfNode.z));
                    const AxialBox bounds(minimumNodeBounds, maximumNodeBounds);
                    if (Intersect3d::intersectTriangleBox(bounds, point1, point2, point3))
                    {
                        Node *&slot = (*m_nodeMatrix)[xx][yy][zz];
                        if (!slot)
                            slot = new Node(bounds);
                        slot->m_indices.push_back(index1);
                        slot->m_indices.push_back(index2);
                        slot->m_indices.push_back(index3);
                    }
                }
            }
        }
    }
}

void CollisionBuckets::destroy()
{
    if (!m_nodeMatrix)
        return;
    for (size_t xx = 0; xx < m_nodeMatrix->size(); ++xx)
        for (size_t yy = 0; yy < (*m_nodeMatrix)[xx].size(); ++yy)
            for (size_t zz = 0; zz < (*m_nodeMatrix)[xx][yy].size(); ++zz)
                delete (*m_nodeMatrix)[xx][yy][zz];
    delete m_nodeMatrix;
    m_nodeMatrix = nullptr;
}

const std::vector<int> *CollisionBuckets::getBucket(unsigned x, unsigned y, unsigned z, AxialBox *bounds) const
{
    if (!m_nodeMatrix || x >= m_bucketsAlongX || y >= m_bucketsAlongY || z >= m_bucketsAlongZ)
        return nullptr;
    const Node *node = (*m_nodeMatrix)[x][y][z];
    if (!node)
        return nullptr;
    if (bounds)
        *bounds = node->m_bounds;
    return &node->m_indices;
}

// the buckets on the Bresenham walk from begin to end (both converted to grid indices), nearest first
void CollisionBuckets::findCandidateBucketsToTestClosestToFarthest(const Vector &begin, const Vector &end, std::vector<Node *> &nodes) const
{
    if (!m_nodeMatrix)
        return;
    // the x scale stays unrounded, the y and z scales are stored as floats
    const double invX = 1.0 / static_cast<double>(m_sizeOfNode.x);
    const float invY = f(1.0 / static_cast<double>(m_sizeOfNode.y));
    const float invZ = f(1.0 / static_cast<double>(m_sizeOfNode.z));
    const int beginX = ftol((static_cast<double>(begin.x) - m_bounds.getMin().x) * invX);
    const int beginY = ftol((static_cast<double>(begin.y) - m_bounds.getMin().y) * invY);
    const int beginZ = ftol((static_cast<double>(begin.z) - m_bounds.getMin().z) * invZ);
    const int endX = ftol((static_cast<double>(end.x) - m_bounds.getMin().x) * invX);
    const int endY = ftol((static_cast<double>(end.y) - m_bounds.getMin().y) * invY);
    const int endZ = ftol((static_cast<double>(end.z) - m_bounds.getMin().z) * invZ);

    NodeChooser chooser(static_cast<int>(m_bucketsAlongX), static_cast<int>(m_bucketsAlongY), static_cast<int>(m_bucketsAlongZ));
    Bresenham::FindPointsAlong(Bresenham::Point3D(beginX, beginY, beginZ), Bresenham::Point3D(endX, endY, endZ), true, chooser);
    nodes.reserve(chooser.m_results.size());
    for (size_t i = 0; i < chooser.m_results.size(); ++i)
    {
        const Bresenham::Point3D &p = chooser.m_results[i];
        Node *node = (*m_nodeMatrix)[static_cast<size_t>(p.x)][static_cast<size_t>(p.y)][static_cast<size_t>(p.z)];
        if (node)
            nodes.push_back(node);
    }
}

bool CollisionBuckets::intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    // direction and magnitude: the component differences stay in extended precision for the magnitude, the direction is the
    // float-stored difference, normalised
    const double dx = static_cast<double>(end.x) - begin.x, dy = static_cast<double>(end.y) - begin.y, dz = static_cast<double>(end.z) - begin.z;
    Vector direction(f(dx), f(dy), f(dz));
    const float magnitude = f(std::sqrt((dx * dx + dy * dy) + dz * dz));
    bool hit = false;
    if (!direction.normalize())
        return false;

    const Ray3d ray(begin, direction);
    Intersect3d::ResultData data(false);
    if (!m_bounds.contains(begin) && !Intersect3d::intersectRayABoxWithData(ray, m_bounds, &data))
        return false;
    const float lengthToFront = data.m_length;
    data.m_length = 0.0f;
    if (!m_bounds.contains(end))
    {
        const Ray3d reverse(end, Vector(-direction.x, -direction.y, -direction.z));
        if (!Intersect3d::intersectRayABoxWithData(reverse, m_bounds, &data))
            return false;
    }
    const float lengthToBack = data.m_length;

    std::vector<Node *> nodesToTest;
    {
        // closeBegin = begin + direction * lengthToFront; closeEnd = begin + direction * (magnitude - lengthToBack) with the
        // subtraction in extended precision
        const Vector offsetBegin(f(static_cast<double>(direction.x) * lengthToFront), f(static_cast<double>(direction.y) * lengthToFront), f(static_cast<double>(direction.z) * lengthToFront));
        const Vector closeBegin(f(static_cast<double>(offsetBegin.x) + begin.x), f(static_cast<double>(offsetBegin.y) + begin.y), f(static_cast<double>(offsetBegin.z) + begin.z));
        const double remaining = static_cast<double>(magnitude) - lengthToBack;
        const Vector offsetEnd(f(static_cast<double>(direction.x) * remaining), f(static_cast<double>(direction.y) * remaining), f(static_cast<double>(direction.z) * remaining));
        const Vector closeEnd(f(static_cast<double>(offsetEnd.x) + begin.x), f(static_cast<double>(offsetEnd.y) + begin.y), f(static_cast<double>(offsetEnd.z) + begin.z));
        findCandidateBucketsToTestClosestToFarthest(closeBegin, closeEnd, nodesToTest);
    }
    if (nodesToTest.empty())
        return false;

    float bestTime = magnitude;
    Triangle3d bestTriangle;
    const std::vector<Vector> &vertices = m_list->getVertices();
    bool done = false;
    for (size_t n = 0; n < nodesToTest.size() && !done; ++n)
    {
        const Node *node = nodesToTest[n];
        if (!node)
            continue;
        if (!Intersect3d::intersectRayABoxWithData(ray, node->m_bounds, &data))
            continue;
        // no point testing further once the bucket entry is beyond the best hit (a NaN length keeps going)
        done = static_cast<double>(data.m_length) > bestTime;
        if (done)
            continue;
        const unsigned numberOfFaces = static_cast<unsigned>(node->m_indices.size() / 3);
        for (unsigned i = 0, index = 0; i < numberOfFaces; ++i)
        {
            const int index1 = node->m_indices[index++];
            const int index2 = node->m_indices[index++];
            const int index3 = node->m_indices[index++];
            const Triangle3d triangle(vertices.at(static_cast<size_t>(index1)), vertices.at(static_cast<size_t>(index2)), vertices.at(static_cast<size_t>(index3)));
            Vector hitPoint(0.0f, 0.0f, 0.0f);
            float t;
            if (Intersect3d::IntersectRayTriSided(ray, triangle, hitPoint, t))
            {
                if (t < bestTime)
                {
                    bestTriangle = triangle;
                    bestTime = t;
                    hit = true;
                }
            }
        }
    }
    if (hit)
    {
        if (surfaceNormal)
            *surfaceNormal = bestTriangle.getNormal();
        if (time)
            *time = f(static_cast<double>(bestTime) / magnitude);
    }
    return hit;
}
