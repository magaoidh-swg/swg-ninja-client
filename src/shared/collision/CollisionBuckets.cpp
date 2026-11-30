// CollisionBuckets.cpp -- see CollisionBuckets.h.
// x87 note: the original is x87 code that converts with __ftol (truncation).  The retail client runs the collision code at precision
// control 24 bits (CollisionWorld::update sets it through FloatingPointUnit::setPrecision).  build
// intersect and findCandidateBucketsToTestClosestToFarthest replay their x87
// chains with X87::Ext (rounded to the precision control of the calling thread: 24 bits there, identity at 53 bits) and round to float where
// the original stores a float.
#include "CollisionBuckets.h"
#include "Ftol.h"

#include "Bresenham.h"
#include "GroundLoadWork.h"
#include "Intersect3d.h"
#include "TriangleTests.h"
#include "X87Precision.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <stdexcept>

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline float f(const X87::Ext &v) { return v.toFloat(); }   // fstp dword of an x87 register value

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

    // span > 100 ? span / 100 : span / 10, truncated, plus one.  The fdiv rounds the
    // quotient to the precision control before __ftol truncates it: at 24 bits a span just below a multiple of 10 (100) gives the next count up.
    inline unsigned bucketCount(const X87::Rounder &q, float span)
    {
        return static_cast<unsigned>(ftol((q.e(span) / (span > 100.0f ? 100.0 : 10.0)).v)) + 1u;
    }

    // ---- [ClientImprovements] fastGroundLoad (new code, no counterpart in the original): the statistics of build (both paths count them) ------
    std::mutex s_statisticsLock;
    CollisionBuckets::BuildStatistics s_statistics;

    void countBuild(bool parallel, unsigned long long tests, double milliseconds)
    {
        std::lock_guard<std::mutex> lock(s_statisticsLock);
        ++s_statistics.builds;
        s_statistics.triangleTests += tests;
        s_statistics.milliseconds += milliseconds;
        if (parallel)
        {
            ++s_statistics.parallelBuilds;
            s_statistics.parallelTriangleTests += tests;
            s_statistics.parallelMilliseconds += milliseconds;
        }
    }

    double millisecondsSince(const std::chrono::steady_clock::time_point &start)
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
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

    const std::chrono::steady_clock::time_point buildStart = std::chrono::steady_clock::now();   // build statistics (both paths)
    const X87::Rounder q;
    const std::vector<Vector> &vertices = m_list->getVertices();
    const std::vector<int32_t> &indices = m_list->getIndices();

    m_bounds.setMin(minimumBounds);
    m_bounds.setMax(maximumBounds);
    m_spanOfBounds = Vector(f(static_cast<double>(m_bounds.getMax().x) - m_bounds.getMin().x), f(static_cast<double>(m_bounds.getMax().y) - m_bounds.getMin().y),
                            f(static_cast<double>(m_bounds.getMax().z) - m_bounds.getMin().z));
    m_bucketsAlongX = bucketCount(q, m_spanOfBounds.x);
    m_bucketsAlongY = bucketCount(q, m_spanOfBounds.y);
    m_bucketsAlongZ = bucketCount(q, m_spanOfBounds.z);
    // span / (float)count: one fdivr of a float by a small integer, stored -- the correctly rounded float at either precision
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

    // fastGroundLoad: the tests on the workers (CollisionBuckets.h); with the key off, or for a mesh that is not one for them, the original loop below
    if (GroundLoadWork::isOn() && buildOnWorkers(minimumBounds, vertices, indices))
    {
        countBuild(true, static_cast<unsigned long long>(indices.size() / 3) * m_bucketsAlongX * m_bucketsAlongY * m_bucketsAlongZ, millisecondsSince(buildStart));
        return;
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
                    // float(xx) * size + min: xx and yy are stored as floats first, the x and y products stay in x87
                    // registers for their sums, the z product (zz loaded as an integer) is stored first; every step rounded to the precision control
                    const float xxf = static_cast<float>(xx), yyf = static_cast<float>(yy);
                    const X87::Ext a = q.e(xxf) * m_sizeOfNode.x;
                    const X87::Ext b = q.e(yyf) * m_sizeOfNode.y;
                    const float c = f(q.e(static_cast<double>(zz)) * m_sizeOfNode.z);
                    const Vector minimumNodeBounds(f(a + minimumBounds.x), f(b + minimumBounds.y), f(q.e(c) + minimumBounds.z));
                    const Vector maximumNodeBounds(f(q.e(minimumNodeBounds.x) + m_sizeOfNode.x), f(q.e(minimumNodeBounds.y) + m_sizeOfNode.y),
                                                   f(q.e(minimumNodeBounds.z) + m_sizeOfNode.z));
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
    countBuild(false, static_cast<unsigned long long>(numberOfFaces) * m_bucketsAlongX * m_bucketsAlongY * m_bucketsAlongZ, millisecondsSince(buildStart));
}

