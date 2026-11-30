// ShipObjectInterface.h -- what ShipDynamicsModel needs to know about the ship it moves (10 pure virtuals, in this order).
//
#ifndef SWG_SHARED_GAME_SPACE_SHIPOBJECTINTERFACE_H
#define SWG_SHARED_GAME_SPACE_SHIPOBJECTINTERFACE_H

class ShipObjectInterface
{
public:
    virtual float getMaximumSpeed() const = 0;
    virtual float getSpeedAcceleration() const = 0;
    virtual float getSpeedDeceleration() const = 0;
    virtual float getSlideDampener() const = 0;
    virtual float getMaximumYaw() const = 0;
    virtual float getYawAcceleration() const = 0;
    virtual float getMaximumPitch() const = 0;
    virtual float getPitchAcceleration() const = 0;
    virtual float getMaximumRoll() const = 0;
    virtual float getRollAcceleration() const = 0;

protected:
    ShipObjectInterface() {}
    ~ShipObjectInterface() {}   // not virtual: the original vtable has no destructor slot
};

#endif
