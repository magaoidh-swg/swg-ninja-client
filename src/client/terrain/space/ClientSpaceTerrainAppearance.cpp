// see ClientSpaceTerrainAppearance.h
#include "ClientSpaceTerrainAppearance.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "SpaceEnvironment.h"

typedef ClientSpaceTerrainAppearanceTemplate CSTAT;

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ClientSpaceTerrainAppearanceTemplate

void CSTAT::install()
{
    AppearanceTemplateList::assignBinding(cms_spaceTerrainAppearanceTemplateTag, &CSTAT::create);
    ExitChain::add(&CSTAT::remove, "ClientSpaceTerrainAppearanceTemplate::remove", 0, false);
}

// AppearanceTemplateList::removeBinding('STAT')
void CSTAT::remove() { AppearanceTemplateList::removeBinding(cms_spaceTerrainAppearanceTemplateTag); }

AppearanceTemplate *CSTAT::create(const char *fileName, Iff *iff) { return new CSTAT(fileName, iff); }

// the space template base loads the file, then the vtable
CSTAT::ClientSpaceTerrainAppearanceTemplate(const char *name, Iff *iff) : SpaceTerrainAppearanceTemplate(name, iff) {}

CSTAT::~ClientSpaceTerrainAppearanceTemplate() {}

Appearance *CSTAT::createAppearance() const { return new ClientSpaceTerrainAppearance(this); }

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ClientSpaceTerrainAppearance

ClientSpaceTerrainAppearance::ClientSpaceTerrainAppearance(const ClientSpaceTerrainAppearanceTemplate *clientSpaceTerrainAppearanceTemplate)
    : SpaceTerrainAppearance(clientSpaceTerrainAppearanceTemplate),
      m_spaceEnvironment(nullptr),                                          // +0x58 := 0
      m_dpvsObject(nullptr)                                                 // +0x5c := 0
{
    m_spaceEnvironment = new SpaceEnvironment(*this);                       // operator new(0x18)
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

ClientSpaceTerrainAppearance::~ClientSpaceTerrainAppearance()
{
    delete m_spaceEnvironment;                                              // operator delete
    m_spaceEnvironment = nullptr;
    ClientObjectDpvs::release(m_dpvsObject);                                // DPVS::ReferenceCount::release
    m_dpvsObject = nullptr;
}

float ClientSpaceTerrainAppearance::alter(float elapsedTime)
{
    (void)SpaceTerrainAppearance::alter(elapsedTime);                       // the result is discarded (fstp st(0))
    m_spaceEnvironment->alter(elapsedTime);
    return 0.0f;                                                            // AlterResult::cms_alterNextFrame
}

void ClientSpaceTerrainAppearance::render() const { m_spaceEnvironment->render(); }

DPVS::Object *ClientSpaceTerrainAppearance::getDpvsObject() const { return m_dpvsObject; }

swg::terrain::PackedRgb ClientSpaceTerrainAppearance::getClearColor() const { return m_spaceEnvironment->getClearColor(); }

const SpaceEnvironment &ClientSpaceTerrainAppearance::getSpaceEnvironment() const { return *m_spaceEnvironment; }
SpaceEnvironment &ClientSpaceTerrainAppearance::getSpaceEnvironment() { return *m_spaceEnvironment; }
