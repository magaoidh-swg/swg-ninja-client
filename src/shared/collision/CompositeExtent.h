// CompositeExtent.h -- base class of extents that own a list of child extents (ComponentExtent, DetailExtent).
#ifndef SWG_SHARED_COLLISION_COMPOSITEEXTENT_H
#define SWG_SHARED_COLLISION_COMPOSITEEXTENT_H

#include "Extent.h"
#include <vector>

class CompositeExtent : public Extent
{
public:
    explicit CompositeExtent(const ExtentType &type);
    virtual ~CompositeExtent();

    virtual void load(Iff &iff);
    virtual void write(Iff &iff) const;                 // UNIMPLEMENTED: the Iff is read-only
    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;
    virtual void copy(const BaseExtent *source);
    virtual void transform(const BaseExtent *source, const Transform &tform, float scale);
    virtual AxialBox getBoundingBox() const;
    virtual Sphere getBoundingSphere() const;

    virtual int getExtentCount() const;
    virtual BaseExtent *getExtent(int whichExtent);
    virtual const BaseExtent *getExtent(int whichExtent) const;
    virtual void attachExtent(BaseExtent *newExtent);

protected:
    void updateBounds();
    void cloneChildren(CompositeExtent *destination) const;
    void load_0000(Iff &iff);

    std::vector<BaseExtent *> *m_extents;
    AxialBox m_box;

private:
    CompositeExtent(const CompositeExtent &);
    CompositeExtent &operator=(const CompositeExtent &);
};

#endif
