// CollisionMesh.h -- CollisionSurface / CollisionMesh: abstract triangle mesh with a lazily rebuilt bounding SimpleExtent.
#ifndef SWG_SHARED_COLLISION_COLLISIONMESH_H
#define SWG_SHARED_COLLISION_COLLISIONMESH_H

#include "ContactPoint.h"
#include "SimpleExtent.h"
#include "Triangle3d.h"
#include "Transform.h"

#include <vector>

class BoxTree;
class Iff;

class CollisionSurface
{
public:
    CollisionSurface() {}
    virtual ~CollisionSurface() {}
};

class CollisionMesh : public CollisionSurface
{
public:
    CollisionMesh();
    virtual ~CollisionMesh();

    virtual const Transform &getTransform_o2p() const;
    virtual const Transform &getTransform_o2w() const;
    virtual float getScale() const;
    virtual const BaseExtent *getExtent_l() const;
    virtual const BaseExtent *getExtent_p() const;

    virtual void clear();
    virtual void merge();
    virtual int scrub();
    virtual void calcBounds() const;
    virtual bool getBoundsDirty() const;
    virtual void setBoundsDirty(bool dirty) const;
    virtual AxialBox getBoundingABox() const;
    virtual Sphere getBoundingSphere() const;

    virtual int getVertexCount() const = 0;
    virtual const Vector &getVertex(int whichVertex) const = 0;
    virtual void setVertex(int whichVertex, const Vector &newPoint) = 0;
    virtual int getTriCount() const = 0;
    virtual const IndexedTri &getIndexedTri(int whichTri) const = 0;
    virtual void setIndexedTri(int whichTri, const IndexedTri &newTri) = 0;
    virtual Triangle3d getTriangle(int whichTri) const = 0;
    virtual void deleteVertex(int whichVertex) = 0;
    virtual void deleteVertices(const std::vector<int> &vertexIndices) = 0;
    virtual void deleteTri(int whichTri) = 0;
    virtual void deleteTris(const std::vector<int> &triIndices) = 0;

    // queries MeshExtent forwards to
    virtual bool intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;
    virtual Range intersectRange(const Segment3d &segment) const;
    virtual Range intersectRange(const Ray3d &ray) const;
    virtual Range intersectRange(const Line3d &line) const;

    // single-triangle queries (sided = front facing hits only)
    virtual bool testIntersect(const Line3d &line, int triId) const;
    virtual bool testIntersect(const Ray3d &ray, int triId) const;
    virtual bool testIntersect(const Segment3d &segment, int triId) const;
    virtual bool testIntersectUnsided(const Line3d &line, int triId) const;
    virtual bool testIntersectUnsided(const Ray3d &ray, int triId) const;
    virtual bool testIntersectUnsided(const Segment3d &segment, int triId) const;
    virtual bool testIntersect(const Line3d &line, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersect(const Ray3d &ray, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersect(const Segment3d &segment, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersectUnsided(const Line3d &line, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersectUnsided(const Ray3d &ray, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersectUnsided(const Segment3d &segment, int triId, ContactPoint &outLoc) const;
    virtual bool testIntersect(const Line3d &line, int triId, LineIntersectResult &result) const;
    virtual bool testIntersect(const Ray3d &ray, int triId, LineIntersectResult &result) const;
    virtual bool testIntersect(const Segment3d &segment, int triId, LineIntersectResult &result) const;

    // whole-mesh queries (the box tree, when there is one, preselects the triangles)
    virtual bool testIntersect(const Line3d &line) const;
    virtual bool testIntersect(const Ray3d &ray) const;
    virtual bool testIntersect(const Segment3d &segment) const;
    virtual bool intersectAny(const Line3d &line, ContactPoint &outLoc) const;
    virtual bool intersectAny(const Ray3d &ray, ContactPoint &outLoc) const;
    virtual bool intersectAny(const Segment3d &segment, ContactPoint &outLoc) const;
    virtual int intersectAll(const Line3d &line, std::vector<LineIntersectResult> &results) const;
    virtual int intersectAll(const Ray3d &ray, std::vector<LineIntersectResult> &results) const;
    virtual int intersectAll(const Segment3d &segment, std::vector<LineIntersectResult> &results) const;
    virtual bool testBounds(const Line3d &line) const;
    virtual bool testBounds(const Segment3d &segment) const;
    virtual bool testBounds(const Ray3d &ray) const;
    // not here (they work on FloorLocator, a class of the floor library; reconstructed as FloorMesh members): intersectClosest,
    // findClosestPair

    void makeResult(bool hit, int id, const Vector &pos, float param, ContactPoint &result) const;
    void makeResult(bool hit, int id, const Vector &pos, float param, LineIntersectResult &result) const;
    void makeResult(bool hit, int id, const Vector &pos, float param, bool &result) const;
    std::vector<int> &getTempResultVector() const;
    // only caller: CellObject::endBaselines: replace the vector by the vertices / by three vertex indices per triangle (getIndexedTri slot 0x48)
    void getVertexList(std::vector<Vector> &out) const;
    void getIndexList(std::vector<int> &out) const;

    virtual void transform(const CollisionMesh *sourceMesh, const Transform &tform, float scale);

    virtual bool hasBoxTree() const;
    virtual void buildBoxTree();
    virtual const BoxTree *getBoxTree() const { return m_boxTree; }

    SimpleExtent *getExtent() const { return m_extent; }

protected:
    virtual void finalizeData() = 0;      // slot 65 (in SimpleCollisionMesh)

    int m_id;
    int m_version;
    BoxTree *m_boxTree;
    mutable SimpleExtent *m_extent;

private:
    mutable bool m_boundsDirty;

    CollisionMesh(const CollisionMesh &);
    CollisionMesh &operator=(const CollisionMesh &);
};

#endif
