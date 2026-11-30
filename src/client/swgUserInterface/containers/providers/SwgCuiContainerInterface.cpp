// SwgCuiContainerInterface.cpp -- see SwgCuiContainerInterface.h.
#include "SwgCuiContainerInterface.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ContainedByProperty.h"
#include "Container.h"
#include "Fatal.h"
#include "Object.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "VolumeContainer.h"

#include <string>

namespace SwgCuiContainerInterface
{
    const Container *getContainer(const Object &object)
    {
        const Container *container = dynamic_cast<const Container *>(object.getSlottedContainerProperty());
        if (!container)
            container = dynamic_cast<const Container *>(object.getVolumeContainerProperty());
        if (!container)
            container = dynamic_cast<const Container *>(object.getContainerProperty());                        // the property cached in the object
        return container;
    }

    const VolumeContainer *getVolumeContainer(const Object &object)
    {
        return dynamic_cast<const VolumeContainer *>(object.getVolumeContainerProperty());
    }

    const Object *getContainedByObject(const Object &object)
    {
        const ContainedByProperty *const containedBy = object.getContainedByProperty();
        return containedBy ? containedBy->getContainedBy() : nullptr;
    }

    ClientObject *getObjectInSlot(const Object &object, const char *slotName)
    {
        if (!slotName)
            return nullptr;

        const SlotId slot = SlotIdManager::findSlotId(std::string(slotName));
        if (slot == SlotId::invalid)
        {
            Warning("invalid slot %s", slotName);
            return nullptr;
        }

        const SlottedContainer *const container = dynamic_cast<const SlottedContainer *>(object.getSlottedContainerProperty());
        if (!container)
            return nullptr;

        Container::ContainerErrorCode error = Container::CEC_Success;
        const CachedNetworkId item(container->getObjectInSlot(slot, error));   // the const form
        Object *const found = item.getObject();
        return found ? found->asClientObject() : nullptr;
    }
}
