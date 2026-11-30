// GameObjectTypeNames.cpp -- see GameObjectTypeNames.h.  The table reproduces the original's: 213 stores, 212 distinct keys (0x80005 is stored twice).
#include "GameObjectTypeNames.h"

#include "StringId.h"
#include "UnicodeUtils.h"

#include <map>

namespace
{
    struct Row { int type; const char *name; };

    const Row kRows[] =
    {
        { 0x0, "none" },
        { 0x1, "corpse" },
        { 0x2, "group" },
        { 0x3, "guild" },
        { 0x4, "lair" },
        { 0x5, "static" },
        { 0x8, "loadbeacon" },
        { 0x100, "armor" },
        { 0x101, "armor_body" },
        { 0x102, "armor_head" },
        { 0x103, "armor_misc" },
        { 0x105, "armor_arm" },
        { 0x104, "armor_leg" },
        { 0x106, "armor_hand" },
        { 0x107, "armor_foot" },
        { 0x108, "armor_shield" },
        { 0x200, "building" },
        { 0x201, "building_municipal" },
        { 0x202, "building_player" },
        { 0x203, "building_factional" },
        { 0x400, "creature" },
        { 0x401, "creature_character" },
        { 0x402, "creature_droid" },
        { 0x403, "creature_droid_probe" },
        { 0x404, "creature_monster" },
        { 0x800, "data" },
        { 0x801, "data_draft_schematic" },
        { 0x802, "data_manufacturing_schematic" },
        { 0x803, "data_mission_object" },
        { 0x804, "data_token" },
        { 0x805, "data_waypoint" },
        { 0x806, "data_fictional" },
        { 0x807, "data_pet_control_device" },
        { 0x808, "data_vehicle_control_device" },
        { 0x80a, "data_ship_control_device" },
        { 0x80b, "data_droid_control_device" },
        { 0x1000, "installation" },
        { 0x1001, "installation_factory" },
        { 0x1002, "installation_generator" },
        { 0x1003, "installation_harvester" },
        { 0x1004, "installation_turret" },
        { 0x1005, "installation_minefield" },
        { 0x2000, "misc" },
        { 0x2001, "misc_ammunition" },
        { 0x2002, "misc_chemical" },
        { 0x2005, "misc_container" },
        { 0x2006, "misc_crafting_station" },
        { 0x2008, "misc_electronics" },
        { 0x2009, "misc_flora" },
        { 0x200a, "misc_food" },
        { 0x200b, "misc_furniture" },
        { 0x200c, "misc_instrument" },
        { 0x200d, "misc_pharmaceutical" },
        { 0x200f, "misc_sign" },
        { 0x2010, "misc_counter" },
        { 0x2011, "misc_factory_crate" },
        { 0x2012, "misc_ticket_travel" },
        { 0x2013, "misc_item" },
        { 0x2014, "misc_trap" },
        { 0x2015, "misc_container_wearable" },
        { 0x2016, "misc_fishing_pole" },
        { 0x2017, "misc_fishing_bait" },
        { 0x2018, "misc_drink" },
        { 0x2019, "misc_firework" },
        { 0x201a, "misc_item_usable" },
        { 0x201b, "misc_petmed" },
        { 0x201c, "misc_firework_show" },
        { 0x201d, "misc_clothing_attachment" },
        { 0x201e, "misc_live_sample" },
        { 0x201f, "misc_armor_attachment" },
        { 0x2020, "misc_community_crafting_project" },
        { 0x2021, "misc_force_crystal" },
        { 0x2022, "misc_droid_programming_chip" },
        { 0x2023, "misc_asteroid" },
        { 0x2024, "misc_pob_ship_pilot_chair" },
        { 0x2025, "misc_operations_chair" },
        { 0x2026, "misc_turret_access_ladder" },
        { 0x2027, "misc_container_ship_loot" },
        { 0x4000, "terminal" },
        { 0x4001, "terminal_bank" },
        { 0x4002, "terminal_bazaar" },
        { 0x4003, "terminal_cloning" },
        { 0x4004, "terminal_insurance" },
        { 0x4005, "terminal_manage" },
        { 0x4006, "terminal_mission" },
        { 0x4007, "terminal_permissions" },
        { 0x4008, "terminal_player_structure" },
        { 0x4009, "terminal_shipping" },
        { 0x400a, "terminal_travel" },
        { 0x400b, "terminal_space" },
        { 0x400c, "terminal_misc" },
        { 0x8000, "tool" },
        { 0x8001, "tool_crafting" },
        { 0x8002, "tool_survey" },
        { 0x8003, "tool_repair" },
        { 0x8004, "tool_camp_kit" },
        { 0x8005, "tool_ship_component_repair" },
        { 0x10000, "vehicle" },
        { 0x10001, "vehicle_hover" },
        { 0x20000, "weapon" },
        { 0x20001, "weapon_melee_misc" },
        { 0x20007, "weapon_melee_1h" },
        { 0x20008, "weapon_melee_2h" },
        { 0x20009, "weapon_melee_polearm" },
        { 0x20002, "weapon_ranged_misc" },
        { 0x2000a, "weapon_ranged_pistol" },
        { 0x2000b, "weapon_ranged_carbine" },
        { 0x2000c, "weapon_ranged_rifle" },
        { 0x20003, "weapon_ranged_thrown" },
        { 0x20004, "weapon_heavy_misc" },
        { 0x20006, "weapon_heavy_special" },
        { 0x20005, "weapon_heavy_mine" },
        { 0x40000, "component" },
        { 0x40001, "component_armor" },
        { 0x40002, "component_chemistry" },
        { 0x40003, "component_clothing" },
        { 0x40004, "component_droid" },
        { 0x40005, "component_electronics" },
        { 0x40006, "component_munition" },
        { 0x40007, "component_structure" },
        { 0x40008, "component_weapon_melee" },
        { 0x40009, "component_weapon_ranged" },
        { 0x4000a, "component_tissue" },
        { 0x4000b, "component_genetic" },
        { 0x4000c, "component_saber_crystal" },
        { 0x4000d, "component_community_crafting" },
        { 0x80000, "powerup_weapon" },
        { 0x80001, "powerup_weapon_melee" },
        { 0x80002, "powerup_weapon_ranged" },
        { 0x80003, "powerup_weapon_thrown" },
        { 0x80004, "powerup_weapon_heavy" },
        { 0x80005, "powerup_weapon_mine" },
        { 0x80005, "powerup_weapon_mine" },     // the original stores this key twice (same name)
        { 0x80006, "powerup_weapon_heavy_special" },
        { 0x100000, "powerup_armor" },
        { 0x100001, "powerup_armor_body" },
        { 0x100002, "powerup_armor_head" },
        { 0x100003, "powerup_armor_misc" },
        { 0x100005, "powerup_armor_arm" },
        { 0x100004, "powerup_armor_leg" },
        { 0x100006, "powerup_armor_hand" },
        { 0x100007, "powerup_armor_foot" },
        { 0x200000, "jewelry" },
        { 0x200001, "jewelry_ring" },
        { 0x200002, "jewelry_bracelet" },
        { 0x200003, "jewelry_necklace" },
        { 0x200004, "jewelry_earring" },
        { 0x400000, "resource_container" },
        { 0x400001, "resource_container_energy_gas" },
        { 0x400002, "resource_container_energy_liquid" },
        { 0x400003, "resource_container_energy_radioactive" },
        { 0x400004, "resource_container_energy_solid" },
        { 0x400005, "resource_container_inorganic_chemicals" },
        { 0x400006, "resource_container_inorganic_gas" },
        { 0x400007, "resource_container_inorganic_minerals" },
        { 0x400008, "resource_container_inorganic_water" },
        { 0x400009, "resource_container_organic_food" },
        { 0x40000a, "resource_container_organic_hide" },
        { 0x40000b, "resource_container_organic_structure" },
        { 0x40000c, "resource_container_pseudo" },
        { 0x800000, "deed" },
        { 0x800001, "deed_building" },
        { 0x800002, "deed_installation" },
        { 0x800003, "deed_pet" },
        { 0x800004, "deed_droid" },
        { 0x800005, "deed_vehicle" },
        { 0x1000000, "clothing" },
        { 0x1000001, "clothing_bandolier" },
        { 0x1000002, "clothing_belt" },
        { 0x1000003, "clothing_bodysuit" },
        { 0x1000004, "clothing_cape" },
        { 0x1000005, "clothing_cloak" },
        { 0x1000006, "clothing_foot" },
        { 0x1000007, "clothing_dress" },
        { 0x1000008, "clothing_hand" },
        { 0x1000009, "clothing_eye" },
        { 0x100000a, "clothing_head" },
        { 0x100000b, "clothing_jacket" },
        { 0x100000c, "clothing_pants" },
        { 0x100000d, "clothing_robe" },
        { 0x100000e, "clothing_shirt" },
        { 0x100000f, "clothing_vest" },
        { 0x1000010, "clothing_wookiee" },
        { 0x1000011, "clothing_misc" },
        { 0x1000012, "clothing_skirt" },
        { 0x40000000, "ship_component" },
        { 0x40000001, "ship_component_reactor" },
        { 0x40000002, "ship_component_engine" },
        { 0x40000003, "ship_component_shield" },
        { 0x40000004, "ship_component_armor" },
        { 0x40000005, "ship_component_weapon" },
        { 0x40000006, "ship_component_capacitor" },
        { 0x40000007, "ship_component_booster" },
        { 0x40000008, "ship_component_droid_interface" },
        { 0x40000009, "ship_component_hangar" },
        { 0x4000000a, "ship_component_targeting_station" },
        { 0x4000000b, "ship_component_bridge" },
        { 0x4000000c, "ship_component_chassis" },
        { 0x4000000d, "ship_component_missilepack" },
        { 0x4000000e, "ship_component_countermeasurepack" },
        { 0x4000000f, "ship_component_missilelauncher" },
        { 0x40000010, "ship_component_countermeasurelauncher" },
        { 0x20000000, "ship" },
        { 0x20000001, "ship_fighter" },
        { 0x20000002, "ship_capital" },
        { 0x20000003, "ship_station" },
        { 0x20000004, "ship_transport" },
        { 0x20000005, "ship_mining_asteroid_static" },
        { 0x20000006, "ship_mining_asteroid_dynamic" },
        { 0x20000100, "cybernetic" },
        { 0x20000101, "cybernetic_arm" },
        { 0x20000102, "cybernetic_legs" },
        { 0x20000103, "cybernetic_torso" },
    };

