// ShipComponentDataHangar.h -- client ship component data for ShipComponentType::SCT_hangar.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAHANGAR_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAHANGAR_H

#include "ClientShipComponentData.h"

class ShipComponentDataHangar : public ClientShipComponentData
{
public:
    explicit ShipComponentDataHangar(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataHangar();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

private:
    ShipComponentDataHangar(const ShipComponentDataHangar &);
    ShipComponentDataHangar &operator=(const ShipComponentDataHangar &);
};

#endif
