// MeshExtent.h -- extent whose shape is a triangle mesh (FORM CMSH).
#ifndef SWG_SHARED_COLLISION_MESHEXTENT_H
#define SWG_SHARED_COLLISION_MESHEXTENT_H

#include "SimpleCollisionMesh.h"
#include "Extent.h"

class MeshExtent : public Extent
{
public:
    MeshExtent();
    explicit MeshExtent(SimpleCollisionMesh *mesh);
    explicit MeshExtent(IndexedTriangleList *list);   // a new SimpleCollisionMesh around the list; nullptr: empty mesh
    virtual ~MeshExtent();

    static Extent *create(Iff &iff);
    static void install();
    static void remove();
    static SimpleCollisionMesh *createMesh(IndexedTriangleList *list = nullptr);   // nullptr: default mesh

    virtual void load(Iff &iff);
    virtual void write(Iff &iff) const;                               // UNIMPLEMENTED: the Iff is read-only
    virtual bool contains(const Vector &vector) const;
    virtual bool contains(const Vector &begin, const Vector &end) const;
    virtual Range rangedIntersect(const Line3d &line) const;
    virtual Range rangedIntersect(const Ray3d &ray) const;
    virtual Range rangedIntersect(const Segment3d &segment) const;
    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;
    virtual BaseExtent *clone() const;
    virtual void copy(const BaseExtent *source);
    virtual void transform(const BaseExtent *source, const Transform &tform, float scale);
    virtual AxialBox getBoundingBox() const;
    virtual Sphere getBoundingSphere() const;

    SimpleCollisionMesh *getMesh() const { return m_mesh; }
    void setMesh(IndexedTriangleList *list);                          // mesh->setMesh, then updateBounds

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void load_0000(Iff &iff);
    void updateBounds();

private:
    SimpleCollisionMesh *m_mesh;
    AxialBox m_box;

    MeshExtent(const MeshExtent &);
    MeshExtent &operator=(const MeshExtent &);
};

#endif
