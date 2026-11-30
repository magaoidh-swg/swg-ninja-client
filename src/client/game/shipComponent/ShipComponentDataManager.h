// ShipComponentDataManager.h -- factory for the per-type ShipComponentData objects.
//
//
// The TangibleObject overload takes the values the original reads from the object (its object template crc,
// ObjectTemplate::getCrcName().getCrc(), and its NetworkId) plus the object itself for readDataFromComponent.
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAMANAGER_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAMANAGER_H

#include <cstdint>

class NetworkId;
class ShipComponentData;
class ShipComponentDescriptor;
class TangibleObject;

class ShipComponentDataManager
{
public:
    static ShipComponentData *create(uint32_t objectTemplateCrc, const NetworkId &objectId, const TangibleObject &component);
    static ShipComponentData *create(const ShipComponentDescriptor &shipComponentDescriptor);

private:
    ShipComponentDataManager();
    ShipComponentDataManager(const ShipComponentDataManager &);
    ShipComponentDataManager &operator=(const ShipComponentDataManager &);
};

#endif
