// SpaceRadarServices.h -- the two Game accessors of the ship the space windows look at, behind a seam so tests can supply a ship without a scene and a player in a pilot seat.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARSERVICES_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SPACERADARSERVICES_H

class ShipObject;

namespace SpaceRadarServices
{
    typedef ShipObject *(*ShipGetter)();

    ShipObject *getPlayerContainingShip();
    ShipObject *getPlayerPilotedShip();

    // test hook: a null getter restores the default
    void setShipGetters(ShipGetter containing, ShipGetter piloted);
}

#endif
