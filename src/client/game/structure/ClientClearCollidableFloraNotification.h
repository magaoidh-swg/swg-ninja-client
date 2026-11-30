// ClientClearCollidableFloraNotification.h -- the notification of an object that clears the collidable flora (trees, boulders) around it: the object is registered with
// the terrain appearance when it enters the world and removed when it leaves it.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTCLEARCOLLIDABLEFLORANOTIFICATION_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTCLEARCOLLIDABLEFLORANOTIFICATION_H

#include "ObjectNotification.h"

class ClientClearCollidableFloraNotification : public ObjectNotification
{
public:
    static ClientClearCollidableFloraNotification &getInstance();

    ClientClearCollidableFloraNotification();
    virtual ~ClientClearCollidableFloraNotification();

    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

private:
    ClientClearCollidableFloraNotification(const ClientClearCollidableFloraNotification &);
    ClientClearCollidableFloraNotification &operator=(const ClientClearCollidableFloraNotification &);
};

#endif
