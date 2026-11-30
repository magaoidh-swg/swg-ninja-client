// NoBuildNotification.h -- base of the notifications that keep a no-build sphere in the LotManager for an object that is in the world.
//
#ifndef SWG_SHARED_LOTMANAGER_NOBUILDNOTIFICATION_H
#define SWG_SHARED_LOTMANAGER_NOBUILDNOTIFICATION_H

#include "ObjectNotification.h"

class NoBuildNotification : public ObjectNotification
{
public:
    NoBuildNotification();
    virtual ~NoBuildNotification();

    virtual void addToWorld(Object &object) const = 0;
    virtual void removeFromWorld(Object &object) const;   // World::getLotManager->removeNoBuildEntry(object)

    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual void rotationChanged(Object &object, bool dueToParentChange) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

protected:
    void addToWorld(Object &object, float noBuildRadius) const;   // World::getLotManager->addNoBuildEntry(object, radius)

private:
    NoBuildNotification(const NoBuildNotification &);
    NoBuildNotification &operator=(const NoBuildNotification &);
};

#endif
