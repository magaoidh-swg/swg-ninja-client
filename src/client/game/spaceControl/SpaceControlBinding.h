// SpaceControlBinding.h -- installs the real controllers / managers of this library into the seams the neighbouring libraries expose.
//
// ShipObjectExternals (src/client/game/ship) calls the controllers, the cockpit camera and the power effects through function pointers; bindShipObjectHooks() points
// them at the reconstructed classes (the calls the original makes directly, the controller virtuals ..., the
// component power effects).  The integration (core) calls it once after the ship library is installed.
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLBINDING_H
#define SWG_CLIENT_GAME_SPACECONTROL_SPACECONTROLBINDING_H

namespace SpaceControl
{
    void bindShipObjectHooks();
    // runs the install functions of the library in the order of the original client setup (ShipController family, managers)
    void install();
}

#endif
