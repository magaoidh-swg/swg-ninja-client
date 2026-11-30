// SpaceVisualsExternals.h -- the seams between the space scene visuals (NebulaManagerClient and its nebula shell primitives, ZoneMapObject, DustAppearance) and the
// neighbouring packages that are NOT part of this package: the space terrain appearance and its SpaceEnvironment (ClientSpaceTerrainAppearance is only a stub row
// there), the user interface preferences (CuiPreferences, SwgCui), the zone map tables of the hyperspace manager.
//
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_SPACEVISUALSEXTERNALS_H
#define SWG_CLIENT_GAME_SPACEVISUALS_SPACEVISUALSEXTERNALS_H

#include "NetworkId.h"
#include "Unicode.h"
#include "Vector.h"

#include <string>
#include <vector>

class Light;
class Object;

namespace SpaceVisualsExternals
{
    // The answer of the two-step terrain test the original performs inline (TerrainObject::getInstance, then the dynamic_cast of the terrain object's appearance
    // (+0x28) to ClientSpaceTerrainAppearance, RTTI descriptor through __RTDynamicCast).
    struct SpaceTerrain
    {
        bool hasTerrainObject;     // TerrainObject::getInstance() != 0
        bool hasSpaceAppearance;   // dynamic_cast<ClientSpaceTerrainAppearance *>(terrainObject->getAppearance()) != 0
    };

    // one waypoint as ZoneMapObject::modifyWaypoints reads it (ClientWaypointObject: getPlanetName, getNetworkId, the active flag at +0x2ac, getLocalizedName
    // getLocation)
    struct WaypointInfo
    {
        WaypointInfo() : networkId(), planetName(), active(false), localizedName(), location(0.0f, 0.0f, 0.0f) {}
        NetworkId networkId;
        std::string planetName;
        bool active;
        Unicode::String localizedName;
        Vector location;
    };
    typedef std::vector<WaypointInfo> WaypointInfoList;

    struct Hooks
    {
        // ---- the terrain ---------------------------------------------------------------------------------------------------------------------------------------
        SpaceTerrain (*querySpaceTerrain)();
        // ClientSpaceTerrainAppearance::getSpaceEnvironment (const) then SpaceEnvironment::getParallelLights: the lights ClientNebula::populate shades the
        // quads with.  Default: NULL (an empty list is used by the caller, the result is that no quad is darkened).
        const std::vector<const Light *> *(*getSpaceEnvironmentParallelLights)();
        // SpaceEnvironment::addEnvironmentObject on ClientSpaceTerrainAppearance::getSpaceEnvironment: the object is rendered with the sky.
        void (*addSpaceEnvironmentObject)(Object *object);

        // ---- the user interface preferences (CuiPreferences, SwgCui) ------------------------------------------------------------------------------------------
        float (*getGlobalNebulaDensity)();   // scales the number of quads of a nebula (a static float, set by the preferences).  Default 1.0.
        float (*getGlobalNebulaRange)();     // the range around the camera the nebulas are populated within (the function returns the constant 16384.0).

        // ---- game state ------------------------------------------------------------------------------------------------------------------------------------------
        float (*getElapsedTime)();           // Game::getElapsedTime: the seconds the game has run (the single player lightning clock).  Default 0.

        // ---- sound on an Object (the Object -> AudioObject adapter lives in the player package) ------------------------------------------------------------------
        void (*attachSoundToObject)(const char *path, Object *object);          // Audio::attachSound (path, object, no hardpoint)
        void (*detachSoundsFromObject)(Object *object, float fadeOutTime);      // Audio::detachSound (object, fade out)

        // ---- the zone map's data feeds ---------------------------------------------------------------------------------------------------------------------------
        // TerrainObject::getConstInstance->getMapWidthInMeters: false when there is no terrain object (the zone then keeps its size 0).
        bool (*getTerrainMapWidthInMeters)(float &widthInMeters);
        // CreatureObject::hasCommand on the player (hyperspace points with a required command): false without a player.
        bool (*playerHasCommand)(const std::string &commandName);
        // the three static waypoint lists of ClientWaypointObject (active, regular, poi), flattened to what modifyWaypoints reads of each entry
        void (*getWaypointLists)(WaypointInfoList &activeList, WaypointInfoList &regularList, WaypointInfoList &poiList);
        // the second halves of the player's group mission critical object pairs (CreatureObject::getGroupMissionCriticalObjects)
        void (*getGroupMissionCriticalObjectIds)(std::vector<NetworkId> &ids);
    };

    Hooks &hooks();
    void resetHooks();
    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
}

#endif
