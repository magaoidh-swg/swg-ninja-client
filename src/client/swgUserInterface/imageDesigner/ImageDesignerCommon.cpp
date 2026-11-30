// ImageDesignerCommon.cpp -- see ImageDesignerCommon.h.
#include "ImageDesignerCommon.h"

#include "CellProperty.h"
#include "CreatureObject.h"
#include "CuiStringIdsImageDesigner.h"
#include "PortalProperty.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "SwgCuiImageDesignerHost.h"
#include "UIText.h"
#include "X87Precision.h"

bool ImageDesignerCommon::watchTent(TentTimers &timers, float const deltaTimeSecs, const CreatureObject &player, const NetworkId &terminal)
{
    bool playerInCorrectCell = false;
    const CellProperty *const cellProp = player.getParentCell();
    if (cellProp)
    {
        const PortalProperty *const portalProp = cellProp->getPortalProperty();   // cell + 0x20
        if (portalProp)
        {
            const Object &owner = portalProp->getOwner();                         // portal + 4
            if (owner.getNetworkId() == terminal)
            {
                timers.timeOutsideTent = 0.0f;
                timers.lastWarnTime = 0.0f;
                playerInCorrectCell = true;
            }
        }
    }
    if (playerInCorrectCell)
        return false;

    // fld timer; fadd dt; fst timer; fcomp 30.0
    const X87::Rounder q;
    const double elapsed = q(static_cast<double>(timers.timeOutsideTent) + static_cast<double>(deltaTimeSecs));
    timers.timeOutsideTent = static_cast<float>(elapsed);
    if (elapsed > static_cast<double>(c_maxTimeOutsideTent))
    {
        SwgCuiImageDesignerHost::get().sendSystemMessage(CuiStringIdsImageDesigner::canceled_session_by_leaving_tent().localize());
        return true;
    }

    // fld 5.0; fadd last; fld timer; fcomp: warn when the stored timer is greater than last + 5
    const double nextWarn = q(static_cast<double>(c_warnTimeIncrement) + static_cast<double>(timers.lastWarnTime));
    if (static_cast<double>(timers.timeOutsideTent) > nextWarn)
    {
        timers.lastWarnTime = static_cast<float>(nextWarn);
        ProsePackage pp;
        pp.stringId = CuiStringIdsImageDesigner::return_to_tent_warning_prose();
        pp.digitInteger = static_cast<int>(q(static_cast<double>(c_maxTimeOutsideTent) - static_cast<double>(timers.lastWarnTime)));   // __ftol
        Unicode::String resultStr;
        ProsePackageManagerClient::appendTranslation(pp, resultStr);
        SwgCuiImageDesignerHost::get().sendSystemMessage(resultStr);
    }
    return false;
}

// the same helper as SwgCuiTrade's clearText
void ImageDesignerCommon::clearText(UIText &text)
{
    if (text.GetFlags() & UIText::F_PreLocalized)
        text.SetLocalText(UIString());
    else
        text.SetText(UIString());
}
