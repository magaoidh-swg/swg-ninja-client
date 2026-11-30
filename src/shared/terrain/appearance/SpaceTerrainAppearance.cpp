// see SpaceTerrainAppearance.h
#include "SpaceTerrainAppearance.h"

#include "SpaceTerrainAppearanceTemplate.h"

const float SpaceTerrainAppearance::cms_mapWidthInMeters = 16384.0f;

SpaceTerrainAppearance::SpaceTerrainAppearance(const SpaceTerrainAppearanceTemplate *spaceTerrainAppearanceTemplate)
    : TerrainAppearance(spaceTerrainAppearanceTemplate)
{
}

// ~TerrainAppearance
SpaceTerrainAppearance::~SpaceTerrainAppearance() {}

float SpaceTerrainAppearance::getMapWidthInMeters() const { return cms_mapWidthInMeters; }

const SpaceTerrainAppearanceTemplate *SpaceTerrainAppearance::getSpaceTerrainAppearanceTemplate() const
{
    return static_cast<const SpaceTerrainAppearanceTemplate *>(getAppearanceTemplate());     // Appearance +4
}

ServerSpaceTerrainAppearance::ServerSpaceTerrainAppearance(const SpaceTerrainAppearanceTemplate *spaceTerrainAppearanceTemplate)
    : SpaceTerrainAppearance(spaceTerrainAppearanceTemplate)
{
}

ServerSpaceTerrainAppearance::~ServerSpaceTerrainAppearance() {}
