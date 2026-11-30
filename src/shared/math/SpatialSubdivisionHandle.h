// SpatialSubdivisionHandle.h -- base class of the handles stored in spatial subdivision containers.
#ifndef SWG_SHARED_MATH_SPATIALSUBDIVISIONHANDLE_H
#define SWG_SHARED_MATH_SPATIALSUBDIVISIONHANDLE_H

class SpatialSubdivisionHandle
{
public:
    SpatialSubdivisionHandle() {}
    virtual ~SpatialSubdivisionHandle() {}
};

static_assert(sizeof(SpatialSubdivisionHandle) == sizeof(void *), "handle is just a vtable pointer");

#endif
