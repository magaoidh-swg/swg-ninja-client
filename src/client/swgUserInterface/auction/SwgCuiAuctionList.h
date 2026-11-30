// SwgCuiAuctionList.h -- the bazaar terminal window ("WS_AuctionList", page "/Auction.AuctionList"): the list base with the five bazaar tabs.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLIST_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLIST_H

#include "SwgCuiAuctionListBase.h"

class SwgCuiAuctionList : public SwgCuiAuctionListBase
{
public:
    static const char *const MediatorName;      // "WS_AuctionList"
    static const char *const PagePath;          // "/Auction.AuctionList"

    explicit SwgCuiAuctionList(UIPage &page);

    const NetworkId &getLastMarketId() const { return m_lastMarketId; }

protected:
    virtual ~SwgCuiAuctionList();
    virtual void performActivate();

private:
    SwgCuiAuctionList(const SwgCuiAuctionList &);
    SwgCuiAuctionList &operator=(const SwgCuiAuctionList &);

    NetworkId m_lastMarketId;                   // +0xd8
};

#endif
