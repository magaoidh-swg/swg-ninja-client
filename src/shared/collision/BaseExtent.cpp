// BaseExtent.cpp -- see BaseExtent.h.
#include "BaseExtent.h"

BaseExtent::BaseExtent(ExtentType extentType) : m_extentType(extentType) {}

BaseExtent::~BaseExtent() {}

// virtual realIntersect (vtable slot 17)
bool BaseExtent::intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const
{
    return realIntersect(begin, end, surfaceNormal, time);
}

bool BaseExtent::intersect(const Vector &begin, const Vector &end, float *time) const
{
    return realIntersect(begin, end, nullptr, time);
}

bool BaseExtent::intersect(const Vector &begin, const Vector &end) const
{
    return realIntersect(begin, end, nullptr, nullptr);
}

Vector BaseExtent::getCenter() const
{
    return getBoundingSphere().getCenter();
}

float BaseExtent::getRadius() const
{
    return getBoundingSphere().getRadius();
}

bool BaseExtent::validate() const
{
    return true;
}
