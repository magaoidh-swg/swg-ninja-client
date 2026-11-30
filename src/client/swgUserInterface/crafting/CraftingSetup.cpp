// CraftingSetup.cpp -- see CraftingSetup.h.
#include "CraftingSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiCraftAssembly.h"
#include "SwgCuiCraftDraft.h"

void CraftingSetup::registerAssembly()
{
    if (CuiMediatorFactory::findConstructor(SwgCuiCraftAssembly::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiCraftAssembly::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiCraftAssembly>(SwgCuiCraftAssembly::PagePath, true));
}

void CraftingSetup::registerDraft()
{
    if (CuiMediatorFactory::findConstructor(SwgCuiCraftDraft::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiCraftDraft::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiCraftDraft>(SwgCuiCraftDraft::PagePath, true));
}

void CraftingSetup::registerMediators()
{
    registerAssembly();
    registerDraft();
}
