// CuiStringIdsImageDesigner.cpp -- see CuiStringIdsImageDesigner.h.
#include "CuiStringIdsImageDesigner.h"

#include "SharedStringIds.h"

namespace CuiStringIdsImageDesigner
{
    const StringId &designer_cancelled_session() { static const StringId s_id("ui_imagedesigner", "designer_cancelled_session"); return s_id; }
    const StringId &recipient_cancelled_session() { static const StringId s_id("ui_imagedesigner", "recipient_cancelled_session"); return s_id; }
    const StringId &noTarget() { static const StringId s_id("ui_imagedesigner", "noTarget"); return s_id; }
    const StringId &noSkill() { static const StringId s_id("ui_imagedesigner", "noSkill"); return s_id; }
    const StringId &ready() { static const StringId s_id("ui_imagedesigner", "ready"); return s_id; }
    const StringId &recipient_caption() { static const StringId s_id("ui_imagedesigner", "recipient_caption"); return s_id; }
    const StringId &canceled_session_by_entering_combat() { static const StringId s_id("ui_imagedesigner", "canceled_session_by_entering_combat"); return s_id; }
    const StringId &canceled_session_by_leaving_tent() { static const StringId s_id("ui_imagedesigner", "canceled_session_by_leaving_tent"); return s_id; }
    const StringId &return_to_tent_warning_prose() { static const StringId s_id("ui_imagedesigner", "return_to_tent_warning_prose"); return s_id; }

    const StringId &yes() { static const StringId s_id(SharedStringIds::yes.table, SharedStringIds::yes.name); return s_id; }
    const StringId &no() { static const StringId s_id(SharedStringIds::no.table, SharedStringIds::no.name); return s_id; }
    const StringId &imagedesigner_wounded_can_not_migrate_stats()
    {
        static const StringId s_id(SharedStringIds::imagedesigner_wounded_can_not_migrate_stats.table, SharedStringIds::imagedesigner_wounded_can_not_migrate_stats.name);
        return s_id;
    }
    const StringId &tooltip_viewer_3d_controls() { static const StringId s_id("ui", "tooltip_viewer_3d_controls"); return s_id; }
    const StringId &err_not_enough_money() { static const StringId s_id("ui_trade", "err_not_enough_money"); return s_id; }
}
