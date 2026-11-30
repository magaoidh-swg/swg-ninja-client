// see ServerTerrainAppearanceTemplate.h
#include "ServerTerrainAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "ExitChain.h"
#include "Iff.h"
#include "Report.h"
#include "SpaceTerrainAppearance.h"
#include "Tag.h"

typedef ServerProceduralTerrainAppearanceTemplate SPTAT;

void SPTAT::install()
{
    AppearanceTemplateList::assignBinding(TAG_STR("MPTA"), &SPTAT::create);
    AppearanceTemplateList::assignBinding(TAG_STR("PTAT"), &SPTAT::create);
    ExitChain::add(&SPTAT::remove, "ServerProceduralTerrainAppearanceTemplate::remove", 0, false);
}

void SPTAT::remove() {}

AppearanceTemplate *SPTAT::create(const char *fileName, Iff *iff) { return new SPTAT(fileName, iff->getData()); }

SPTAT::ServerProceduralTerrainAppearanceTemplate(const char *name, const std::vector<uint8_t> &fileImage) : ProceduralTerrainAppearanceTemplate(name, fileImage) {}

SPTAT::~ServerProceduralTerrainAppearanceTemplate() {}

Appearance *SPTAT::createAppearance() const
{
    Report::setFlags(3);
    Report::printf("UNIMPLEMENTED ServerProceduralTerrainAppearanceTemplate::createAppearance: the server's ServerProceduralTerrainAppearance is not reconstructed\n");
    return nullptr;
}

typedef ServerSpaceTerrainAppearanceTemplate SSTAT;

void SSTAT::install()
{
    AppearanceTemplateList::assignBinding(SpaceTerrainAppearanceTemplate::cms_spaceTerrainAppearanceTemplateTag, &SSTAT::create);
    ExitChain::add(&SSTAT::remove, "ServerSpaceTerrainAppearanceTemplate::remove", 0, false);
}

// AppearanceTemplateList::removeBinding('STAT')
void SSTAT::remove() { AppearanceTemplateList::removeBinding(SpaceTerrainAppearanceTemplate::cms_spaceTerrainAppearanceTemplateTag); }

AppearanceTemplate *SSTAT::create(const char *fileName, Iff *iff) { return new SSTAT(fileName, iff); }

// the space template base (it loads the file), then the vtable
SSTAT::ServerSpaceTerrainAppearanceTemplate(const char *name, Iff *iff) : SpaceTerrainAppearanceTemplate(name, iff) {}

SSTAT::~ServerSpaceTerrainAppearanceTemplate() {}

Appearance *SSTAT::createAppearance() const { return new ServerSpaceTerrainAppearance(this); }
