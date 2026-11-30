// CollisionNotification.h -- the ObjectNotification that keeps the collision world informed about the objects that carry a CollisionProperty.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONNOTIFICATION_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONNOTIFICATION_H

#include "ObjectNotification.h"

class CollisionNotification : public ObjectNotification
{
public:
    static const CollisionNotification &getInstance();
    static void processQueuedNotifications();                          // called first thing by CollisionWorld::update
    static int getQueuedNotificationCount();                           // test support: the size of the deferred list

    CollisionNotification();
    virtual ~CollisionNotification();

    virtual int getPriority() const;
    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual void cellChanged(Object &object, bool dueToParentChange) const;
    virtual void extentChanged(Object &object) const;
};

#endif
