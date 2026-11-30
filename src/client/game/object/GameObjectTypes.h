// GameObjectTypes.h -- the part of sharedGame's GameObjectTypes that the clientGame object classes need.
//
#ifndef SWG_CLIENT_GAME_OBJECT_GAMEOBJECTTYPES_H
#define SWG_CLIENT_GAME_OBJECT_GAMEOBJECTTYPES_H

#include <algorithm>
#include <map>
#include <vector>

namespace GameObjectTypes
{
    // Names for the game object types this repository's code tests for (the original's SharedObjectTemplate::GameObjectType).  This is the attested subset, not the
    // whole list: a type is named here only when the repository itself gives that name for that value -- as a GOT_ name in a comment or a named constant next to
    // the literal, or as the type's entry in the client's own name table (src/client/cuiGame/hosts/GameObjectTypeNames.cpp: "misc_sign" is GOT_misc_sign).  A
    // value the repository has no name for (6 and 7, for example) stays a literal where it is used.
    //
    // A type whose low byte is zero is a category; isTypeOf(type, category) below is true for the category itself and for the sub types in its 0x100 wide range.
    // The enum is unscoped and has no fixed underlying type on purpose: a name then converts exactly like the int literal it stands for.
    enum GameObjectType
    {
        GOT_none                              = 0x0,
        GOT_corpse                            = 0x1,
        GOT_lair                              = 0x4,
        GOT_static                            = 0x5,

        // armor
        GOT_armor                             = 0x100,

        // buildings
        GOT_building                          = 0x200,
        GOT_building_municipal                = 0x201,
        GOT_building_player                   = 0x202,

        // creatures
        GOT_creature_droid                    = 0x402,
        GOT_creature_droid_probe              = 0x403,

        // data (intangible) objects
        GOT_data                              = 0x800,
        GOT_data_manufacturing_schematic      = 0x802,
        GOT_data_token                        = 0x804,
        GOT_data_pet_control_device           = 0x807,
        GOT_data_vehicle_control_device       = 0x808,
        GOT_data_ship_control_device          = 0x80a,
        GOT_data_droid_control_device         = 0x80b,

        // installations
        GOT_installation_factory              = 0x1001,
        GOT_installation_generator            = 0x1002,
        GOT_installation_harvester            = 0x1003,
        GOT_installation_turret               = 0x1004,
        GOT_installation_minefield            = 0x1005,

        // miscellaneous items
        GOT_misc_container                    = 0x2005,
        GOT_misc_crafting_station             = 0x2006,
        GOT_misc_food                         = 0x200a,
        GOT_misc_furniture                    = 0x200b,
        GOT_misc_instrument                   = 0x200c,
        GOT_misc_pharmaceutical               = 0x200d,
        GOT_misc_sign                         = 0x200f,
        GOT_misc_factory_crate                = 0x2011,
        GOT_misc_ticket_travel                = 0x2012,
        GOT_misc_trap                         = 0x2014,
        GOT_misc_container_wearable           = 0x2015,
        GOT_misc_fishing_pole                 = 0x2016,
        GOT_misc_fishing_bait                 = 0x2017,
        GOT_misc_drink                        = 0x2018,
        GOT_misc_firework                     = 0x2019,
        GOT_misc_item_usable                  = 0x201a,
        GOT_misc_force_crystal                = 0x2021,
        GOT_misc_droid_programming_chip       = 0x2022,
        GOT_misc_asteroid                     = 0x2023,
        GOT_misc_container_ship_loot          = 0x2027,

        // terminals
        GOT_terminal                          = 0x4000,
        GOT_terminal_bank                     = 0x4001,
        GOT_terminal_bazaar                   = 0x4002,
        GOT_terminal_cloning                  = 0x4003,
        GOT_terminal_insurance                = 0x4004,
        GOT_terminal_manage                   = 0x4005,
        GOT_terminal_mission                  = 0x4006,
        GOT_terminal_permissions              = 0x4007,
        GOT_terminal_player_structure         = 0x4008,
        GOT_terminal_shipping                 = 0x4009,
        GOT_terminal_travel                   = 0x400a,
        GOT_terminal_space                    = 0x400b,
        GOT_terminal_misc                     = 0x400c,

