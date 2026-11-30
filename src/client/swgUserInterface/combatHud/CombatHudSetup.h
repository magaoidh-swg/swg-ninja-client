// CombatHudSetup.h -- the combat HUD part of SwgCuiMediatorFactorySetup::install and the install of the services the combat HUD needs.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_COMBATHUDSETUP_H

namespace CombatHudSetup
{
    // Adds the "WS_NetStatus" constructor to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Call it in the
    // position of the NetStatus registration inside SwgCuiMediatorFactorySetup::install (after "WS_Opt", before "WS_Holocron").
    void registerMediators();
}

#endif
