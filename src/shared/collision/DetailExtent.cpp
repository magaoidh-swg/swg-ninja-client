// DetailExtent.cpp -- see DetailExtent.h.
#include "DetailExtent.h"

#include "CollisionIff.h"
#include "ExtentList.h"
#include "Intersect3d.h"

#include <cmath>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_DTAL = TAG(D, T, A, L);
    const Tag TAG_0000 = TAG_STR("0000");

    inline float f(double v) { return static_cast<float>(v); }
}

SWG_ORIGINAL_LAYOUT(sizeof(DetailExtent) == 0x38, "DetailExtent is 0x38 bytes");

void DetailExtent::install()
{
    ExtentList::assignBinding(TAG_DTAL, DetailExtent::create);
}

void DetailExtent::remove() {}

Extent *DetailExtent::create(Iff &iff)
{
    DetailExtent *extent = new DetailExtent();
    extent->load(iff);
    return extent;
}

DetailExtent::DetailExtent() : CompositeExtent(ET_Detail) {}

DetailExtent::~DetailExtent() {}

void DetailExtent::load_0000(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_0000);
    CompositeExtent::load(iff);
    CollisionIff::exitForm(iff);
}

void DetailExtent::load(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_DTAL);
    if (iff.getCurrentName() != TAG_0000)
        Fatal("DetailExtent::load - unsupported format");
    else
        load_0000(iff);
    CollisionIff::exitForm(iff);
}

// write FORM DTAL > 0000 > CPST...  UNIMPLEMENTED: the Iff is read-only.
void DetailExtent::write(Iff &) const
{
    Warning("UNIMPLEMENTED: DetailExtent::write: Iff writing is not part of the reconstruction");
}

bool DetailExtent::contains(const Vector &vector) const
{
    for (int i = 0; i < getExtentCount(); ++i)
        if (!getExtent(i)->contains(vector))
            return false;
    return true;
}

bool DetailExtent::contains(const Vector &begin, const Vector &end) const
{
    for (int i = 0; i < getExtentCount(); ++i)
        if (!getExtent(i)->contains(begin, end))
            return false;
    return true;
}

// pre-test against the composite's bounding box (+0x20, the box of all children); the first child (the coarse
// bound) is skipped and only children 1..n-1 are intersected
bool DetailExtent::realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    float bestTime = SharedMath::REAL_MAX;
    bool hit = false;
    const int count = getExtentCount();
    if (count == 0)
        return false;
    Vector direction(f(static_cast<double>(end.x) - begin.x), f(static_cast<double>(end.y) - begin.y), f(static_cast<double>(end.z) - begin.z));
    if (direction.normalize())
    {
        const Ray3d ray(begin, direction);
        if (Intersect3d::intersectRayABoxWithData(ray, m_box, nullptr))
        {
            for (int i = 1; i < count; ++i)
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
        }
    }
    return hit;
}

// the result of the first empty child, else of the last child
Range DetailExtent::rangedIntersect(const Line3d &line) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
    {
        range = getExtent(i)->rangedIntersect(line);
        if (range.getMax() < range.getMin())
            break;
    }
    return range;
}

Range DetailExtent::rangedIntersect(const Ray3d &ray) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
    {
        range = getExtent(i)->rangedIntersect(ray);
        if (range.getMax() < range.getMin())
            break;
    }
    return range;
}

Range DetailExtent::rangedIntersect(const Segment3d &segment) const
{
    Range range = RangeConstants::empty();
    for (int i = 0; i < getExtentCount(); ++i)
    {
        range = getExtent(i)->rangedIntersect(segment);
        if (range.getMax() < range.getMin())
            break;
    }
    return range;
}

BaseExtent *DetailExtent::clone() const
{
    DetailExtent *copy = new DetailExtent();
    cloneChildren(copy);
    return copy;
}

// number of leaf extents below an extent (dynamic_cast to CompositeExtent in the original)
int DetailExtent::countExtents(const BaseExtent *extent)
{
    if (!extent)
        return 0;
    const CompositeExtent *composite = dynamic_cast<const CompositeExtent *>(extent);
    if (!composite)
        return 1;
    int count = 0;
    for (int i = 0; i < composite->getExtentCount(); ++i)
        count += countExtents(composite->getExtent(i));
    return count;
}

// valid with at least two levels and strictly increasing leaf counts
bool DetailExtent::validate() const
{
    const int count = getExtentCount();
    if (count < 2)
        return false;
    int last = -1;
    for (int i = 0; i < count; ++i)
    {
        const int next = countExtents(getExtent(i));
        if (next <= last)
            return false;
        last = next;
    }
    return true;
}
