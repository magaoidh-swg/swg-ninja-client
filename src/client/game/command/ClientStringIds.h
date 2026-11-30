// ClientStringIds.h -- the StringIds of the "client" string table that the command queue code (and its neighbours in the
// image) construct at startup.
//
#ifndef SWG_CLIENT_GAME_COMMAND_CLIENTSTRINGIDS_H
#define SWG_CLIENT_GAME_COMMAND_CLIENTSTRINGIDS_H

#include "StringId.h"

namespace ClientStringIds
{
    const StringId &resource_type_label_prose();
    const StringId &input_scheme_confirm_reset_prose();
    const StringId &group_auto_invite_reject_prose();
    const StringId &group_auto_invite_reject();
    const StringId &group_invite();
    const StringId &follow_start_prose();
    const StringId &follow_stop_prose();
    const StringId &enemy_flags();
    const StringId &no_enemy_flags();
    const StringId &too_many_commands_queued();
    const StringId &too_many_commands_queued_generic();
    const StringId &near_zone_edge();
    const StringId &autopilot_obstacle();
    const StringId &group_space_launch_invite();
    const StringId &group_space_launch_cannot_be_passenger();
    const StringId &you_cannot_log_out_while_in_combat();
}

#endif
