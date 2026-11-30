// SwgCuiVendor.h -- the vendor terminal window ("WS_Vendor", page "/Auction.AuctionList"): the list base with the three tabs of the vendor's owner (selling, offers,
// stockroom) or the three tabs of a customer (selling, offers, available).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIVENDOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIVENDOR_H

#include "SwgCuiAuctionListBase.h"

class SwgCuiVendor : public SwgCuiAuctionListBase
{
public:
    static const char *const MediatorName;      // "WS_Vendor"
    static const char *const PagePath;          // "/Auction.AuctionList"

    explicit SwgCuiVendor(UIPage &page);

    const NetworkId &getLastMarketId() const { return m_lastMarketId; }
    bool getHaveLastMarket() const { return m_haveLastMarket; }
    bool getLastWasOwner() const { return m_lastWasOwner; }

    // the tab tables of the owner and of a customer: three entries each
    static const TabInfo *getOwnerTabs();
    static const TabInfo *getCustomerTabs();

protected:
    virtual ~SwgCuiVendor();
    virtual void performActivate();

private:
    SwgCuiVendor(const SwgCuiVendor &);
    SwgCuiVendor &operator=(const SwgCuiVendor &);

    bool m_haveLastMarket;                      // +0xd8
    bool m_lastWasOwner;                        // +0xd9
    NetworkId m_lastMarketId;                   // +0xe0
};

#endif
