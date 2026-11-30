// ShipComponentType.cpp -- see ShipComponentType.h.
#include "ShipComponentType.h"

#include <unordered_map>

namespace
{
    const int cs_numTypes = static_cast<int>(ShipComponentType::SCT_num_types);

    // 0199c8c0 (static init; the strings live at reactor, engine, shield
    // armor, weapon, capacitor, booster, droid_interface, bridge
    // hangar, targeting_station)
    const char *const s_typeNames[cs_numTypes] =
    {
        "reactor", "engine", "shield", "armor", "weapon", "capacitor", "booster", "droid_interface", "bridge", "hangar", "targeting_station"
    };

    // 0199c838 (static init; strings .. 0x18e3a..)
    const char *const s_typePrefixes[cs_numTypes] =
    {
        "rct_", "eng_", "shd_", "arm_", "wpn_", "cap_", "bst_", "ddi_", "bdg_", "hgr_", "tst_"
    };

    std::string s_names[cs_numTypes];
    std::string s_prefixes[cs_numTypes];
    std::unordered_map<std::string, int> s_nameTypeMap;     // hash_map<string,int>
    bool s_tablesBuilt = false;

    void buildTables()
    {
        if (s_tablesBuilt)
            return;
        s_tablesBuilt = true;
        for (int i = 0; i < cs_numTypes; ++i)
        {
            s_names[i] = s_typeNames[i];
            s_prefixes[i] = s_typePrefixes[i];
            s_nameTypeMap.insert(std::make_pair(s_names[i], i));
        }
    }

    const std::string &emptyString()
    {
        static const std::string s_empty;
        return s_empty;
    }
}

const std::string &ShipComponentType::getNameFromType(Type type)
{
    buildTables();
    const int i = static_cast<int>(type);
    if (i >= 0 && i < cs_numTypes)
        return s_names[i];
    return emptyString();
}

ShipComponentType::Type ShipComponentType::getTypeFromName(const std::string &name)
{
    buildTables();
    const std::unordered_map<std::string, int>::const_iterator it = s_nameTypeMap.find(name);
    if (it == s_nameTypeMap.end())
        return SCT_num_types;
    return static_cast<Type>(it->second);
}

const std::string &ShipComponentType::getCanonicalPrefixForType(Type type)
{
    buildTables();
    const int i = static_cast<int>(type);
    if (i >= 0 && i < cs_numTypes)
        return s_prefixes[i];
    return emptyString();
}

bool ShipComponentType::isCanonicalPrefix(const std::string &prefix)
{
    for (int i = 0; i < cs_numTypes; ++i)
        if (prefix == s_typePrefixes[i])
            return true;
    return false;
}
