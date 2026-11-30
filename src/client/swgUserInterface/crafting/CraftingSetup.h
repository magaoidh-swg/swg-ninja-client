// CraftingSetup.h -- the crafting part of SwgCuiMediatorFactorySetup::install.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGSETUP_H

namespace CraftingSetup
{
    // Add the "WS_CraftAssembly" / "WS_CraftDraft" constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Call
    // registerAssembly where install registers WS_CraftAssembly (after "WS_ControlsMenu"), registerDraft where it registers WS_CraftDraft (after WS_CraftCustomize),
    // or registerMediators for both in that order.
    void registerAssembly();
    void registerDraft();
    void registerMediators();
}

#endif
