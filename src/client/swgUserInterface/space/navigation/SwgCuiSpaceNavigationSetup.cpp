// SwgCuiSpaceNavigationSetup.cpp -- see SwgCuiSpaceNavigationSetup.h.
#include "SwgCuiSpaceNavigationSetup.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Game.h"
#include "ShipObject.h"
#include "SwgCuiHyperspaceMap.h"
#include "SwgCuiSpaceZoneMap.h"
#include "UnicodeUtils.h"

const char *const SwgCuiSpaceNavigationSetup::MediatorNames::HyperspaceMap = "WS_HyperspaceMap";
const char *const SwgCuiSpaceNavigationSetup::MediatorNames::SpaceZoneMap = "WS_SpaceZoneMap";

void SwgCuiSpaceNavigationSetup::installMediators()
{
    if (!CuiMediatorFactory::findConstructor(MediatorNames::HyperspaceMap))
        CuiMediatorFactory::addConstructor(MediatorNames::HyperspaceMap, new CuiMediatorFactory::Constructor<SwgCuiHyperspaceMap>(SwgCuiHyperspaceMap::PagePath, true));
    if (!CuiMediatorFactory::findConstructor(MediatorNames::SpaceZoneMap))
        CuiMediatorFactory::addConstructor(MediatorNames::SpaceZoneMap, new CuiMediatorFactory::Constructor<SwgCuiSpaceZoneMap>(SwgCuiSpaceZoneMap::PagePath, true));
}

// spawnHyperspaceMap is implemented as SwgCuiHudWindowManagerSpace::spawnHyperspaceMap (space/hud)

CuiMediator *SwgCuiSpaceNavigationSetup::spawnSpaceZoneMap(const Unicode::String &params)
{
    CuiMediator *const mediator = CuiMediatorFactory::toggleInWorkspace(MediatorNames::SpaceZoneMap);
    SwgCuiSpaceZoneMap *const zoneMap = dynamic_cast<SwgCuiSpaceZoneMap *>(mediator);               // the mediator is the second base of the window
    if (zoneMap)
    {
        std::string sceneId = Unicode::wideToNarrow(params);
        if (sceneId.empty())
            sceneId = Game::getSceneId();
        zoneMap->setSceneId(sceneId);
    }
    return mediator;
}

bool SwgCuiSpaceNavigationSetup::routeAction(const std::string &id, const Unicode::String &params, bool playerInShip, bool inSpaceScene)
{
    if (id == "planetMap" && playerInShip)                                                           // Game::getPlayerContainingShip is not null: spawnSpaceZoneMap(params), the route answers true
    {
        spawnSpaceZoneMap(params);
        return true;
    }
    if (id == "spaceZoneMap")                                                                        // Game::isSpace; the branch answers true either way
    {
        if (inSpaceScene)
            spawnSpaceZoneMap(params);
        return true;
    }
    return false;
}

bool SwgCuiSpaceNavigationSetup::routeActionLive(const std::string &id, const Unicode::String &params)
{
    return routeAction(id, params, ShipObject::getPlayerContainingShip() != nullptr, Game::isSpace());
}
