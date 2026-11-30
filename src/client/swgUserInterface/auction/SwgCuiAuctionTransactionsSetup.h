// SwgCuiAuctionTransactionsSetup.h -- the CuiMediatorFactory registrations of the buy / bid / details / sell / vendor windows (package).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTRANSACTIONSSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTRANSACTIONSSETUP_H

namespace SwgCuiAuctionTransactionsSetup
{
    // idempotent: a name that already has a constructor keeps it
    void registerMediators();
}

#endif
