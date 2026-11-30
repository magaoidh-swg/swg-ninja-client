// CollisionSphereTrees.h -- the two sphere tree instantiations of the collision world: SphereTree<CollisionProperty *, CollisionSphereAccessor> (the static,
// dynamic, door and barrier trees of the SpatialDatabase) and SphereTree<Floor *, FloorSphereAccessor> (its floor tree).
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONSPHERETREES_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONSPHERETREES_H

#include "CollisionProperty.h"
#include "Floor.h"
#include "SphereTree.h"

class CollisionSphereAccessor : public BaseSphereTreeAccessor<CollisionProperty *, CollisionSphereAccessor>
{
public:
    static Sphere getExtent(CollisionProperty *collision) { return collision->getBoundingSphere_w(); }
};

class FloorSphereAccessor : public BaseSphereTreeAccessor<Floor *, FloorSphereAccessor>
{
public:
    static Sphere getExtent(Floor *floor) { return floor->getBoundingSphere_w(); }
};

typedef SphereTree<CollisionProperty *, CollisionSphereAccessor> CollisionSphereTree;
typedef SphereTree<Floor *, FloorSphereAccessor> FloorSphereTree;

#endif
