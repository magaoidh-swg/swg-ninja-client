// ServerProceduralTerrainAppearanceTemplate (RTTI vtable, 0xa4 bytes; its server appearance is not part of a client) and
// ServerSpaceTerrainAppearanceTemplate (vtable, 0x8c bytes; reconstructed with the space template base and ServerSpaceTerrainAppearance)
// ServerTerrainAppearanceTemplate.h
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_SERVERTERRAINAPPEARANCETEMPLATE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_SERVERTERRAINAPPEARANCETEMPLATE_H

#include "ProceduralTerrainAppearanceTemplate.h"
#include "SpaceTerrainAppearanceTemplate.h"

class Iff;

class ServerProceduralTerrainAppearanceTemplate : public ProceduralTerrainAppearanceTemplate
{
public:
    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    ServerProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage);
    virtual ~ServerProceduralTerrainAppearanceTemplate();

    virtual Appearance *createAppearance() const;                                   // slot 1 (UNIMPLEMENTED: the server appearance)
};

class ServerSpaceTerrainAppearanceTemplate : public SpaceTerrainAppearanceTemplate
{
public:
    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    ServerSpaceTerrainAppearanceTemplate(const char *name, Iff *iff);
    virtual ~ServerSpaceTerrainAppearanceTemplate();

    virtual Appearance *createAppearance() const;
};

#if defined(_M_IX86)
static_assert(sizeof(ServerSpaceTerrainAppearanceTemplate) == 0x8c, "ServerSpaceTerrainAppearanceTemplate is 0x8c bytes (operator new)");
#endif

#endif
