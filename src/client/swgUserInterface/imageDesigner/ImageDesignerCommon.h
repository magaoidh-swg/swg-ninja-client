// ImageDesignerCommon.h -- code that both image designer windows contain a copy of: the watch on the player leaving the building of the terminal, the "clear a UIText" helper and
// the doll teardown order.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_IMAGEDESIGNERCOMMON_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_IMAGEDESIGNERCOMMON_H

#include "NetworkId.h"

class CreatureObject;
class UIText;

namespace ImageDesignerCommon
{
    struct TentTimers
    {
        TentTimers() : timeOutsideTent(0.0f), lastWarnTime(0.0f) {}
        float timeOutsideTent;     // seconds the player has been outside the building of the terminal
        float lastWarnTime;        // the value of timeOutsideTent at the last warning (multiples of the warn increment)
    };

    const float c_maxTimeOutsideTent = 30.0f;
    const float c_warnTimeIncrement = 5.0f;

    // The player is in the building (cell owner) of `terminal`: the timers are reset.  Otherwise the time outside grows by the frame time: more than 30 seconds sends the
    // "canceled_session_by_leaving_tent" system message and returns true (the window closes itself); every further 5 seconds sends the "return_to_tent_warning_prose" system
    // message with the whole seconds left.
    bool watchTent(TentTimers &timers, float deltaTimeSecs, const CreatureObject &player, const NetworkId &terminal);

    // UIText::Clear
    void clearText(UIText &text);
}

#endif
