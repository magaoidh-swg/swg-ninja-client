// CollisionBuckets.h -- uniform grid of triangle buckets over a mesh, used to accelerate SimpleCollisionMesh::intersect.
#ifndef SWG_SHARED_COLLISION_COLLISIONBUCKETS_H
#define SWG_SHARED_COLLISION_COLLISIONBUCKETS_H

#include "AxialBox.h"
#include "IndexedTriangleList.h"
#include "Shapes3d.h"
#include <vector>

class CollisionBuckets
{
public:
    explicit CollisionBuckets(const IndexedTriangleList *list);
    ~CollisionBuckets();

    void build(const Vector &minimumBounds, const Vector &maximumBounds);
    void destroy();
    bool intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    // inspection for the tests
    bool isBuilt() const { return m_nodeMatrix != nullptr; }
    unsigned getBucketsAlongX() const { return m_bucketsAlongX; }
    unsigned getBucketsAlongY() const { return m_bucketsAlongY; }
    unsigned getBucketsAlongZ() const { return m_bucketsAlongZ; }
    const Vector &getSizeOfNode() const { return m_sizeOfNode; }
    const AxialBox &getBounds() const { return m_bounds; }
    // the triangle indices stored in bucket (x, y, z), or nullptr for an empty bucket; *bounds receives the bucket box
    const std::vector<int> *getBucket(unsigned x, unsigned y, unsigned z, AxialBox *bounds = nullptr) const;
    // the boxes of the buckets findCandidateBucketsToTestClosestToFarthest returns for (begin, end), in its order
    void getCandidateBucketBounds(const Vector &begin, const Vector &end, std::vector<AxialBox> &bounds) const;

    // New code, no counterpart in the original ([ClientImprovements] fastGroundLoad through GroundLoadWork::isOn): build's triangle tests run on the
    // GroundLoadWork workers when a mesh needs at least cms_minimumParallelTests of them.  Each worker takes whole buckets and tests every face against them
    // in the faces' order, so every bucket gets the same indices in the same order as the original loop; the buckets' boxes are the same expressions.  With
    // the key off, a smaller mesh or a mesh with an index outside its vertices (the original loop throws there, part way through) runs the original loop.
    static const unsigned cms_minimumParallelTests = 16384;
    struct BuildStatistics
    {
        unsigned long long builds = 0;              // build calls that built a matrix
        unsigned long long parallelBuilds = 0;      // ... on the workers
        unsigned long long triangleTests = 0;       // intersectTriangleBox calls of those builds
        unsigned long long parallelTriangleTests = 0;
        double milliseconds = 0.0;                  // the calling thread's time in build
        double parallelMilliseconds = 0.0;
    };
    static BuildStatistics getBuildStatistics();

private:
    struct Node
    {
        explicit Node(const AxialBox &bounds) : m_indices(), m_bounds(bounds) {}
        std::vector<int> m_indices;
        AxialBox m_bounds;
    };
    typedef std::vector<Node *> NodeRow;
    typedef std::vector<NodeRow> NodeColumn;
    typedef std::vector<NodeColumn> NodeMatrix;

    void findCandidateBucketsToTestClosestToFarthest(const Vector &begin, const Vector &end, std::vector<Node *> &nodes) const;
    // fastGroundLoad: the triangle tests of build on the workers; false when the mesh is not one for them (build then runs the original loop)
    bool buildOnWorkers(const Vector &minimumBounds, const std::vector<Vector> &vertices, const std::vector<int32_t> &indices);

    const IndexedTriangleList *m_list;
    AxialBox m_bounds;
    Vector m_spanOfBounds;
    Vector m_sizeOfNode;
    unsigned m_bucketsAlongX, m_bucketsAlongY, m_bucketsAlongZ;
    NodeMatrix *m_nodeMatrix;

    CollisionBuckets(const CollisionBuckets &);
    CollisionBuckets &operator=(const CollisionBuckets &);
};

#endif
