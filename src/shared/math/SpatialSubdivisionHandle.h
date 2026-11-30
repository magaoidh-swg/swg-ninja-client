// SpatialSubdivisionHandle.h -- base class of the handles stored in spatial subdivision containers.
#ifndef SWG_SHARED_MATH_SPATIALSUBDIVISIONHANDLE_H
#define SWG_SHARED_MATH_SPATIALSUBDIVISIONHANDLE_H
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SpatialSubdivisionHandle
{
public:
    SpatialSubdivisionHandle() {}
    virtual ~SpatialSubdivisionHandle() {}
};

SWG_PORTABLE_LAYOUT(sizeof(SpatialSubdivisionHandle) == sizeof(void *), "handle is just a vtable pointer");

#endif
