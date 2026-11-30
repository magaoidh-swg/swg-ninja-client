// SpatialSubdivision.h -- abstract interface of the spatial containers (SphereTree is the only implementation used by the client world).
//
#ifndef SWG_SHARED_MATH_SPATIALSUBDIVISION_H
#define SWG_SHARED_MATH_SPATIALSUBDIVISION_H

#include "SpatialSubdivisionHandle.h"
#include "Vector.h"

#include <vector>

// vtable: slot 0 deleting destructor, slot 1 operator
template <class ObjectType>
class SpatialSubdivisionFilter
{
public:
    virtual ~SpatialSubdivisionFilter() {}
    virtual bool operator()(const ObjectType &object) const = 0;
};

template <class ObjectType, class ExtentType, class ExtentAccessor>
class SpatialSubdivision
{
public:
    SpatialSubdivision() {}
    virtual ~SpatialSubdivision() {}
    virtual SpatialSubdivisionHandle *addObject(ObjectType object) = 0;
    virtual bool canSee(SpatialSubdivisionHandle *target, const Vector &start, float distance, float fov = 0.0f) const = 0;
    virtual void findInRange(const Vector &origin, float distance, const SpatialSubdivisionFilter<ObjectType> &filter, std::vector<ObjectType> &results) const = 0;
    virtual void findInRange(const Vector &origin, float distance, std::vector<ObjectType> &results) const = 0;
    virtual void findOnRay(const Vector &begin, const Vector &dir, std::vector<ObjectType> &results) const = 0;
    virtual void findOnSegment(const Vector &begin, const Vector &end, std::vector<ObjectType> &results) const = 0;
    virtual void move(SpatialSubdivisionHandle *object) = 0;
    virtual void removeObject(SpatialSubdivisionHandle *object) = 0;

private:
    SpatialSubdivision(const SpatialSubdivision &);
    SpatialSubdivision &operator=(const SpatialSubdivision &);
};

#endif
