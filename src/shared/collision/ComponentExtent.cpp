// ComponentExtent.cpp -- see ComponentExtent.h.
#include "ComponentExtent.h"

#include "CollisionIff.h"
#include "ExtentList.h"
#include "Intersect3d.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_CMPT = TAG(C, M, P, T);
    const Tag TAG_0000 = TAG_STR("0000");
}

SWG_ORIGINAL_LAYOUT(sizeof(ComponentExtent) == 0x38, "ComponentExtent is 0x38 bytes");

void ComponentExtent::install()
{
    ExtentList::assignBinding(TAG_CMPT, ComponentExtent::create);
}

void ComponentExtent::remove() {}

Extent *ComponentExtent::create(Iff &iff)
{
    ComponentExtent *extent = new ComponentExtent();
    extent->load(iff);
    return extent;
}

ComponentExtent::ComponentExtent() : CompositeExtent(ET_Component) {}

ComponentExtent::~ComponentExtent() {}

void ComponentExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    CompositeExtent::load(iff);
    CollisionIff::exitForm(iff);
}

void ComponentExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_CMPT);
    if (iff.getCurrentName() != TAG_0000)
        Fatal("ComponentExtent::load - unsupported format");
    else
        load_0000(iff);
    CollisionIff::exitForm(iff);
}

// write FORM CMPT > 0000 > CPST...  UNIMPLEMENTED: the Iff is read-only.
void ComponentExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: ComponentExtent::write: Iff writing is not part of the reconstruction");
}

bool ComponentExtent::contains(const Vector &vector) const
{
    for (int i = 0; i < getExtentCount(); ++i)
        if (getExtent(i)->contains(vector))
            return true;
    return false;
}

bool ComponentExtent::contains(const Vector &begin, const Vector &end) const
{
    for (int i = 0; i < getExtentCount(); ++i)
        if (getExtent(i)->contains(begin, end))
            return true;
    return false;
}

// nearest hit over all children
bool ComponentExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    float bestTime = SharedMath::REAL_MAX;
    bool hit = false;
    const int count = getExtentCount();
    for (int i = 0; i < count; ++i)
    {
        Vector normal(0.0f, 0.0f, 0.0f);
        float t = 0.0f;
        const BaseExtent *child = getExtent(i);
        if (child->intersect(begin, end, surfaceNormal ? &normal : nullptr, &t))
        {
            if (t < bestTime)
            {
                if (surfaceNormal)
                    *surfaceNormal = normal;
                if (time)
                    *time = t;
                bestTime = t;
            }
            hit = true;
        }
    }
    return hit;
}

Range ComponentExtent::rangedIntersect(const Line3d &line) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
        range = Intersect3d::EncloseRanges(range, getExtent(i)->rangedIntersect(line));
    return range;
}

Range ComponentExtent::rangedIntersect(const Ray3d &ray) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
        range = Intersect3d::EncloseRanges(range, getExtent(i)->rangedIntersect(ray));
    return range;
}

Range ComponentExtent::rangedIntersect(const Segment3d &segment) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
        range = Intersect3d::EncloseRanges(range, getExtent(i)->rangedIntersect(segment));
    return range;
}

BaseExtent *ComponentExtent::clone() const
{
    ComponentExtent *copy = new ComponentExtent();
    cloneChildren(copy);
    return copy;
}
