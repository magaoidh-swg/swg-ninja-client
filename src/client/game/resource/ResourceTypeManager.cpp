// ResourceTypeManager.cpp -- see ResourceTypeManager.h.
#include "ResourceTypeManager.h"

#include "ClientStringIds.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "ObjectAttributeManager.h"
#include "ResourceClassObject.h"
#include "ResourceIconManager.h"
#include "Universe.h"
#include "UnicodeUtils.h"

#include <map>

namespace
{
    // the node value of the map (0x38 byte nodes: key + { id, displayName, parent })
    struct TypeInfo
    {
        NetworkId id;                    // +0x18
        Unicode::String displayName;     // +0x20
        std::string parent;              // +0x2c
    };

    typedef std::map<NetworkId, TypeInfo> IdTypeMap;
    IdTypeMap &typeMap()
    {
        static IdTypeMap s_idTypeMap;
        return s_idTypeMap;
    }

    const Unicode::String s_emptyString;
}

// the original erases the tree node by node (the node destructor frees both strings) and resets the header
void ResourceTypeManager::clear()
{
    typeMap().clear();
}

// the entries are visited in NetworkId order (begin .. end); the comparison is the string equality of the display names
const NetworkId &ResourceTypeManager::findTypeByName(const Unicode::String &name)
{
    const IdTypeMap &m = typeMap();
    for (IdTypeMap::const_iterator it = m.begin(); it != m.end(); ++it)
        if (it->second.displayName == name)
            return it->first;
    return NetworkId::cms_invalid;
}

void ResourceTypeManager::setTypeInfo(const NetworkId &id, const Unicode::String &displayName, const std::string &parent)
{
    if (!id.isValid())
        return;
    if (displayName.empty())
        return;
    if (parent.empty())
        return;

    TypeInfo &info = typeMap()[id];     // the original inserts a default TypeInfo when the key is missing
    info.id = id;                       // node +0x18 / +0x1c
    info.displayName = displayName;     // +0x20
    info.parent = parent;               // +0x2c
    ObjectAttributeManager::requestUpdate(id);
}

bool ResourceTypeManager::findTypeParent(const NetworkId &id, std::string &parent)
{
    const IdTypeMap::const_iterator it = typeMap().find(id);
    if (it == typeMap().end())
        return false;
    parent = it->second.parent;
    return true;
}

ResourceClassObject *ResourceTypeManager::findTypeParent(const NetworkId &id)
{
    std::string parentName;
    if (!findTypeParent(id, parentName))
        return nullptr;
    return Universe::getInstance().getResourceClassByName(parentName);
}

bool ResourceTypeManager::findTypeParentDisplayName(const NetworkId &id, Unicode::String &name)
{
    const ResourceClassObject *const rc = findTypeParent(id);
    if (!rc)
        return false;
    name = Unicode::narrowToWide(rc->getFriendlyName());   // on the std::string at +0x14
    return true;
}

bool ResourceTypeManager::findTypeDisplayName(const NetworkId &id, Unicode::String &name)
{
    const IdTypeMap::const_iterator it = typeMap().find(id);
    if (it == typeMap().end())
        return false;
    name = it->second.displayName;
    return true;
}

bool ResourceTypeManager::createTypeDisplayLabel(const NetworkId &id, Unicode::String &label)
{
    const IdTypeMap::const_iterator it = typeMap().find(id);
    if (it == typeMap().end())
        return false;

    const ResourceClassObject *const parentClass = Universe::getInstance().getResourceClassByName(it->second.parent);
    if (!parentClass)
    {
        Warning("type with no parent");
        return false;
    }

    const Unicode::String parentName = Unicode::narrowToWide(parentClass->getFriendlyName());
    CuiStringVariablesManager::process(ClientStringIds::resource_type_label_prose(), it->second.displayName, parentName, s_emptyString, label);
    return true;
}

size_t ResourceTypeManager::getTypeCount()
{
    return typeMap().size();
}

void ResourceTypeManager::install()
{
    ResourceIconManager::setTypeParentLookup(&ResourceTypeManager::findTypeParent);
}
