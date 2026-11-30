// ResourceTypeManager.h -- the client's table of resource types (the individual resources of the galaxy): resource type id -> display name and resource class name.
//
#ifndef SWG_CLIENT_GAME_RESOURCE_RESOURCETYPEMANAGER_H
#define SWG_CLIENT_GAME_RESOURCE_RESOURCETYPEMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstddef>
#include <string>

class ResourceClassObject;

class ResourceTypeManager
{
public:
    static const NetworkId &findTypeByName(const Unicode::String &name);
    static void setTypeInfo(const NetworkId &id, const Unicode::String &displayName, const std::string &parent);
    static bool findTypeParent(const NetworkId &id, std::string &parent);
    static ResourceClassObject *findTypeParent(const NetworkId &id);
    static bool findTypeParentDisplayName(const NetworkId &id, Unicode::String &name);
    static bool findTypeDisplayName(const NetworkId &id, Unicode::String &name);
    static bool createTypeDisplayLabel(const NetworkId &id, Unicode::String &label);
    static void clear();

    // binds ResourceIconManager::setTypeParentLookup to findTypeParent(id, string &) (the original calls it directly)
    static void install();

    // test support (the map itself is a file static of the original)
    static size_t getTypeCount();
};

#endif
