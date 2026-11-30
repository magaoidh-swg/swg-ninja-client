#include "CuiDragManager.h"

#include "ClientObject.h"
#include "ContainerInterface.h"
#include "Crc.h"
#include "CreatureObject.h"
#include "CuiDragInfo.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiSecureTradeManager.h"
#include "ClientMissionObject.h"
#include "ClientTangibleObjectTemplate.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "NetworkId.h"
#include "ResourceContainerObject.h"
#include "SharedResourceContainerObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "TangibleObject.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>

namespace
{
    // Object::getObjectType of the resource container template 'RCCT' (0x52434354)
    bool isResourceContainer(const ClientObject &object) { return static_cast<const Object &>(object).getObjectType() == SharedResourceContainerObjectTemplate::tag; }

    ResourceContainerObject *asResourceContainer(ClientObject &object) { return dynamic_cast<ResourceContainerObject *>(&object); }

    void sendCommand(const char *name, const NetworkId &target, const std::string &params)
    {
        CuiManagersHost::get().enqueueCommand(Crc::normalizeAndCalculate(name), target, Unicode::narrowToWide(params));
    }
}

bool CuiDragManager::handleDrop(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName)
{
    ClientObject *const object = info.getClientObject();
    if (object)
        return handleDrop(*object, destination, slotName);
    return false;
}

bool CuiDragManager::handleDrop(ClientObject &source, ClientObject &destination, const std::string &slotName)
{
    TargetInfo target;
    target.slotName = slotName;
    if (!findTarget(source, destination, target, false))
        return false;

    if (!target.creature)
    {
        if (target.volumeContainerObject)
        {
            // a mission object is a volume container too, but nothing is dropped into it
            if (dynamic_cast<ClientMissionObject *>(target.volumeContainerObject) != nullptr)
                return false;
            return ContainerInterface::transferItemToVolumeContainer(*target.volumeContainerObject, source);
        }

        if (isResourceContainer(source) && isResourceContainer(destination))
        {
            // resource container combining
            ResourceContainerObject *const from = asResourceContainer(source);
            ResourceContainerObject *const to = asResourceContainer(destination);
            if (from && to && from->getResourceType() == to->getResourceType() && to->getQuantity() < to->getMaxQuantity())
            {
                const int amount = std::min(from->getQuantity(), to->getMaxQuantity() - to->getQuantity());
                char text[128];
                std::snprintf(text, sizeof(text), "%s %d", destination.getNetworkId().getValueString().c_str(), amount);
                sendCommand("resourceContainerTransfer", source.getNetworkId(), text);
                return true;
            }
        }
    }
    else if (target.creature->isPlayerOrAttackerFlagged())
    {
        CuiSecureTradeManager::initiateTrade(target.creature->getNetworkId(), source.getNetworkId());
        return true;
    }

    if (target.powerup)
        sendCommand("applyPowerup", source.getNetworkId(), destination.getNetworkId().getValueString());
    else
        sendCommand("giveItem", source.getNetworkId(), destination.getNetworkId().getValueString());
    return true;
}

bool CuiDragManager::isDropOk(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName)
{
    if (info.type != CuiDragInfoTypes::CDIT_object)
    {
        Warning("bad type");
        return false;
    }

    ClientObject *const object = info.getClientObject();
    if (!object)
        return false;

    TargetInfo target;
    target.slotName = slotName;
    if (!findTarget(*object, destination, target, false))
        return false;

    if (!isResourceContainer(*object) || !isResourceContainer(destination))
        return true;

    // two resource containers: only the same resource type, and only while the destination has room
    ResourceContainerObject *const from = asResourceContainer(*object);
    ResourceContainerObject *const to = asResourceContainer(destination);
    if (from && to && from->getResourceType() == to->getResourceType())
        return to->getQuantity() < to->getMaxQuantity();
    return false;
}

