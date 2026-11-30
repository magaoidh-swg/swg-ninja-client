// ShipComponentAttributes.h -- the attribute-name strings of the ship-component entries of SharedObjectAttributes.
//
#ifndef SWG_SHARED_GAME_SHIP_SHIPCOMPONENTATTRIBUTES_H
#define SWG_SHARED_GAME_SHIP_SHIPCOMPONENTATTRIBUTES_H

namespace ShipComponentAttributes
{
    const char *const category = "ship_component.";

    const char *const armor = "ship_component_armor";                                                // init
    const char *const hitpoints = "ship_component_hitpoints";                                        // init
    const char *const efficiency_general = "ship_component_efficiency_general";                      // init
    const char *const efficiency_energy = "ship_component_efficiency_energy";                        // init
    const char *const energy_required = "ship_component_energy_required";                            // init
    const char *const mass = "ship_component_mass";                                                  // init
    const char *const flags = "ship_component_flags";
    const char *const booster_energy = "ship_component_booster_energy";
    const char *const booster_energy_recharge_rate = "ship_component_booster_energy_recharge_rate";
    const char *const booster_energy_consumption_rate = "ship_component_booster_energy_consumption_rate";
    const char *const booster_acceleration = "ship_component_booster_acceleration";
    const char *const booster_speed_maximum = "ship_component_booster_speed_maximum";
    const char *const capacitor_energy = "ship_component_capacitor_energy";
    const char *const capacitor_energy_recharge_rate = "ship_component_capacitor_energy_recharge_rate";
    const char *const droidinterface_speed = "ship_component_droidinterface_speed";
    const char *const engine_acceleration_rate = "ship_component_engine_acceleration_rate";
    const char *const engine_deceleration_rate = "ship_component_engine_deceleration_rate";
    const char *const engine_pitch_acceleration_rate = "ship_component_engine_pitch_acceleration_rate";
    const char *const engine_yaw_acceleration_rate = "ship_component_engine_yaw_acceleration_rate";
    const char *const engine_roll_acceleration_rate = "ship_component_engine_roll_acceleration_rate";
    const char *const engine_pitch_rate_maximum = "ship_component_engine_pitch_rate_maximum";
    const char *const engine_yaw_rate_maximum = "ship_component_engine_yaw_rate_maximum";
    const char *const engine_roll_rate_maximum = "ship_component_engine_roll_rate_maximum";
    const char *const engine_speed_maximum = "ship_component_engine_speed_maximum";
    const char *const reactor_generation_rate = "ship_component_reactor_generation_rate";
    const char *const shield_hitpoints_front = "ship_component_shield_hitpoints_front";
    const char *const shield_hitpoints_back = "ship_component_shield_hitpoints_back";
    const char *const shield_recharge_rate = "ship_component_shield_recharge_rate";
    const char *const weapon_damage = "ship_component_weapon_damage";
    const char *const weapon_effectiveness_shields = "ship_component_weapon_effectiveness_shields";
    const char *const weapon_effectiveness_armor = "ship_component_weapon_effectiveness_armor";
    const char *const weapon_energy_per_shot = "ship_component_weapon_energy_per_shot";
    const char *const weapon_refire_rate = "ship_component_weapon_refire_rate";
    const char *const weapon_ammo = "ship_component_weapon_ammo";
}

#endif
