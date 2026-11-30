// BuildingInteriorLayouts.cpp -- see BuildingInteriorLayouts.h.
#include "BuildingInteriorLayouts.h"

#include "ClientInteriorLayoutManager.h"
#include "ClientTemplateExternals.h"
#include "CreatureBuildingExternals.h"
#include "InteriorLayoutReaderWriter.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "SharedBuildingObjectTemplate.h"
#include "TangibleObject.h"

#include <map>
#include <memory>
#include <string>

namespace
{
    struct Entry
    {
        std::string templateName;
        std::string fileName;
        std::unique_ptr<InteriorLayoutReaderWriter> reader;
    };

    std::map<const ObjectTemplate *, Entry> &entries()
    {
        static std::map<const ObjectTemplate *, Entry> *s_entries = new std::map<const ObjectTemplate *, Entry>;   // never destroyed: the readers hold crc strings
        return *s_entries;
    }
}

// The cached reader of a building template: an empty reader, loaded when the interior layout file name is not empty.
const InteriorLayoutReaderWriter *BuildingInteriorLayouts::get(const ObjectTemplate *objectTemplate)
{
    const SharedBuildingObjectTemplate *const buildingTemplate = dynamic_cast<const SharedBuildingObjectTemplate *>(objectTemplate);
    if (!buildingTemplate)
        return nullptr;
    const std::string &fileName = buildingTemplate->getInteriorLayoutFileName();
    const std::string templateName = objectTemplate->getName();
    Entry &entry = entries()[objectTemplate];
    if (!entry.reader || entry.fileName != fileName || entry.templateName != templateName)
    {
        entry.templateName = templateName;
        entry.fileName = fileName;
        entry.reader.reset(new InteriorLayoutReaderWriter);
        if (!fileName.empty())
            entry.reader->load(fileName.c_str());
    }
    return entry.reader.get();
}

const void *BuildingInteriorLayouts::getInteriorLayout(const Object &building) { return get(building.getObjectTemplate()); }

// the template's reader is handed to ClientInteriorLayoutManager::applyInteriorLayout
void BuildingInteriorLayouts::addInteriorLayout(Object &building)
{
    TangibleObject *const tangible = dynamic_cast<TangibleObject *>(&building);
    ClientInteriorLayoutManager::applyInteriorLayout(tangible, get(building.getObjectTemplate()));
}

namespace
{
    // ClientBuildingObjectTemplate::applyInteriorLayout / ClientShipObjectTemplate::applyInteriorLayout with the template's own reader
    void applyInteriorLayoutOfTemplate(Object &object, const InteriorLayoutReaderWriter *layout)
    {
        ClientInteriorLayoutManager::applyInteriorLayout(dynamic_cast<TangibleObject *>(&object), layout);
    }
}

void BuildingInteriorLayouts::install()
{
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    hooks.buildingGetInteriorLayout = &BuildingInteriorLayouts::getInteriorLayout;
    hooks.buildingAddInteriorLayout = &BuildingInteriorLayouts::addInteriorLayout;
    // the template route (ClientBuildingObjectTemplate::bindBuildingHooks installs addInteriorLayoutOfTemplate, which ends in this seam) no longer logs UNIMPLEMENTED
    ClientTemplateExternals::hooks().applyInteriorLayout = &applyInteriorLayoutOfTemplate;
}

void BuildingInteriorLayouts::clear() { entries().clear(); }
int BuildingInteriorLayouts::getNumberOfCachedLayouts() { return static_cast<int>(entries().size()); }
