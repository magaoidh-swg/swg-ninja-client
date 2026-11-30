// ClearNonCollidableFloraNotification.h -- the notification of an object whose client data file lists flora clearing entries: while the object is in the world the terrain does not
// grow the non-collidable flora (grass, bushes, small plants) inside the listed circles around it.  ClientDataFile::apply adds it to such an object
// (ClientDataFileExternals::getClearNonCollidableFloraNotification).  The collidable flora (trees, boulders) of a structure is cleared by the sibling
// ClientClearCollidableFloraNotification.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLEARNONCOLLIDABLEFLORANOTIFICATION_H
#define SWG_CLIENT_GAME_STRUCTURE_CLEARNONCOLLIDABLEFLORANOTIFICATION_H

#include "ObjectNotification.h"

class ClearNonCollidableFloraNotification : public ObjectNotification
{
public:
    static ClearNonCollidableFloraNotification &getInstance();

    ClearNonCollidableFloraNotification();
    virtual ~ClearNonCollidableFloraNotification();

    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

private:
    ClearNonCollidableFloraNotification(const ClearNonCollidableFloraNotification &);
    ClearNonCollidableFloraNotification &operator=(const ClearNonCollidableFloraNotification &);
};

#endif