// New code, no counterpart in the original ([ClientImprovements] fastGroundLoad): build's triangle tests on the GroundLoadWork workers.  The matrix is
// set up by build (the same sizes); the workers take whole buckets (ranges in the original loop's xx / yy / zz order) and test every face against each of them in
// the faces' order, appending to that bucket's own list, so each bucket ends with the indices of the original loop in its order.  The box of a bucket is the
// original loop's expression (computed once per bucket instead of once per face and bucket: the same operands, the same value).  The nodes are then made on the
// calling thread in the original loop's bucket order.  Every index is checked first: a mesh with one outside its vertices takes the original loop, which throws
// std::out_of_range part way through.
bool CollisionBuckets::buildOnWorkers(const Vector &minimumBounds, const std::vector<Vector> &vertices, const std::vector<int32_t> &indices)
{
    const unsigned numberOfFaces = static_cast<unsigned>(indices.size() / 3);
    const unsigned long long buckets = static_cast<unsigned long long>(m_bucketsAlongX) * m_bucketsAlongY * m_bucketsAlongZ;
    if (buckets < 2 || buckets > 0x1000000ull || static_cast<unsigned long long>(numberOfFaces) * buckets < cms_minimumParallelTests)
        return false;
    const size_t vertexCount = vertices.size();
    for (size_t i = 0; i < static_cast<size_t>(numberOfFaces) * 3; ++i)
        if (indices[i] < 0 || static_cast<size_t>(indices[i]) >= vertexCount)
            return false;
    const int workers = GroundLoadWork::getNumberOfWorkers();
    if (workers <= 0)
        return false;

    const unsigned bucketTotal = static_cast<unsigned>(buckets);
    std::vector<AxialBox> boxes;
    boxes.reserve(bucketTotal);
    const X87::Rounder q;   // the calling thread's precision control, as in the original loop (the workers get the caller's control word from GroundLoadWork)
    for (unsigned xx = 0; xx < m_bucketsAlongX; ++xx)
        for (unsigned yy = 0; yy < m_bucketsAlongY; ++yy)
            for (unsigned zz = 0; zz < m_bucketsAlongZ; ++zz)
            {
                // the expressions of the original loop of build (every step rounded to the precision control)
                const float xxf = static_cast<float>(xx), yyf = static_cast<float>(yy);
                const X87::Ext a = q.e(xxf) * m_sizeOfNode.x;
                const X87::Ext b = q.e(yyf) * m_sizeOfNode.y;
                const float c = f(q.e(static_cast<double>(zz)) * m_sizeOfNode.z);
                const Vector minimumNodeBounds(f(a + minimumBounds.x), f(b + minimumBounds.y), f(q.e(c) + minimumBounds.z));
                const Vector maximumNodeBounds(f(q.e(minimumNodeBounds.x) + m_sizeOfNode.x), f(q.e(minimumNodeBounds.y) + m_sizeOfNode.y),
                                               f(q.e(minimumNodeBounds.z) + m_sizeOfNode.z));
                boxes.push_back(AxialBox(minimumNodeBounds, maximumNodeBounds));
            }

    std::vector<std::vector<int> > lists(bucketTotal);
    const unsigned chunks = std::min<unsigned>(bucketTotal, static_cast<unsigned>(workers + 1) * 4u);
    GroundLoadWork::parallelFor(static_cast<int>(chunks), [&](int chunk) {
        const unsigned first = static_cast<unsigned>((static_cast<unsigned long long>(bucketTotal) * static_cast<unsigned>(chunk)) / chunks);
        const unsigned last = static_cast<unsigned>((static_cast<unsigned long long>(bucketTotal) * (static_cast<unsigned>(chunk) + 1u)) / chunks);
        for (unsigned i = 0, index = 0; i < numberOfFaces; ++i)
        {
            const int index1 = indices[index++];
            const int index2 = indices[index++];
            const int index3 = indices[index++];
            const Vector &point1 = vertices[static_cast<size_t>(index1)];
            const Vector &point2 = vertices[static_cast<size_t>(index2)];
            const Vector &point3 = vertices[static_cast<size_t>(index3)];
            for (unsigned bucket = first; bucket < last; ++bucket)
                if (Intersect3d::intersectTriangleBox(boxes[bucket], point1, point2, point3))
                {
                    std::vector<int> &list = lists[bucket];
                    list.push_back(index1);
                    list.push_back(index2);
                    list.push_back(index3);
                }
        }
    });

    unsigned bucket = 0;
    for (unsigned xx = 0; xx < m_bucketsAlongX; ++xx)
        for (unsigned yy = 0; yy < m_bucketsAlongY; ++yy)
            for (unsigned zz = 0; zz < m_bucketsAlongZ; ++zz, ++bucket)
                if (!lists[bucket].empty())
                {
                    Node *const node = new Node(boxes[bucket]);
                    node->m_indices.swap(lists[bucket]);
                    (*m_nodeMatrix)[xx][yy][zz] = node;
                }
    return true;
}

