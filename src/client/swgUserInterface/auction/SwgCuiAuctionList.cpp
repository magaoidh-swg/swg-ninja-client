// SwgCuiAuctionList.cpp -- see SwgCuiAuctionList.h.
#include "SwgCuiAuctionList.h"

#include "AuctionManagerClient.h"
#include "CuiStringIdsAuction.h"
#include "SwgCuiAuctionPaneTypes.h"

const char *const SwgCuiAuctionList::MediatorName = "WS_AuctionList";
const char *const SwgCuiAuctionList::PagePath = "/Auction.AuctionList";

SwgCuiAuctionList::SwgCuiAuctionList(UIPage &page)
: SwgCuiAuctionListBase("SwgCuiAuctionList", page),
  m_lastMarketId()
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiAuctionList::~SwgCuiAuctionList()
{
}

void SwgCuiAuctionList::performActivate()
{
    AuctionManagerClient::setIsAtCommodityMarket(true);

    static const TabInfo s_tabs[5] =                                                        // built on the first call
    {
        TabInfo("SwgCuiAuctionListPaneAll", SwgCuiAuctionPaneTypes::T_all, "pageAll", CuiStringIdsAuction::list_tab_all(), false),
        TabInfo("SwgCuiAuctionListPaneMyBids", SwgCuiAuctionPaneTypes::T_myBids, "pageMyBids", CuiStringIdsAuction::list_tab_bids(), false),
        TabInfo("SwgCuiAuctionListPaneMySales", SwgCuiAuctionPaneTypes::T_mySales, "pageMySales", CuiStringIdsAuction::list_tab_sales(), false),
        TabInfo("SwgCuiAuctionListPaneAvailable", SwgCuiAuctionPaneTypes::T_available, "pageAvailable", CuiStringIdsAuction::list_tab_available(), false),
        TabInfo("SwgCuiAuctionListPaneLocation", SwgCuiAuctionPaneTypes::T_location, "pageVendorSLocation", CuiStringIdsAuction::list_tab_location(), true)
    };

    bool singlePlayer = false;
    if (AuctionManagerClient::Host *const host = AuctionManagerClient::getHost())
        singlePlayer = host->getSinglePlayer();

    if (AuctionManagerClient::getMarketObjectId().getNetworkId() != m_lastMarketId || singlePlayer)
        setTabs(s_tabs, 5);

    m_lastMarketId = AuctionManagerClient::getMarketObjectId().getNetworkId();

    SwgCuiAuctionListBase::performActivate();
}
