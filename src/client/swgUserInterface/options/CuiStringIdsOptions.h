// CuiStringIdsOptions.h -- the StringIds of the string tables "ui_opt" and "ui_opt_sound" (the options screens). The "ui_alarm" ids are CuiStringIdsAlarm (game/command).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_CUISTRINGIDSOPTIONS_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_CUISTRINGIDSOPTIONS_H

#include "StringId.h"

namespace CuiStringIdsOptions
{
    const StringId &away_from_keyboard_never();
    const StringId &confirm_modal_chat();
    const StringId &confirm_modeless_chat();
    const StringId &confirm_reset_defaults_prose();
    const StringId &sound_cache_size_16();
    const StringId &sound_cache_size_32();
    const StringId &sound_cache_size_64();
    const StringId &sound_set_provider_error();
    const StringId &confirm_keymap_reset();
    const StringId &confirm_keymap_chat_clash();
    const StringId &invalid_command_type();
}

#endif
