// ClientStringIds.cpp -- see ClientStringIds.h.  The image builds the objects in static initialisers; they are
// function-local statics here so no initialisation order dependence on the StringId class exists.
#include "ClientStringIds.h"

namespace
{
    const char *const s_table = "client";
}

#define SWG_CLIENT_STRING_ID(name)                                                                                           \
    const StringId &ClientStringIds::name()                                                                                  \
    {                                                                                                                        \
        static const StringId id(s_table, #name);                                                                            \
        return id;                                                                                                           \
    }

SWG_CLIENT_STRING_ID(resource_type_label_prose)
SWG_CLIENT_STRING_ID(input_scheme_confirm_reset_prose)
SWG_CLIENT_STRING_ID(group_auto_invite_reject_prose)
SWG_CLIENT_STRING_ID(group_auto_invite_reject)
SWG_CLIENT_STRING_ID(group_invite)
SWG_CLIENT_STRING_ID(follow_start_prose)
SWG_CLIENT_STRING_ID(follow_stop_prose)
SWG_CLIENT_STRING_ID(enemy_flags)
SWG_CLIENT_STRING_ID(no_enemy_flags)
SWG_CLIENT_STRING_ID(too_many_commands_queued)
SWG_CLIENT_STRING_ID(too_many_commands_queued_generic)
SWG_CLIENT_STRING_ID(near_zone_edge)
SWG_CLIENT_STRING_ID(autopilot_obstacle)
SWG_CLIENT_STRING_ID(group_space_launch_invite)
SWG_CLIENT_STRING_ID(group_space_launch_cannot_be_passenger)
SWG_CLIENT_STRING_ID(you_cannot_log_out_while_in_combat)

#undef SWG_CLIENT_STRING_ID
