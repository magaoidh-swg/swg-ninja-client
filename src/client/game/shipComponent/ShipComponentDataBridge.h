// ShipComponentDataBridge.h -- client ship component data for ShipComponentType::SCT_bridge.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATABRIDGE_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATABRIDGE_H

#include "ClientShipComponentData.h"

class ShipComponentDataBridge : public ClientShipComponentData
{
public:
    explicit ShipComponentDataBridge(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataBridge();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

private:
    ShipComponentDataBridge(const ShipComponentDataBridge &);
    ShipComponentDataBridge &operator=(const ShipComponentDataBridge &);
};

#endif
