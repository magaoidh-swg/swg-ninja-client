// ClientBuildingObjectTemplate.cpp -- see ClientBuildingObjectTemplate.h.
#include "ClientBuildingObjectTemplate.h"

#include "ClientInteriorPreloadManager.h"
#include "ClientObjectFactory.h"
#include "ClientTemplateExternals.h"
#include "CreatureBuildingExternals.h"
#include "InteriorLayoutReaderWriter.h"
#include "Object.h"
#include "ObjectTemplateList.h"

namespace
{
    bool s_allowDefaultTemplateParams = false;

    // CreatureBuildingExternals::buildingAddInteriorLayout: BuildingObject::addToWorld calls it with the building
    void addInteriorLayoutOfTemplate(Object &building)
    {
        const ClientBuildingObjectTemplate *const buildingTemplate = dynamic_cast<const ClientBuildingObjectTemplate *>(building.getObjectTemplate());
        if (buildingTemplate)
            buildingTemplate->applyInteriorLayout(building);
    }
}

ClientBuildingObjectTemplate::ClientBuildingObjectTemplate(const std::string &filename)
    : SharedBuildingObjectTemplate(filename), m_interiorLayoutReader(new InteriorLayoutReaderWriter), m_preloadManager(nullptr)
{
}

ClientBuildingObjectTemplate::~ClientBuildingObjectTemplate()
{
    delete m_interiorLayoutReader;
    if (m_preloadManager)
    {
        delete m_preloadManager;
        m_preloadManager = nullptr;
    }
}

bool ClientBuildingObjectTemplate::getAllowDefaultTemplateParams()
{
    return s_allowDefaultTemplateParams;
}

ObjectTemplate *ClientBuildingObjectTemplate::create(const std::string &filename)
{
    return new ClientBuildingObjectTemplate(filename);
}

void ClientBuildingObjectTemplate::install(bool allowDefaultTemplateParams)
{
    s_allowDefaultTemplateParams = allowDefaultTemplateParams;
    SharedBuildingObjectTemplate::install();
    ObjectTemplateList::assignBinding(SharedBuildingObjectTemplate::tag, create);
    bindBuildingHooks();
}

void ClientBuildingObjectTemplate::bindBuildingHooks()
{
    CreatureBuildingExternals::hooks().buildingAddInteriorLayout = &addInteriorLayoutOfTemplate;
}

// operator new(0x3c8) + BuildingObject::BuildingObject; when the template names a structure footprint the object gets the footprint notification
// (ClientStructureFootprintObjectNotification::getInstance) and, when the outline is requested, a ClientStructureFootprintObject child
Object *ClientBuildingObjectTemplate::createObject() const
{
    Object *const object = ClientObjectFactory::create(ClientObjectFactory::K_Building, this);
    if (object)
        ClientObjectFactory::applyStructureFootprint(*object, *this);
    return object;
}

void ClientBuildingObjectTemplate::preloadAssets() const
{
    SharedBuildingObjectTemplate::preloadAssets();
    if (!m_preloadManager)
        m_preloadManager = new ClientInteriorPreloadManager(m_interiorLayoutReader);
}

void ClientBuildingObjectTemplate::garbageCollect() const
{
    SharedBuildingObjectTemplate::garbageCollect();
    if (m_preloadManager)
    {
        delete m_preloadManager;                                                                // operator delete
        m_preloadManager = nullptr;
    }
}

const InteriorLayoutReaderWriter *ClientBuildingObjectTemplate::getInteriorLayout() const
{
    return m_interiorLayoutReader;
}

void ClientBuildingObjectTemplate::applyInteriorLayout(Object &buildingObject) const
{
    // the call of the interior layout file name getter in the original has no effect on the outcome
    ClientTemplateExternals::hooks().applyInteriorLayout(buildingObject, m_interiorLayoutReader);   // ClientInteriorLayoutManager::applyInteriorLayout
}

void ClientBuildingObjectTemplate::postLoad()
{
    SharedBuildingObjectTemplate::postLoad();

    const char *const fileName = getInteriorLayoutFileName().c_str();
    if (fileName && *fileName)
        m_interiorLayoutReader->load(fileName);                                                 // the result is not examined
}
