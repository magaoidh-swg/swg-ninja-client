// ShipComponentDataShield.h -- client ship component data for ShipComponentType::SCT_shield.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATASHIELD_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATASHIELD_H

#include "ClientShipComponentData.h"

class ShipComponentDataShield : public ClientShipComponentData
{
public:
    explicit ShipComponentDataShield(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataShield();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_shieldHitpointsFrontCurrent;     // +0x60
    float m_shieldHitpointsFrontMaximum;     // +0x64
    float m_shieldHitpointsBackCurrent;      // +0x68
    float m_shieldHitpointsBackMaximum;      // +0x6c
    float m_shieldRechargeRate;              // +0x70

private:
    ShipComponentDataShield(const ShipComponentDataShield &);
    ShipComponentDataShield &operator=(const ShipComponentDataShield &);
};

#endif
