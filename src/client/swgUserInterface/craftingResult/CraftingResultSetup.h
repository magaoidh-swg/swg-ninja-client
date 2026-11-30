// CraftingResultSetup.h -- the crafting result part of SwgCuiMediatorFactorySetup::install.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTINGRESULTSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_CRAFTINGRESULTSETUP_H

namespace CraftingResultSetup
{
    // Adds the four constructors above to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Call it between the
    // "WS_CraftAssembly" and "WS_CraftDraft" registrations (Customize) and after "WS_CraftDraft" (Experiment, Option, Summary) inside SwgCuiMediatorFactorySetup::install,
    // or once after the package registered its two: the factory map is ordered by name, so the call position does not change the behaviour.
    void registerMediators();
}

#endif
