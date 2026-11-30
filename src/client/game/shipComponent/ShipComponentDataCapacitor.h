// ShipComponentDataCapacitor.h -- client ship component data for ShipComponentType::SCT_capacitor.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATACAPACITOR_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATACAPACITOR_H

#include "ClientShipComponentData.h"

class ShipComponentDataCapacitor : public ClientShipComponentData
{
public:
    explicit ShipComponentDataCapacitor(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataCapacitor();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_capacitorEnergyCurrent;          // +0x60
    float m_capacitorEnergyMaximum;          // +0x64
    float m_capacitorEnergyRechargeRate;     // +0x68

private:
    ShipComponentDataCapacitor(const ShipComponentDataCapacitor &);
    ShipComponentDataCapacitor &operator=(const ShipComponentDataCapacitor &);
};

#endif
