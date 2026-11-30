// SetupClientTerrain::install (the part that belongs to this package; the rest is logged UNIMPLEMENTED)
// SetupClientTerrain.h
//
#ifndef SWG_CLIENT_TERRAIN_SETUPCLIENTTERRAIN_H
#define SWG_CLIENT_TERRAIN_SETUPCLIENTTERRAIN_H

class ConfigFile;

class SetupClientTerrain
{
public:
    // `systemMemoryMegabytes`: the figure that the original reads from in ClientProceduralTerrainAppearance::install
    static void install(const ConfigFile &config, int systemMemoryMegabytes);
    static bool isInstalled();
};

#endif
