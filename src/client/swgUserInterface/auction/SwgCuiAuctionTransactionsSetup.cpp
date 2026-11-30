// SwgCuiAuctionTransactionsSetup.cpp -- see SwgCuiAuctionTransactionsSetup.h.
#include "SwgCuiAuctionTransactionsSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiAuctionBid.h"
#include "SwgCuiAuctionBuy.h"
#include "SwgCuiAuctionDetails.h"
#include "SwgCuiAuctionSell.h"
#include "SwgCuiVendor.h"
#include "SwgCuiVendorSetPrice.h"

namespace
{
    template <typename T> void add()
    {
        if (CuiMediatorFactory::findConstructor(T::MediatorName))
            return;
        CuiMediatorFactory::addConstructor(T::MediatorName, new CuiMediatorFactory::Constructor<T>(T::PagePath, true));
    }
}

void SwgCuiAuctionTransactionsSetup::registerMediators()
{
    add<SwgCuiAuctionBid>();
    add<SwgCuiAuctionBuy>();
    add<SwgCuiAuctionDetails>();
    add<SwgCuiAuctionSell>();
    add<SwgCuiVendor>();
    add<SwgCuiVendorSetPrice>();
}
