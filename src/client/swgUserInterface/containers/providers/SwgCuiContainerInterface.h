// SwgCuiContainerInterface.h -- the ContainerInterface helpers the container providers call, on the sharedObject container properties.
//
// Thin wrappers for the providers.  clientGame's ContainerInterface (src/client/game/object/ContainerInterface.h) has the same accessors except getObjectInSlot, which
// exists only here.
//   getContainer(object)                the slotted container, else the volume container, else the other container properties
//                                       (here the property cached at Object +0x88)
//   getVolumeContainer(object)          the volume container
//   getContainedByObject(object)        the object the ContainedByProperty points at, NULL without the property
//   getObjectInSlot(object, slotName)   the slot id of the name (SlotIdManager; "invalid slot %s" warning when unknown), the object's slotted container
//                                       and its contents in that slot; NULL for a NULL name or a missing container
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERINTERFACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUICONTAINERINTERFACE_H

class ClientObject;
class Container;
class Object;
class VolumeContainer;

namespace SwgCuiContainerInterface
{
    const Container *getContainer(const Object &object);
    const VolumeContainer *getVolumeContainer(const Object &object);
    const Object *getContainedByObject(const Object &object);
    ClientObject *getObjectInSlot(const Object &object, const char *slotName);
}

#endif
