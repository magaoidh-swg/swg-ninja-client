// SwgCuiAuctionSetup.h -- the CuiMediatorFactory registration of the bazaar list window.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONSETUP_H

namespace SwgCuiAuctionSetup
{
    void registerMediators();     // idempotent: a name that is already registered is left alone
}

#endif
