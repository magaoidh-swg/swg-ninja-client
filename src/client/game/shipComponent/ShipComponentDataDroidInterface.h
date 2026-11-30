// ShipComponentDataDroidInterface.h -- client ship component data for ShipComponentType::SCT_droid_interface.
//
#ifndef SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATADROIDINTERFACE_H
#define SWG_CLIENT_GAME_SHIPCOMPONENT_SHIPCOMPONENTDATADROIDINTERFACE_H

#include "ClientShipComponentData.h"

class ShipComponentDataDroidInterface : public ClientShipComponentData
{
public:
    explicit ShipComponentDataDroidInterface(const ShipComponentDescriptor &shipComponentDescriptor);
    virtual ~ShipComponentDataDroidInterface();

    virtual bool readDataFromShip(int chassisSlot, const ShipComponentDataSource &ship);
    virtual void printDebugString(Unicode::String &result, const Unicode::String &padding) const;
    virtual void getAttributes(AttributeVector &data) const;

    // public: instances are short-lived temporaries filled from a ShipObject
    float m_droidInterfaceCommandSpeed;      // +0x60

private:
    ShipComponentDataDroidInterface(const ShipComponentDataDroidInterface &);
    ShipComponentDataDroidInterface &operator=(const ShipComponentDataDroidInterface &);
};

#endif
