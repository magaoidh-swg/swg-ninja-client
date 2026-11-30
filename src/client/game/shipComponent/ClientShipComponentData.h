// ClientShipComponentData.h -- the client's concrete ShipComponentData base: reads the common component attributes from a ShipObject and
// provides the no-op write / component hooks.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_CLIENTSHIPCOMPONENTDATA_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_CLIENTSHIPCOMPONENTDATA_H

#include "ShipComponentData.h"

class ClientShipComponentData : public ShipComponentData
{
public:
    explicit ClientShipComponentData(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ClientShipComponentData();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void writeDataToShip(int chassisSlot, ShipObject &ship) const;
    virtual bool readDataFromComponent(const TangibleObject &component);
    virtual void writeDataToComponent(TangibleObject &component) const;
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

private:
    ClientShipComponentData(const ClientShipComponentData &);
    ClientShipComponentData &operator=(const ClientShipComponentData &);
};

#endif
