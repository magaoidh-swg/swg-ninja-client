// SwgCuiTradeSetup.cpp -- see SwgCuiTradeSetup.h.
#include "SwgCuiTradeSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiResourceSplitter.h"
#include "SwgCuiTrade.h"

const char *const SwgCuiTradeSetup::MediatorNames::Trade = "WS_Trade";
const char *const SwgCuiTradeSetup::MediatorNames::ResourceSplitter = "ResourceSplitter";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiTradeSetup::installMediators()
{
    add<SwgCuiTrade>(MediatorNames::Trade, "/pda.trade", true);
    add<SwgCuiResourceSplitter>(MediatorNames::ResourceSplitter, "/pda.SplitResource.main", false);
}
