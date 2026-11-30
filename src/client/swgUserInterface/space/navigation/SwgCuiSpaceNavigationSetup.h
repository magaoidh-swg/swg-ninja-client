// SwgCuiSpaceNavigationSetup.h -- the registration of the two space map windows in SwgCuiMediatorFactorySetup::install, the HUD window manager's two spawn helpers for them
// and the HUD router branches that open the zone map.
//
// "WS_HyperspaceMap" -> "/space.hyperspace" (SwgCuiHyperspaceMap) and "WS_SpaceZoneMap" -> "/space.ZoneMap" (SwgCuiSpaceZoneMap) are workspace
// windows (duplicateOnly true), calls 78 and 80 of the install.  The window manager helpers (SwgCuiHudWindowManager members; spawnHyperspaceMap is implemented once, as
// SwgCuiHudWindowManagerSpace::spawnHyperspaceMap in space/hud):
//   spawnHyperspaceMap  CuiMediatorFactory::toggleInWorkspace("WS_HyperspaceMap"); its one caller is the space HUD's action "hyperspaceMap" (SwgCuiHudActionSpace, when the player pilots a ship)
//   spawnSpaceZoneMap  toggles "WS_SpaceZoneMap", then setSceneId(params narrowed, or the current scene id when empty)
// The ground HUD router SwgCuiHudAction::performAction calls spawnSpaceZoneMap from two branches: "planetMap" when the player sits in a ship (Game::getPlayerContainingShip is
// not null) and "spaceZoneMap" (the command /zoneMap, used on the ground for the decimator map) when Game::isSpace.  SwgCuiSpaceNavigationSetup::routeAction
// is those two branches; the cuiGame hosts chain it in front of GroundHudBindings' router.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUISPACENAVIGATIONSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_NAVIGATION_SWGCUISPACENAVIGATIONSETUP_H

#include "Unicode.h"

#include <string>

class CuiMediator;

namespace SwgCuiSpaceNavigationSetup
{
    struct MediatorNames
    {
        static const char *const HyperspaceMap;     // "WS_HyperspaceMap"
        static const char *const SpaceZoneMap;      // "WS_SpaceZoneMap"
    };

    void installMediators();                         // idempotent: a name that already has a constructor keeps it

    CuiMediator *spawnSpaceZoneMap(const Unicode::String &params);   // the window (null when the factory has none)

    // The two branches of SwgCuiHudAction::performAction described above (true: the action was handled).  `playerInShip` / `inSpaceScene` are the answers of Game::getPlayerContainingShip != 0 / Game::isSpace, passed in so
    // that tests can call the route without a scene.
    bool routeAction(const std::string &id, const Unicode::String &params, bool playerInShip, bool inSpaceScene);
    // the same with the live answers of Game / ShipObject
    bool routeActionLive(const std::string &id, const Unicode::String &params);
}

#endif
