// SwgCuiShipManagementSetup.h -- the registrations of the ship management screens in SwgCuiMediatorFactorySetup::install and the hooks that open them.
//
// The five registrations (CuiMediatorFactory::addConstructor, Constructor<T> vtables in brackets, all workspace windows, duplicateOnly true)
//   "WS_ShipComponentDetail"  "/space.componentdetails"  SwgCuiShipComponentDetail
//   "WS_WeaponGroupAssignment"  "/space.weapongroupassignment"  SwgCuiWeaponGroupAssignment
//   "WS_ShipComponentManagement"  "/space.shipcomponents"  SwgCuiShipComponentManagement
//   "WS_ShipChoose"  "/space.shipchoose"  SwgCuiShipChoose
//   "WS_ShipView"  "/space.shipview"  SwgCuiShipView
// The windows are opened by the HUD window managers:
//   SwgCuiHudWindowManagerGround::spawnShipChoose / spawnShipView hand the activated window to SwgCuiToolbarHost::services.windowAction("shipChoose"
//   "shipView", window, a, b) -> setTerminal / setShip + setTerminal (installHooks chains that action)
//   SwgCuiHudAction::performAction "manageShipComponents" -> SwgCuiHudWindowManager::spawnShipComponentManagement (installHooks chains
//   SwgCuiToolbarHost::services().routeAction; spawnShipComponentManagement below is that function);
//   SwgCuiHudActionSpace "shipComponentDetail" -> SwgCuiHudWindowManagerSpace::spawnShipComponentDetail (space/hud; the production space HUD
//   host calls SwgCuiShipComponentDetail::setShip).
// installHooks also adds the "Ship" command parser (and its "WeaponGroup" sub parser) to the sub parsers of SwgCuiCommandParserDefault (called by the default
// parser constructor).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPMANAGEMENTSETUP_H

#include "NetworkId.h"
#include "SwgCuiShipComponentManagement.h"

namespace SwgCuiShipManagementSetup
{
    struct MediatorNames
    {
        static const char *const ShipView;                          // "WS_ShipView"
        static const char *const ShipChoose;                        // "WS_ShipChoose"
        static const char *const ShipComponentManagement;           // "WS_ShipComponentManagement"
        static const char *const ShipComponentDetail;               // "WS_ShipComponentDetail"
        static const char *const WeaponGroupAssignment;             // "WS_WeaponGroupAssignment"
    };

    void installMediators();                                        // idempotent: a name that already has a constructor keeps it; also installs the hooks
    void installHooks();                                            // windowAction + routeAction + the ship parsers (once)
    void resetHooksForTests();                                      // forgets that the hooks were chained (tests that reset the toolbar services / the parser host)

    // SwgCuiHudWindowManager::spawnShipComponentManagement: opens the window for the ship and hands it the terminal; a refused ship gets an info box.
    // Returns false when no window was opened (the ship is not a ship, the factory has no such window).
    bool spawnShipComponentManagement(const NetworkId &shipId, const NetworkId &terminalId);
}

#endif
