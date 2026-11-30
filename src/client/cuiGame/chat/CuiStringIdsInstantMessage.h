// CuiStringIdsInstantMessage.h -- the StringIds of the instant message manager and the chat system listener.
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUISTRINGIDSINSTANTMESSAGE_H
#define SWG_CLIENT_CUIGAME_CHAT_CUISTRINGIDSINSTANTMESSAGE_H

#include "StringId.h"

// CuiStringIdsAwayFromKeyBoard: the 6 "ui_afk" ids of the translation unit that are not declared by AwayFromKeyBoardManager.h
namespace CuiStringIdsAwayFromKeyBoard
{
    const StringId &away_from_keyboard_automatic_disabled();
    const StringId &away_from_keyboard_automatic_time_many();
    const StringId &away_from_keyboard_automatic_time_one();
    const StringId &away_from_keyboard_automatic_time_invalid();
    const StringId &away_from_keyboard_off();
    const StringId &away_from_keyboard_on();
}

// CuiStringIdsInstantMessage (18 ids): the instant message results of the string table "ui"
namespace CuiStringIdsInstantMessage
{
    const StringId &im_bad_target_format();
    const StringId &im_failed_insufficient_privs_prose();
    const StringId &im_failed_unknown_prose();
    const StringId &im_message_dupe_discarded_prose();
    const StringId &im_messages_sent();
    const StringId &im_no_message();
    const StringId &im_no_reply_target();
    const StringId &im_no_retell_target();
    const StringId &im_no_targets();
    const StringId &im_recipient_ignored_prose();
    const StringId &im_recipient_invalid_prose();
    const StringId &im_recipient_offline_prose();
    const StringId &im_tell_usage();
    const StringId &im_received_brief_prose();
    const StringId &im_received_prose();
    const StringId &im_success_prose();
    const StringId &im_success_reply_prose();
    const StringId &im_ttell_no_target();
}

#endif
