// SimpleCollisionMesh.h -- CollisionMesh backed by an IndexedTriangleList (the mesh MeshExtent owns).
#ifndef SWG_SHARED_COLLISION_SIMPLECOLLISIONMESH_H
#define SWG_SHARED_COLLISION_SIMPLECOLLISIONMESH_H

#include "CollisionBuckets.h"
#include "CollisionMesh.h"
#include "IndexedTriangleList.h"

class SimpleCollisionMesh : public CollisionMesh
{
public:
    SimpleCollisionMesh();
    explicit SimpleCollisionMesh(IndexedTriangleList *mesh);
    virtual ~SimpleCollisionMesh();

    static void setUseBuckets(bool useBuckets);
    static bool getUseBuckets();

    SimpleCollisionMesh *clone() const;

    virtual int getVertexCount() const;
    virtual const Vector &getVertex(int whichVertex) const;
    virtual void setVertex(int whichVertex, const Vector &newPoint);
    virtual int getTriCount() const;
    virtual const IndexedTri &getIndexedTri(int whichTri) const;
    virtual void setIndexedTri(int whichTri, const IndexedTri &newTri);
    virtual Triangle3d getTriangle(int whichTri) const;
    virtual void deleteVertex(int whichVertex);
    virtual void deleteVertices(const std::vector<int> &vertexIndices);
    virtual void deleteTri(int whichTri);
    virtual void deleteTris(const std::vector<int> &triIndices);

    virtual bool intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    virtual void transform(const CollisionMesh *sourceMesh, const Transform &tform, float scale);

    virtual void read(Iff &iff);
    virtual void write(Iff &iff) const;                          // UNIMPLEMENTED: the Iff is read-only
    virtual void setMesh(IndexedTriangleList *mesh);
    virtual void assignMesh(const CollisionMesh *source);
    virtual const IndexedTriangleList *getMesh() const;
    const CollisionBuckets *getBuckets() const { return m_buckets; }

protected:
    virtual void finalizeData();

private:
    IndexedTriangleList *m_mesh;
    CollisionBuckets *m_buckets;
};

#endif
