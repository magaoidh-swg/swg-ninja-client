// SwgCuiAuctionSetup.cpp -- see SwgCuiAuctionSetup.h.
#include "SwgCuiAuctionSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiAuctionList.h"

void SwgCuiAuctionSetup::registerMediators()
{
    if (CuiMediatorFactory::findConstructor(SwgCuiAuctionList::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiAuctionList::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiAuctionList>(SwgCuiAuctionList::PagePath, true));
}
