// FactoryObject.cpp -- see FactoryObject.h.
#include "FactoryObject.h"

#include "SharedFactoryObjectTemplate.h"
#include "VolumeContainer.h"

namespace
{
    // share the lookup: count > 0, the first (non free) item of the volume container, its loaded object as ClientObject
    const ClientObject *getFirstContainedClientObject(const FactoryObject &crate)
    {
        if (crate.getCount() > 0)                                                                       // *(int *)(this + 0x378) > 0
        {
            const Property *const property = crate.getVolumeContainerProperty();                      // ContainerInterface::getVolumeContainer
            if (!property)
                return 0;
            const VolumeContainer *const container = static_cast<const VolumeContainer *>(property);
            const CachedNetworkId &id = *container->begin();
            const Object *const object = id.getObject();
            if (object)
                return object->asClientObject();                                                        // vtable slot 0x40 (16)
        }
        return 0;
    }
}

FactoryObject::FactoryObject(const SharedFactoryObjectTemplate *newTemplate) : TangibleObject(newTemplate) {}

FactoryObject::~FactoryObject() {}

const char *FactoryObject::getContainedTemplateName() const
{
    if (const ClientObject *const object = getFirstContainedClientObject(*this))
        return object->getTemplateName();
    return 0;
}

const ObjectTemplate *FactoryObject::getContainedObjectTemplate() const
{
    if (const ClientObject *const object = getFirstContainedClientObject(*this))
        return object->getObjectTemplate();   // *(object + 0x10)
    return 0;
}

const ClientObject *FactoryObject::getContainedObject() const
{
    return getFirstContainedClientObject(*this);
}
