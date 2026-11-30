// InventorySetup.cpp -- see InventorySetup.h.
#include "InventorySetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiInventory.h"

void InventorySetup::registerMediators()
{
    if (CuiMediatorFactory::findConstructor(SwgCuiInventory::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiInventory::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiInventory>(SwgCuiInventory::PagePath, false));
}
