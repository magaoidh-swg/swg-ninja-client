// ComponentExtent.h -- union of child extents (FORM CMPT): a point/segment is inside if ANY child contains it.
#ifndef SWG_SHARED_COLLISION_COMPONENTEXTENT_H
#define SWG_SHARED_COLLISION_COMPONENTEXTENT_H

#include "CompositeExtent.h"

class ComponentExtent : public CompositeExtent
{
public:
    ComponentExtent();
    virtual ~ComponentExtent();

    static Extent *create(Iff &iff);
    static void install();
    static void remove();

    virtual void load(Iff &iff);
    virtual void write(Iff &iff) const;                               // UNIMPLEMENTED: the Iff is read-only
    virtual bool contains(const Vector &vector) const;
    virtual bool contains(const Vector &begin, const Vector &end) const;
    virtual Range rangedIntersect(const Line3d &line) const;
    virtual Range rangedIntersect(const Ray3d &ray) const;
    virtual Range rangedIntersect(const Segment3d &segment) const;
    virtual BaseExtent *clone() const;

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void load_0000(Iff &iff);

private:
    ComponentExtent(const ComponentExtent &);
    ComponentExtent &operator=(const ComponentExtent &);
};

#endif
