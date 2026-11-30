// ObjectCollisionHooks.cpp -- binds the ObjectExternals extent seams to the reconstructed sharedCollision library (src/shared/collision).
//
#include "ObjectExternals.h"

#include "Extent.h"
#include "ExtentList.h"

namespace
{
    const Extent *collisionExtentFetch(const Extent *extent)
    {
        return ExtentList::fetch(extent);
    }

    void collisionExtentRelease(const Extent *extent)
    {
        ExtentList::release(extent);
    }

    const Extent *collisionExtentCreateFromIff(Iff &iff)
    {
        return ExtentList::fetch(iff);
    }

    void collisionExtentValidate(const Extent *extent)
    {
        static_cast<void>(extent->validate());
    }

    const Sphere *collisionExtentGetSphere(const Extent *extent)
    {
        return &extent->getSphere();
    }
}

void ObjectExternals::installCollisionExtentHooks()
{
    Hooks &h = hooks();
    h.extentFetch = &collisionExtentFetch;
    h.extentRelease = &collisionExtentRelease;
    h.extentCreateFromIff = &collisionExtentCreateFromIff;
    h.extentValidate = &collisionExtentValidate;
    h.extentGetSphere = &collisionExtentGetSphere;
}
