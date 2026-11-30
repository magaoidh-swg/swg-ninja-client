// CuiStringIdsTrade.h -- the StringIds of the "ui_trade" string table that ClientSecureTradeManager and the trade UI uses (20 ids).
//
#ifndef SWG_CLIENT_GAME_COMMERCE_CUISTRINGIDSTRADE_H
#define SWG_CLIENT_GAME_COMMERCE_CUISTRINGIDSTRADE_H

#include "StringId.h"

namespace CuiStringIdsTrade
{
    const StringId &start_fail_target_not_player();
    const StringId &start_fail_target_ship();
    const StringId &err_not_enough_money_prose();
    const StringId &err_not_enough_money();
    const StringId &target_lost();
    const StringId &out_of_range_prose();
    const StringId &start_fail_target_other_prose();
    const StringId &add_item_failed_prose();
    const StringId &request_player_unreachable_no_obj();
    const StringId &request_player_unreachable_prose();
    const StringId &request_player_denied_no_obj();
    const StringId &request_player_denied_prose();
    const StringId &request_player_busy_no_obj();
    const StringId &request_player_busy_prose();
    const StringId &complete();
    const StringId &request_sent_prose();
    const StringId &requested_prose();
    const StringId &waiting_complete_prose();
    const StringId &acceptable_other();
    const StringId &aborted();
}

#endif
