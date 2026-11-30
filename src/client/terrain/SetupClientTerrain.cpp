// SetupClientTerrain::install
#include "SetupClientTerrain.h"

#include "CelestialObject.h"
#include "ClientSpaceTerrainAppearance.h"
#include "ClientDynamicRadialFloraManager.h"
#include "ClientGlobalWaterManager2.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ClientRadialFloraManager.h"
#include "ClientStaticRadialFloraManager.h"
#include "ClientTerrainAppearanceTemplate.h"
#include "ConfigClientTerrain.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "PlanetAppearanceTemplate.h"
#include "ProceduralTerrainAppearance.h"
#include "ShaderPrimitiveSorter.h"
#include "SkyBoxAppearance.h"
#include "StarAppearance.h"
#include "Tag.h"
#include "TerrainEnvironmentConfig.h"
#include "TerrainObject.h"

namespace
{
    bool  s_installed;

    // the callback the sorter asks whether a primitive lies below the (transparent) water
    bool isBelowWater(const Vector &position_w)
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain && terrain->isBelowWater(position_w);
    }

    void removeSetup()
    {
        s_installed = false;
        ShaderPrimitiveSorter::setBelowTransparentWaterFunctionAndPhases(nullptr, 0, 0, 0);
    }
}

void SetupClientTerrain::install(const ConfigFile &config, int systemMemoryMegabytes)
{
    s_installed = true;
    ConfigClientTerrain::install(config);
    TerrainEnvironmentConfig::install(&config);                                                 // a second copy of the same values (GroundEnvironment reads it)
    ProceduralTerrainAppearance::setMaximumNumberOfChunksAllowed(ConfigClientTerrain::getMaximumNumberOfChunksAllowed());
    ClientProceduralTerrainAppearanceTemplate::install();
    ClientProceduralTerrainAppearance::install(systemMemoryMegabytes);
    ClientProceduralTerrainAppearance::configureSafeTeardown(&config);                          // improvement, no counterpart in the original: [ClientImprovements] safeTeardown
    ClientRadialFloraManager::install();
    ClientStaticRadialFloraManager::install();
    ClientDynamicRadialFloraManager::install();
    ClientGlobalWaterManager2::install();
    ClientSpaceTerrainAppearanceTemplate::install();                                            // the 'STAT' binding of the space zones
    CelestialObject::install();
    // two more install functions of the original are empty and have no counterpart here
    PlanetAppearanceTemplate::install();
    StarAppearance::install();
    SkyBoxAppearance::install();
    LocalMachineOptionManager::registerOption(ConfigClientTerrain::getWaterDetailLevelStorage(), "ClientTerrain", "waterDetailLevel");
    ShaderPrimitiveSorter::setBelowTransparentWaterFunctionAndPhases(&isBelowWater, ShaderPrimitiveSorter::getPhase(TAG_STR("ALPH")),
                                                                     ShaderPrimitiveSorter::getPhase(TAG_STR("WBLW")), ShaderPrimitiveSorter::getPhase(TAG_STR("WABV")));
    ExitChain::add(&removeSetup, "SetupClientTerrain", 0, false);
}

bool SetupClientTerrain::isInstalled() { return s_installed; }
