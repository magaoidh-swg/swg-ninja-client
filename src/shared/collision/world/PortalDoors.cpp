// PortalDoors.cpp -- see PortalDoors.h.
#include "PortalDoors.h"

#include "BarrierObject.h"
#include "CellProperty.h"
#include "DoorObject.h"
#include "Object.h"
#include "Portal.h"
#include "Transform.h"

// after the DoorInfo record is built: operator new(0x130) + the transform, the render world, the attachment
Object *PortalDoors::createDoor(Portal &portal, const DoorInfo &info)
{
    DoorObject *const door = new DoorObject(info, &portal);
    const Transform doorTransform = portal.getDoorTransform();

    door->setTransform_o2p(doorTransform);
    if (BarrierObject *const barrier = door->getBarrier())
        barrier->setTransform_o2p(doorTransform);

    CellProperty::addToRenderWorld(*door);
    for (int i = 0; i < door->getNumberOfDrawnDoors(); ++i)
        CellProperty::addToRenderWorld(*door->getDrawnDoor(i));
    if (BarrierObject *const barrier = door->getBarrier())
        CellProperty::addToRenderWorld(*barrier);

    Object *const relativeTo = portal.getRelativeToObject();
    door->attachToObject_p(relativeTo, true);
    if (BarrierObject *const barrier = door->getBarrier())
        barrier->attachToObject_p(relativeTo, true);
    return door;
}

// door vtable +0x80 (slot 32)
void PortalDoors::setNeighbor(Object *door, Object *neighborDoor)
{
    static_cast<DoorObject *>(door)->setNeighbor(static_cast<DoorObject *>(neighborDoor));
}

void PortalDoors::install() { Portal::setDoorHookFunctions(&PortalDoors::createDoor, &PortalDoors::setNeighbor); }
