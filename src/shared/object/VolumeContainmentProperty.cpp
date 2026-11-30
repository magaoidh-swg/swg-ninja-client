// VolumeContainmentProperty.cpp -- see VolumeContainmentProperty.h.
#include "VolumeContainmentProperty.h"

#include "Object.h"
#include "VolumeContainer.h"

PropertyId VolumeContainmentProperty::getClassPropertyId() { return 0x8701647cu; }

VolumeContainmentProperty::VolumeContainmentProperty(Object &owner, int volume) : Property(getClassPropertyId(), owner), m_volume(volume) {}

VolumeContainmentProperty::~VolumeContainmentProperty() {}

void VolumeContainmentProperty::setVolume(int volume) { m_volume = volume; }

int VolumeContainmentProperty::getVolume() const
{
    int result = m_volume;
    const VolumeContainer *const container = static_cast<const VolumeContainer *>(getOwner().getVolumeContainerProperty());
    if (container)
        result += container->getCurrentVolume();
    return result;
}
