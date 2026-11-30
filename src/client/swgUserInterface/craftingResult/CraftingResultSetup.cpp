// CraftingResultSetup.cpp -- see CraftingResultSetup.h.
#include "CraftingResultSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiCraftCustomize.h"
#include "SwgCuiCraftExperiment.h"
#include "SwgCuiCraftOption.h"
#include "SwgCuiCraftSummary.h"

namespace
{
    template <typename T>
    void registerOne()
    {
        if (CuiMediatorFactory::findConstructor(T::MediatorName))
            return;
        CuiMediatorFactory::addConstructor(T::MediatorName, new CuiMediatorFactory::Constructor<T>(T::PagePath, true));
    }
}

void CraftingResultSetup::registerMediators()
{
    registerOne<SwgCuiCraftCustomize>();         // Constructor vtable 0x15ee... ("WS_CraftCustomize")
    registerOne<SwgCuiCraftExperiment>();
    registerOne<SwgCuiCraftOption>();
    registerOne<SwgCuiCraftSummary>();
}
