// CollisionDetect.h -- extent / object overlap tests used by the spatial database and the collision resolution.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONDETECT_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONDETECT_H

#include "Capsule.h"
#include "Shapes3d.h"
#include "Sphere.h"
#include "Vector.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BaseExtent;
class Object;

class DetectResult
{
public:
    DetectResult();   // "no collision": the empty range, no extents
    DetectResult(bool collidedArg, const Range &timeArg, const BaseExtent *a, const BaseExtent *b)
        : collided(collidedArg), collisionTime(timeArg), extentA(a), extentB(b)
    {
    }

    bool collided;
    Range collisionTime;
    const BaseExtent *extentA;
    const BaseExtent *extentB;
};

SWG_ORIGINAL_LAYOUT(sizeof(DetectResult) == 0x14, "DetectResult is five words");

namespace CollisionDetect
{
    const BaseExtent *getExtent_p(const Object *object);   // updates the extents when they are dirty

    DetectResult testObjects(const Object *objectA, const Object *objectB);
    DetectResult testObjects(const Object *objectA, const Vector &velocity, const Object *objectB);
    DetectResult testObjectsAsCylinders(const Object *objectA, const Object *objectB);
    DetectResult testObjectExtent(const Object *objectA, const BaseExtent *extentB);
    DetectResult testSphereExtent(const Sphere &sphereA, const BaseExtent *extentB);
    DetectResult testSphereExtent(const Sphere &sphereA, const Vector &velocity, const BaseExtent *extentB);
    DetectResult testSphereObject(const Sphere &sphereA_w, const Object *objectB);
    DetectResult testSphereObject(const Sphere &sphereA_w, const Vector &velocity, const Object *objectB);
    DetectResult testCapsuleExtent(const Capsule &capsuleA, const BaseExtent *extentB);
    DetectResult testCapsuleObject(const Capsule &capsuleA_w, const Object *objectB);
    DetectResult testCapsuleObjectAgainstAllTypes(const Capsule &capsule_w, const Object *objectB);

    DetectResult testExtents(const BaseExtent *extentA, const BaseExtent *extentB);
    DetectResult testExtents(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB);
    DetectResult testExtentsAsCylinders(const BaseExtent *extentA, const BaseExtent *extentB);

    int getTestCounter();
    void resetTestCounter();
}

#endif
