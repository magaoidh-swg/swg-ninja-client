// SwgCuiVendor.cpp -- see SwgCuiVendor.h.
#include "SwgCuiVendor.h"

#include "AuctionManagerClient.h"
#include "CuiStringIdsAuction.h"
#include "SwgCuiAuctionPaneTypes.h"

const char *const SwgCuiVendor::MediatorName = "WS_Vendor";
const char *const SwgCuiVendor::PagePath = "/Auction.AuctionList";

namespace
{
    // the tab table: the owner's tabs start at entry 0, a customer's at entry 3; it is built by the first call
    const SwgCuiAuctionListBase::TabInfo *tabTable(bool owner)
    {
        static const SwgCuiAuctionListBase::TabInfo s_tabs[6] =
        {
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneSellerSelling", SwgCuiAuctionPaneTypes::T_vendorSellerSelling, "pageVendorSSelling", CuiStringIdsAuction::list_tab_vendor_seller_selling(), false),
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneSellerOffers", SwgCuiAuctionPaneTypes::T_vendorSellerOffers, "pageVendorSOffers", CuiStringIdsAuction::list_tab_vendor_seller_offers(), false),
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneSellerStockroom", SwgCuiAuctionPaneTypes::T_vendorSellerStockroom, "pageVendorSStock", CuiStringIdsAuction::list_tab_vendor_seller_stockroom(), false),
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneBuyerSelling", SwgCuiAuctionPaneTypes::T_vendorBuyerSelling, "pageVendorBSelling", CuiStringIdsAuction::list_tab_vendor_buyer_selling(), false),
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneBuyerOffers", SwgCuiAuctionPaneTypes::T_vendorBuyerOffers, "pageVendorBOffers", CuiStringIdsAuction::list_tab_vendor_buyer_offers(), false),
            SwgCuiAuctionListBase::TabInfo("SwgCuiVendorPaneAvailable", SwgCuiAuctionPaneTypes::T_available, "pageAvailable", CuiStringIdsAuction::list_tab_available(), false)
        };
        return owner ? s_tabs : s_tabs + 3;
    }
}

const SwgCuiAuctionListBase::TabInfo *SwgCuiVendor::getOwnerTabs() { return tabTable(true); }
const SwgCuiAuctionListBase::TabInfo *SwgCuiVendor::getCustomerTabs() { return tabTable(false); }

SwgCuiVendor::SwgCuiVendor(UIPage &page)
: SwgCuiAuctionListBase("SwgCuiVendor", page),
  m_haveLastMarket(false),
  m_lastWasOwner(false),
  m_lastMarketId()
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiVendor::~SwgCuiVendor()
{
}

// the tabs are rebuilt when the window is activated for another market or when the player is the owner of the vendor now and was not (or the other way round)
void SwgCuiVendor::performActivate()
{
    bool playerOwns = false;
    AuctionManagerClient::isAtVendor(playerOwns);                                           // the result is the out flag

    const NetworkId &market = AuctionManagerClient::getMarketObjectId().getNetworkId();
    const bool sameKind = m_haveLastMarket && (m_lastWasOwner == playerOwns);
    if (!(sameKind && !(market != m_lastMarketId)))                                         // operator!=: skipped only when the same market is reopened in the same role
        setTabs(playerOwns ? getOwnerTabs() : getCustomerTabs(), 3);

    m_lastMarketId = market;
    m_haveLastMarket = true;
    m_lastWasOwner = playerOwns;

    SwgCuiAuctionListBase::performActivate();
}
