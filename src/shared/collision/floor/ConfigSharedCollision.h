// ConfigSharedCollision.h -- the [SharedCollision] configuration values the floor code reads.
#ifndef SWG_SHARED_COLLISION_FLOOR_CONFIGSHAREDCOLLISION_H
#define SWG_SHARED_COLLISION_FLOOR_CONFIGSHAREDCOLLISION_H

class ConfigFile;

class ConfigSharedCollision
{
public:
    static void install(const ConfigFile &config);   // the float keys; the DebugFlags registrations are not reproduced

    static float getWallEpsilon() { return ms_wallEpsilon; }
    static float getAreaEpsilon() { return ms_areaEpsilon; }
    static float getHopHeight() { return ms_hopHeight; }
    static float getTerrainLOSMinDistance() { return ms_terrainLosMinDistance; }
    static float getTerrainLOSMaxDistance() { return ms_terrainLosMaxDistance; }
    static bool getBuildBoxTrees() { return ms_buildBoxTrees; }
    static bool getShoveEnabled() { return ms_shoveEnabled; }
    static void setShoveEnabled(bool enabled) { ms_shoveEnabled = enabled; }
    static bool getEnableMountRadii() { return ms_enableMountRadii; }
    static void setEnableMountRadii(bool enabled) { ms_enableMountRadii = enabled; }
    static void setBuildBoxTrees(bool build) { ms_buildBoxTrees = build; }

private:
    static float ms_wallEpsilon;
    static float ms_areaEpsilon;
    static float ms_hopHeight;
    static float ms_terrainLosMinDistance;
    static float ms_terrainLosMaxDistance;
    static bool ms_buildBoxTrees;
    static bool ms_shoveEnabled;
    static bool ms_enableMountRadii;
};

#endif
