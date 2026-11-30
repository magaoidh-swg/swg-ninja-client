// SharedObjectAttributes.cpp -- see SharedObjectAttributes.h.
#include "SharedObjectAttributes.h"

namespace SharedObjectAttributes
{
    namespace StringTables
    {
        const std::string Name("obj_attr_n");
        const std::string Desc("obj_attr_d");
    }

    const std::string craft_tool_status("craft_tool_status");
    const std::string craft_tool_time("craft_tool_time");
    const std::string serial_number("serial_number");
    const std::string crafter("crafter");
    const std::string craft_tool_effectiveness("craft_tool_effectiveness");
    const std::string armorRating("armorRating");
    const std::string baseEffectiveness("baseEffectiveness");
    const std::string baseIntegrity("baseIntegrity");
    const std::string volume("volume");
    const std::string data_volume("data_volume");
    const std::string condition("condition");
    const std::string contents("contents");
    const std::string data_contents("data_contents");
    const std::string resource_contents("resource_contents");
    const std::string resource_name("resource_name");
    const std::string resource_class("resource_class");
    const std::string waypoint_planet("waypoint_planet");
    const std::string waypoint_region("waypoint_region");
    const std::string waypoint_position("waypoint_position");
    const std::string waypoint_active("waypoint_active");
    const std::string counter_uses_remaining("counter_uses_remaining");
    const std::string counter_charges_remaining("counter_charges_remaining");
    const std::string cat_wpn_attack_cost("cat_wpn_attack_cost");
    const std::string cat_pup_attack_cost("cat_pup_attack_cost");
    const std::string attr_health("attr_health");
    const std::string attr_strength("attr_strength");
    const std::string attr_constitution("attr_constitution");
    const std::string attr_action("attr_action");
    const std::string attr_quickness("attr_quickness");
    const std::string attr_stamina("attr_stamina");
    const std::string attr_mind("attr_mind");
    const std::string attr_focus("attr_focus");
    const std::string attr_willpower("attr_willpower");
    const std::string wpn_attack_cost_health("wpn_attack_cost_health");
    const std::string wpn_attack_cost_mind("wpn_attack_cost_mind");
    const std::string wpn_attack_speed("wpn_attack_speed");
    const std::string wpn_damage("wpn_damage");
    const std::string wpn_damage_max("wpn_damage_max");
    const std::string wpn_damage_min("wpn_damage_min");
    const std::string wpn_damage_radius("wpn_damage_radius");
    const std::string wpn_range_max("wpn_range_max");
    const std::string wpn_range_mid("wpn_range_mid");
    const std::string wpn_range_zero("wpn_range_zero");
    const std::string wpn_wound_chance("wpn_wound_chance");
    const std::string wpn_armor_pierce_rating("wpn_armor_pierce_rating");
    const std::string wpn_damage_type("wpn_damage_type");
    const std::string wpn_dot_attrib("wpn_dot_attrib");
    const std::string wpn_dot_duration("wpn_dot_duration");
    const std::string wpn_dot_potency("wpn_dot_potency");
    const std::string wpn_dot_strength("wpn_dot_strength");
    const std::string wpn_dot_uses("wpn_dot_uses");
    const std::string wpn_dot_type("wpn_dot_type");
    const std::string armor_pierce_("armor_pierce_");
    const std::string complexity("complexity");
    const std::string manufacture_schematic_volume("manufacture_schematic_volume");
    const std::string sockets("sockets");
    const std::string travel_arrival_planet("travel_arrival_planet");
    const std::string travel_arrival_point("travel_arrival_point");
    const std::string travel_departure_planet("travel_departure_planet");
    const std::string travel_departure_point("travel_departure_point");
    const std::string cat_manf_schem_ing_resource("cat_manf_schem_ing_resource");
    const std::string cat_manf_schem_ing_component("cat_manf_schem_ing_component");
    const std::string manf_limit("manf_limit");
    const std::string manf_attribs("manf_attribs");
    const std::string cat_armor_encumbrance("cat_armor_encumbrance");
    const std::string cat_armor_effectiveness("cat_armor_effectiveness");
    const std::string armor_eff_("armor_eff_");
    const std::string armor_eff_base("armor_eff_base");
    const std::string cat_armor_special_protection("cat_armor_special_protection");
    const std::string cat_armor_vulnerability("cat_armor_vulnerability");
    const std::string cat_wpn_damage("cat_wpn_damage");
    const std::string cat_wpn_dot_("cat_wpn_dot_");
    const std::string cat_wpn_rangemods("cat_wpn_rangemods");
    const std::string cat_skill_mod_bonus("cat_skill_mod_bonus");
    const std::string weapon_cert_status("weapon_cert_status");
    const std::string original_name("original_name");
    const std::string original_name_creature("original_name_creature");
    const std::string factory_count("factory_count");
    const std::string factory_attribs("factory_attribs");
    const std::string manufacture_object("manufacture_object");
    const std::string manufacture_time("manufacture_time");
    const std::string manufacture_count("manufacture_count");
    const std::string object_type("object_type");
    const std::string consider("consider");
    const std::string ship_component_armor("ship_component_armor");
    const std::string ship_component_hitpoints("ship_component_hitpoints");
    const std::string ship_component_efficiency_general("ship_component_efficiency_general");
    const std::string ship_component_efficiency_energy("ship_component_efficiency_energy");
    const std::string ship_component_energy_required("ship_component_energy_required");
    const std::string ship_component_mass("ship_component_mass");
    const std::string ship_component_flags("ship_component_flags");
    const std::string ship_component_booster_energy("ship_component_booster_energy");
    const std::string ship_component_booster_energy_recharge_rate("ship_component_booster_energy_recharge_rate");
    const std::string ship_component_booster_energy_consumption_rate("ship_component_booster_energy_consumption_rate");
    const std::string ship_component_booster_acceleration("ship_component_booster_acceleration");
    const std::string ship_component_booster_speed_maximum("ship_component_booster_speed_maximum");
    const std::string ship_component_capacitor_energy("ship_component_capacitor_energy");
    const std::string ship_component_capacitor_energy_recharge_rate("ship_component_capacitor_energy_recharge_rate");
    const std::string ship_component_droidinterface_speed("ship_component_droidinterface_speed");
    const std::string ship_component_engine_acceleration_rate("ship_component_engine_acceleration_rate");
    const std::string ship_component_engine_deceleration_rate("ship_component_engine_deceleration_rate");
    const std::string ship_component_engine_pitch_acceleration_rate("ship_component_engine_pitch_acceleration_rate");
    const std::string ship_component_engine_yaw_acceleration_rate("ship_component_engine_yaw_acceleration_rate");
    const std::string ship_component_engine_roll_acceleration_rate("ship_component_engine_roll_acceleration_rate");
    const std::string ship_component_engine_pitch_rate_maximum("ship_component_engine_pitch_rate_maximum");
    const std::string ship_component_engine_yaw_rate_maximum("ship_component_engine_yaw_rate_maximum");
    const std::string ship_component_engine_roll_rate_maximum("ship_component_engine_roll_rate_maximum");
    const std::string ship_component_engine_speed_maximum("ship_component_engine_speed_maximum");
    const std::string ship_component_reactor_generation_rate("ship_component_reactor_generation_rate");
    const std::string ship_component_shield_hitpoints_front("ship_component_shield_hitpoints_front");
    const std::string ship_component_shield_hitpoints_back("ship_component_shield_hitpoints_back");
    const std::string ship_component_shield_recharge_rate("ship_component_shield_recharge_rate");
    const std::string ship_component_weapon_damage("ship_component_weapon_damage");
    const std::string ship_component_weapon_effectiveness_shields("ship_component_weapon_effectiveness_shields");
    const std::string ship_component_weapon_effectiveness_armor("ship_component_weapon_effectiveness_armor");
    const std::string ship_component_weapon_energy_per_shot("ship_component_weapon_energy_per_shot");
    const std::string ship_component_weapon_refire_rate("ship_component_weapon_refire_rate");
    const std::string ship_component_weapon_ammo("ship_component_weapon_ammo");

