// SimpleExtent.h -- extent wrapping one MultiShape (FORM XSMP).  Used internally by CollisionMesh for its bounds; it is not bound
// to a tag in ExtentList (and is a BaseExtent, not an Extent: no sphere, no reference count).
#ifndef SWG_SHARED_COLLISION_SIMPLEEXTENT_H
#define SWG_SHARED_COLLISION_SIMPLEEXTENT_H

#include "BaseExtent.h"
#include "MultiShape.h"
#include <cstddef>

class SimpleExtent : public BaseExtent
{
public:
    SimpleExtent();
    explicit SimpleExtent(const MultiShape &shape);
    virtual ~SimpleExtent();

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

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

    const MultiShape &getShape() const { return m_shape; }
    void setShape(const MultiShape &shape) { m_shape = shape; }
    virtual Vector getCenter() const;
    virtual float getRadius() const;
    Vector getPosition() const { return m_shape.getCenter(); }        // = getCenter()

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void load_0000(Iff &iff);
    void loadShape(Iff &iff);

private:
    MultiShape m_shape;

    SimpleExtent(const SimpleExtent &);
    SimpleExtent &operator=(const SimpleExtent &);
};

#endif
