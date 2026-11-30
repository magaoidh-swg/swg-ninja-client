// ClientSpaceTerrainAppearance (RTTI vtable, sizeof 0x60) and ClientSpaceTerrainAppearanceTemplate
// ClientSpaceTerrainAppearance.h -- the terrain appearance of a space zone ("terrain/space_*.trn", FORM STAT): no ground, the SpaceEnvironment draws the sky.
//
#ifndef SWG_CLIENT_TERRAIN_SPACE_CLIENTSPACETERRAINAPPEARANCE_H
#define SWG_CLIENT_TERRAIN_SPACE_CLIENTSPACETERRAINAPPEARANCE_H

#include "SpaceTerrainAppearance.h"
#include "SpaceTerrainAppearanceTemplate.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class SpaceEnvironment;
namespace DPVS { class Object; }

class ClientSpaceTerrainAppearanceTemplate : public SpaceTerrainAppearanceTemplate
{
public:
    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    ClientSpaceTerrainAppearanceTemplate(const char *name, Iff *iff);
    virtual ~ClientSpaceTerrainAppearanceTemplate();

    virtual Appearance *createAppearance() const;

private:
    ClientSpaceTerrainAppearanceTemplate(const ClientSpaceTerrainAppearanceTemplate &);
    ClientSpaceTerrainAppearanceTemplate &operator=(const ClientSpaceTerrainAppearanceTemplate &);
};

class ClientSpaceTerrainAppearance : public SpaceTerrainAppearance
{
public:
    explicit ClientSpaceTerrainAppearance(const ClientSpaceTerrainAppearanceTemplate *clientSpaceTerrainAppearanceTemplate);
    virtual ~ClientSpaceTerrainAppearance();

    virtual float alter(float elapsedTime);
    virtual void render() const;
    virtual DPVS::Object *getDpvsObject() const;
    virtual swg::terrain::PackedRgb getClearColor() const;

    const SpaceEnvironment &getSpaceEnvironment() const;
    SpaceEnvironment &getSpaceEnvironment();

private:
    ClientSpaceTerrainAppearance(const ClientSpaceTerrainAppearance &);
    ClientSpaceTerrainAppearance &operator=(const ClientSpaceTerrainAppearance &);

    SpaceEnvironment *m_spaceEnvironment;                                   // +0x58
    DPVS::Object *m_dpvsObject;                                             // +0x5c
};

SWG_ORIGINAL_LAYOUT(sizeof(ClientSpaceTerrainAppearanceTemplate) == 0x8c, "ClientSpaceTerrainAppearanceTemplate is 0x8c bytes (operator new)");
SWG_ORIGINAL_LAYOUT(sizeof(ClientSpaceTerrainAppearance) == 0x60, "ClientSpaceTerrainAppearance is 0x60 bytes (operator new)");

#endif
