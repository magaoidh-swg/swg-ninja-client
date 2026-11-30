// ContainerInterface.h -- clientGame's ContainerInterface: the container property accessors and the item transfers.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CONTAINERINTERFACE_H
#define SWG_CLIENT_GAME_OBJECT_CONTAINERINTERFACE_H

#include "SlotId.h"

class CellProperty;
class ClientObject;
class ContainedByProperty;
class Container;
class Object;
class Property;
class SlottedContainer;
class SlottedContainmentProperty;
class Transform;
class VolumeContainer;
class VolumeContainmentProperty;

class ContainerInterface
{
public:
    // ---- the transfers -----------------------------------------------------------------------------------------------------------------------------------
    static bool canTransferTo(ClientObject &destination, ClientObject &item);
    static bool sharedTransferBegin(ClientObject &item, Container **sourceContainer);
    static bool handleTransferSource(Container *source, ClientObject &item);
    static bool transferItemToSlottedContainer(ClientObject &destination, ClientObject &item, int arrangementIndex);
    static bool transferItemToVolumeContainer(ClientObject &destination, ClientObject &item);
    static bool transferItemToCell(ClientObject &destination, ClientObject &item, const Transform &position);
    static bool transferItemToWorld(ClientObject &item, const Transform &position);
    static bool transferItemToUnknownContainer(ClientObject &destination, ClientObject &item, int arrangementIndex, const Transform &transform);

    static bool canPlayerManipulateSlot(const SlotId &slot);
    static ClientObject *getSource(ClientObject &item);

    // ---- the property accessors ----------------------------------------------------------------------------------------------------------------------------
    static Container *getContainer(Object &object);                          // the property cached in the object
    static const Container *getContainer(const Object &object);
    static SlottedContainer *getSlottedContainer(Object &object);
    static const SlottedContainer *getSlottedContainer(const Object &object);
    static VolumeContainer *getVolumeContainer(Object &object);
    static const VolumeContainer *getVolumeContainer(const Object &object);
    static CellProperty *getCell(Object &object);
    static const CellProperty *getCell(const Object &object);
    static Property *getPortalProperty(Object &object);
    static const Property *getPortalProperty(const Object &object);
    static ContainedByProperty *getContainedByProperty(Object &object);
    static const ContainedByProperty *getContainedByProperty(const Object &object);
    static SlottedContainmentProperty *getSlottedContainmentProperty(Object &object);
    static const SlottedContainmentProperty *getSlottedContainmentProperty(const Object &object);
    static VolumeContainmentProperty *getVolumeContainmentProperty(Object &object);
    static const VolumeContainmentProperty *getVolumeContainmentProperty(const Object &object);
    static Object *getContainedByObject(Object &object);
    static const Object *getContainedByObject(const Object &object);
    static Object *getParentCellOwner(const Object &object);                 // the owner of the parent cell property, NULL without one
    static const Object *getFirstParentInWorld(const Object &object);
    // the topmost container -- the object that holds the others, found by following
    // getContainedByObject until nothing contains the current object.  With `stopAtCell` the walk ends at the object that a cell holds, and an object that is a cell
    // itself gives NULL.  A NULL object gives NULL.
    static Object *getTopmostContainer(Object *object, bool stopAtCell);
};

#endif
