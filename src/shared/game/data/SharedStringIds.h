// SharedStringIds.h -- the StringId constants of namespace SharedStringIds (table + name; resolving them to text is the localization system, see GameDataLocalization.h).
//
#ifndef SWG_SHARED_GAME_DATA_SHAREDSTRINGIDS_H
#define SWG_SHARED_GAME_DATA_SHAREDSTRINGIDS_H

namespace SharedStringIds
{
    struct Id { const char *table; const char *name; };

    extern const Id rsp_object_deleted_prose;    // init, storage
    extern const Id no;    // init, storage
    extern const Id no_sitting_in_water;    // init, storage
    extern const Id yes;    // init, storage
    extern const Id basic;    // init, storage
    extern const Id unstick_in_progress;    // init, storage
    extern const Id unstick_request_complete;    // init, storage
    extern const Id unstick_request_cancelled;    // init, storage
    extern const Id revoke_dependant_skill;    // init, storage
    extern const Id no_waypoint_datapad_full;    // init, storage
    extern const Id player_sit_on_chair_prose;    // init, storage
    extern const Id player_sit;    // init, storage
    extern const Id player_stand;    // init, storage
    extern const Id player_prone;    // init, storage
    extern const Id player_kneel;    // init, storage
    extern const Id harvester_no_power;    // init, storage
    extern const Id harvester_no_maint_1;    // init, storage
    extern const Id harvester_no_maint_2;    // init, storage
    extern const Id harvester_no_maint_3;    // init, storage
    extern const Id harvester_no_maint_4;    // init, storage
    extern const Id harvester_hopper_full;    // init, storage
    extern const Id harvester_resource_depleted;    // init, storage
    extern const Id harvester_no_resource;    // init, storage
    extern const Id gem_inserted;    // init, storage
    extern const Id gem_not_inserted;    // init, storage
    extern const Id vehicle_disabled_name_prose;    // init, storage
    extern const Id vehicle_destroyed_name_prose;    // init, storage
    extern const Id imagedesigner_designer_success;    // init, storage
    extern const Id imagedesigner_recipient_success;    // init, storage
    extern const Id imagedesigner_session_not_valid;    // init, storage
    extern const Id imagedesigner_not_enough_time_passed;    // init, storage
    extern const Id imagedesigner_failed_to_send_money;    // init, storage
    extern const Id imagedesigner_not_paying_enough;    // init, storage
    extern const Id imagedesigner_hair_not_valid;    // init, storage
    extern const Id imagedesigner_bald_not_valid;    // init, storage
    extern const Id imagedesigner_recip_paid;    // init, storage
    extern const Id imagedesigner_designer_was_paid;    // init, storage
    extern const Id imagedesigner_canceled_by_recip;    // init, storage
    extern const Id imagedesigner_wounded_can_not_migrate_stats;    // init, storage
    extern const Id waypoint_on_other_planet;    // init, storage
    extern const Id waypoint_in_other_space_zone;    // init, storage
    extern const Id mission_on_other_planet;    // init, storage
    extern const Id no_destroy_in_flight;    // init, storage
    extern const Id no_booster;    // init, storage
    extern const Id booster_disabled;    // init, storage
    extern const Id booster_low_energy;    // init, storage
    extern const Id booster_energy_depleted;    // init, storage
    extern const Id booster_pilot_only;    // init, storage
    extern const Id booster_not_ready;    // init, storage
    extern const Id not_group_leader_for_formation;    // init, storage
    extern const Id not_a_pilot;    // init, storage
    extern const Id shipcomponentinstall_noinventory;    // init, storage
    extern const Id shipcomponentinstall_noinventorycontainer;    // init, storage
    extern const Id shipcomponentinstall_inventoryfull;    // init, storage
    extern const Id too_many_waypoints;    // init, storage

    extern const Id *const all[];
    extern const int count;
}

#endif
