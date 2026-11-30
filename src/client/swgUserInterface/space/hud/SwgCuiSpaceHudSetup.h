// SwgCuiSpaceHudSetup.h -- the CuiMediatorFactory registrations of the space HUD, made at their places in SwgCuiMediatorFactorySetup::install: "WS_ShipTargetInfo"
// (Constructor<CuiShipTargetInfo>, "/pda.ShipTargetInfo", duplicate only), "WS_ShipSelfInfo" (Constructor<CuiShipSelfInfo>, "/pda.ShipSelfInfo", duplicate
// only) and "HudSpace" (Constructor<SwgCuiHudSpace>, "/HudSpace").  The create functions of CuiShipSelfInfo (operator new(0xb8)) and of
// SwgCuiHudSpace (operator new(0x214)) are CuiMediatorFactory::Constructor<T>.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISPACEHUDSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISPACEHUDSETUP_H

namespace SwgCuiSpaceHudSetup
{
    struct MediatorNames
    {
        static const char *const ShipTargetInfo;     // "WS_ShipTargetInfo"
        static const char *const ShipSelfInfo;       // "WS_ShipSelfInfo"
        static const char *const HudSpace;           // "HudSpace"
    };
    struct PagePaths
    {
        static const char *const ShipTargetInfo;     // "/pda.ShipTargetInfo"
        static const char *const ShipSelfInfo;       // "/pda.ShipSelfInfo"
        static const char *const HudSpace;           // "/HudSpace"
    };

    // the three addConstructor calls (an existing name keeps its constructor, as CuiMediatorFactory does)
    void installMediators();
}

#endif
