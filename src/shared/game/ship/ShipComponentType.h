// ShipComponentType.h -- ship component categories (JTL space) and their canonical names / prefixes.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTTYPE_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTTYPE_H

#include <string>

namespace ShipComponentType
{
    enum Type
    {
        SCT_reactor,
        SCT_engine,
        SCT_shield,
        SCT_armor,
        SCT_weapon,
        SCT_capacitor,
        SCT_booster,
        SCT_droid_interface,
        SCT_bridge,
        SCT_hangar,
        SCT_targeting_station,
        SCT_num_types           // 0xb
    };

    const std::string &getNameFromType(Type type);
    Type getTypeFromName(const std::string &name);
    const std::string &getCanonicalPrefixForType(Type type);
    bool isCanonicalPrefix(const std::string &prefix);
}

#endif
