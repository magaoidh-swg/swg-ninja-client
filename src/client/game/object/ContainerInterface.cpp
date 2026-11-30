#include "ContainerInterface.h"

#include "CellProperty.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "Crc.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "NetworkId.h"
#include "Object.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "Transform.h"
#include "Unicode.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cstdio>
#include <string>

namespace
{
    // the test every transfer starts with == 0 && Game::getPlayer
    bool isOnline()
    {
        const ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        if (h.getSinglePlayer && h.getSinglePlayer())
            return false;
        return h.getPlayer && h.getPlayer() != nullptr;
    }

    void enqueue(uint32_t commandCrc, const NetworkId &target, const Unicode::String &params)
    {
        const ClientObjectExternals::Hooks &h = ClientObjectExternals::hooks();
        if (h.enqueueCommand)
            h.enqueueCommand(commandCrc, target, params);   // ClientCommandQueue::enqueueCommand
    }

    // " %s %d %f %f %f" with the position of the transform (x +0x0c, y +0x1c, z +0x2c)
    Unicode::String transferParams(const std::string &idText, int arrangementIndex, const Transform &transform)
    {
        char buffer[256];
        const Vector position = transform.getPosition_p();
        std::snprintf(buffer, sizeof(buffer), " %s %d %f %f %f", idText.c_str(), arrangementIndex, static_cast<double>(position.x), static_cast<double>(position.y),
                      static_cast<double>(position.z));
        buffer[sizeof(buffer) - 1] = '\0';
        return Unicode::narrowToWide(std::string(buffer));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- accessors

Container *ContainerInterface::getContainer(Object &object) { return static_cast<Container *>(object.getContainerProperty()); }
const Container *ContainerInterface::getContainer(const Object &object)
{
    const Container *container = getSlottedContainer(object);
    if (!container)
    {
        container = getVolumeContainer(object);
        if (!container)
        {
            container = getCell(object);
            if (!container)
                container = static_cast<const Container *>(getPortalProperty(object));
        }
    }
    return container;
}

SlottedContainer *ContainerInterface::getSlottedContainer(Object &object) { return static_cast<SlottedContainer *>(object.getSlottedContainerProperty()); }
const SlottedContainer *ContainerInterface::getSlottedContainer(const Object &object) { return static_cast<const SlottedContainer *>(object.getSlottedContainerProperty()); }
VolumeContainer *ContainerInterface::getVolumeContainer(Object &object) { return static_cast<VolumeContainer *>(object.getVolumeContainerProperty()); }
const VolumeContainer *ContainerInterface::getVolumeContainer(const Object &object) { return static_cast<const VolumeContainer *>(object.getVolumeContainerProperty()); }
CellProperty *ContainerInterface::getCell(Object &object) { return object.getCellProperty(); }
const CellProperty *ContainerInterface::getCell(const Object &object) { return object.getCellProperty(); }
Property *ContainerInterface::getPortalProperty(Object &object) { return object.getPortalProperty(); }
const Property *ContainerInterface::getPortalProperty(const Object &object) { return object.getPortalProperty(); }

ContainedByProperty *ContainerInterface::getContainedByProperty(Object &object) { return object.getContainedByProperty(); }
const ContainedByProperty *ContainerInterface::getContainedByProperty(const Object &object) { return object.getContainedByProperty(); }

SlottedContainmentProperty *ContainerInterface::getSlottedContainmentProperty(Object &object)
{
    return static_cast<SlottedContainmentProperty *>(object.getProperty(SlottedContainmentProperty::getClassPropertyId()));
}
const SlottedContainmentProperty *ContainerInterface::getSlottedContainmentProperty(const Object &object)
{
    return static_cast<const SlottedContainmentProperty *>(object.getProperty(SlottedContainmentProperty::getClassPropertyId()));
}
VolumeContainmentProperty *ContainerInterface::getVolumeContainmentProperty(Object &object)
{
    return static_cast<VolumeContainmentProperty *>(object.getProperty(VolumeContainmentProperty::getClassPropertyId()));
}
const VolumeContainmentProperty *ContainerInterface::getVolumeContainmentProperty(const Object &object)
{
    return static_cast<const VolumeContainmentProperty *>(object.getProperty(VolumeContainmentProperty::getClassPropertyId()));
}

Object *ContainerInterface::getContainedByObject(Object &object)
{
    const ContainedByProperty *const property = getContainedByProperty(object);
    return property ? property->getContainedBy() : nullptr;
}
const Object *ContainerInterface::getContainedByObject(const Object &object)
{
    const ContainedByProperty *const property = getContainedByProperty(object);
    return property ? property->getContainedBy() : nullptr;
}

Object *ContainerInterface::getParentCellOwner(const Object &object)
{
    CellProperty *const cell = object.getParentCell();
    return cell ? &cell->getOwner() : nullptr;                                                                                              // Property +4
}

bool ContainerInterface::canPlayerManipulateSlot(const SlotId &slot) { return SlotIdManager::isSlotPlayerModifiable(slot); }

ClientObject *ContainerInterface::getSource(ClientObject &item)
{
    ContainedByProperty *const property = getContainedByProperty(item);
    if (!property)
        return nullptr;
    return property->getOwner().asClientObject();                                                                                           // dynamic_cast<ClientObject *>(Property +4), as in the original
}

const Object *ContainerInterface::getFirstParentInWorld(const Object &object)
{
    const Object *current = &object;
    const ContainedByProperty *property = current->getContainedByProperty();
    bool inWorld = current->isInWorld();
    while (!inWorld && property)
    {
        const Object *const parent = property->getContainedBy();
        if (!parent)
            break;
        property = parent->getContainedByProperty();
        inWorld = parent->isInWorld();
        current = parent;
    }
    return current;
}

// the loop of the original keeps the child in param_1 and asks for its container; a container that is a cell ends the walk with the child
Object *ContainerInterface::getTopmostContainer(Object *object, bool stopAtCell)
{
    if (stopAtCell && object && getCell(*object))
        return nullptr;
    Object *current = object;
    while (current)
    {
        Object *const container = getContainedByObject(*current);
        if (!container)
            return current;
        if (stopAtCell && getCell(*container))
            return current;
        current = container;
    }
    return current;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- transfers

bool ContainerInterface::canTransferTo(ClientObject &destination, ClientObject &item)
{
    Container *const container = getContainer(static_cast<Object &>(destination));
    Container::ContainerErrorCode error = Container::CEC_Success;
    if (container)
        return container->mayAdd(item, error);
    return false;
}

// the container the item sits in; NULL (and success) when it is in the world
bool ContainerInterface::sharedTransferBegin(ClientObject &item, Container **sourceContainer)
{
    const ContainedByProperty *const containedBy = getContainedByProperty(static_cast<const Object &>(item));
    Object *const containerObject = containedBy ? containedBy->getContainedBy() : nullptr;
    if (!containedBy || !containerObject)
    {
        *sourceContainer = nullptr;
        return true;
    }

    ClientObject *const source = containerObject->asClientObject();
    if (!source)
    {
        WarningStrictFatal("This item's source was not found!");
        return false;
    }

    *sourceContainer = getContainer(static_cast<Object &>(*source));
    if (!*sourceContainer)
    {
        WarningStrictFatal("This source contains stuff, but has no property!!");
        return false;
    }
    return true;
}

// take the item out of its source container (a NULL source = the world: nothing to do)
bool ContainerInterface::handleTransferSource(Container *source, ClientObject &item)
{
    if (!source)
        return true;
    Container::ContainerErrorCode error = Container::CEC_Success;
    return source->remove(item, error);                                                                                                     // vtable +0x2c
}

bool ContainerInterface::transferItemToSlottedContainer(ClientObject &destination, ClientObject &item, int arrangementIndex)
{
    if (isOnline())
        return transferItemToUnknownContainer(destination, item, arrangementIndex, Transform::identity);

    if (arrangementIndex < 0)
    {
        WarningStrictFatal("Invaid arrangement index in transferItemToSlottedContainer");
        return false;
    }

    Container *sourceContainer = nullptr;
    if (!sharedTransferBegin(item, &sourceContainer))
        return false;

    SlottedContainer *const destContainer = getSlottedContainer(static_cast<Object &>(destination));
    if (!destContainer)
    {
        WarningStrictFatal("This destination is not a slot container!!");
        return false;
    }

    Container::ContainerErrorCode error = Container::CEC_Success;
    if (!destContainer->mayAdd(item, arrangementIndex, error))
        return false;
    if (!handleTransferSource(sourceContainer, item))
        return false;

    item.setTransferInProgress(sourceContainer != nullptr);
    const bool added = destContainer->add(item, arrangementIndex, error);
    item.setTransferInProgress(false);
    if (!added)
    {
        Fatal("Checks to add an item succeeded, but the add failed! Panic");
        return false;
    }
    return true;
}

bool ContainerInterface::transferItemToVolumeContainer(ClientObject &destination, ClientObject &item)
{
    if (isOnline())
        return transferItemToUnknownContainer(destination, item, -1, Transform::identity);

    Container *sourceContainer = nullptr;
    if (!sharedTransferBegin(item, &sourceContainer))
        return false;

    VolumeContainer *const destContainer = getVolumeContainer(static_cast<Object &>(destination));
    if (!destContainer)
    {
        WarningStrictFatal("This destination is not a volume container!!");
        return false;
    }

    Container::ContainerErrorCode error = Container::CEC_Success;
    if (!destContainer->mayAdd(item, error))                                                                                                // vtable +0x24
        return false;
    if (!handleTransferSource(sourceContainer, item))
        return false;

    item.setTransferInProgress(sourceContainer != nullptr);
    const bool added = destContainer->add(item, error, false);
    item.setTransferInProgress(false);
    if (!added)
    {
        Fatal("Checks to add an item succeeded, but the add failed! Panic");
        return false;
    }
    return true;
}

bool ContainerInterface::transferItemToCell(ClientObject &destination, ClientObject &item, const Transform &position)
{
    if (isOnline())
        return transferItemToUnknownContainer(destination, item, -1, position);

    Container *sourceContainer = nullptr;
    if (!sharedTransferBegin(item, &sourceContainer))
        return false;

    CellProperty *const cell = getCell(static_cast<Object &>(destination));
    if (!cell)
    {
        WarningStrictFatal("This destination is not a volume container!!");                                                                // the original reuses the volume text
        return false;
    }
    if (!handleTransferSource(sourceContainer, item))
        return false;

    item.setTransferInProgress(sourceContainer != nullptr);
    cell->addObject_w(item);
    item.setTransferInProgress(false);
    return true;
}

bool ContainerInterface::transferItemToWorld(ClientObject &item, const Transform &position)
{
    if (isOnline())
    {
        static const uint32_t hashMisc = Crc::normalizeAndCalculate("transferItemMisc");
        enqueue(hashMisc, item.getNetworkId(), transferParams(NetworkId::cms_invalid.getValueString(), -1, position));
        return true;
    }

    Container *sourceContainer = nullptr;
    if (!sharedTransferBegin(item, &sourceContainer))
        return false;
    if (!handleTransferSource(sourceContainer, item))
        return false;

    item.setTransferInProgress(sourceContainer != nullptr);
    item.addToWorld();                                                                                                                      // vtable +8
    item.setTransferInProgress(false);
    item.setTransform_o2p(position);                                                                                                        // the inlined matrix copy + vtable +0x58
    return true;
}

bool ContainerInterface::transferItemToUnknownContainer(ClientObject &destination, ClientObject &item, int arrangementIndex, const Transform &transform)
{
    if (!isOnline())
    {
        if (getVolumeContainer(static_cast<Object &>(destination)))
            return transferItemToVolumeContainer(destination, item);
        if (getSlottedContainer(static_cast<Object &>(destination)))
            return transferItemToSlottedContainer(destination, item, arrangementIndex);
        return false;
    }

    static const uint32_t hashWeapon = Crc::normalizeAndCalculate("transferItemWeapon");
    static const uint32_t hashArmor = Crc::normalizeAndCalculate("transferItemArmor");
    static const uint32_t hashMisc = Crc::normalizeAndCalculate("transferItemMisc");

    uint32_t command = hashMisc;
    if (static_cast<const Object *>(&destination) == ClientObjectExternals::hooks().getPlayer())
    {
        const SlottedContainmentProperty *const slotted = getSlottedContainmentProperty(static_cast<const Object &>(item));
        if (slotted)
        {
            if (GameObjectTypes::isTypeOf(static_cast<unsigned int>(item.getGameObjectType()), 0x100))
            {
                command = hashArmor;
            }
            else
            {
                static const SlotId rightHand = SlotIdManager::findSlotId(std::string("hold_r"));
                static const SlotId leftHand = SlotIdManager::findSlotId(std::string("hold_l"));
                const int slotCount = slotted->getNumberOfSlots(arrangementIndex);
                for (int i = 0; i < slotCount; ++i)
                {
                    const SlotId slot = slotted->getSlotId(arrangementIndex, i);
                    if (slot == rightHand || slot == leftHand)
                    {
                        command = hashWeapon;
                        break;
                    }
                }
            }
        }
    }

    enqueue(command, item.getNetworkId(), transferParams(destination.getNetworkId().getValueString(), arrangementIndex, transform));
    return true;
}
