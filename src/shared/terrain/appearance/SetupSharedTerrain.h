// SetupSharedTerrain::install
// SetupSharedTerrain.h -- the install of the sharedTerrain library (retires the src/client/game/core stand-in of the same name).
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_SETUPSHAREDTERRAIN_H
#define SWG_SHARED_TERRAIN_APPEARANCE_SETUPSHAREDTERRAIN_H

class ConfigFile;

class SetupSharedTerrain
{
public:
    static void install(const ConfigFile &config);
    static void remove();
    static bool isInstalled();
};

#endif
