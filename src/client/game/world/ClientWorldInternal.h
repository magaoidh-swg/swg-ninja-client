// ClientWorldInternal.h -- the ClientWorldNamespace pieces of ClientWorld.cpp that the tests (and the network layer) need to reach.
//
#ifndef SWG_CLIENT_GAME_WORLD_CLIENTWORLDINTERNAL_H
#define SWG_CLIENT_GAME_WORLD_CLIENTWORLDINTERNAL_H

#include "SphereTree.h"
#include "SpatialSubdivision.h"
#include "Sphere.h"
#include "Vector.h"

#include <vector>

class Object;

namespace ClientWorldNamespace
{
    // Not in the original: the radius clamp (0.5) is done by the sphere tree node code.
    class ObjectSphereExtentAccessor : public BaseSphereTreeAccessor<Object *, ObjectSphereExtentAccessor>
    {
    public:
        static Sphere getExtent(Object *object);
    };

    // skeletal appearances are not returned
    class NoSkeletalAppearanceFilter : public SpatialSubdivisionFilter<Object *>
    {
    public:
        virtual bool operator()(Object *const &object) const;
    };

    // orders objects front to back (nearest to position_w first)
    class CollisionObjectSorter
    {
    public:
        explicit CollisionObjectSorter(const Vector &position_w) : m_position_w(position_w) {}
        bool operator()(const Object *object1, const Object *object2) const;
    private:
        Vector m_position_w;
    };

    // in internalCollideObjects: std::stable_sort(objects, CollisionObjectSorter(start_w)) with the original's STLport stable sort
    // (StlportSort::stableSort).  Named so that the differential test runs exactly the call the collision query makes.
    void sortCollisionObjects(std::vector<Object *> &objects, const Vector &start_w);

    typedef SphereTree<Object *, ObjectSphereExtentAccessor> ObjectSphereTree;

    ObjectSphereTree &getTangibleSphereTree();
    ObjectSphereTree &getTangibleNotTargetableSphereTree();
    ObjectSphereTree &getTangibleFloraSphereTree();
}

#endif