bool CuiDragManager::findTarget(ClientObject &source, ClientObject &destination, TargetInfo &target, bool warning)
{
    target.creature = nullptr;
    target.volumeContainerObject = nullptr;
    target.slottedContainerObject = nullptr;
    target.powerup = false;

    if (&source == &destination)
        return false;

    target.creature = destination.asCreatureObject();
    if (target.creature)
        return true;

    const unsigned int sourceType = static_cast<unsigned int>(source.getGameObjectType());
    const unsigned int destinationType = static_cast<unsigned int>(destination.getGameObjectType());

    if (ContainerInterface::getVolumeContainer(static_cast<Object &>(destination)))
    {
        if (destinationType == GameObjectTypes::GOT_misc_container || destinationType == GameObjectTypes::GOT_misc_container_wearable ||
            destinationType == GameObjectTypes::GOT_misc_container_ship_loot || destinationType == GameObjectTypes::GOT_misc_crafting_station ||
            destinationType == GameObjectTypes::GOT_misc_furniture)
            target.volumeContainerObject = &destination;
        if (destinationType == GameObjectTypes::GOT_installation_minefield)
        {
            if (sourceType == GameObjectTypes::GOT_weapon_heavy_mine)
                target.volumeContainerObject = &destination;
        }
        else if (destinationType == GameObjectTypes::GOT_misc_fishing_pole && sourceType == GameObjectTypes::GOT_misc_fishing_bait)
        {
            target.volumeContainerObject = &destination;
        }
    }
    else if (target.slotName.empty())
    {
        // the original skips the test of the destination object type against 0x2006 as a no-op for a resource container pair (it compares the object TYPE tag)
        if (isResourceContainer(source) && isResourceContainer(destination))
            return true;
    }
    else
    {
        SlottedContainer *const slotted = ContainerInterface::getSlottedContainer(static_cast<Object &>(destination));
        const SlotId slot = SlotIdManager::findSlotId(target.slotName);
        if (slot != SlotId::invalid && slotted && slotted->hasSlot(slot))                                 // the original does not test for the container
            target.slottedContainerObject = &destination;
    }

    ClientObject *const container = target.volumeContainerObject ? target.volumeContainerObject : target.slottedContainerObject;
    if (!container)
    {
        // no container: a powerup onto what it applies to, or a gem into a socket
        if (GameObjectTypes::isTypeOf(sourceType, GameObjectTypes::GOT_powerup_armor) && GameObjectTypes::isTypeOf(destinationType, GameObjectTypes::GOT_armor) &&
            GameObjectTypes::doesPowerupApply(sourceType, destinationType))
        {
            target.powerup = true;
            return true;
        }
        if (GameObjectTypes::isTypeOf(sourceType, GameObjectTypes::GOT_powerup_weapon) && GameObjectTypes::isTypeOf(destinationType, GameObjectTypes::GOT_weapon) &&
            GameObjectTypes::doesPowerupApply(sourceType, destinationType))
        {
            target.powerup = true;
            return true;
        }

        if (TangibleObject *const gem = source.asTangibleObject())
        {
            // dynamic_cast ObjectTemplate -> ClientTangibleObjectTemplate, so the other tangible templates (weapons, creatures
            // resource containers, ...: Client*ObjectTemplate over Shared*ObjectTemplate, not over ClientTangibleObjectTemplate) have no sockets
            const ClientTangibleObjectTemplate *const gemTemplate = dynamic_cast<const ClientTangibleObjectTemplate *>(static_cast<Object &>(*gem).getObjectTemplate());
            if (gemTemplate)
            {
                const int count = gemTemplate->getSocketDestinationsCount();
                for (int i = 0; i < count; ++i)
                {
                    if (static_cast<int>(destinationType) == gemTemplate->getSocketDestinations(i))
                        return true;
                }
            }
        }
        return false;
    }

    if (container == &source)
    {
        if (warning)
            Warning("Attempt to drop object into self.");
    }
    else if (ContainerInterface::getContainedByObject(static_cast<const Object &>(source)) == static_cast<const Object *>(container))
    {
        if (warning)
            Warning("Attempt to drop object into current container.");
    }
    else if (CuiInventoryManager::isNestedInContainer(*container, source, nullptr))
    {
        if (warning)
            Warning("Attempt to drop object into subcontainer of self.");
    }
    else
    {
        return true;
    }

    target.volumeContainerObject = nullptr;
    target.slottedContainerObject = nullptr;
    return false;
}
