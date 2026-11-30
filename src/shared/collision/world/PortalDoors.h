// PortalDoors.h -- the DoorObject half of Portal::createDoor and the door side of Portal::setNeighbor: the binding of the two door hooks of the
// sharedObject Portal to DoorObject.
//
#ifndef SWG_SHARED_COLLISION_WORLD_PORTALDOORS_H
#define SWG_SHARED_COLLISION_WORLD_PORTALDOORS_H

#include "DoorInfo.h"

class Object;
class Portal;

namespace PortalDoors
{
    Object *createDoor(Portal &portal, const DoorInfo &info);        // the DoorObject construction and placement
    void setNeighbor(Object *door, Object *neighborDoor);           // door vtable slot 32
    // Portal::setDoorHookFunctions(createDoor, setNeighbor): from now on a Portal created while door creation is on (Portal::setHookFunctions createDoors) gets its door
    void install();
}

#endif
