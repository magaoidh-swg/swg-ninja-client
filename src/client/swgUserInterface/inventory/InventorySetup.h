// InventorySetup.h -- the inventory part of SwgCuiMediatorFactorySetup::install.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYSETUP_H

namespace InventorySetup
{
    // Adds the "Inventory" constructor to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Call it in the position
    // of the Inventory registration inside SwgCuiMediatorFactorySetup::install (after "HudSpace", before "LoadingGround").
    void registerMediators();
}

#endif
