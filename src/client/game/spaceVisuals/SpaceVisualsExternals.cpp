// SpaceVisualsExternals.cpp -- default (conservative, logging) implementations of the seams declared in SpaceVisualsExternals.h.
#include "SpaceVisualsExternals.h"

#include "ClientObjectExternals.h"

namespace
{
    using SpaceVisualsExternals::unimplemented;

    SpaceVisualsExternals::SpaceTerrain d_querySpaceTerrain()
    {
        unimplemented("TerrainObject::getInstance + dynamic_cast<ClientSpaceTerrainAppearance *>: no space terrain, nebulas are not populated");
        SpaceVisualsExternals::SpaceTerrain none = { false, false };
        return none;
    }
    const std::vector<const Light *> *d_getSpaceEnvironmentParallelLights()
    {
        unimplemented("ClientSpaceTerrainAppearance::getSpaceEnvironment->getParallelLights: the nebula quads are not shaded by the main light");
        return nullptr;
    }
    void d_addSpaceEnvironmentObject(Object *) { unimplemented("SpaceEnvironment::addEnvironmentObject: the far nebula object is not rendered"); }
    float d_getGlobalNebulaDensity() { return 1.0f; }
    float d_getGlobalNebulaRange() { return 16384.0f; }
    float d_getElapsedTime() { unimplemented("Game::getElapsedTime"); return 0.0f; }
    void d_attachSoundToObject(const char *, Object *) { unimplemented("Audio::attachSound on an Object (ObjectAudio adapter)"); }
    void d_detachSoundsFromObject(Object *, float) { unimplemented("Audio::detachSound on an Object (ObjectAudio adapter)"); }

    bool d_getTerrainMapWidthInMeters(float &)
    {
        unimplemented("TerrainObject::getConstInstance->getMapWidthInMeters: the zone map has size 0");
        return false;
    }
    bool d_playerHasCommand(const std::string &)
    {
        unimplemented("CreatureObject::hasCommand on the player (hyperspace points with a required command are not shown)");
        return false;
    }
    void d_getWaypointLists(SpaceVisualsExternals::WaypointInfoList &, SpaceVisualsExternals::WaypointInfoList &, SpaceVisualsExternals::WaypointInfoList &)
    {
        unimplemented("ClientWaypointObject static waypoint lists: the zone map shows no waypoints");
    }
    void d_getGroupMissionCriticalObjectIds(std::vector<NetworkId> &)
    {
        unimplemented("CreatureObject::getGroupMissionCriticalObjects: the zone map shows no mission critical objects");
    }

    SpaceVisualsExternals::Hooks s_hooks;
    bool s_hooksInitialised = false;

    void install()
    {
        SpaceVisualsExternals::Hooks &h = s_hooks;
        h.querySpaceTerrain = &d_querySpaceTerrain;
        h.getSpaceEnvironmentParallelLights = &d_getSpaceEnvironmentParallelLights;
        h.addSpaceEnvironmentObject = &d_addSpaceEnvironmentObject;
        h.getGlobalNebulaDensity = &d_getGlobalNebulaDensity;
        h.getGlobalNebulaRange = &d_getGlobalNebulaRange;
        h.getElapsedTime = &d_getElapsedTime;
        h.attachSoundToObject = &d_attachSoundToObject;
        h.detachSoundsFromObject = &d_detachSoundsFromObject;
        h.getTerrainMapWidthInMeters = &d_getTerrainMapWidthInMeters;
        h.playerHasCommand = &d_playerHasCommand;
        h.getWaypointLists = &d_getWaypointLists;
        h.getGroupMissionCriticalObjectIds = &d_getGroupMissionCriticalObjectIds;
        s_hooksInitialised = true;
    }
}

SpaceVisualsExternals::Hooks &SpaceVisualsExternals::hooks()
{
    if (!s_hooksInitialised)
        install();
    return s_hooks;
}

void SpaceVisualsExternals::resetHooks()
{
    install();
}

void SpaceVisualsExternals::unimplemented(const char *what)
{
    ClientObjectExternals::unimplemented(what);
}
