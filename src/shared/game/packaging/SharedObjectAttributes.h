// SharedObjectAttributes.h -- the names of the object attributes (string table keys / attribute ids) shared by client and server.
//
#ifndef SWG_SHARED_GAME_PACKAGING_SHAREDOBJECTATTRIBUTES_H
#define SWG_SHARED_GAME_PACKAGING_SHAREDOBJECTATTRIBUTES_H

#include <cstddef>
#include <string>

namespace SharedObjectAttributes
{
    namespace StringTables
    {
        extern const std::string Name;      // "obj_attr_n"
        extern const std::string Desc;      // "obj_attr_d"
    }

    extern const std::string craft_tool_status;
    extern const std::string craft_tool_time;
    extern const std::string serial_number;
    extern const std::string crafter;
    extern const std::string craft_tool_effectiveness;
    extern const std::string armorRating;
    extern const std::string baseEffectiveness;
    extern const std::string baseIntegrity;
    extern const std::string volume;
    extern const std::string data_volume;
    extern const std::string condition;
    extern const std::string contents;
    extern const std::string data_contents;
    extern const std::string resource_contents;
    extern const std::string resource_name;
    extern const std::string resource_class;
    extern const std::string waypoint_planet;
    extern const std::string waypoint_region;
    extern const std::string waypoint_position;
    extern const std::string waypoint_active;
    extern const std::string counter_uses_remaining;
    extern const std::string counter_charges_remaining;
    extern const std::string cat_wpn_attack_cost;
    extern const std::string cat_pup_attack_cost;
    extern const std::string attr_health;
    extern const std::string attr_strength;
    extern const std::string attr_constitution;
    extern const std::string attr_action;
    extern const std::string attr_quickness;
    extern const std::string attr_stamina;
    extern const std::string attr_mind;
    extern const std::string attr_focus;
    extern const std::string attr_willpower;
    extern const std::string wpn_attack_cost_health;
    extern const std::string wpn_attack_cost_mind;
    extern const std::string wpn_attack_speed;
    extern const std::string wpn_damage;
    extern const std::string wpn_damage_max;
    extern const std::string wpn_damage_min;
    extern const std::string wpn_damage_radius;
    extern const std::string wpn_range_max;
    extern const std::string wpn_range_mid;
    extern const std::string wpn_range_zero;
    extern const std::string wpn_wound_chance;
    extern const std::string wpn_armor_pierce_rating;
    extern const std::string wpn_damage_type;
    extern const std::string wpn_dot_attrib;
    extern const std::string wpn_dot_duration;
    extern const std::string wpn_dot_potency;
    extern const std::string wpn_dot_strength;
    extern const std::string wpn_dot_uses;
    extern const std::string wpn_dot_type;
    extern const std::string armor_pierce_;
    extern const std::string complexity;
    extern const std::string manufacture_schematic_volume;
    extern const std::string sockets;
    extern const std::string travel_arrival_planet;
    extern const std::string travel_arrival_point;
    extern const std::string travel_departure_planet;
    extern const std::string travel_departure_point;
    extern const std::string cat_manf_schem_ing_resource;
    extern const std::string cat_manf_schem_ing_component;
    extern const std::string manf_limit;
    extern const std::string manf_attribs;
    extern const std::string cat_armor_encumbrance;
    extern const std::string cat_armor_effectiveness;
    extern const std::string armor_eff_;
    extern const std::string armor_eff_base;
    extern const std::string cat_armor_special_protection;
    extern const std::string cat_armor_vulnerability;
    extern const std::string cat_wpn_damage;
    extern const std::string cat_wpn_dot_;
    extern const std::string cat_wpn_rangemods;
    extern const std::string cat_skill_mod_bonus;
    extern const std::string weapon_cert_status;
    extern const std::string original_name;
    extern const std::string original_name_creature;
    extern const std::string factory_count;
    extern const std::string factory_attribs;
    extern const std::string manufacture_object;
    extern const std::string manufacture_time;
    extern const std::string manufacture_count;
    extern const std::string object_type;
    extern const std::string consider;
    extern const std::string ship_component_armor;
    extern const std::string ship_component_hitpoints;
    extern const std::string ship_component_efficiency_general;
    extern const std::string ship_component_efficiency_energy;
    extern const std::string ship_component_energy_required;
    extern const std::string ship_component_mass;
    extern const std::string ship_component_flags;
    extern const std::string ship_component_booster_energy;
    extern const std::string ship_component_booster_energy_recharge_rate;
    extern const std::string ship_component_booster_energy_consumption_rate;
    extern const std::string ship_component_booster_acceleration;
    extern const std::string ship_component_booster_speed_maximum;
    extern const std::string ship_component_capacitor_energy;
    extern const std::string ship_component_capacitor_energy_recharge_rate;
    extern const std::string ship_component_droidinterface_speed;
    extern const std::string ship_component_engine_acceleration_rate;
    extern const std::string ship_component_engine_deceleration_rate;
    extern const std::string ship_component_engine_pitch_acceleration_rate;
    extern const std::string ship_component_engine_yaw_acceleration_rate;
    extern const std::string ship_component_engine_roll_acceleration_rate;
    extern const std::string ship_component_engine_pitch_rate_maximum;
    extern const std::string ship_component_engine_yaw_rate_maximum;
    extern const std::string ship_component_engine_roll_rate_maximum;
    extern const std::string ship_component_engine_speed_maximum;
    extern const std::string ship_component_reactor_generation_rate;
    extern const std::string ship_component_shield_hitpoints_front;
    extern const std::string ship_component_shield_hitpoints_back;
    extern const std::string ship_component_shield_recharge_rate;
    extern const std::string ship_component_weapon_damage;
    extern const std::string ship_component_weapon_effectiveness_shields;
    extern const std::string ship_component_weapon_effectiveness_armor;
    extern const std::string ship_component_weapon_energy_per_shot;
    extern const std::string ship_component_weapon_refire_rate;
    extern const std::string ship_component_weapon_ammo;

    // every attribute name in initialiser (image) order, without the two string table names
    extern const char *const AllNames[];
    extern const size_t AllNamesCount;
}

#endif
