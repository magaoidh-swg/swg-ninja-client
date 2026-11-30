#include "SharedStringIds.h"

namespace SharedStringIds
{
    const Id rsp_object_deleted_prose = { "shared", "rsp_object_deleted_prose" };
    const Id no = { "ui", "no" };
    const Id no_sitting_in_water = { "ui", "no_sitting_in_water" };
    const Id yes = { "ui", "yes" };
    const Id basic = { "game_language", "basic" };
    const Id unstick_in_progress = { "cmd_err", "unstick_in_progress" };
    const Id unstick_request_complete = { "cmd_err", "unstick_request_complete" };
    const Id unstick_request_cancelled = { "cmd_err", "unstick_request_cancelled" };
    const Id revoke_dependant_skill = { "shared", "revoke_dependant_skill" };
    const Id no_waypoint_datapad_full = { "shared", "no_waypoint_datapad_full" };
    const Id player_sit_on_chair_prose = { "shared", "player_sit_on_chair_prose" };
    const Id player_sit = { "shared", "player_sit" };
    const Id player_stand = { "shared", "player_stand" };
    const Id player_prone = { "shared", "player_prone" };
    const Id player_kneel = { "shared", "player_kneel" };
    const Id harvester_no_power = { "shared", "harvester_no_power" };
    const Id harvester_no_maint_1 = { "shared", "harvester_no_maint_1" };
    const Id harvester_no_maint_2 = { "shared", "harvester_no_maint_2" };
    const Id harvester_no_maint_3 = { "shared", "harvester_no_maint_3" };
    const Id harvester_no_maint_4 = { "shared", "harvester_no_maint_4" };
    const Id harvester_hopper_full = { "shared", "harvester_hopper_full" };
    const Id harvester_resource_depleted = { "shared", "harvester_resource_depleted" };
    const Id harvester_no_resource = { "shared", "harvester_no_resource" };
    const Id gem_inserted = { "shared", "gem_inserted" };
    const Id gem_not_inserted = { "shared", "gem_not_inserted" };
    const Id vehicle_disabled_name_prose = { "shared", "vehicle_disabled_name_prose" };
    const Id vehicle_destroyed_name_prose = { "shared", "vehicle_destroyed_name_prose" };
    const Id imagedesigner_designer_success = { "shared", "imagedesigner_designer_success" };
    const Id imagedesigner_recipient_success = { "shared", "imagedesigner_recipient_success" };
    const Id imagedesigner_session_not_valid = { "shared", "imagedesigner_session_not_valid" };
    const Id imagedesigner_not_enough_time_passed = { "shared", "imagedesigner_not_enough_time_passed" };
    const Id imagedesigner_failed_to_send_money = { "shared", "imagedesigner_failed_to_send_money" };
    const Id imagedesigner_not_paying_enough = { "shared", "imagedesigner_not_paying_enough" };
    const Id imagedesigner_hair_not_valid = { "shared", "imagedesigner_hair_not_valid" };
    const Id imagedesigner_bald_not_valid = { "shared", "imagedesigner_bald_not_valid" };
    const Id imagedesigner_recip_paid = { "shared", "imagedesigner_recip_paid" };
    const Id imagedesigner_designer_was_paid = { "shared", "imagedesigner_designer_was_paid" };
    const Id imagedesigner_canceled_by_recip = { "shared", "imagedesigner_canceled_by_recip" };
    const Id imagedesigner_wounded_can_not_migrate_stats = { "shared", "imagedesigner_wounded_can_not_migrate_stats" };
    const Id waypoint_on_other_planet = { "shared", "waypoint_on_other_planet" };
    const Id waypoint_in_other_space_zone = { "shared", "waypoint_in_other_space_zone" };
    const Id mission_on_other_planet = { "shared", "mission_on_other_planet" };
    const Id no_destroy_in_flight = { "space/space_interaction", "no_destroy_in_flight" };
    const Id no_booster = { "space/space_interaction", "no_booster" };
    const Id booster_disabled = { "space/space_interaction", "booster_disabled" };
    const Id booster_low_energy = { "space/space_interaction", "booster_low_energy" };
    const Id booster_energy_depleted = { "space/space_interaction", "booster_energy_depleted" };
    const Id booster_pilot_only = { "space/space_interaction", "booster_pilot_only" };
    const Id booster_not_ready = { "space/space_interaction", "booster_not_ready" };
    const Id not_group_leader_for_formation = { "space/space_interaction", "not_group_leader_for_formation" };
    const Id not_a_pilot = { "ui_weapongroupassignment", "not_a_pilot" };
    const Id shipcomponentinstall_noinventory = { "shared", "shipcomponentinstall_noinventory" };
    const Id shipcomponentinstall_noinventorycontainer = { "shared", "shipcomponentinstall_noinventorycontainer" };
    const Id shipcomponentinstall_inventoryfull = { "shared", "shipcomponentinstall_inventoryfull" };
    const Id too_many_waypoints = { "base_player", "too_many_waypoints" };

    const Id *const all[] = {
        &rsp_object_deleted_prose,
        &no,
        &no_sitting_in_water,
        &yes,
        &basic,
        &unstick_in_progress,
        &unstick_request_complete,
        &unstick_request_cancelled,
        &revoke_dependant_skill,
        &no_waypoint_datapad_full,
        &player_sit_on_chair_prose,
        &player_sit,
        &player_stand,
        &player_prone,
        &player_kneel,
        &harvester_no_power,
        &harvester_no_maint_1,
        &harvester_no_maint_2,
        &harvester_no_maint_3,
        &harvester_no_maint_4,
        &harvester_hopper_full,
        &harvester_resource_depleted,
        &harvester_no_resource,
        &gem_inserted,
        &gem_not_inserted,
        &vehicle_disabled_name_prose,
        &vehicle_destroyed_name_prose,
        &imagedesigner_designer_success,
        &imagedesigner_recipient_success,
        &imagedesigner_session_not_valid,
        &imagedesigner_not_enough_time_passed,
        &imagedesigner_failed_to_send_money,
        &imagedesigner_not_paying_enough,
        &imagedesigner_hair_not_valid,
        &imagedesigner_bald_not_valid,
        &imagedesigner_recip_paid,
        &imagedesigner_designer_was_paid,
        &imagedesigner_canceled_by_recip,
        &imagedesigner_wounded_can_not_migrate_stats,
        &waypoint_on_other_planet,
        &waypoint_in_other_space_zone,
        &mission_on_other_planet,
        &no_destroy_in_flight,
        &no_booster,
        &booster_disabled,
        &booster_low_energy,
        &booster_energy_depleted,
        &booster_pilot_only,
        &booster_not_ready,
        &not_group_leader_for_formation,
        &not_a_pilot,
        &shipcomponentinstall_noinventory,
        &shipcomponentinstall_noinventorycontainer,
        &shipcomponentinstall_inventoryfull,
        &too_many_waypoints,
    };
    const int count = 55;
}
