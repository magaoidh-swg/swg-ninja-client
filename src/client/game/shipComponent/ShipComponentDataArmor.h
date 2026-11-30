// ShipComponentDataArmor.h -- client ship component data for ShipComponentType::SCT_armor.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAARMOR_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAARMOR_H

#include "ClientShipComponentData.h"

class ShipComponentDataArmor : public ClientShipComponentData
{
public:
    explicit ShipComponentDataArmor(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataArmor();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

private:
    ShipComponentDataArmor(const ShipComponentDataArmor &);
    ShipComponentDataArmor &operator=(const ShipComponentDataArmor &);
};

#endif
