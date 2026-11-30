// ShipComponentDataReactor.h -- client ship component data for ShipComponentType::SCT_reactor.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAREACTOR_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAREACTOR_H

#include "ClientShipComponentData.h"

class ShipComponentDataReactor : public ClientShipComponentData
{
public:
    explicit ShipComponentDataReactor(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataReactor();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_energyGenerationRate;            // +0x60

private:
    ShipComponentDataReactor(const ShipComponentDataReactor &);
    ShipComponentDataReactor &operator=(const ShipComponentDataReactor &);
};

#endif
