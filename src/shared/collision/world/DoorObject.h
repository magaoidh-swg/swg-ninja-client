// DoorObject.h -- the object a Portal with a door puts into the world: the frame and door appearances, the open / close animation, the trigger sphere that
// opens it and the barrier that closes the doorway to those who may not pass.
//
#ifndef SWG_SHARED_COLLISION_WORLD_DOOROBJECT_H
#define SWG_SHARED_COLLISION_WORLD_DOOROBJECT_H

#include "CollisionProperty.h"
#include "DoorHelper.h"
#include "Object.h"
#include "Vector.h"
#include "Watcher.h"

#include <vector>

class BarrierObject;
class Portal;

class DoorObject : public Object
{
public:
    DoorObject(const DoorInfo &info, Portal *portal);
    virtual ~DoorObject();

    Vector getCurrentPos() const;                        // tween(position) * delta
    float getOpenParam() const { return m_doorHelper.getPos(); }
    bool isOpen() const { return m_doorHelper.isOpen(); }
    bool isClosed() const { return m_doorHelper.isClosed(); }
    bool isOpening() const { return m_doorHelper.isOpening(); }
    bool isClosing() const { return m_doorHelper.isClosing(); }
    const DoorHelper &getDoorHelper() const { return m_doorHelper; }
    const DoorHelper &getDoorHelper2() const { return m_doorHelper2; }
    DoorHelper &getDoorHelper() { return m_doorHelper; }
    DoorHelper &getDoorHelper2() { return m_doorHelper2; }

    virtual float alter(float time);
    virtual void scheduleForAlter();                                // slot 15 (forwards to the object it is attached to)
    virtual bool isPassageAllowed() const;
    virtual bool isAllPassageAllowed() const;
    virtual float tween(float t) const;
    virtual void hitBy(const CollisionProperty *collision);
    virtual Portal *getPortal() { return m_portal; }
    virtual const Portal *getPortal() const { return m_portal; }
    virtual void setPortal(Portal *portal) { m_portal = portal; }
    virtual DoorObject *getNeighbor() { return m_neighbor; }
    virtual const DoorObject *getNeighbor() const { return m_neighbor; }
    virtual void setNeighbor(DoorObject *neighbor);
    virtual int getNumberOfDrawnDoors() const;                      // slot 33 (the number of non-null drawn doors)
    virtual Object *getDrawnDoor(int index) { return m_drawnDoor[index]; }
    virtual BarrierObject *getBarrier() { return m_barrier; }

    // test support
    std::size_t getHitByObjectCount() const { return m_hitByObjects.size(); }
    bool isForceField() const { return m_isForceField; }
    bool getAlwaysOpen() const { return m_alwaysOpen; }
    float getTriggerRadiusSquared() const { return m_triggerRadiusSquared; }

protected:
    void createAppearance(const DoorInfo &info);
    void createTrigger(const DoorInfo &info);
    void createBarrier(const DoorInfo &info);

private:
    DoorObject(const DoorObject &);
    DoorObject &operator=(const DoorObject &);

    void trackHitByObject(const Object &hitByObject);
    void maintainHitByObjectVector();

    DoorHelper m_doorHelper;       // +0xa0
    DoorHelper m_doorHelper2;      // +0xb8
    Vector m_delta;                // +0xd0
    Portal *m_portal;              // +0xdc
    DoorObject *m_neighbor;        // +0xe0
    float m_spring;                // +0xe4
    float m_smoothness;            // +0xe8
    bool m_draw;                   // +0xec
    Object *m_drawnDoor[2];        // +0xf0
    BarrierObject *m_barrier;      // +0xf8
    Vector m_oldDoorPos;           // +0xfc
    const std::string *m_effects[4];   // +0x10c
    bool m_isForceField;           // +0x11c
    bool m_alwaysOpen;             // +0x11d
    float m_triggerRadiusSquared;  // +0x120
    std::vector<ConstWatcher<Object> > m_hitByObjects;   // +0x124
};

// the collision property of a door: everybody triggers it, nothing is blocked, and a hit goes to the door itself
class DoorCollisionProperty : public CollisionProperty
{
public:
    explicit DoorCollisionProperty(Object &owner);
    virtual ~DoorCollisionProperty();
    virtual bool canCollideWith(CollisionProperty const *otherCollision) const;
    virtual bool blocksInteraction(unsigned interactionMask) const;
    virtual bool blocksMovement(unsigned materialMask) const;
    virtual void hitBy(CollisionProperty *dynamicCollider);
};

#endif
