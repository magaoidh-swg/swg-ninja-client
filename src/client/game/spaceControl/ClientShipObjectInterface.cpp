// ClientShipObjectInterface.cpp -- see ClientShipObjectInterface.h.
#include "ClientShipObjectInterface.h"

#include "ShipObject.h"

float ClientShipObjectInterface::getMaximumSpeed() const { return m_ship->getShipActualSpeedMaximum(); }
float ClientShipObjectInterface::getSpeedAcceleration() const { return m_ship->getShipActualAccelerationRate(); }
float ClientShipObjectInterface::getSpeedDeceleration() const { return m_ship->getShipActualDecelerationRate(); }
float ClientShipObjectInterface::getSlideDampener() const { return m_ship->getSlideDampener(); }
float ClientShipObjectInterface::getMaximumYaw() const { return m_ship->getShipActualYawRateMaximum(); }
float ClientShipObjectInterface::getYawAcceleration() const { return m_ship->getShipActualYawAccelerationRate(); }
float ClientShipObjectInterface::getMaximumPitch() const { return m_ship->getShipActualPitchRateMaximum(); }
float ClientShipObjectInterface::getPitchAcceleration() const { return m_ship->getShipActualPitchAccelerationRate(); }
float ClientShipObjectInterface::getMaximumRoll() const { return m_ship->getShipActualRollRateMaximum(); }
float ClientShipObjectInterface::getRollAcceleration() const { return m_ship->getShipActualRollAccelerationRate(); }
