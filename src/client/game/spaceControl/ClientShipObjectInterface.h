// ClientShipObjectInterface.h -- the ShipObjectInterface the client hands to ShipDynamicsModel: the ten flight parameters of a ShipObject.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_CLIENTSHIPOBJECTINTERFACE_H
#define SWG_CLIENT_GAME_SPACECONTROL_CLIENTSHIPOBJECTINTERFACE_H

#include "ShipObjectInterface.h"

class ShipObject;

class ClientShipObjectInterface : public ShipObjectInterface
{
public:
    explicit ClientShipObjectInterface(const ShipObject *ship) : m_ship(ship) {}
    ~ClientShipObjectInterface() {}

    virtual float getMaximumSpeed() const;
    virtual float getSpeedAcceleration() const;
    virtual float getSpeedDeceleration() const;
    virtual float getSlideDampener() const;
    virtual float getMaximumYaw() const;
    virtual float getYawAcceleration() const;
    virtual float getMaximumPitch() const;
    virtual float getPitchAcceleration() const;
    virtual float getMaximumRoll() const;
    virtual float getRollAcceleration() const;

private:
    const ShipObject *m_ship;   // +4
};

#endif