    const char *const AllNames[] =
    {
        "craft_tool_status",
        "craft_tool_time",
        "serial_number",
        "crafter",
        "craft_tool_effectiveness",
        "armorRating",
        "baseEffectiveness",
        "baseIntegrity",
        "volume",
        "data_volume",
        "condition",
        "contents",
        "data_contents",
        "resource_contents",
        "resource_name",
        "resource_class",
        "waypoint_planet",
        "waypoint_region",
        "waypoint_position",
        "waypoint_active",
        "counter_uses_remaining",
        "counter_charges_remaining",
        "cat_wpn_attack_cost",
        "cat_pup_attack_cost",
        "attr_health",
        "attr_strength",
        "attr_constitution",
        "attr_action",
        "attr_quickness",
        "attr_stamina",
        "attr_mind",
        "attr_focus",
        "attr_willpower",
        "wpn_attack_cost_health",
        "wpn_attack_cost_mind",
        "wpn_attack_speed",
        "wpn_damage",
        "wpn_damage_max",
        "wpn_damage_min",
        "wpn_damage_radius",
        "wpn_range_max",
        "wpn_range_mid",
        "wpn_range_zero",
        "wpn_wound_chance",
        "wpn_armor_pierce_rating",
        "wpn_damage_type",
        "wpn_dot_attrib",
        "wpn_dot_duration",
        "wpn_dot_potency",
        "wpn_dot_strength",
        "wpn_dot_uses",
        "wpn_dot_type",
        "armor_pierce_",
        "complexity",
        "manufacture_schematic_volume",
        "sockets",
        "travel_arrival_planet",
        "travel_arrival_point",
        "travel_departure_planet",
        "travel_departure_point",
        "cat_manf_schem_ing_resource",
        "cat_manf_schem_ing_component",
        "manf_limit",
        "manf_attribs",
        "cat_armor_encumbrance",
        "cat_armor_effectiveness",
        "armor_eff_",
        "armor_eff_base",
        "cat_armor_special_protection",
        "cat_armor_vulnerability",
        "cat_wpn_damage",
        "cat_wpn_dot_",
        "cat_wpn_rangemods",
        "cat_skill_mod_bonus",
        "weapon_cert_status",
        "original_name",
        "original_name_creature",
        "factory_count",
        "factory_attribs",
        "manufacture_object",
        "manufacture_time",
        "manufacture_count",
        "object_type",
        "consider",
        "ship_component_armor",
        "ship_component_hitpoints",
        "ship_component_efficiency_general",
        "ship_component_efficiency_energy",
        "ship_component_energy_required",
        "ship_component_mass",
        "ship_component_flags",
        "ship_component_booster_energy",
        "ship_component_booster_energy_recharge_rate",
        "ship_component_booster_energy_consumption_rate",
        "ship_component_booster_acceleration",
        "ship_component_booster_speed_maximum",
        "ship_component_capacitor_energy",
        "ship_component_capacitor_energy_recharge_rate",
        "ship_component_droidinterface_speed",
        "ship_component_engine_acceleration_rate",
        "ship_component_engine_deceleration_rate",
        "ship_component_engine_pitch_acceleration_rate",
        "ship_component_engine_yaw_acceleration_rate",
        "ship_component_engine_roll_acceleration_rate",
        "ship_component_engine_pitch_rate_maximum",
        "ship_component_engine_yaw_rate_maximum",
        "ship_component_engine_roll_rate_maximum",
        "ship_component_engine_speed_maximum",
        "ship_component_reactor_generation_rate",
        "ship_component_shield_hitpoints_front",
        "ship_component_shield_hitpoints_back",
        "ship_component_shield_recharge_rate",
        "ship_component_weapon_damage",
        "ship_component_weapon_effectiveness_shields",
        "ship_component_weapon_effectiveness_armor",
        "ship_component_weapon_energy_per_shot",
        "ship_component_weapon_refire_rate",
        "ship_component_weapon_ammo",
    };
    const size_t AllNamesCount = sizeof(AllNames) / sizeof(AllNames[0]);
}