CollisionBuckets::BuildStatistics CollisionBuckets::getBuildStatistics()
{
    std::lock_guard<std::mutex> lock(s_statisticsLock);
    return s_statistics;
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

void CollisionBuckets::getCandidateBucketBounds(const Vector &begin, const Vector &end, std::vector<AxialBox> &bounds) const
{
    std::vector<Node *> nodes;
    findCandidateBucketsToTestClosestToFarthest(begin, end, nodes);
    bounds.clear();
    for (size_t i = 0; i < nodes.size(); ++i)
        bounds.push_back(nodes[i]->m_bounds);
}

// the buckets on the Bresenham walk from begin to end (both converted to grid indices), nearest first.  The grid
// coordinates follow: 1.0f / size.x stays in a register for the whole function, 1.0f / size.y and 1.0f / size.z
// are stored as floats; each (coordinate - minimum) * scale is a register value that __ftol truncates.  Every fsub / fmul / fdiv is rounded to
// the precision control (X87::Ext: 24 bits in the retail client's collision update, identity at 53), so at 24 bits a coordinate just below a
// bucket boundary can round up onto it, as in the original.
void CollisionBuckets::findCandidateBucketsToTestClosestToFarthest(const Vector &begin, const Vector &end, std::vector<Node *> &nodes) const
{
    if (!m_nodeMatrix)
        return;
    typedef X87::Ext E;
    const X87::Rounder q;
    const E invX = q.e(1.0) / m_sizeOfNode.x;
    const float invY = f(q.e(1.0) / m_sizeOfNode.y);
    const float invZ = f(q.e(1.0) / m_sizeOfNode.z);
    const Vector &minimum = m_bounds.getMin();
    const int beginX = ftol(((q.e(begin.x) - minimum.x) * invX).v);
    const int beginY = ftol(((q.e(begin.y) - minimum.y) * invY).v);
    const int beginZ = ftol(((q.e(begin.z) - minimum.z) * invZ).v);
    const int endX = ftol(((q.e(end.x) - minimum.x) * invX).v);
    const int endY = ftol(((q.e(end.y) - minimum.y) * invY).v);
    const int endZ = ftol(((q.e(end.z) - minimum.z) * invZ).v);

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

// The x87 chains are replayed through X87::Ext (every fsub / fmul / faddp / fsqrt rounded to the precision control: 24 bits
// in the retail client's collision update, identity at 53): the segment length and the distance to the back of the
// bounds, magnitude - lengthToBack, which stays in a register for its three products.
bool CollisionBuckets::intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    typedef X87::Ext E;
    const X87::Rounder q;
    // direction and magnitude: the component differences stay in registers for the magnitude, ((dx*dx + dy*dy) + dz*dz) and its fsqrt; the
    // direction is the float-stored difference, normalised
    const E dx = q.e(end.x) - begin.x, dy = q.e(end.y) - begin.y, dz = q.e(end.z) - begin.z;
    Vector direction(f(dx), f(dy), f(dz));
    const float magnitude = f(q.sqrt((dx * dx + dy * dy) + dz * dz));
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
        // subtraction in a register (one rounded operation per stored float everywhere else; Vector::operator+ adds the stored offset)
        const Vector offsetBegin(f(q.e(direction.x) * lengthToFront), f(q.e(direction.y) * lengthToFront), f(q.e(direction.z) * lengthToFront));
        const Vector closeBegin(f(q.e(begin.x) + offsetBegin.x), f(q.e(begin.y) + offsetBegin.y), f(q.e(begin.z) + offsetBegin.z));
        const E remaining = q.e(magnitude) - lengthToBack;
        const Vector offsetEnd(f(q.e(direction.x) * remaining), f(q.e(direction.y) * remaining), f(q.e(direction.z) * remaining));
        const Vector closeEnd(f(q.e(begin.x) + offsetEnd.x), f(q.e(begin.y) + offsetEnd.y), f(q.e(begin.z) + offsetEnd.z));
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
