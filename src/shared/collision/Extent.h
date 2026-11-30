// Extent.h -- the generic (sphere) collision extent and the reference-counted base of all concrete extents.
#ifndef SWG_SHARED_COLLISION_EXTENT_H
#define SWG_SHARED_COLLISION_EXTENT_H

#include "BaseExtent.h"
#include <cstddef>

class Extent : public BaseExtent
{
public:
    Extent();                                                   // ET_Sphere, empty sphere
    explicit Extent(const ExtentType &type);
    explicit Extent(const Sphere &sphere);
    Extent(const ExtentType &type, const Sphere &sphere);
    Extent(const Vector &center, float radius);
    virtual ~Extent();

    static Extent *create(Iff &iff);
    static void install();
    static void remove();              // (empty in the binary)

    int getReferenceCount() const { return m_referenceCount; }
    int incrementReference() const { return ++m_referenceCount; }
    int decrementReference() const { return --m_referenceCount; }

    const Sphere &getSphere() const { return m_sphere; }
    void setSphere(const Sphere &sphere) { m_sphere = sphere; }

    // tests the segment against the bounding sphere only
    bool testSphereOnly(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;
    bool testSphereOnly(const Vector &point) const;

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

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void loadSphere(Iff &iff);
    void loadSphere_old(Iff &iff);
    void load_0000(Iff &iff);
    void load_0001(Iff &iff);

    Sphere m_sphere;

private:
    Extent(const Extent &);
    Extent &operator=(const Extent &);

    mutable int m_referenceCount;
};

#endif
