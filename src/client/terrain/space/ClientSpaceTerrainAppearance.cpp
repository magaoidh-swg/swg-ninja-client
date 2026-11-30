// see ClientSpaceTerrainAppearance.h
#include "ClientSpaceTerrainAppearance.h"

#include "AppearanceTemplateList.h"
#include "ClientObjectServices.h"
#include "ExitChain.h"
#include "SpaceEnvironment.h"

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ClientSpaceTerrainAppearanceTemplate

void ClientSpaceTerrainAppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(cms_spaceTerrainAppearanceTemplateTag, &ClientSpaceTerrainAppearanceTemplate::create);
    ExitChain::add(&ClientSpaceTerrainAppearanceTemplate::remove, "ClientSpaceTerrainAppearanceTemplate::remove", 0, false);
}

// AppearanceTemplateList::removeBinding('STAT')
void ClientSpaceTerrainAppearanceTemplate::remove() { AppearanceTemplateList::removeBinding(cms_spaceTerrainAppearanceTemplateTag); }

AppearanceTemplate *ClientSpaceTerrainAppearanceTemplate::create(const char *fileName, Iff *iff) { return new ClientSpaceTerrainAppearanceTemplate(fileName, iff); }

// the space template base loads the file, then the vtable
ClientSpaceTerrainAppearanceTemplate::ClientSpaceTerrainAppearanceTemplate(const char *name, Iff *iff) : SpaceTerrainAppearanceTemplate(name, iff) {}

ClientSpaceTerrainAppearanceTemplate::~ClientSpaceTerrainAppearanceTemplate() {}

Appearance *ClientSpaceTerrainAppearanceTemplate::createAppearance() const { return new ClientSpaceTerrainAppearance(this); }

// ---------------------------------------------------------------------------------------------------------------------------------------------
// ClientSpaceTerrainAppearance

ClientSpaceTerrainAppearance::ClientSpaceTerrainAppearance(const ClientSpaceTerrainAppearanceTemplate *clientSpaceTerrainAppearanceTemplate)
    : SpaceTerrainAppearance(clientSpaceTerrainAppearanceTemplate),
      m_spaceEnvironment(nullptr),
      m_dpvsObject(nullptr)
{
    m_spaceEnvironment = new SpaceEnvironment(*this);                       // 0x18 bytes in the original
    m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);
}

ClientSpaceTerrainAppearance::~ClientSpaceTerrainAppearance()
{
    delete m_spaceEnvironment;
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
