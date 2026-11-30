// LotManagerNotification.h -- base of the notifications that keep a structure footprint entry in the LotManager for an object that is in the world.
//
#ifndef SWG_SHARED_LOTMANAGER_LOTMANAGERNOTIFICATION_H
#define SWG_SHARED_LOTMANAGER_LOTMANAGERNOTIFICATION_H

#include "ObjectNotification.h"

class StructureFootprint;

class LotManagerNotification : public ObjectNotification
{
public:
    LotManagerNotification();
    virtual ~LotManagerNotification();

    virtual void addToWorld(Object &object) const = 0;
    virtual void removeFromWorld(Object &object) const;

    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

protected:
    void addToWorld(Object &object, const StructureFootprint &structureFootprint) const;

private:
    LotManagerNotification(const LotManagerNotification &);
    LotManagerNotification &operator=(const LotManagerNotification &);
};

#endif
