// ClientShipObjectTemplate.cpp -- see ClientShipObjectTemplate.h.
#include "ClientShipObjectTemplate.h"

#include "ClientInteriorPreloadManager.h"
#include "ClientObjectFactory.h"
#include "ClientTemplateExternals.h"
#include "InteriorLayoutReaderWriter.h"
#include "ObjectTemplateList.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;
}

ClientShipObjectTemplate::ClientShipObjectTemplate(const std::string &filename)
    : SharedShipObjectTemplate(filename), m_interiorLayoutReader(nullptr), m_preloadManager(nullptr)
{
}

ClientShipObjectTemplate::~ClientShipObjectTemplate()
{
    delete m_interiorLayoutReader;       // operator delete when non-NULL
    delete m_preloadManager;             // operator delete when non-NULL
}

bool ClientShipObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientShipObjectTemplate::create(const std::string &filename)
{
    return new ClientShipObjectTemplate(filename);
}

void ClientShipObjectTemplate::install()
{
    s_allowDefaultTemplateParams = true;
    SharedShipObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedShipObjectTemplate::tag, create);
}

Object *ClientShipObjectTemplate::createObject() const
{
    return ClientObjectFactory::create(ClientObjectFactory::K_Ship, this);   // the object class belongs to another library: operator new(0xdb8) + ctor
}

void ClientShipObjectTemplate::preloadAssets() const
{
    SharedShipObjectTemplate::preloadAssets();
    if (!m_preloadManager)
        m_preloadManager = new ClientInteriorPreloadManager(m_interiorLayoutReader);
}

void ClientShipObjectTemplate::garbageCollect() const
{
    SharedShipObjectTemplate::garbageCollect();
    if (m_preloadManager)
    {
        delete m_preloadManager;                                                           // operator delete
        m_preloadManager = nullptr;
    }
}

const InteriorLayoutReaderWriter *ClientShipObjectTemplate::getInteriorLayout() const
{
    return m_interiorLayoutReader;
}

void ClientShipObjectTemplate::applyInteriorLayout(Object &shipObject) const
{
    // the call of the interior layout file name getter in the original has no effect on the outcome
    ClientTemplateExternals::hooks().applyInteriorLayout(shipObject, m_interiorLayoutReader);   // ClientInteriorLayoutManager::applyInteriorLayout
}

void ClientShipObjectTemplate::postLoad()
{
    SharedShipObjectTemplate::postLoad();

    const char *const fileName = getInteriorLayoutFileName().c_str();
    if (fileName && *fileName)
    {
        m_interiorLayoutReader = new InteriorLayoutReaderWriter;                           // operator new(0x18)
        m_interiorLayoutReader->load(fileName);                                            // the result is not examined
    }
}
