// SwgCuiSpaceHudSetup.cpp -- see SwgCuiSpaceHudSetup.h.
#include "SwgCuiSpaceHudSetup.h"

#include "CuiMediatorFactory.h"
#include "CuiShipInfo.h"
#include "SwgCuiHudSpace.h"

const char *const SwgCuiSpaceHudSetup::MediatorNames::ShipTargetInfo = "WS_ShipTargetInfo";
const char *const SwgCuiSpaceHudSetup::MediatorNames::ShipSelfInfo = "WS_ShipSelfInfo";
const char *const SwgCuiSpaceHudSetup::MediatorNames::HudSpace = "HudSpace";
const char *const SwgCuiSpaceHudSetup::PagePaths::ShipTargetInfo = "/pda.ShipTargetInfo";
const char *const SwgCuiSpaceHudSetup::PagePaths::ShipSelfInfo = "/pda.ShipSelfInfo";
const char *const SwgCuiSpaceHudSetup::PagePaths::HudSpace = "/HudSpace";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiSpaceHudSetup::installMediators()
{
    // in the order: WS_ShipTargetInfo and WS_ShipSelfInfo early in the list, HudSpace after HudGround
    add<CuiShipTargetInfo>(MediatorNames::ShipTargetInfo, PagePaths::ShipTargetInfo, true);
    add<CuiShipSelfInfo>(MediatorNames::ShipSelfInfo, PagePaths::ShipSelfInfo, true);
    add<SwgCuiHudSpace>(MediatorNames::HudSpace, PagePaths::HudSpace, false);
}
