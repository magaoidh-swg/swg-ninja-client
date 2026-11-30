// VolumeContainer.cpp -- see VolumeContainer.h.
#include "VolumeContainer.h"

#include "ContainedByProperty.h"
#include "Fatal.h"
#include "Object.h"
#include "VolumeContainmentProperty.h"

#include <algorithm>

namespace
{
    // the volume container (if any) of the object that contains this container's owner
    VolumeContainer *getVolumeContainerParent(VolumeContainer &self)
    {
        ContainedByProperty *const containedBy = self.getOwner().getContainedByProperty();
        if (containedBy)
        {
            Object *const parent = containedBy->getContainedBy();
            if (parent)
                return static_cast<VolumeContainer *>(parent->getVolumeContainerProperty());
        }
        return nullptr;
    }

    const VolumeContainer *getVolumeContainerParent(const VolumeContainer &self)
    {
        const ContainedByProperty *const containedBy = self.getOwner().getContainedByProperty();
        if (containedBy)
        {
            const Object *const parent = containedBy->getContainedBy();
            if (parent)
                return static_cast<const VolumeContainer *>(parent->getVolumeContainerProperty());
        }
        return nullptr;
    }

    VolumeContainmentProperty *volumePropertyOf(Object &item)
    {
        return static_cast<VolumeContainmentProperty *>(item.getProperty(VolumeContainmentProperty::getClassPropertyId()));
    }
    const VolumeContainmentProperty *volumePropertyOf(const Object &item)
    {
        return static_cast<const VolumeContainmentProperty *>(item.getProperty(VolumeContainmentProperty::getClassPropertyId()));
    }
}

PropertyId VolumeContainer::getClassPropertyId() { return PropertyIds::volumeContainer; }

VolumeContainer::VolumeContainer(Object &owner, int totalVolume) : Container(getClassPropertyId(), owner), m_currentVolume(0), m_totalVolume(totalVolume) {}

VolumeContainer::~VolumeContainer() {}

// the volume of a child container changed; pass the change up the chain of volume containers
void VolumeContainer::childVolumeChanged(int volume, bool updateParent)
{
    VolumeContainer *self = this;
    for (;;)
    {
        if (self->m_totalVolume != VL_NoVolumeLimit)
            self->m_currentVolume += volume;
        if (!updateParent)
            break;
        self = getVolumeContainerParent(*self);
        if (!self)
            return;
        updateParent = true;
    }
}

void VolumeContainer::insertNewItem(const Object &item, const VolumeContainmentProperty *itemProp)
{
    const VolumeContainmentProperty *prop = itemProp;
    if (!prop)
    {
        prop = volumePropertyOf(item);
        if (!prop)
        {
            WarningStrictFatal("Item %s has no volume property", item.getNetworkId().getValueString().c_str());
            return;
        }
    }
    if (m_totalVolume != VL_NoVolumeLimit)
        m_currentVolume += prop->getVolume();
}

bool VolumeContainer::add(Object &item, ContainerErrorCode &error, bool allowOverloaded)
{
    const int oldVolume = m_currentVolume;
    error = CEC_Success;
    VolumeContainmentProperty *const prop = volumePropertyOf(item);
    if (!prop)
    {
        WarningStrictFatal("Cannot add an item to a volume container without a containment property.");
        error = CEC_Unknown;
        return false;
    }
    if (!allowOverloaded && !checkVolume(*prop))
    {
        error = CEC_Full;
        return false;
    }
    if (addToContents(item, error) == -1)
        return false;

    insertNewItem(item, prop);

    if (m_currentVolume != oldVolume)
    {
        VolumeContainer *const parent = getVolumeContainerParent(*this);
        if (parent)
            parent->childVolumeChanged(m_currentVolume - oldVolume, true);
    }
    return true;
}

bool VolumeContainer::checkVolume(const VolumeContainmentProperty &item) const { return checkVolume(item.getVolume()); }

// room for the volume here and in every volume container above
bool VolumeContainer::checkVolume(int addedVolume) const
{
    if (m_totalVolume == VL_NoVolumeLimit)
        return true;
    bool retval = m_currentVolume + addedVolume <= m_totalVolume;
    if (retval)
    {
        const VolumeContainer *const parent = getVolumeContainerParent(*this);
        if (parent)
            retval = parent->checkVolume(addedVolume);
    }
    return retval;
}

int VolumeContainer::debugDoNotUseSetCapacity(int newValue)
{
    const int oldValue = m_totalVolume;
    m_totalVolume = newValue;
    return oldValue;
}

bool VolumeContainer::mayAdd(const Object &item, ContainerErrorCode &error) const
{
    error = CEC_Success;
    if (item.getNetworkId() == getOwner().getNetworkId())
    {
        error = CEC_AddSelf;
        return false;
    }

    const VolumeContainmentProperty *const prop = volumePropertyOf(item);
    if (!prop)
    {
        error = CEC_Unknown;
        return false;
    }

    // a volume container cannot hold a volume container that is as large as itself
    const VolumeContainer *const vol = static_cast<const VolumeContainer *>(item.getProperty(VolumeContainer::getClassPropertyId()));
    if (vol && m_totalVolume != VL_NoVolumeLimit && m_totalVolume <= vol->getTotalVolume())
    {
        error = CEC_TooLarge;
        return false;
    }

    if (!checkVolume(*prop))
    {
        error = CEC_Full;
        return false;
    }
    return Container::mayAdd(item, error);
}

