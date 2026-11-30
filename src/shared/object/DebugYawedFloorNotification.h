// DebugYawedFloorNotification.h -- the notification every BuildingObject carries (BuildingObject constructor adds the singleton).
//
#ifndef SWG_SHARED_OBJECT_DEBUGYAWEDFLOORNOTIFICATION_H
#define SWG_SHARED_OBJECT_DEBUGYAWEDFLOORNOTIFICATION_H

#include "ObjectNotification.h"

class DebugYawedFloorNotification : public ObjectNotification
{
public:
    DebugYawedFloorNotification();
    virtual ~DebugYawedFloorNotification();

    virtual void addToWorld(Object &object) const;
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

    static const ObjectNotification &getInstance();
};

#endif
