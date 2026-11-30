// BarrierObject.h -- NeighborObject and BarrierObject: the invisible wall a door puts into a doorway when it must not be walked through, and its collision
// property.
//
#ifndef SWG_SHARED_COLLISION_WORLD_BARRIEROBJECT_H
#define SWG_SHARED_COLLISION_WORLD_BARRIEROBJECT_H

#include "CollisionProperty.h"
#include "Object.h"

class DoorObject;

class NeighborObject : public Object
{
public:
    NeighborObject();
    virtual ~NeighborObject();
    virtual void setNeighbor(NeighborObject *neighbor);
    virtual bool shouldRender() const;                  // slot 24

protected:
    NeighborObject *m_neighbor;   // +0xa0
};

class BarrierObject : public NeighborObject
{
public:
    BarrierObject(const DoorObject *door, bool needsAppearance);
    virtual ~BarrierObject();
    virtual bool shouldRender() const;
    virtual bool isActive() const;
    const DoorObject *getDoor() const { return m_door; }

protected:
    void createCollisionExtent();
    void createAppearance();

    const DoorObject *m_door;   // +0xa8
};

// the collision property of a barrier: only players are stopped, only by an active barrier, and what is seen through a barrier depends on the door
class BarrierCollisionProperty : public CollisionProperty
{
public:
    explicit BarrierCollisionProperty(Object &owner);
    virtual ~BarrierCollisionProperty();
    virtual bool canCollideWith(CollisionProperty const *otherCollision) const;
    virtual bool blocksInteraction(unsigned interactionMask) const;
    virtual bool blocksMovement(unsigned materialMask) const;
};

#endif
