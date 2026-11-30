// SpaceTerrainAppearance (RTTI vtable, sizeof 0x58) and ServerSpaceTerrainAppearance (vtable, sizeof 0x58)
// SpaceTerrainAppearance.h
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_SPACETERRAINAPPEARANCE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_SPACETERRAINAPPEARANCE_H

#include "TerrainAppearance.h"

class SpaceTerrainAppearanceTemplate;

class SpaceTerrainAppearance : public TerrainAppearance
{
public:
    static const float cms_mapWidthInMeters;

    explicit SpaceTerrainAppearance(const SpaceTerrainAppearanceTemplate *spaceTerrainAppearanceTemplate);
    virtual ~SpaceTerrainAppearance();

    virtual float getMapWidthInMeters() const;

    const SpaceTerrainAppearanceTemplate *getSpaceTerrainAppearanceTemplate() const;

private:
    SpaceTerrainAppearance(const SpaceTerrainAppearance &);
    SpaceTerrainAppearance &operator=(const SpaceTerrainAppearance &);
};

// the server's appearance of a space zone (ServerSpaceTerrainAppearanceTemplate::createAppearance); a client only creates it when the client binding of
// 'STAT' (ClientSpaceTerrainAppearanceTemplate, SetupClientTerrain) is not installed
class ServerSpaceTerrainAppearance : public SpaceTerrainAppearance
{
public:
    explicit ServerSpaceTerrainAppearance(const SpaceTerrainAppearanceTemplate *spaceTerrainAppearanceTemplate);
    virtual ~ServerSpaceTerrainAppearance();

private:
    ServerSpaceTerrainAppearance(const ServerSpaceTerrainAppearance &);
    ServerSpaceTerrainAppearance &operator=(const ServerSpaceTerrainAppearance &);
};

#if defined(_M_IX86)
static_assert(sizeof(SpaceTerrainAppearance) == 0x58, "SpaceTerrainAppearance is TerrainAppearance (0x58) with no members of its own");
static_assert(sizeof(ServerSpaceTerrainAppearance) == 0x58, "ServerSpaceTerrainAppearance is 0x58 bytes (operator new)");
#endif

#endif