    const char *const kStringTable = "got_n";

    typedef std::map<int, std::string> NameMap;
    typedef std::map<int, Unicode::String> LocalizedMap;            // the cache getLocalizedName fills

    NameMap &names()
    {
        static NameMap *const map = []() { NameMap *m = new NameMap; for (size_t i = 0; i < sizeof(kRows) / sizeof(kRows[0]); ++i) (*m)[kRows[i].type] = kRows[i].name; return m; }();
        return *map;
    }

    LocalizedMap &cache() { static LocalizedMap *const map = new LocalizedMap; return *map; }
}

const std::string &GameObjectTypeNames::getName(int type)
{
    static const std::string unknown("unknown");
    const NameMap::const_iterator it = names().find(type);
    return it != names().end() ? it->second : unknown;
}

const Unicode::String &GameObjectTypeNames::getLocalizedName(int type)
{
    static const Unicode::String seriousError = Unicode::narrowToWide("Serious Error");
    const LocalizedMap::const_iterator cached = cache().find(type);
    if (cached != cache().end())
        return cached->second;
    // the StringId of the type, else = StringId("got_n", "unknown"); isInvalid -> "Serious Error"
    const StringId id(kStringTable, getName(type));
    if (id.isInvalid())
        return seriousError;
    return cache()[type] = id.localize();                        // inserted and returned
}

std::vector<int> GameObjectTypeNames::getKeys()                                 // the map's keys, ascending
{
    std::vector<int> keys;
    for (NameMap::const_iterator it = names().begin(); it != names().end(); ++it)
        keys.push_back(it->first);
    return keys;
}

void GameObjectTypeNames::resetLocalizedCache() { cache().clear(); }
