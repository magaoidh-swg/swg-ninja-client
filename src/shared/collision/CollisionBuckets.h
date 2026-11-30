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
