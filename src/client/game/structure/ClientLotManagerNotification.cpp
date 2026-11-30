// ClientLotManagerNotification.cpp -- see ClientLotManagerNotification.h.
#include "ClientLotManagerNotification.h"

#include "Object.h"
#include "SharedTangibleObjectTemplate.h"
#include "StructureFootprint.h"

#include <map>
#include <string>

namespace
{
    // keyed by the footprint FILE NAME, not by the template pointer: a template is freed when its last reference goes (ObjectTemplateList), and a later
    // template allocated at the same address must not inherit the footprint of the freed one.  The footprint depends only on the file, so templates that
    // name the same file share one (read only) footprint.
    typedef std::map<std::string, StructureFootprint *> FootprintMap;
    FootprintMap &footprints()
    {
        static FootprintMap s_footprints;
        return s_footprints;
    }
}

// the post load step of SharedTangibleObjectTemplate: a footprint is created when the file name is not empty
const StructureFootprint *StructureFootprints::get(const ObjectTemplate *objectTemplate)
{
    if (!objectTemplate)
        return 0;

    const SharedTangibleObjectTemplate *const tangibleTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(objectTemplate);
    if (!tangibleTemplate)
        return 0;
    const std::string &fileName = tangibleTemplate->getStructureFootprintFileName();
    if (fileName.empty())
        return 0;

    FootprintMap &map = footprints();
    FootprintMap::const_iterator i = map.find(fileName);
    if (i != map.end())
        return i->second;

    StructureFootprint *const footprint = new StructureFootprint;   // operator new 0x28
    footprint->load(fileName.c_str());
    map[fileName] = footprint;
    return footprint;
}

void StructureFootprints::clear()
{
    FootprintMap &map = footprints();
    for (FootprintMap::iterator i = map.begin(); i != map.end(); ++i)
        delete i->second;
    map.clear();
}

ClientLotManagerNotification &ClientLotManagerNotification::getInstance()
{
    static ClientLotManagerNotification s_instance;
    return s_instance;
}

ClientLotManagerNotification::ClientLotManagerNotification() : LotManagerNotification() {}

ClientLotManagerNotification::~ClientLotManagerNotification() {}

void ClientLotManagerNotification::addToWorld(Object &object) const
{
    if (const StructureFootprint *const footprint = StructureFootprints::get(object.getObjectTemplate()))
        LotManagerNotification::addToWorld(object, *footprint);
}
