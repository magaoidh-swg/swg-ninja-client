// ShipComponentDataEngine.h -- client ship component data for ShipComponentType::SCT_engine.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAENGINE_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATAENGINE_H

#include "ClientShipComponentData.h"

class ShipComponentDataEngine : public ClientShipComponentData
{
public:
    explicit ShipComponentDataEngine(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataEngine();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_engineAccelerationRate;         // +0x60
    float m_engineDecelerationRate;         // +0x64
    float m_enginePitchAccelerationRate;    // +0x68
    float m_engineYawAccelerationRate;      // +0x6c
    float m_engineRollAccelerationRate;     // +0x70
    float m_enginePitchRateMaximum;         // +0x74
    float m_engineYawRateMaximum;           // +0x78
    float m_engineRollRateMaximum;          // +0x7c
    float m_engineSpeedMaximum;             // +0x80

private:
    ShipComponentDataEngine(const ShipComponentDataEngine &);
    ShipComponentDataEngine &operator=(const ShipComponentDataEngine &);
};

#endif
