// DetailExtent.h -- level-of-detail stack of child extents (FORM DTAL): a query must satisfy EVERY child.
#ifndef SWG_SHARED_COLLISION_DETAILEXTENT_H
#define SWG_SHARED_COLLISION_DETAILEXTENT_H

#include "CompositeExtent.h"

class DetailExtent : public CompositeExtent
{
public:
    DetailExtent();
    virtual ~DetailExtent();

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
    virtual bool validate() const;

    static int countExtents(const BaseExtent *extent);

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void load_0000(Iff &iff);

private:
    DetailExtent(const DetailExtent &);
    DetailExtent &operator=(const DetailExtent &);
};

#endif
