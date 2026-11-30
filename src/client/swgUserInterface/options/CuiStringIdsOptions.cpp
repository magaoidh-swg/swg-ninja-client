// CuiStringIdsOptions.cpp -- see CuiStringIdsOptions.h.
#include "CuiStringIdsOptions.h"

namespace CuiStringIdsOptions
{
    const StringId &away_from_keyboard_never() { static const StringId s_id("ui_opt", "away_from_keyboard_never"); return s_id; }
    const StringId &confirm_modal_chat() { static const StringId s_id("ui_opt", "confirm_modal_chat"); return s_id; }
    const StringId &confirm_modeless_chat() { static const StringId s_id("ui_opt", "confirm_modeless_chat"); return s_id; }
    const StringId &confirm_reset_defaults_prose() { static const StringId s_id("ui_opt", "confirm_reset_defaults_prose"); return s_id; }
    const StringId &sound_cache_size_16() { static const StringId s_id("ui_opt_sound", "sound_cache_size_16"); return s_id; }
    const StringId &sound_cache_size_32() { static const StringId s_id("ui_opt_sound", "sound_cache_size_32"); return s_id; }
    const StringId &sound_cache_size_64() { static const StringId s_id("ui_opt_sound", "sound_cache_size_64"); return s_id; }
    const StringId &sound_set_provider_error() { static const StringId s_id("ui_opt_sound", "sound_set_provider_error"); return s_id; }
    const StringId &confirm_keymap_reset() { static const StringId s_id("ui_opt", "confirm_keymap_reset"); return s_id; }
    const StringId &confirm_keymap_chat_clash() { static const StringId s_id("ui_opt", "confirm_keymap_chat_clash"); return s_id; }
    const StringId &invalid_command_type() { static const StringId s_id("ui_opt", "invalid_command_type"); return s_id; }
}
