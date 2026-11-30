// see SetupSharedTerrain.h
#include "SetupSharedTerrain.h"

#include "ConfigSharedTerrain.h"
#include "ExitChain.h"
#include "ProceduralTerrainAppearance.h"
#include "ServerTerrainAppearanceTemplate.h"
#include "TerrainObject.h"

namespace
{
    bool s_installed = false;
}

void SetupSharedTerrain::install(const ConfigFile &config)
{
    s_installed = true;
    ConfigSharedTerrain::install(config);
    TerrainObject::install();
    ProceduralTerrainAppearance::install();
    ServerProceduralTerrainAppearanceTemplate::install();
    ServerSpaceTerrainAppearanceTemplate::install();
    ExitChain::add(&SetupSharedTerrain::remove, "SetupSharedTerrain", 0, false);
}

void SetupSharedTerrain::remove() { s_installed = false; }

bool SetupSharedTerrain::isInstalled() { return s_installed; }