// sum the contents again and make every volume container above do the same
int VolumeContainer::recalculateVolume()
{
    int volume = 0;
    for (ContainerIterator iter = begin(); iter != end(); ++iter)
    {
        Object *const obj = (*iter).getObject();
        if (!obj)
        {
            WarningStrictFatal("Container with non-existant object %s", (*iter).getNetworkId().getValueString().c_str());
        }
        else
        {
            VolumeContainmentProperty *const prop = volumePropertyOf(*obj);
            if (!prop)
                WarningStrictFatal("We have an item in a volume container with no property %s", (*iter).getNetworkId().getValueString().c_str());
            else if (m_totalVolume != VL_NoVolumeLimit)
                volume += prop->getVolume();
        }
    }
    m_currentVolume = volume;

    VolumeContainer *const parent = getVolumeContainerParent(*this);
    if (parent)
        (void)parent->recalculateVolume();

    if (m_totalVolume > 0 && m_totalVolume < m_currentVolume)
        WarningStrictFatal("Recalculate Volume ended up being greater than our capacity");
    return m_currentVolume;
}

bool VolumeContainer::internalRemove(const Object &item, const VolumeContainmentProperty *itemProp)
{
    const VolumeContainmentProperty *prop = itemProp;
    if (!prop)
    {
        prop = volumePropertyOf(item);
        if (!prop)
        {
            WarningStrictFatal("Item %s has no volume property", item.getNetworkId().getValueString().c_str());
            return false;
        }
    }
    if (m_totalVolume != VL_NoVolumeLimit)
        m_currentVolume = m_currentVolume - prop->getVolume();
    return true;
}

bool VolumeContainer::remove(Object &item, ContainerErrorCode &error)
{
    const int oldVolume = m_currentVolume;
    error = CEC_Success;
    if (!volumePropertyOf(item))
    {
        WarningStrictFatal("Cannot remove an item from a volume container without a containment property.");
        error = CEC_Unknown;
        return false;
    }
    if (!Container::remove(item, error))
        return false;
    if (!internalRemove(item))
    {
        WarningStrictFatal("tried to remove item %s from volume container in internal routine but failed", item.getNetworkId().getValueString().c_str());
        error = CEC_Unknown;
        return false;
    }
    if (m_currentVolume != oldVolume)
    {
        VolumeContainer *const parent = getVolumeContainerParent(*this);
        if (parent)
            parent->childVolumeChanged(m_currentVolume - oldVolume, true);
    }
    return true;
}

bool VolumeContainer::remove(ContainerIterator &pos, ContainerErrorCode &error)
{
    error = CEC_Success;
    Object *const obj = (*pos).getObject();
    if (obj)
        return remove(*obj, error);
    error = CEC_Unknown;
    return false;
}

// an item is restored into the container (baseline / delta); the parent's count only changes when this container already is in the parent
int VolumeContainer::depersistContents(const Object &item)
{
    const int oldVolume = m_currentVolume;
    insertNewItem(item, nullptr);
    if (m_currentVolume != oldVolume)
    {
        VolumeContainer *const parent = getVolumeContainerParent(*this);
        if (parent)
        {
            for (ContainerIterator i = parent->begin(); i != parent->end(); ++i)
            {
                if ((*i).getNetworkId() == getOwner().getNetworkId())
                {
                    parent->childVolumeChanged(m_currentVolume - oldVolume, true);
                    break;
                }
            }
        }
    }
    return Container::depersistContents(item);
}

bool VolumeContainer::internalItemRemoved(const Object &item)
{
    const int oldVolume = m_currentVolume;
    if (internalRemove(item))
    {
        if (m_currentVolume != oldVolume)
        {
            if (volumePropertyOf(item))
            {
                VolumeContainer *const parent = getVolumeContainerParent(*this);
                if (parent)
                    parent->childVolumeChanged(m_currentVolume - oldVolume, true);
            }
        }
        return Container::internalItemRemoved(item);
    }
    return false;
}

// the volume this container could hold at most, given how full the volume containers above it are
int VolumeContainer::getTotalVolumeLimitedByParents() const
{
    if (m_totalVolume <= 0)
        return m_totalVolume;

    int remainingVolume = m_totalVolume - m_currentVolume;
    const Object *parent = &getOwner();
    while (parent)
    {
        const ContainedByProperty *const containedBy = parent->getContainedByProperty();
        parent = containedBy->getContainedBy();
        if (!parent)
            break;
        const VolumeContainer *const volumeContainer = static_cast<const VolumeContainer *>(parent->getVolumeContainerProperty());
        if (!volumeContainer || volumeContainer->getTotalVolume() <= 0)
            break;
        const int remainingInParent = std::max(0, volumeContainer->getTotalVolume() - volumeContainer->getCurrentVolume());
        remainingVolume = std::min(remainingVolume, remainingInParent);
    }
    return m_currentVolume + remainingVolume;
}
