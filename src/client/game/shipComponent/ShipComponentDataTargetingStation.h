// ShipComponentDataTargetingStation.h -- client ship component data for ShipComponentType::SCT_targeting_station.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATATARGETINGSTATION_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATATARGETINGSTATION_H

#include "ClientShipComponentData.h"

class ShipComponentDataTargetingStation : public ClientShipComponentData
{
public:
    explicit ShipComponentDataTargetingStation(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataTargetingStation();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

private:
    ShipComponentDataTargetingStation(const ShipComponentDataTargetingStation &);
    ShipComponentDataTargetingStation &operator=(const ShipComponentDataTargetingStation &);
};

#endif
