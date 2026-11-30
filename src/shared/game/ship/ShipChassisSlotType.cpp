// ShipChassisSlotType.cpp -- see ShipChassisSlotType.h.
#include "ShipChassisSlotType.h"

#include "LocalizationManager.h"
#include "StringId.h"

#include <cstdio>
#include <unordered_map>
#include <vector>

static_assert(ShipChassisSlotType::SCST_num_types == 0x70 && ShipChassisSlotType::SCST_weapon_last == 111 && ShipChassisSlotType::SCST_weapon_8 == 20 && ShipChassisSlotType::SCST_num_explicit_types == 0x14,
              "slot type enum matches the original numbering (112 types, 20 of them explicit ship_chassis.iff columns)");

namespace
{
    const int cs_numTypes = static_cast<int>(ShipChassisSlotType::SCST_num_types);          // 0x70

    // slot type -> ShipComponentType (0..10); every weapon slot is component type 4 (weapon)
    int componentTypeOfSlot(int slot)
    {
        static const int s_head[12] = { 0, 1, 2, 2, 3, 3, 5, 6, 7, 8, 9, 10 };
        return slot < 12 ? s_head[slot] : 4;
    }

    const char *const s_head[12] =
    {
        "reactor", "engine", "shield_0", "shield_1", "armor_0", "armor_1", "capacitor", "booster", "droid_interface", "bridge", "hangar", "targeting_station"
    };

    std::vector<std::string> s_names;                           // [112] + the "none" entry
    std::vector<Unicode::String> s_shortNames;
    std::unordered_map<std::string, int> s_nameTypeMap;
    bool s_built = false;

    void build()
    {
        if (s_built)
            return;
        s_built = true;
        s_names.clear();
        s_shortNames.clear();
        s_nameTypeMap.clear();
        for (int i = 0; i < cs_numTypes; ++i)
        {
            if (i < 12)
                s_names.push_back(s_head[i]);
            else
            {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "weapon_%d", i - 12);
                s_names.push_back(buf);
            }
        }
        s_names.push_back("none");                              // entry 0x70: static string
        for (int i = 0; i < cs_numTypes; ++i)
            s_nameTypeMap.insert(std::make_pair(s_names[static_cast<size_t>(i)], i));
    }

    // localizes the 112 short names in the same pass that builds the name map; they are resolved on first use here so that the
    // name tables work before LocalizationManager is installed (the original would fault in that situation).  Nothing is cached while the
    // manager is missing.
    bool buildShortNames()
    {
        if (!s_shortNames.empty())
            return true;
        if (!LocalizationManager::isInstalled())
            return false;
        for (int i = 0; i < cs_numTypes; ++i)
            s_shortNames.push_back(StringId("space/scst_short_n", s_names[static_cast<size_t>(i)]).localize());
        return true;
    }
}

const std::string &ShipChassisSlotType::getNameFromType(Type type)
{
    build();
    const int i = static_cast<int>(type);
    if (i >= 0 && i <= cs_numTypes)
        return s_names[static_cast<size_t>(i)];
    static const std::string s_empty;
    return s_empty;
}

const Unicode::String &ShipChassisSlotType::getShortNameFromType(Type type)
{
    build();
    const int i = static_cast<int>(type);
    if (i >= 0 && i < cs_numTypes && buildShortNames())
        return s_shortNames[static_cast<size_t>(i)];
    static const Unicode::String s_empty;
    return s_empty;
}

ShipChassisSlotType::Type ShipChassisSlotType::getTypeFromName(const std::string &name)
{
    build();
    const std::unordered_map<std::string, int>::const_iterator it = s_nameTypeMap.find(name);
    return it == s_nameTypeMap.end() ? SCST_num_types : static_cast<Type>(it->second);
}

int ShipChassisSlotType::getComponentTypeForSlot(Type slotType)
{
    const int i = static_cast<int>(slotType);
    if (i == cs_numTypes)
        return cs_numTypes;
    if (i < 0 || i > cs_numTypes)       // the original indexes its table unchecked; callers never pass these
        return cs_numTypes;
    return componentTypeOfSlot(i);
}

bool ShipChassisSlotType::isWeaponChassisSlot(Type type)
{
    const int i = static_cast<int>(type);
    return i > 11 && i < cs_numTypes;
}

int ShipChassisSlotType::getWeaponIndex(Type type)
{
    return static_cast<int>(type) - 12;
}

bool ShipChassisSlotType::isWeaponIndex(int index)
{
    return index > -1 && index < cms_numWeaponIndices;
}
