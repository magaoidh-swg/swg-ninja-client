// NoBuildNotification.cpp -- see NoBuildNotification.h.
#include "NoBuildNotification.h"

#include "LotManager.h"
#include "Object.h"
#include "World.h"

NoBuildNotification::NoBuildNotification() : ObjectNotification() {}

NoBuildNotification::~NoBuildNotification() {}

// the release code does not test the lot manager for NULL
void NoBuildNotification::removeFromWorld(Object &object) const
{
    if (LotManager *const lotManager = World::getLotManager())
        lotManager->removeNoBuildEntry(object);
}

bool NoBuildNotification::positionChanged(Object &object, bool, const Vector &) const
{
    rotationChanged(object, false);   // vtable slot 4
    return true;
}

void NoBuildNotification::rotationChanged(Object &object, bool) const
{
    if (object.isInWorld())
    {
        removeFromWorld(object);   // vtable slot 2
        addToWorld(object);        // vtable slot 1
    }
}

bool NoBuildNotification::positionAndRotationChanged(Object &object, bool, const Vector &) const
{
    rotationChanged(object, false);
    return true;
}

void NoBuildNotification::addToWorld(Object &object, const float noBuildRadius) const
{
    if (LotManager *const lotManager = World::getLotManager())
        lotManager->addNoBuildEntry(object, noBuildRadius);
}
