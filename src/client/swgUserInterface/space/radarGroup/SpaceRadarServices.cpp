// SpaceRadarServices.cpp -- see SpaceRadarServices.h.
#include "SpaceRadarServices.h"

#include "ShipObject.h"

namespace
{
    SpaceRadarServices::ShipGetter s_containing = nullptr;
    SpaceRadarServices::ShipGetter s_piloted = nullptr;
}

ShipObject *SpaceRadarServices::getPlayerContainingShip() { return s_containing ? s_containing() : ShipObject::getPlayerContainingShip(); }
ShipObject *SpaceRadarServices::getPlayerPilotedShip() { return s_piloted ? s_piloted() : ShipObject::getPlayerPilotedShip(); }

void SpaceRadarServices::setShipGetters(ShipGetter containing, ShipGetter piloted)
{
    s_containing = containing;
    s_piloted = piloted;
}
