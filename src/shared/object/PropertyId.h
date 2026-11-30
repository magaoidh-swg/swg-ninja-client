#ifndef SWG_SHARED_OBJECT_PROPERTYID_H
#define SWG_SHARED_OBJECT_PROPERTYID_H

#include <cstdint>

typedef uint32_t PropertyId;

namespace PropertyIds
{
    const PropertyId cellProperty = 0x9c3dff88u;
    const PropertyId portalProperty = 0x939616b9u;
    const PropertyId slottedContainer = 0x7ed71f2eu;
    const PropertyId volumeContainer = 0xa5193f23u;
    const PropertyId containedByProperty = 0x704360ecu;
    const PropertyId collisionProperty = 0x01d26659u;
    const PropertyId customizationDataProperty = 0xde36cb96u;
    const PropertyId layerProperty = 0x78e8a2d2u;
}

#endif
