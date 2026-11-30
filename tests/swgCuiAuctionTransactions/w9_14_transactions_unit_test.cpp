// w9_14_transactions_unit_test -- behaviour of the bazaar windows (SwgCuiAuctionBid, SwgCuiAuctionBuy, SwgCuiAuctionDetails, SwgCuiVendorSetPrice, SwgCuiVendor and the
// factory registrations) with expectations derived by hand from the behaviour of the original client.  The commodities client is the REAL AuctionManagerClient
// (its transceivers drive the windows, the messages it sends are compared with the BidAuctionMessage bytes), CuiMessageBox and CuiMediatorFactory are the real
// classes; the list panes are recording stand-ins.
#include "TestHarness.h"
#include "Fatal.h"
#include "TransactionsTestSupport.h"

#include "AuctionMessages.h"
#include "SwgCuiAuctionBid.h"
#include "SwgCuiAuctionBuy.h"
#include "SwgCuiAuctionDetails.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "SwgCuiAuctionTransactionsSetup.h"
#include "SwgCuiVendor.h"
#include "SwgCuiVendorSetPrice.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIText.h"

#include <windows.h>
#include <cstdio>
#include <cstring>

using namespace TxTest;
typedef AuctionManagerClient AMC;

namespace
{
    std::vector<uint8_t> bytesOf(const GameNetworkMessage &m)
    {
        const Archive::ByteStream b = m.pack();
        return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize());
    }

    void setBox(UITextbox *box, const char *text) { box->SetLocalText(W(text)); }

    // ---- SwgCuiAuctionBid ----------------------------------------------------------------------------------------------------------------------------
    void testBidSuggestions()
    {
        std::printf("-- SwgCuiAuctionBid: the suggested bid and proxy bid\n");
        TxFixture f;
        UIPage *const page = loadPage(bidPageXml(), "bid");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAuctionBid *const bid = new SwgCuiAuctionBid(*page);
        bid->fetch();
        CHECK(bid->getTextItemName() && bid->getTextHighBid() && bid->getTextboxBid() && bid->getTextboxProxyBid() && bid->getButtonCancel() && bid->getButtonOk());
        CHECK(bid->getMessageBox() == nullptr);

        // bid = high + max(10, high * 10 / 100), proxy = high + max(20, high * 20 / 100) (the integer divisions truncate): the cmp / cmovg
        struct Row { int high, bid, proxy; };
        const Row rows[] = { { 0, 10, 20 }, { 5, 15, 25 }, { 99, 109, 119 }, { 100, 110, 120 }, { 101, 111, 121 }, { 199, 218, 238 }, { 1000, 1100, 1200 }, { 123456, 135801, 148147 } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            const int64_t id = 1000 + static_cast<int64_t>(i);
            addAuction(header(id, rows[i].high, false));
            AMC::setAuctionToBidOn(NetworkId(id));
            bid->activate();
            CHECK(bid->isActive());
            CHECK_EQ(bid->getHighBid(), rows[i].high);
            CHECK_EQ(N(bid->getTextHighBid()->GetLocalText()), std::to_string(rows[i].high));
            CHECK_EQ(N(bid->getTextboxBid()->GetLocalText()), std::to_string(rows[i].bid));
            CHECK_EQ(N(bid->getTextboxProxyBid()->GetLocalText()), std::to_string(rows[i].proxy));
            const AuctionManagerClientData *const data = AMC::findAuction(NetworkId(id));
            Unicode::String expectedName;
            if (data)
                data->constructLocalizedName(expectedName);
            CHECK(bid->getTextItemName()->GetLocalText() == expectedName);
            bid->deactivate();
            CHECK(!bid->isActive());
        }

        // an instant sale is bought through WS_AuctionBuy: the bid window closes itself (data + 0x28 != 0)
        addAuction(header(2000, 50, true));
        AMC::setAuctionToBidOn(NetworkId(2000));
        bid->activate();
        CHECK(!bid->isActive());

        // an unknown id: "bad bid id" and the window closes
        AMC::setAuctionToBidOn(NetworkId(3000));
        bid->activate();
        CHECK(!bid->isActive());
        bid->release();
    }

    void testBidOk()
    {
        std::printf("-- SwgCuiAuctionBid: ok, the response, the container warning, close\n");
        TxFixture f;
        UIPage *const page = loadPage(bidPageXml(), "bid");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAuctionBid *const bid = new SwgCuiAuctionBid(*page);
        bid->fetch();
        addAuction(header(1500, 100, false));
        AMC::setAuctionToBidOn(NetworkId(1500));
        bid->activate();
        CHECK(bid->isActive());
        f.host.cash = 100;
        f.host.bank = 100;

        const int boxes0 = CuiMessageBox::getModalMessageBoxCount();
        // the bid must beat the high bid (value <= highBid is rejected)
        setBox(bid->getTextboxBid(), "100");
        setBox(bid->getTextboxProxyBid(), "120");
        bid->ok();
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes0 + 1);
        CHECK(f.amcHost.sent.empty());
        CHECK(bid->getMessageBox() == nullptr);
        CHECK(bid->isActive());

        // the proxy bid must be covered by cash + bank
        setBox(bid->getTextboxBid(), "150");
        setBox(bid->getTextboxProxyBid(), "201");
        bid->ok();
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes0 + 2);
        CHECK(f.amcHost.sent.empty());

        // 200 is exactly cash + bank: accepted, the BidAuctionMessage goes out reliably and the waiting box opens
        setBox(bid->getTextboxBid(), "150");
        setBox(bid->getTextboxProxyBid(), "200");
        bid->ok();
        CHECK_EQ(static_cast<int>(f.amcHost.sent.size()), 1);
        if (!f.amcHost.sent.empty())
        {
            CHECK(f.amcHost.sent[0].reliable);
            CHECK(f.amcHost.sent[0].bytes == bytesOf(BidAuctionMessage(1500, 150, 200)));
        }
        CHECK(bid->getMessageBox() != nullptr);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes0 + 3);

        // a rejected answer shows its text and keeps the window; the waiting box is gone
        AMC::receiveBidResponse(NetworkId(1500), AMC::ar_BID_REJECTED);
        CHECK(bid->getMessageBox() == nullptr);
        CHECK(bid->isActive());

        // an accepted bid (code 0) closes the window
        setBox(bid->getTextboxBid(), "150");
        setBox(bid->getTextboxProxyBid(), "200");
        bid->ok();
        CHECK_EQ(static_cast<int>(f.amcHost.sent.size()), 2);
        AMC::receiveBidResponse(NetworkId(1500), AMC::ar_OK);
        CHECK(!bid->isActive());
        CHECK(bid->getMessageBox() == nullptr);

        // an auction that vanished: "invalid item" and the window closes
        bid->activate();
        CHECK(bid->isActive());
        dropAuction(1500);
        setBox(bid->getTextboxBid(), "150");
        setBox(bid->getTextboxProxyBid(), "200");
        const size_t sentBefore = f.amcHost.sent.size();
        bid->ok();
        CHECK_EQ(f.amcHost.sent.size(), sentBefore);
        CHECK(!bid->isActive());

        // the container warning: the first update for a container item (0x2005 / 0x2015) opens an info box and remembers the id, the second does nothing
        addAuction(header(1600, 100, false, 0x2005));
        AMC::setAuctionToBidOn(NetworkId(1600));
        bid->activate();
        const int boxes1 = CuiMessageBox::getModalMessageBoxCount();
        bid->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 1);
        CHECK(CuiAuctionManager::getLastContainerItemId() == NetworkId(1600));
        bid->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 1);
        // a plain item: the id is remembered, no box
        addAuction(header(1601, 100, false, 0x1234));
        AMC::setAuctionToBidOn(NetworkId(1601));
        bid->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 1);
        CHECK(CuiAuctionManager::getLastContainerItemId() == NetworkId(1601));
        // the wearable container type 0x2015 warns too
        addAuction(header(1602, 100, false, 0x2015));
        AMC::setAuctionToBidOn(NetworkId(1602));
        bid->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 2);

        // close forgets the container item (NetworkId::cms_invalid)
        bid->close();
        CHECK(CuiAuctionManager::getLastContainerItemId() == NetworkId::cms_invalid);
        bid->release();
    }

    // ---- SwgCuiAuctionBuy ----------------------------------------------------------------------------------------------------------------------------
    void testBuy()
    {
        std::printf("-- SwgCuiAuctionBuy\n");
        TxFixture f;
        UIPage *const page = loadPage(buyPageXml(), "buy");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAuctionBuy *const buy = new SwgCuiAuctionBuy(*page);
        buy->fetch();
        CHECK(buy->getTextItemName() && buy->getTextInstant() && buy->getButtonCancel() && buy->getButtonOk());

        // only an instant sale is bought here; an auction closes the window
        addAuction(header(2100, 750, false));
        AMC::setAuctionToBidOn(NetworkId(2100));
        buy->activate();
        CHECK(!buy->isActive());

        addAuction(header(2200, 1234, true));
        AMC::setAuctionToBidOn(NetworkId(2200));
        buy->activate();
        CHECK(buy->isActive());
        CHECK_EQ(buy->getPrice(), 1234);
        CHECK_EQ(N(buy->getTextInstant()->GetLocalText()), std::string("1234"));
        CHECK(buy->getTextInstant()->IsVisible());

        const int boxes0 = CuiMessageBox::getModalMessageBoxCount();
        // not enough money: the error box, no message, the window stays
        f.host.cash = 1000;
        f.host.bank = 233;
        buy->ok();
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes0 + 1);
        CHECK(f.amcHost.sent.empty());
        CHECK(buy->isActive());

        // exactly enough: BidAuctionMessage(id, price, price), the waiting box
        f.host.bank = 234;
        buy->ok();
        CHECK_EQ(static_cast<int>(f.amcHost.sent.size()), 1);
        if (!f.amcHost.sent.empty())
            CHECK(f.amcHost.sent[0].bytes == bytesOf(BidAuctionMessage(2200, 1234, 1234)));
        CHECK(buy->getMessageBox() != nullptr);

        // the answer closes the waiting box; code 0 closes the window
        AMC::receiveBidResponse(NetworkId(2200), AMC::ar_BID_REJECTED);
        CHECK(buy->getMessageBox() == nullptr);
        CHECK(buy->isActive());
        buy->ok();
        AMC::receiveBidResponse(NetworkId(2200), AMC::ar_OK);
        CHECK(!buy->isActive());

        // the money is read before the auction is looked up: an unknown auction gives the "invalid item" box (no message) and closes the window
        // (the accepted purchase above moved the auction to another list of the client, so the test selects an id nobody knows)
        addAuction(header(2250, 10, true));
        AMC::setAuctionToBidOn(NetworkId(2250));
        buy->activate();
        CHECK(buy->isActive());
        AMC::setAuctionToBidOn(NetworkId(9999));                  // the change message closes the window ("bad bid id")
        CHECK(!buy->isActive());
        const size_t sentBefore = f.amcHost.sent.size();
        const int boxes2 = CuiMessageBox::getModalMessageBoxCount();
        buy->ok();
        CHECK_EQ(f.amcHost.sent.size(), sentBefore);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes2 + 1);

        // the container warning and close behave like the bid window's
        addAuction(header(2300, 10, true, 0x2015));
        AMC::setAuctionToBidOn(NetworkId(2300));
        buy->activate();
        const int boxes1 = CuiMessageBox::getModalMessageBoxCount();
        buy->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 1);
        buy->update(0.0f);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes1 + 1);
        buy->close();
        CHECK(CuiAuctionManager::getLastContainerItemId() == NetworkId::cms_invalid);
        buy->release();
    }

    // ---- SwgCuiVendorSetPrice -------------------------------------------------------------------------------------------------------------------------
    void testVendorSetPrice()
    {
        std::printf("-- SwgCuiVendorSetPrice\n");
        TxFixture f;
        UIPage *const page = loadPage(setPricePageXml(), "price");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiVendorSetPrice *const window = new SwgCuiVendorSetPrice(*page);
        window->fetch();
        CHECK(window->getTextItemName() && window->getTextboxPrice() && window->getButtonCancel() && window->getButtonOk());

        // an auction (not an instant sale) closes the window
        addAuction(header(3100, 400, false));
        AMC::setAuctionToSetPriceOn(NetworkId(3100));
        window->activate();
        CHECK(!window->isActive());

        addAuction(header(3200, 4321, true));
        AMC::setAuctionToSetPriceOn(NetworkId(3200));
        window->activate();
        CHECK(window->isActive());
        CHECK_EQ(N(window->getTextboxPrice()->GetLocalText()), std::string("4321"));
        const AuctionManagerClientData *const data = AMC::findAuction(NetworkId(3200));
        Unicode::String expectedName;
        if (data)
            data->constructLocalizedName(expectedName);
        CHECK(window->getTextItemName()->GetLocalText() == expectedName);

        // a change of the selected item refreshes the box
        addAuction(header(3201, 77, true));
        AMC::setAuctionToSetPriceOn(NetworkId(3201));
        CHECK_EQ(N(window->getTextboxPrice()->GetLocalText()), std::string("77"));

        // Ok runs the empty function and closes: the new price is never sent in this build
        window->OnButtonPressed(window->getButtonOk());
        CHECK(!window->isActive());
        CHECK(f.amcHost.sent.empty());
        // after the deactivation the callback is gone
        setBox(window->getTextboxPrice(), "5");
        AMC::setAuctionToSetPriceOn(NetworkId(3200));
        CHECK_EQ(N(window->getTextboxPrice()->GetLocalText()), std::string("5"));

        // Cancel closes through the workspace (no workspace in the test: the window stays active until it is closed by hand)
        window->activate();
        CHECK(window->isActive());
        window->release();
    }

    // ---- SwgCuiVendor --------------------------------------------------------------------------------------------------------------------------------
    int countPanes(const FakeAuctionHost &host)
    {
        int n = 0;
        for (size_t i = 0; i < host.log.size(); ++i)
            if (host.log[i].compare(0, 11, "createPane:") == 0)
                ++n;
        return n;
    }

    void testVendor()
    {
        std::printf("-- SwgCuiVendor: the tab tables and the re-activation rule\n");
        // the two static tables (owner, customer)
        {
            const SwgCuiAuctionListBase::TabInfo *const o = SwgCuiVendor::getOwnerTabs();
            const SwgCuiAuctionListBase::TabInfo *const c = SwgCuiVendor::getCustomerTabs();
            const char *const ownerNames[3] = { "SwgCuiVendorPaneSellerSelling", "SwgCuiVendorPaneSellerOffers", "SwgCuiVendorPaneSellerStockroom" };
            const int ownerTypes[3] = { 4, 5, 6 };
            const char *const ownerPages[3] = { "pageVendorSSelling", "pageVendorSOffers", "pageVendorSStock" };
            const char *const customerNames[3] = { "SwgCuiVendorPaneBuyerSelling", "SwgCuiVendorPaneBuyerOffers", "SwgCuiVendorPaneAvailable" };
            const int customerTypes[3] = { 7, 8, 3 };
            const char *const customerPages[3] = { "pageVendorBSelling", "pageVendorBOffers", "pageAvailable" };
            for (int i = 0; i < 3; ++i)
            {
                CHECK_STR(o[i].name, ownerNames[i]);
                CHECK_EQ(o[i].type, ownerTypes[i]);
                CHECK_STR(o[i].page, ownerPages[i]);
                CHECK(!o[i].disableBuyInDetails);
                CHECK_STR(c[i].name, customerNames[i]);
                CHECK_EQ(c[i].type, customerTypes[i]);
                CHECK_STR(c[i].page, customerPages[i]);
                CHECK(!c[i].disableBuyInDetails);
            }
            CHECK(o[0].label == &CuiStringIdsAuction::list_tab_vendor_seller_selling());
            CHECK(o[2].label == &CuiStringIdsAuction::list_tab_vendor_seller_stockroom());
            CHECK(c[0].label == &CuiStringIdsAuction::list_tab_vendor_buyer_selling());
            CHECK(c[2].label == &CuiStringIdsAuction::list_tab_available());
        }

        TxFixture f;
        UIPage *const page = loadSelectingPage(vendorPageXml(), "list");
        CHECK(page != nullptr);
        if (!page)
            return;
        AMC::setMarketObjectId(NetworkId(500));
        AMC::setIsAtVendor(true, true);                        // the player owns the vendor
        f.host.playerOk = false;                               // no player object: the money read-out has nobody to show

        std::printf("   [a] constructing\n");
        SwgCuiVendor *const vendor = new SwgCuiVendor(*page);
        vendor->fetch();
        std::printf("   [b] constructed\n");
        CHECK(!vendor->getHaveLastMarket());
        vendor->activate();
        std::printf("   [c] activated\n");
        CHECK_EQ(countPanes(f.host), 3);
        {
            // the tabs are built before the base activation asks for the range of the terminal (menu type 0x2d = 45)
            bool range = false;
            for (size_t i = 0; i < f.host.log.size(); ++i)
                range = range || f.host.log[i] == "range:45";
            CHECK(range);
        }
        {
            std::vector<std::string> names;
            for (size_t i = 0; i < f.host.log.size(); ++i)
                if (f.host.log[i].compare(0, 11, "createPane:") == 0)
                    names.push_back(f.host.log[i]);
            CHECK_EQ(names.size(), static_cast<size_t>(3));
            if (names.size() == 3)
            {
                CHECK_EQ(names[0], std::string("createPane:SwgCuiVendorPaneSellerSelling:4:0"));
                CHECK_EQ(names[1], std::string("createPane:SwgCuiVendorPaneSellerOffers:5:0"));
                CHECK_EQ(names[2], std::string("createPane:SwgCuiVendorPaneSellerStockroom:6:0"));
            }
        }
        CHECK(vendor->getHaveLastMarket() && vendor->getLastWasOwner() && vendor->getLastMarketId() == NetworkId(500));

        // the same market in the same role: the tabs are kept
        std::printf("   [d] panes %zu\n", vendor->getPaneMap().size());
        vendor->deactivate();
        std::printf("   [e] deactivated\n");
        vendor->activate();
        std::printf("   [f] re-activated\n");
        CHECK_EQ(countPanes(f.host), 3);

        // the player no longer owns it (another role): the customer tabs
        vendor->deactivate();
        AMC::setIsAtVendor(true, false);
        vendor->activate();
        CHECK_EQ(countPanes(f.host), 6);
        CHECK(!vendor->getLastWasOwner());
        CHECK(f.host.log.back().find("createPane:") == std::string::npos || f.host.log.size() > 0);
        bool sawAvailable = false;
        for (size_t i = 0; i < f.host.log.size(); ++i)
            sawAvailable = sawAvailable || f.host.log[i] == "createPane:SwgCuiVendorPaneAvailable:3:0";
        CHECK(sawAvailable);

        // another market in the same role: rebuilt
        vendor->deactivate();
        AMC::setMarketObjectId(NetworkId(501));
        vendor->activate();
        CHECK_EQ(countPanes(f.host), 9);
        CHECK(vendor->getLastMarketId() == NetworkId(501));
        vendor->deactivate();
        vendor->release();
    }

    // ---- SwgCuiAuctionDetails ------------------------------------------------------------------------------------------------------------------------
    void testDetails()
    {
        std::printf("-- SwgCuiAuctionDetails\n");
        TxFixture f;
        UIPage *const page = loadPage(detailsPageXml(), "details");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAuctionDetails *const details = new SwgCuiAuctionDetails(*page);
        details->fetch();
        CHECK(details->getButtonBid() && details->getButtonRetrieve() && details->getButtonWithdraw() && details->getButtonAccept() && details->getTextAttribs());
        CHECK(details->getViewer() == nullptr);                   // the synthetic page has no 3D viewer
        CHECK(details->getBuyButtonEnabled());
        CHECK_EQ(details->getLastSecsRemaining(), -1);

        // a bazaar auction of another player: high bid, "place bid", the time remaining
        AMC::setIsAtCommodityMarket(true);
        addAuction(header(4100, 1500, false, 0x1234, 3725));
        AMC::setAuctionToView(NetworkId(4100));
        details->activate();
        CHECK(details->isActive());
        CHECK(details->getItemId() == NetworkId(4100));
        CHECK_EQ(N(details->getTextPrice()->GetLocalText()), std::string("1500"));
        CHECK_EQ(N(details->getLabelPrice()->GetLocalText()), loc("details_high_bid"));
        CHECK_EQ(N(details->getButtonBid()->GetLocalText()), loc("place_bid"));
        CHECK(details->getButtonBid()->IsVisible());
        CHECK(!details->getButtonRetrieve()->IsVisible() && !details->getButtonWithdraw()->IsVisible() && !details->getButtonAccept()->IsVisible());
        CHECK(!details->getButtonSell()->IsVisible());
        CHECK(details->getTextTime()->IsVisible());
        CHECK(!details->getTextTime()->GetLocalText().empty());
        CHECK_EQ(N(details->getTextType()->GetLocalText()), std::string("T4660"));         // the host's GameObjectTypes::getLocalizedName(0x1234)
        CHECK_EQ(N(details->getTextSeller()->GetLocalText()), std::string("seller"));
        CHECK_EQ(N(details->getTextAttribs()->GetLocalText()), loc("waiting_details"));      // no details yet: requested
        CHECK(details->getTextDesc()->GetLocalText().empty());

        // an instant sale: green price, "buy", "details_instant_sale"
        addAuction(header(4200, 99, true));
        AMC::setAuctionToView(NetworkId(4200));
        CHECK(details->getItemId() == NetworkId(4200));
        CHECK_EQ(N(details->getLabelPrice()->GetLocalText()), loc("details_instant_sale"));
        CHECK_EQ(N(details->getButtonBid()->GetLocalText()), loc("buy"));

        // the bid button: instant sale -> WS_AuctionBuy, auction -> WS_AuctionBid; the auction to bid on is set first
        details->OnButtonPressed(details->getButtonBid());
        CHECK(AMC::getAuctionToBidOn() == NetworkId(4200));
        AMC::setAuctionToView(NetworkId(4100));
        details->OnButtonPressed(details->getButtonBid());
        CHECK(AMC::getAuctionToBidOn() == NetworkId(4100));

        // next / previous walk the list
        details->OnButtonPressed(details->getButtonNext());
        details->OnButtonPressed(details->getButtonPrev());
        CHECK(details->isActive());

        // my own active sale: withdraw / accept appear, the bid button goes
        addAuction(header(4300, 10, false, 0, 100, 900, AuctionHeader::FLAG_ACTIVE));
        AMC::setAuctionToView(NetworkId(4300));
        CHECK(details->getButtonWithdraw()->IsVisible());
        CHECK(!details->getButtonBid()->IsVisible());
        CHECK(!details->getButtonRetrieve()->IsVisible());
        CHECK_EQ(N(details->getButtonWithdraw()->GetLocalText()), loc("withdraw"));

        // a finished auction I won: retrieve
        {
            // the high bidder is the player and the auction is not active
            NetAuctionItemDataHeader won = header(4400, 10, false, 0, 100, 77, 0);
            won.highBidderId = 900;
            addAuction(won);
        }
        AMC::setAuctionToView(NetworkId(4400));
        CHECK(details->getButtonRetrieve()->IsVisible());
        CHECK(!details->getButtonBid()->IsVisible() && !details->getButtonWithdraw()->IsVisible());

        // at a vendor: price label, no time, "buy" on the button, stockroom items can be sold
        details->deactivate();
        CHECK(details->getItemId() == NetworkId::cms_invalid);
        AMC::setIsAtVendor(true, true);
        addAuction(header(4500, 250, true, 0, 100, 77, AuctionHeader::FLAG_ACTIVE));
        AMC::setAuctionToView(NetworkId(4500));
        details->activate();
        CHECK_EQ(N(details->getLabelPrice()->GetLocalText()), loc("details_vendor_price"));
        CHECK(!details->getTextTime()->IsVisible());
        CHECK(!details->getButtonSell()->IsVisible());
        CHECK_EQ(N(details->getButtonBid()->GetLocalText()), loc("buy"));

        // the owner's own stock at a vendor reads "withdraw", somebody else's offer "reject"
        addAuction(header(4600, 250, true, 0, 100, 900, AuctionHeader::FLAG_ACTIVE));
        AMC::setAuctionToView(NetworkId(4600));
        CHECK(details->getButtonWithdraw()->IsVisible());
        CHECK_EQ(N(details->getButtonWithdraw()->GetLocalText()), loc("withdraw"));

        // the buy button can be turned off (SwgCuiAuctionListPane of the location tab); update() hides it
        details->setBuyButtonEnabled(false);
        CHECK(!details->getBuyButtonEnabled());
        addAuction(header(4700, 1, false));
        AMC::setIsAtCommodityMarket(true);
        AMC::setAuctionToView(NetworkId(4700));
        CHECK(details->getButtonBid()->IsVisible());
        details->update(0.1f);
        CHECK(!details->getButtonBid()->IsVisible());

        // the clock: one update of a second refreshes the remaining time, a shorter one does not
        details->setBuyButtonEnabled(true);
        details->getTextTime()->SetLocalText(W("x"));
        details->update(0.5f);
        CHECK_EQ(N(details->getTextTime()->GetLocalText()), std::string("x"));
        details->update(0.5f);
        CHECK(N(details->getTextTime()->GetLocalText()) != "x");

        // the item the list shows disappears: the window closes
        dropAuction(4700);
        details->deactivate();
        AMC::setAuctionToView(NetworkId(4700));
        details->activate();
        CHECK(!details->isActive());
        details->release();
    }

    // ---- registrations ------------------------------------------------------------------------------------------------------------------------------
    void testRegistration()
    {
        std::printf("-- SwgCuiAuctionTransactionsSetup (registrations)\n");
        installLocalization();
        CuiMediatorFactory::install();
        struct Row { const char *name; const char *path; };
        const Row rows[] = { { "WS_AuctionBid", "/Auction.AuctionBid" }, { "WS_AuctionBuy", "/Auction.AuctionBuy" }, { "WS_AuctionDetails", "/Auction.AuctionDetails" },
                             { "WS_AuctionSell", "/Auction.AuctionSell" }, { "WS_Vendor", "/Auction.AuctionList" }, { "WS_VendorSetPrice", "/Auction.AuctionsetPrice" } };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
            CHECK(CuiMediatorFactory::findConstructor(rows[i].name) == nullptr);
        SwgCuiAuctionTransactionsSetup::registerMediators();
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            CuiMediatorFactory::ConstructorBase *const c = CuiMediatorFactory::findConstructor(rows[i].name);
            CHECK(c != nullptr);
            if (c)
            {
                CHECK_EQ(c->getPath(), std::string(rows[i].path));
                CHECK(c->isDuplicateOnly());
            }
        }
        CuiMediatorFactory::ConstructorBase *const before = CuiMediatorFactory::findConstructor("WS_AuctionBid");
        SwgCuiAuctionTransactionsSetup::registerMediators();                  // a registered name keeps its constructor
        CHECK(CuiMediatorFactory::findConstructor("WS_AuctionBid") == before);
        CuiMediatorFactory::remove();
    }
}


namespace
{
    LONG WINAPI printCrash(EXCEPTION_POINTERS *info)
    {
        std::printf("CRASH %08lx at %p (module base %p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress, static_cast<void *>(GetModuleHandleA(nullptr)));
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    void printReport(int flags, const char *text) { std::printf("REPORT[%x] %s\n", flags, text); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(printCrash);
    FoundationDebug::setReportSink(printReport);
    testBidSuggestions();
    testBidOk();
    testBuy();
    testVendorSetPrice();
    testVendor();
    testDetails();
    testRegistration();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
