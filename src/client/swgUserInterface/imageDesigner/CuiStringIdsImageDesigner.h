// CuiStringIdsImageDesigner.h -- the StringIds of the "ui_imagedesigner" string table that the image designer windows use, and the "ui" StringIds yes / no they show.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_CUISTRINGIDSIMAGEDESIGNER_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_CUISTRINGIDSIMAGEDESIGNER_H

#include "StringId.h"

namespace CuiStringIdsImageDesigner
{
    const StringId &designer_cancelled_session();            // ui_imagedesigner:designer_cancelled_session
    const StringId &recipient_cancelled_session();           // ui_imagedesigner:recipient_cancelled_session
    const StringId &noTarget();                              // ui_imagedesigner:noTarget
    const StringId &noSkill();                               // ui_imagedesigner:noSkill
    const StringId &ready();                                 // ui_imagedesigner:ready
    const StringId &recipient_caption();                     // ui_imagedesigner:recipient_caption
    const StringId &canceled_session_by_entering_combat();   // ui_imagedesigner:canceled_session_by_entering_combat
    const StringId &canceled_session_by_leaving_tent();      // ui_imagedesigner:canceled_session_by_leaving_tent
    const StringId &return_to_tent_warning_prose();          // ui_imagedesigner:return_to_tent_warning_prose

    const StringId &yes();                                   // ui:yes (SharedStringIds::yes)
    const StringId &no();                                    // ui:no (SharedStringIds::no)
    const StringId &imagedesigner_wounded_can_not_migrate_stats();   // shared:imagedesigner_wounded_can_not_migrate_stats
    const StringId &tooltip_viewer_3d_controls();            // ui:tooltip_viewer_3d_controls
    const StringId &err_not_enough_money();                  // ui_trade:err_not_enough_money
}

#endif