        // tools
        GOT_tool                              = 0x8000,
        GOT_tool_crafting                     = 0x8001,
        GOT_tool_ship_component_repair        = 0x8005,

        // vehicles
        GOT_vehicle                           = 0x10000,
        GOT_vehicle_hover                     = 0x10001,

        // weapons
        GOT_weapon                            = 0x20000,
        GOT_weapon_melee_misc                 = 0x20001,
        GOT_weapon_ranged_misc                = 0x20002,
        GOT_weapon_ranged_thrown              = 0x20003,
        GOT_weapon_heavy_mine                 = 0x20005,
        GOT_weapon_heavy_special              = 0x20006,
        GOT_weapon_melee_1h                   = 0x20007,
        GOT_weapon_melee_2h                   = 0x20008,
        GOT_weapon_melee_polearm              = 0x20009,
        GOT_weapon_ranged_pistol              = 0x2000a,
        GOT_weapon_ranged_carbine             = 0x2000b,
        GOT_weapon_ranged_rifle               = 0x2000c,

        // components
        GOT_component_saber_crystal           = 0x4000c,

        // powerups
        GOT_powerup_weapon                    = 0x80000,
        GOT_powerup_armor                     = 0x100000,

        // jewelry, deeds, clothing
        GOT_jewelry                           = 0x200000,
        GOT_deed                              = 0x800000,
        GOT_deed_installation                 = 0x800002,
        GOT_clothing                          = 0x1000000,

        // ships
        GOT_ship                              = 0x20000000,
        GOT_ship_fighter                      = 0x20000001,
        GOT_ship_capital                      = 0x20000002,
        GOT_ship_station                      = 0x20000003,
        GOT_ship_transport                    = 0x20000004,
        GOT_ship_mining_asteroid_static       = 0x20000005,
        GOT_ship_mining_asteroid_dynamic      = 0x20000006,

        // ship components
        GOT_ship_component                    = 0x40000000,
        GOT_ship_component_missilepack        = 0x4000000d,
        GOT_ship_component_countermeasurepack = 0x4000000e
    };

    inline bool isTypeOf(unsigned int type, unsigned int baseType)
    {
        if (type == baseType)
            return true;
        return (type & 0xffffff00u) == baseType;
    }

    // doesPowerupApply(powerup, target): a powerup of the armor range (0x100000) applies to an armor type (range 0x100) and a powerup of the weapon range
    // (0x80000) to a weapon type (range 0x20000); for the weapon powerups the static table (built on the first call) lists the weapon types the powerup applies to and a
    // powerup with no entry applies to every weapon.  Any other pair does not apply.
    inline bool doesPowerupApply(unsigned int powerup, unsigned int target)
    {
        static std::map<unsigned int, std::vector<unsigned int> > table;   // powerup type -> sorted target types
        static bool built = false;
        if (!built)
        {
            built = true;
            const unsigned int entries[][2] = { { 0x80001u, 0x20001u }, { 0x80001u, 0x20007u }, { 0x80001u, 0x20008u }, { 0x80001u, 0x20009u },
                                                { 0x80002u, 0x20002u }, { 0x80002u, 0x2000au }, { 0x80002u, 0x2000bu }, { 0x80002u, 0x2000cu },
                                                { 0x80003u, 0x20003u }, { 0x80004u, 0x20004u }, { 0x80006u, 0x20006u }, { 0x80005u, 0x20005u } };
            for (size_t i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i)
                table[entries[i][0]].push_back(entries[i][1]);
            for (std::map<unsigned int, std::vector<unsigned int> >::iterator it = table.begin(); it != table.end(); ++it)
                std::sort(it->second.begin(), it->second.end());
        }

        if (!(isTypeOf(powerup, GOT_powerup_armor) && isTypeOf(target, GOT_armor)) && !(isTypeOf(powerup, GOT_powerup_weapon) && isTypeOf(target, GOT_weapon)))
            return false;
        const std::map<unsigned int, std::vector<unsigned int> >::const_iterator found = table.find(powerup);
        if (found == table.end())
            return true;
        return std::binary_search(found->second.begin(), found->second.end(), target);
    }
}

#endif
