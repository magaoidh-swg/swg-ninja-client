// ShipComponentDataBooster.h -- client ship component data for ShipComponentType::SCT_booster.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATABOOSTER_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATABOOSTER_H

#include "ClientShipComponentData.h"

class ShipComponentDataBooster : public ClientShipComponentData
{
public:
    explicit ShipComponentDataBooster(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataBooster();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_boosterEnergyCurrent;            // +0x60
    float m_boosterEnergyMaximum;            // +0x64
    float m_boosterEnergyRechargeRate;       // +0x68
    float m_boosterEnergyConsumptionRate;    // +0x6c
    float m_boosterAcceleration;             // +0x70
    float m_boosterSpeedMaximum;             // +0x74

private:
    ShipComponentDataBooster(const ShipComponentDataBooster &);
    ShipComponentDataBooster &operator=(const ShipComponentDataBooster &);
};

#endif
