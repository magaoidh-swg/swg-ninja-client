// VolumeContainmentProperty.h -- how much room an object takes up inside a volume container.
//
#ifndef SWG_SHARED_OBJECT_VOLUMECONTAINMENTPROPERTY_H
#define SWG_SHARED_OBJECT_VOLUMECONTAINMENTPROPERTY_H

#include "Property.h"

class VolumeContainmentProperty : public Property
{
public:
    static PropertyId getClassPropertyId();

    VolumeContainmentProperty(Object &owner, int volume);
    virtual ~VolumeContainmentProperty();

    int getVolume() const;
    void setVolume(int volume);

private:
    VolumeContainmentProperty();
    VolumeContainmentProperty(const VolumeContainmentProperty &);
    VolumeContainmentProperty &operator=(const VolumeContainmentProperty &);

    int m_volume;   // +0xc
};

#endif
