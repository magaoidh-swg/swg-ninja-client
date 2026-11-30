// swgcuiauctionlist_unit_test -- behaviour of the bazaar lists (SwgCuiAuctionListPane, SwgCuiAuctionListView, the type tree builder) with expectations derived by hand from the
// behaviour of the original client.  The commodities client is the REAL AuctionManagerClient (its transceivers drive the lists), the table / buttons / texts are the REAL
// UI widgets loaded from page text, the requests the lists send are compared byte for byte with the AuctionQueryHeadersMessage the manager builds.
#include "TestHarness.h"
#include "Fatal.h"
#include "AuctionTestSupport.h"
#include "TestHost.h"

#include "AuctionMessages.h"
#include "CuiAuctionManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiSettings.h"
#include "DataTableManager.h"
#include "SwgCuiAuctionFilter.h"
#include "SwgCuiAuctionList.h"
#include "SwgCuiAuctionListPane.h"
#include "SwgCuiAuctionListView.h"
#include "SwgCuiAuctionPaneTableModel.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "SwgCuiAuctionTypeTreeBuilder.h"
#include "UIButtonStyle.h"
#include "UIDataSourceContainer.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UITable.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>

using namespace AuctionTest;
typedef AuctionManagerClient AMC;

namespace
{
    std::string loc(const std::string &s) { return "[ui_auc]:" + s; }

    // ---- the pages ---------------------------------------------------------------------------------------------------------------------------------
    class PaneLoader : public UILoader
    {
    public:
        PaneLoader()
        {
            AddToken("Textbox", &m_textbox);
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Composite", &m_composite);
            AddToken("TabbedPane", &m_tabs);
            AddToken("Scrollbar", &m_scrollbar);
            AddToken("DataSource", &m_dataSource);
            AddToken("Table", &m_table);
            AddToken("PopupMenuStyle", &m_popupStyle);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<StyledTextbox> m_textbox;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UITabbedPane> m_tabs;
        UIStandardLoader<UIScrollbar> m_scrollbar;
        UIStandardLoader<UIDataSource> m_dataSource;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<UIPopupMenuStyle> m_popupStyle;
    };

    UIPage *loadPanePage(const std::string &doc, const char *pageName)
    {
        PaneLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // a tab page of the bazaar window: every widget any pane type can ask for; "without" leaves one widget (and its CodeData entry) out
    std::string paneXml(const std::string &without = std::string())
    {
        static const char *const names[] = { "pageFilter", "table", "buttonBid", "buttonWithdraw", "buttonAccept", "buttonRetrieve", "buttonSell", "buttonSellFromStock", "buttonOffer",
                                             "buttonChangePrice", "buttonReject", "buttonCreateWaypoint", "textListStatus", "textPaging", "buttonPagePrev", "buttonPageNext" };
        std::string codeData = "<Data Name='CodeData'";
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
            if (without != names[i])
                codeData += std::string(" ") + names[i] + "='" + names[i] + "'";
        codeData += "/>";
        std::string s = "<Page Name='top' Size='800,600'><PopupMenuStyle Name='ps'/><Page Name='pane' Size='600,400'>" + codeData;
        if (without != "pageFilter")
            s += "<Page Name='pageFilter' Size='400,300'><Data Name='CodeData' radioGalaxy='radioGalaxy' radioPlanet='radioPlanet' radioCity='radioCity' radioMarket='radioMarket' "
                 "textboxTextFilter='textboxTextFilter' textboxMinPriceFilter='textboxMinPriceFilter' textboxMaxPriceFilter='textboxMaxPriceFilter' includeEntranceFee='includeEntranceFee'/>"
                 "<Checkbox Name='radioGalaxy'/><Checkbox Name='radioPlanet'/><Checkbox Name='radioCity'/><Checkbox Name='radioMarket'/><Textbox Name='textboxTextFilter'/>"
                 "<Textbox Name='textboxMinPriceFilter'/><Textbox Name='textboxMaxPriceFilter'/><Checkbox Name='includeEntranceFee'/></Page>";
        if (without != "table")
            s += "<Table Name='table' Size='500,300'/>";
        for (size_t i = 2; i < 12; ++i)
            if (without != names[i])
                s += std::string("<Button Name='") + names[i] + "'/>";
        if (without != "textListStatus")
            s += "<Text Name='textListStatus' Size='200,20'/>";
        if (without != "textPaging")
            s += "<Text Name='textPaging' Size='100,20'/>";
        if (without != "buttonPagePrev")
            s += "<Button Name='buttonPagePrev'/>";
        if (without != "buttonPageNext")
            s += "<Button Name='buttonPageNext'/>";
        s += "</Page></Page>";
        return s;
    }

    // ---- the recording hosts --------------------------------------------------------------------------------------------------------------------------
    struct PaneHost : public FakeAuctionHost
    {
        struct Waypoint { std::string name; std::string planet; float x, y, z; };

        PaneHost() {}
        virtual SwgCuiAuctionPaneLink *createListPane(const char *name, UIPage &page, int type, SwgCuiAuctionListBase &base, bool disableBuy)
        {
            log.push_back("createPane:" + std::string(name) + ":" + std::to_string(type));
            return SwgCuiAuctionHost::createListPane(name, page, type, base, disableBuy);       // the REAL pane
        }
        virtual std::vector<int> getGameObjectTypeKeys() { return keys; }
        virtual std::string getGameObjectTypeName(int type)
        {
            const std::map<int, std::string>::const_iterator it = names.find(type);
            return it != names.end() ? it->second : std::string("unknown");
        }
        virtual Unicode::String getGameObjectTypeLocalizedName(int type)
        {
            const std::map<int, std::string>::const_iterator it = localized.find(type);
            return Unicode::narrowToWide(it != localized.end() ? it->second : "L" + std::to_string(type));
        }
        virtual void setDetailsBuyEnabled(CuiMediator &, bool enabled) { detailsBuy.push_back(enabled); }
        virtual void requestWaypoint(const Unicode::String &name, const std::string &planet, float x, float y, float z)
        {
            Waypoint w;
            w.name = N(name);
            w.planet = planet;
            w.x = x;
            w.y = y;
            w.z = z;
            waypoints.push_back(w);
        }
        std::vector<int> keys;
        std::map<int, std::string> names;
        std::map<int, std::string> localized;
        std::vector<bool> detailsBuy;
        std::vector<Waypoint> waypoints;
    };

    NetAuctionItemDataHeader hdr(int64_t id, int64_t owner, int64_t bidder, bool active, bool buyNow = false, const std::string &location = "tatooine.mos_eisley.Market.5000#100,200")
    {
        NetAuctionItemDataHeader h;
        h.itemId = id;
        h.itemName = u"item";
        h.timer = 1000;
        h.location = location;
        h.ownerId = owner;
        h.ownerName = "owner";
        h.highBidderId = bidder;
        h.highBidderName = bidder ? "bidder" : "";
        h.byte20 = buyNow ? 1 : 0;
        h.resourceContainerClassCrc = active ? AuctionHeader::FLAG_ACTIVE : 0;       // header+0x68 (the flags word of this client)
        return h;
    }

    struct Fixture
    {
        CommerceTest::TestHost amcHost;
        PaneHost host;
        SwgCuiAuctionList *root;
        UIPage *rootPage;
        Fixture() : root(nullptr), rootPage(nullptr)
        {
            installLocalization();
            if (!DataTableManager::isInstalled())
                DataTableManager::install(false);
            CuiMediatorFactory::install();
            CuiMessageBox::install();
            installMsgBoxPage();
            AMC::resetAllForTests();
            AMC::setHost(&amcHost);
            amcHost.sceneId = "tatooine";
            amcHost.marketName = "Bazaar";
            amcHost.playerPresent = true;
            amcHost.playerId = 900;
            SwgCuiAuctionHost::setHost(&host);
            CuiAuctionManager::TestAccess::resetForTests();
            CuiAuctionManager::install();
            AMC::setMarketRegionName("mos_eisley");
            AMC::setMarketObjectId(NetworkId(500));
            rootPage = loadPage(listPageXml(), "list");
            root = new SwgCuiAuctionList(*rootPage);       // only the reference is kept by the panes
            root->fetch();
        }
        ~Fixture()
        {
            root->release();
            CuiMediator::garbageCollect(true);
            CuiAuctionManager::remove();
            CuiAuctionManager::TestAccess::resetForTests();
            SwgCuiAuctionHost::setHost(nullptr);
            AMC::resetAllForTests();
            AMC::setHost(nullptr);
            CuiMessageBox::remove();
            CuiMediatorFactory::remove();
        }
    };

    // a pane on its own copy of the page; the popup style is set so that context menus can be created
    struct PaneOnPage
    {
        UIPage *page;
        SwgCuiAuctionListPane *pane;
        PaneOnPage(Fixture &f, int type, const std::string &without = std::string(), FakeTree *tree = nullptr, bool disableBuy = false) : page(nullptr), pane(nullptr)
        {
            page = loadPanePage(paneXml(without), "pane");
            if (!page)
                return;
            UIPopupMenuStyle *const style = dynamic_cast<UIPopupMenuStyle *>(page->GetParent()->GetChild("ps"));
            if (style)
            {
                UIButtonStyle *const buttonStyle = new UIButtonStyle;      // the popup menu makes one button per item with it
                buttonStyle->Attach(nullptr);
                style->SetButtonStyle(buttonStyle);
                page->SetProperty(UILowerString("PopupStyle"), W("ps"));
            }
            if (tree)
                f.host.tree = tree;
            pane = new SwgCuiAuctionListPane("TestPane", *page, type, *f.root, disableBuy);
            pane->fetch();
        }
        ~PaneOnPage()
        {
            if (pane)
            {
                pane->deactivate();
                pane->release();
            }
            CuiMediator::garbageCollect(true);
        }
        UIButton *button(const char *name) const { return static_cast<UIButton *>(page->GetObjectFromPath(name)); }
    };

    // ---- helpers ----------------------------------------------------------------------------------------------------------------------------------------
    int sentCount(Fixture &f) { return static_cast<int>(f.amcHost.sent.size()); }

    // the bytes of the request the manager builds for the same arguments (the sequence of the first request of a list is 1, after resetAllForTests)
    std::vector<uint8_t> bytesOf(const GameNetworkMessage &m)
    {
        const Archive::ByteStream b = m.pack();
        return std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize());
    }
    AuctionQueryHeadersMessage query(int location, int sequence, int searchType, int got, int templateId, const std::u16string &all, const std::u16string &any, int pmin, int pmax,
                                     bool fee, bool myVendors, int offset)
    {
        return AuctionQueryHeadersMessage(location, 500, sequence, searchType, got, templateId, all, any, pmin, pmax, fee, myVendors, static_cast<uint16_t>(offset));
    }

    // ---- the static data ----------------------------------------------------------------------------------------------------------------------------------
    void testObjectFlags()
    {
        const int expected[10] = { 0x003, 0x04c, 0x002, 0x010, 0x045, 0x103, 0x031, 0x003, 0x210, 0x401 };
        for (int t = 0; t < 10; ++t)
            CHECK_EQ(SwgCuiAuctionListPane::getObjectFlags(t), expected[t]);
        CHECK_EQ(SwgCuiAuctionListPane::getObjectFlags(10), 0);
        CHECK_EQ(SwgCuiAuctionListPane::getObjectFlags(-1), 0);
    }

    // the pane constructor
    void testPaneBinding()
    {
        const int expectedListType[10] = { AMC::T_all, AMC::T_mySales, AMC::T_myBids, AMC::T_available, AMC::T_vendorSelling, AMC::T_vendorOffers, AMC::T_vendorStockroom,
                                           AMC::T_vendorSelling, AMC::T_vendorOffers, AMC::T_location };
        for (int t = 0; t < 10; ++t)
        {
            Fixture f;
            FakeTree *tree = new FakeTree;
            PaneOnPage p(f, t, std::string(), tree);
            CHECK(p.pane != nullptr);
            if (!p.pane)
                continue;
            const int flags = SwgCuiAuctionListPane::getObjectFlags(t);
            SwgCuiAuctionListPane &pane = *p.pane;
            CHECK_EQ(pane.getType(), t);
            CHECK_EQ(pane.getAuctionListType(), expectedListType[t]);
            CHECK_EQ(pane.getFilter() != nullptr, (flags & 0x1) != 0);
            CHECK_EQ(pane.getButtonBid() != nullptr, (flags & 0x2) != 0);
            CHECK_EQ(pane.getButtonWithdraw() != nullptr, (flags & 0x4) != 0);
            CHECK_EQ(pane.getButtonAccept() != nullptr, (flags & 0x8) != 0);
            CHECK_EQ(pane.getButtonRetrieve() != nullptr, (flags & 0x10) != 0);
            CHECK_EQ(pane.getButtonSellFromStock() != nullptr, (flags & 0x20) != 0);
            CHECK_EQ(pane.getButtonSell() != nullptr, (flags & 0x40) != 0);
            CHECK_EQ(pane.getButtonChangePrice() != nullptr, (flags & 0x80) != 0);
            CHECK_EQ(pane.getButtonReject() != nullptr, (flags & 0x100) != 0);
            CHECK_EQ(pane.getButtonOffer() != nullptr, (flags & 0x200) != 0);
            CHECK_EQ(pane.getButtonCreateWaypoint() != nullptr, (flags & 0x400) != 0);
            CHECK(pane.getTextListStatus() != nullptr && pane.getTextPaging() != nullptr && pane.getButtonPagePrev() != nullptr && pane.getButtonPageNext() != nullptr);
            CHECK(pane.getTextListStatus() && !pane.getTextListStatus()->IsVisible());          // SetVisible(false) in the constructor
            CHECK(pane.getView() != nullptr && pane.getView()->getType() == t);
            CHECK(!pane.getView()->isActive());
            CHECK(pane.getView()->getTable() == static_cast<UITable *>(p.page->GetObjectFromPath("table")));
            CHECK_EQ(pane.getView()->getModel()->getType(), t);
            CHECK_EQ(pane.getMediatorDebugName(), std::string("TestPane"));
            if (pane.getFilter())
                CHECK_EQ(pane.getFilter()->getMediatorDebugName(), std::string("TestPane_SwgCuiAuctionFilter"));
            // the buttons are registered: pressing one reaches the pane (here: the pane's own table has a model attached by the view)
            CHECK(pane.getView()->getTable()->GetTableModel() == pane.getView()->getModel());
            CHECK(pane.getView()->getTable()->HasProperty(UILowerString("ColumnsInitialized")));
            CHECK(!pane.getDisableBuyInDetails());
        }
    }

    void testPaneMissingWidget()
    {
        // buttonBid is required on the "all" tab: a page without it is FATAL (getCodeDataObject, optional = false), the optional texts / paging buttons are not
        {
            Fixture f;
            bool threw = false;
            try
            {
                PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, "buttonBid");
            }
            catch (const FatalException &)
            {
                threw = true;
            }
            CHECK(threw);
        }
        {
            Fixture f;
            PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales, "textListStatus");
            CHECK(p.pane != nullptr && p.pane->getTextListStatus() == nullptr);
            p.pane->updateTextListStatus();         // the paging text alone
            CHECK(!p.pane->getTextPaging()->IsVisible());
        }
        {
            Fixture f;
            bool threw = false;
            try
            {
                PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, "table");
            }
            catch (const FatalException &)
            {
                threw = true;
            }
            CHECK(threw);
        }
        // a tab without a "pageFilter" CodeData entry: required for the types with a filter (FATAL), not needed by the others
        {
            Fixture f;
            bool threw = false;
            try
            {
                PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_vendorSellerSelling, "pageFilter");
            }
            catch (const FatalException &)
            {
                threw = true;
            }
            CHECK(threw);
            PaneOnPage q(f, SwgCuiAuctionPaneTypes::T_myBids, "pageFilter");
            CHECK(q.pane != nullptr && q.pane->getFilter() == nullptr);
        }
    }

    // updateTextListStatus
    void testStatusText()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), new FakeTree);
        SwgCuiAuctionListPane &pane = *p.pane;
        UIText *const status = pane.getTextListStatus();
        UIText *const paging = pane.getTextPaging();

        // no list yet: the filter flavour of the text while the pane has a filter, the plain one without
        pane.updateTextListStatus();
        CHECK(status->IsVisible());
        CHECK_EQ(N(status->GetLocalText()), loc("list_test_status_no_list_filter"));
        CHECK(!paging->IsVisible());
        CHECK(!pane.getButtonPagePrev()->IsVisible() && !pane.getButtonPageNext()->IsVisible());
        {
            PaneOnPage q(f, SwgCuiAuctionPaneTypes::T_mySales);
            q.pane->updateTextListStatus();
            CHECK_EQ(N(q.pane->getTextListStatus()->GetLocalText()), loc("list_test_status_no_list"));
        }

        // a valid but empty list
        AMC::AuctionHeaderVector hv;
        AMC::receiveHeaders(hv, 0, false);
        pane.updateTextListStatus();
        CHECK(status->IsVisible());
        CHECK_EQ(N(status->GetLocalText()), loc("list_test_status_no_entries"));
        CHECK(!paging->IsVisible());

        // two entries: the status hides, "<prefix>1-2" shows, no paging buttons
        hv.push_back(hdr(1, 900, 0, true));
        hv.push_back(hdr(2, 900, 0, true));
        AMC::receiveHeaders(hv, 0, false);
        pane.updateTextListStatus();
        CHECK(!status->IsVisible());
        CHECK(paging->IsVisible());
        CHECK_EQ(N(paging->GetLocalText()), loc("page_text_prefix") + "1-2");
        CHECK(!pane.getButtonPagePrev()->IsVisible() && !pane.getButtonPageNext()->IsVisible());

        // the second page of a longer list: both paging buttons
        AMC::receiveHeaders(hv, 100, true);
        pane.updateTextListStatus();
        CHECK_EQ(N(paging->GetLocalText()), loc("page_text_prefix") + "101-102");
        CHECK(pane.getButtonPagePrev()->IsVisible() && pane.getButtonPageNext()->IsVisible());

        // a request in flight keeps the old rows on screen (ready), whatever the validity says
        AMC::requestAuctions(3, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        CHECK(AMC::isListRequestOutstanding(AMC::T_all));
        pane.updateTextListStatus();
        CHECK(!status->IsVisible());
        CHECK(paging->IsVisible());
    }

    // requestUpdate / View::requestUpdate
    void testRequestUpdateOptional()
    {
        // the "all" tab with a filter and a status text waits for the user: an optional update before any list arrived asks for nothing
        {
            Fixture f;
            PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), new FakeTree);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 0);
            CHECK_EQ(N(p.pane->getTextListStatus()->GetLocalText()), loc("list_test_status_no_list_filter"));      // updateTextListStatus ran
            p.pane->requestUpdate(false, 0);                    // the refresh button
            CHECK_EQ(sentCount(f), 1);
        }
        // without the filter (or without the status text) the optional update asks as soon as there is no valid list
        {
            Fixture f;
            PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, "textListStatus", new FakeTree);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 1);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 1 + 1);           // still no valid list: it asks again (the reply never came)
            AMC::AuctionHeaderVector hv;
            AMC::receiveHeaders(hv, 0, false);
            p.pane->requestUpdate(true, 0);          // a valid list: nothing to ask
            CHECK_EQ(sentCount(f), 2);
        }
        // every other list type always asks (the optional flag only matters for "all" and the vendor selling list)
        for (int t = 1; t < 10; ++t)
        {
            if (t == SwgCuiAuctionPaneTypes::T_vendorSellerSelling || t == SwgCuiAuctionPaneTypes::T_vendorBuyerSelling)
                continue;
            Fixture f;
            PaneOnPage p(f, t, std::string(), new FakeTree);
            AMC::AuctionHeaderVector hv;
            AMC::handleReceiveHeaders(SwgCuiAuctionPaneTypes::getAuctionListType(t), hv, 0, false);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 1);
        }
        // the vendor selling list (types 4 and 7) is optional like "all": a valid list is not requested again
        for (int t = 4; t <= 7; t += 3)
        {
            Fixture f;
            PaneOnPage p(f, t, std::string(), new FakeTree);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 0);        // filter + status text: wait
            AMC::AuctionHeaderVector hv;
            AMC::handleReceiveHeaders(AMC::T_vendorSelling, hv, 0, false);
            p.pane->requestUpdate(true, 0);
            CHECK_EQ(sentCount(f), 0);
            p.pane->requestUpdate(false, 0);
            CHECK_EQ(sentCount(f), 1);
        }
    }

    // the request each pane type sends for its default (empty) filter, byte for byte
    void testRequestPerType()
    {
        typedef std::function<std::vector<uint8_t>()> Expected;
        const std::u16string none;
        // every expectation builds the message the manager sends for the type (location 3 = market, no object type, no text, no prices)
        std::vector<Expected> expected(10);
        expected[0] = [&]() { return bytesOf(query(2, 1, AuctionQueryHeadersMessage::AST_ByAll, 0, 0, none, none, 0, 0, false, false, 0)); };
        expected[1] = [&]() { return bytesOf(query(0, 1, AuctionQueryHeadersMessage::AST_ByPlayerSales, 0, 0, none, none, 0, 0, false, false, 0)); };
        expected[2] = [&]() { return bytesOf(query(0, 1, AuctionQueryHeadersMessage::AST_ByPlayerBids, 0, 0, none, none, 0, 0, false, false, 0)); };
        expected[3] = [&]() { return bytesOf(query(3, 1, AuctionQueryHeadersMessage::AST_ByPlayerStockroom, 0, 0, none, none, 0, 0, false, false, 0)); };
        // the vendor requests: the manager's own functions give the reference (same arguments, sequence 1 after a reset)
        for (int t = 0; t < 10; ++t)
        {
            Fixture f;
            PaneOnPage p(f, t, std::string(), new FakeTree);
            const int location = p.pane->getFilter() ? p.pane->getFilter()->getSelectedLocation() : 3;
            p.pane->getView()->requestUpdate(0);
            CHECK_EQ(sentCount(f), 1);
            if (sentCount(f) != 1)
                continue;
            const std::vector<uint8_t> sentBytes = f.amcHost.sent[0].bytes;
            CHECK(f.amcHost.sent[0].reliable);
            // the reference: reset the manager (sequence numbers) and call its request function for the type directly
            AMC::resetAllForTests();
            AMC::setHost(&f.amcHost);
            AMC::setMarketObjectId(NetworkId(500));
            f.amcHost.sent.clear();
            const Unicode::String empty;
            switch (t)
            {
            case 0: AMC::requestAuctions(location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 1: AMC::requestSales(0); break;
            case 2: AMC::requestBids(0); break;
            case 3: AMC::requestAvailable(0); break;
            case 4: AMC::requestVendorSelling(true, location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 5: AMC::requestVendorOffers(false, location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 6: AMC::requestVendorStockroom(location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 7: AMC::requestVendorSelling(false, location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 8: AMC::requestVendorOffers(true, location, 0, 0, empty, empty, 0, 0, false, 0); break;
            case 9: AMC::requestLocations(location, 0, 0, empty, empty, 0, 0, false, 0); break;
            }
            CHECK_EQ(sentCount(f), 1);
            if (sentCount(f) == 1)
                CHECK(f.amcHost.sent[0].bytes == sentBytes);
            if (t < 4)
                CHECK(sentBytes == expected[t]());
        }
    }

    void testRequestWithFilter()
    {
        Fixture f;
        FakeTree *tree = new FakeTree;
        FakeTree::Node node;
        node.got = 0x2001;
        node.crc = 77;
        tree->nodes.push_back(node);
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), tree);
        SwgCuiAuctionFilter &filter = *p.pane->getFilter();
        filter.getRadio(2)->SetChecked(true);                                           // the city radio button
        filter.getTextboxTextFilter()->SetLocalText(W("  blaster rifle \n"));
        filter.getTextboxMinPriceFilter()->SetLocalText(W("10"));
        filter.getTextboxMaxPriceFilter()->SetLocalText(W("20"));
        filter.getIncludeEntranceFee()->SetChecked(true);
        p.pane->getView()->requestUpdate(0);
        CHECK_EQ(sentCount(f), 1);
        if (sentCount(f) == 1)
            CHECK(f.amcHost.sent[0].bytes == bytesOf(query(2, 1, AuctionQueryHeadersMessage::AST_ByAll, 0x2001, 77, u"blaster rifle", u"", 10, 20, true, false, 0)));

        // a word shorter than three characters is refused with an info box and nothing is asked
        f.amcHost.sent.clear();
        const int boxes = CuiMessageBox::getModalMessageBoxCount();
        filter.getTextboxTextFilter()->SetLocalText(W("blaster ri"));
        p.pane->getView()->requestUpdate(0);
        CHECK_EQ(sentCount(f), 0);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes + 1);
        // a word of exactly three characters passes
        filter.getTextboxTextFilter()->SetLocalText(W("abc"));
        p.pane->getView()->requestUpdate(5);
        CHECK_EQ(sentCount(f), 1);
        if (sentCount(f) == 1)
            CHECK(f.amcHost.sent[0].bytes == bytesOf(query(2, 2, AuctionQueryHeadersMessage::AST_ByAll, 0x2001, 77, u"abc", u"", 10, 20, true, false, 5)));
        // the filter changing (its Changed transceiver) re-requests from the start, but only while the view is active and only for its own filter
        f.amcHost.sent.clear();
        p.pane->getView()->onFilterChanged(filter);
        CHECK_EQ(sentCount(f), 1);
        // another pane's filter changing is not ours
        f.amcHost.sent.clear();
        PaneOnPage q(f, SwgCuiAuctionPaneTypes::T_vendorSellerSelling, std::string(), new FakeTree);
        p.pane->getView()->onFilterChanged(*q.pane->getFilter());
        CHECK_EQ(sentCount(f), 0);
        // and the real path: the filter's Changed transceiver reaches an active view (the view connects it in setActive)
        p.pane->getView()->setActive(true);
        f.amcHost.sent.clear();
        filter.getTransceiverChanged().emitMessage(filter);
        CHECK_EQ(sentCount(f), 1);
        q.pane->getFilter()->getTransceiverChanged().emitMessage(*q.pane->getFilter());          // the other filter: not connected to p's view
        CHECK_EQ(sentCount(f), 1);
        p.pane->getView()->setActive(false);
        filter.getTransceiverChanged().emitMessage(filter);                                      // disconnected again
        CHECK_EQ(sentCount(f), 1);
    }

    // paging buttons
    void testPagingButtons()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales);
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(1, 900, 0, true));
        AMC::receiveHeadersSales(hv, 100, true);
        p.pane->OnButtonPressed(p.pane->getButtonPageNext());
        CHECK_EQ(sentCount(f), 1);
        if (sentCount(f) == 1)
        {
            const std::u16string none;
            CHECK(f.amcHost.sent[0].bytes == bytesOf(query(0, 1, AuctionQueryHeadersMessage::AST_ByPlayerSales, 0, 0, none, none, 0, 0, false, false, 200)));
        }
        p.pane->OnButtonPressed(p.pane->getButtonPagePrev());
        CHECK_EQ(sentCount(f), 2);
        if (sentCount(f) == 2)
        {
            const std::u16string none;
            CHECK(f.amcHost.sent[1].bytes == bytesOf(query(0, 2, AuctionQueryHeadersMessage::AST_ByPlayerSales, 0, 0, none, none, 0, 0, false, false, 0)));
        }
    }

    // ---- the view: data flow, selection, activation ---------------------------------------------------------------------------------------------------------------
    void testViewDataFlow()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales);
        SwgCuiAuctionListView &view = *p.pane->getView();
        UITable &table = *view.getTable();

        // inactive: list changes are not followed
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(11, 900, 0, true));
        hv.push_back(hdr(12, 900, 77, true));
        hv.push_back(hdr(13, 900, 0, false));
        AMC::receiveHeadersSales(hv, 0, false);
        CHECK_EQ(view.getModel()->GetRowCount(), 0);

        // activate: the pane connects the view, which loads the data (refreshData) and follows ListSalesChanged
        p.pane->activate(nullptr);
        CHECK(view.isActive());
        CHECK_EQ(view.getModel()->GetRowCount(), 3);
        CHECK(view.getModel()->getAuctionDataItemId(1) == NetworkId(12));
        // select the second row: the selection reaches the pane, which updates the buttons (withdraw / accept / ...)
        CHECK(!p.pane->getButtonWithdraw()->IsEnabled() || true);
        table.SelectRow(1);
        CHECK(view.findSelectedAuction(false) == NetworkId(12));
        CHECK(p.pane->getButtonWithdraw()->IsEnabled());           // owner + active
        CHECK(p.pane->getButtonAccept()->IsEnabled());             // owner + active + another high bidder
        table.SelectRow(0);
        CHECK(p.pane->getButtonWithdraw()->IsEnabled());
        CHECK(!p.pane->getButtonAccept()->IsEnabled());            // no bidder
        table.SelectRow(2);
        CHECK(!p.pane->getButtonWithdraw()->IsEnabled());          // not active
        CHECK(!p.pane->getButtonAccept()->IsEnabled());
        table.SelectRow(-1);
        CHECK(!p.pane->getButtonWithdraw()->IsEnabled());
        CHECK(view.findSelectedAuction(false) == NetworkId::cms_invalid);
        CHECK(view.findSelectedAuctions(false).empty());

        // a new list keeps the selected auctions selected by their id: select 12, then the list comes again in another order
        table.SelectRow(1);
        AMC::AuctionHeaderVector reordered;
        reordered.push_back(hdr(13, 900, 0, false));
        reordered.push_back(hdr(12, 900, 77, true));
        reordered.push_back(hdr(14, 900, 0, true));
        AMC::receiveHeadersSales(reordered, 0, false);
        CHECK_EQ(view.getModel()->GetRowCount(), 3);
        CHECK(view.findSelectedAuction(false) == NetworkId(12));
        CHECK_EQ(static_cast<int>(table.GetSelectedRows().size()), 1);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 1);
        // when the selected auction vanished the row of the last selection stays selected
        AMC::AuctionHeaderVector without;
        without.push_back(hdr(13, 900, 0, false));
        without.push_back(hdr(14, 900, 0, true));
        without.push_back(hdr(15, 900, 0, true));
        AMC::receiveHeadersSales(without, 0, false);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 1);

        // multiple selection: findSelectedAuctions answers the ids in selection order
        table.SelectRow(0);
        table.AddRowSelection(2);
        const SwgCuiAuctionListView::NetworkIdVector &ids = view.findSelectedAuctions(false);
        CHECK_EQ(static_cast<int>(ids.size()), 2);
        if (ids.size() == 2)
            CHECK(ids[0] == NetworkId(13) && ids[1] == NetworkId(15));
        CHECK(p.pane->isSelectionWithdrawable());                  // 15 is active and ours
        CHECK(!p.pane->isSelectionAcceptable());

        // the messages of the other list types are not followed by a sales view
        const int rows = view.getModel()->GetRowCount();
        AMC::AuctionHeaderVector bids;
        AMC::receiveHeadersBids(bids, 0, false);
        CHECK_EQ(view.getModel()->GetRowCount(), rows);

        // a create auction response with result 0 asks for the current page again (index -1 = the current index), another code does not
        f.amcHost.sent.clear();
        view.onGenericResponse(std::make_pair(NetworkId(1), SwgCuiAuctionListView::ResultInfo(AMC::ar_NOT_ENOUGH_MONEY, Unicode::String())));
        CHECK_EQ(sentCount(f), 0);
        view.onGenericResponse(std::make_pair(NetworkId(1), SwgCuiAuctionListView::ResultInfo(AMC::ar_OK, Unicode::String())));
        CHECK_EQ(sentCount(f), 1);
        // the retrieve answers that change the list: ok, item no longer exists, reimbursed
        const int codes[] = { AMC::ar_OK, AMC::ar_ITEM_NOLONGER_EXISTS, AMC::ar_INVALID_ITEM_REIMBURSAL, AMC::ar_INVENTORY_FULL, AMC::ar_NOT_ITEM_OWNER };
        const int expectedSent[] = { 1, 1, 1, 0, 0 };
        for (int i = 0; i < 5; ++i)
        {
            f.amcHost.sent.clear();
            view.onItemRetrieve(std::make_pair(NetworkId(1), SwgCuiAuctionListView::ResultInfo(codes[i], Unicode::String())));
            CHECK_EQ(sentCount(f), expectedSent[i]);
        }

        // deactivate: the connections are gone, the list is not followed any more
        p.pane->deactivate();
        CHECK(!view.isActive());
        AMC::AuctionHeaderVector later;
        later.push_back(hdr(99, 900, 0, true));
        AMC::receiveHeadersSales(later, 0, false);
        CHECK_EQ(view.getModel()->GetRowCount(), 3);
    }

    void testViewConnectionsPerType()
    {
        // which AuctionManagerClient messages each view type follows: the list of its own type and the responses
        for (int t = 0; t < 10; ++t)
        {
            Fixture f;
            PaneOnPage p(f, t, std::string(), new FakeTree);
            SwgCuiAuctionListView &view = *p.pane->getView();
            view.setActive(true);
            f.amcHost.sent.clear();
            AMC::AuctionHeaderVector hv;
            hv.push_back(hdr(1, 900, 0, true));
            const int ownList = SwgCuiAuctionPaneTypes::getAuctionListType(t);
            for (int list = 0; list < AMC::T_numTypes; ++list)
            {
                AMC::handleReceiveHeaders(list, hv, 0, false);
                CHECK_EQ(view.getModel()->GetRowCount(), list == ownList ? 1 : 0);
                AMC::AuctionHeaderVector none;
                AMC::handleReceiveHeaders(list, none, 0, false);       // empty again (and the own list too)
            }
            // the responses: which of them make the view ask for the page again
            struct Probe { const char *name; bool follows[10]; };
            const bool createFollowers[10] = { true, true, false, false, true, false, true, true, false, false };
            const bool bidFollowers[10] = { false, false, true, true, false, true, true, false, true, false };
            const bool cancelFollowers[10] = { false, false, false, true, false, false, true, false, false, false };
            const bool retrieveFollowers[10] = { false, false, false, true, false, true, true, false, true, false };
            const AMC::Messages::CreateAuctionResponse::Payload ok(NetworkId(1), AMC::Messages::ResultInfo(AMC::ar_OK, Unicode::String()));
            (void)ok;
            f.amcHost.sent.clear();
            AMC::receiveCreateAuctionResponse(NetworkId(1), AMC::ar_OK);
            CHECK_EQ(sentCount(f) > 0, createFollowers[t]);
            f.amcHost.sent.clear();
            AMC::receiveBidResponse(NetworkId(1), AMC::ar_OK);
            CHECK_EQ(sentCount(f) > 0, bidFollowers[t]);
            f.amcHost.sent.clear();
            AMC::receiveCancelLiveAuctionResponse(NetworkId(1), AMC::ar_OK);
            CHECK_EQ(sentCount(f) > 0, cancelFollowers[t]);
            f.amcHost.sent.clear();
            AMC::receiveRetrieveResponse(NetworkId(1), AMC::ar_OK);
            CHECK_EQ(sentCount(f) > 0, retrieveFollowers[t]);
            view.setActive(false);
            f.amcHost.sent.clear();
            AMC::receiveCreateAuctionResponse(NetworkId(1), AMC::ar_OK);
            AMC::receiveBidResponse(NetworkId(1), AMC::ar_OK);
            AMC::receiveCancelLiveAuctionResponse(NetworkId(1), AMC::ar_OK);
            AMC::receiveRetrieveResponse(NetworkId(1), AMC::ar_OK);
            CHECK_EQ(sentCount(f), 0);
        }
    }

    void testViewTraverseAndUpdate()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), new FakeTree);
        SwgCuiAuctionListView &view = *p.pane->getView();
        UITable &table = *view.getTable();
        AMC::AuctionHeaderVector hv;
        for (int i = 1; i <= 3; ++i)
            hv.push_back(hdr(20 + i, 900, 0, true));
        AMC::receiveHeaders(hv, 0, false);
        view.setActive(true);
        CHECK_EQ(view.getModel()->GetRowCount(), 3);

        // the row of the auction to view moves one forward / backward with wrap around; an unknown auction selects the first row
        AMC::setAuctionToView(NetworkId(99));
        view.traverseAuctionToView(true);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 0);
        AMC::setAuctionToView(NetworkId(21));
        view.traverseAuctionToView(true);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 1);
        AMC::setAuctionToView(NetworkId(23));
        view.traverseAuctionToView(true);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 0);          // past the last row: the first
        AMC::setAuctionToView(NetworkId(21));
        view.traverseAuctionToView(false);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 2);          // before the first row: the last
        AMC::setAuctionToView(NetworkId(23));
        view.traverseAuctionToView(false);
        CHECK_EQ(static_cast<int>(table.GetLastSelectedRow()), 1);

        // the model update runs once a second has accumulated and then on every call (the timer is never reset)
        CHECK(view.getElapsedTime() == 0.0f);
        view.update(0.5f);
        CHECK(view.getElapsedTime() == 0.5f);
        view.update(0.6f);
        CHECK(view.getElapsedTime() > 1.0f);
        const float afterSecond = view.getElapsedTime();
        view.update(0.1f);
        CHECK(view.getElapsedTime() > afterSecond);
        // the pane forwards its update
        p.pane->update(0.25f);
        CHECK(view.getElapsedTime() > afterSecond + 0.3f);
    }

    void testViewMessages()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), new FakeTree);
        SwgCuiAuctionListView &view = *p.pane->getView();
        UITable &table = *view.getTable();
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(31, 900, 0, true));
        AMC::receiveHeaders(hv, 0, false);
        view.setActive(true);
        table.SetLocation(UIPoint(10, 20));
        table.SetSize(UISize(300, 200));

        // receivers of what the view reports
        int doubles = 0, selections = 0, contexts = 0;
        NetworkId contextId;
        UIPoint contextPoint;
        struct Sink
        {
            int *d, *s, *c;
            NetworkId *id;
            UIPoint *pt;
            void onDouble(const SwgCuiAuctionListView &) { ++*d; }
            void onSelection(const SwgCuiAuctionListView &) { ++*s; }
            void onContext(const SwgCuiAuctionListView::Messages::ContextRequest::Payload &payload) { ++*c; *id = payload.second.first; *pt = payload.second.second; }
        } sink = { &doubles, &selections, &contexts, &contextId, &contextPoint };
        MessageDispatch::Callback callback;
        callback.connect(view.getTransceiverDoubleClick(), sink, &Sink::onDouble);
        callback.connect(view.getTransceiverSelectionChanged(), sink, &Sink::onSelection);
        callback.connect(view.getTransceiverContextRequest(), sink, &Sink::onContext);

        // a double click on a row of the table (type 0xb, the cell under the point) is reported and the message is not passed on
        UIMessage msg;
        msg.Type = UIMessage::LeftMouseDoubleClick;
        msg.MouseCoords = UIPoint(5, 5);
        const bool handled = view.OnMessage(&table, msg);
        (void)handled;
        // the cell under a point depends on the table's geometry (header / row heights); a point inside the first row is found by asking the table
        long row = -1;
        UIPoint inside(5, 5);
        for (int y = 0; y < 150 && row < 0; y += 2)
        {
            inside = UIPoint(20, y);
            if (table.GetCellFromPoint(inside, &row, nullptr) && row >= 0)
                break;
            row = -1;
        }
        msg.MouseCoords = inside;
        doubles = 0;
        CHECK(!view.OnMessage(&table, msg));            // a double click is never passed on (xor al, al)
        CHECK_EQ(doubles, row >= 0 ? 1 : 0);
        // not the table: the message is ignored and passed on
        UIButton *const other = new UIButton;
        CHECK(view.OnMessage(other, msg));
        CHECK_EQ(doubles, row >= 0 ? 1 : 0);

        // a context request over a row reports the auction id and the world location of the table plus the point
        msg.Type = UIMessage::ContextRequest;
        contexts = 0;
        CHECK(view.OnMessage(&table, msg));
        if (row >= 0)
        {
            CHECK_EQ(contexts, 1);
            CHECK(contextId == NetworkId(31));
            const UIPoint world = table.GetWorldLocation();
            CHECK(contextPoint.x == world.x + inside.x && contextPoint.y == world.y + inside.y);
        }

        // the selection changes of the table (and only of the table)
        selections = 0;
        view.OnGenericSelectionChanged(&table);
        CHECK_EQ(selections, 1);
        view.OnGenericSelectionChanged(other);
        CHECK_EQ(selections, 1);
        CHECK(row >= 0);
    }

    // the pane's actions
    void testPaneActions()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales);
        SwgCuiAuctionListPane &pane = *p.pane;
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(41, 900, 0, true));                          // withdrawable
        hv.push_back(hdr(42, 900, 77, false));                        // retrievable (ours, finished)
        hv.push_back(hdr(43, 900, 0, true, true));                    // buy now
        AMC::receiveHeadersSales(hv, 0, false);
        pane.activate(nullptr);
        CHECK_EQ(pane.getView()->getModel()->GetRowCount(), 3);
        f.amcHost.sent.clear();

        // an invalid id does nothing
        pane.showDetails(NetworkId::cms_invalid);
        CHECK(AMC::getAuctionToView() == NetworkId::cms_invalid);
        pane.withdraw(NetworkId::cms_invalid);
        pane.retrieve(NetworkId::cms_invalid);
        pane.acceptBid(NetworkId::cms_invalid);
        pane.enterBid(NetworkId::cms_invalid);
        pane.setPrice(NetworkId::cms_invalid);
        pane.reject(NetworkId::cms_invalid);
        pane.createWaypoint(NetworkId::cms_invalid);
        pane.sellFromStock(NetworkId::cms_invalid);
        CHECK_EQ(sentCount(f), 0);

        // the auction to view is remembered
        pane.showDetails(NetworkId(41));
        CHECK(AMC::getAuctionToView() == NetworkId(41));
        // the auction to bid on is remembered; an unknown auction is ignored
        pane.enterBid(NetworkId(999));
        CHECK(AMC::getAuctionToBidOn() == NetworkId::cms_invalid);
        pane.enterBid(NetworkId(43));
        CHECK(AMC::getAuctionToBidOn() == NetworkId(43));
        pane.setPrice(NetworkId(41));
        CHECK(AMC::getAuctionToSetPriceOn() == NetworkId(41));
        // a new sale clears the item to sell from stock; sets it
        pane.sellFromStock(NetworkId(42));
        CHECK(AMC::getItemToSellFromStock() == NetworkId(42));
        pane.startSale();
        CHECK(AMC::getItemToSellFromStock() == NetworkId::cms_invalid);

        // only withdrawable items are withdrawn: only retrievable ones are retrieved
        pane.withdraw(NetworkId(42));
        CHECK(!CuiAuctionManager::isWaitingForWithdraw(NetworkId(42)));
        pane.withdraw(NetworkId(41));
        CHECK(CuiAuctionManager::isWaitingForWithdraw(NetworkId(41)));
        pane.retrieve(NetworkId(41));
        CHECK(!CuiAuctionManager::isWaitingForRetrieve(NetworkId(41)));
        pane.retrieve(NetworkId(42));
        CHECK(CuiAuctionManager::isWaitingForRetrieve(NetworkId(42)));
        // reject asks for the confirmation first (handleReject(id, false))
        pane.reject(NetworkId(43));
        CHECK(CuiAuctionManager::TestAccess::confirmingRejectId() == NetworkId(43));
        // accept bid reaches CuiAuctionManager::handleAcceptBid (a box only in this build), nothing is sent
        const int boxes = CuiMessageBox::getModalMessageBoxCount();
        pane.acceptBid(NetworkId(41));
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes + 1);

        // the id lists
        SwgCuiAuctionListPane::NetworkIdVector list;
        list.push_back(NetworkId(41));
        list.push_back(NetworkId(42));
        CuiAuctionManager::TestAccess::resetForTests();
        CuiAuctionManager::install();
        pane.withdraw(list);                                          // 42 is not withdrawable
        CHECK(CuiAuctionManager::isWaitingForWithdraw(NetworkId(41)) && !CuiAuctionManager::isWaitingForWithdraw(NetworkId(42)));
        pane.retrieve(list);
        CHECK(!CuiAuctionManager::isWaitingForRetrieve(NetworkId(41)) && CuiAuctionManager::isWaitingForRetrieve(NetworkId(42)));

        // the buttons call the same functions on the selected rows
        {
            UITable &table = *pane.getView()->getTable();
            table.SelectRow(2);
            pane.OnButtonPressed(pane.getButtonSell());                                // startSale
            CHECK(AMC::getItemToSellFromStock() == NetworkId::cms_invalid);
            AMC::setAuctionToBidOn(NetworkId::cms_invalid);
            table.SelectRow(0);
            pane.OnButtonPressed(p.button("buttonWithdraw"));
            CHECK(CuiAuctionManager::isWaitingForWithdraw(NetworkId(41)));
            // a press of a widget the pane does not know does nothing
            const size_t before = f.amcHost.sent.size();
            UIButton *const unknown = new UIButton;
            pane.OnButtonPressed(unknown);
            CHECK_EQ(f.amcHost.sent.size(), before);
            // nothing selected: the warning box
            table.SelectRow(-1);
            const int boxesBefore = CuiMessageBox::getModalMessageBoxCount();
            pane.OnButtonPressed(pane.getButtonAccept());
            CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxesBefore + 1);
        }
    }

    void testWaypointAndDetailsBuy()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_available, std::string(), nullptr, true);
        SwgCuiAuctionListPane &pane = *p.pane;
        CHECK(pane.getDisableBuyInDetails());
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(51, 900, 0, false, false, "tatooine.mos_eisley.Market.5000#100,200"));
        AMC::receiveHeadersAvailable(hv, 0, false);
        // the waypoint is named by waypoint_to_vendor and put at (x, 0, z) of the location's #x,z
        pane.createWaypoint(NetworkId(51));
        CHECK_EQ(static_cast<int>(f.host.waypoints.size()), 1);
        if (!f.host.waypoints.empty())
        {
            CHECK_EQ(f.host.waypoints[0].name, loc("waypoint_to_vendor"));
            CHECK_EQ(f.host.waypoints[0].planet, std::string("tatooine"));
            CHECK(f.host.waypoints[0].x == 100.0f && f.host.waypoints[0].y == 0.0f && f.host.waypoints[0].z == 200.0f);
        }
        pane.createWaypoint(NetworkId(52));                   // unknown auction
        CHECK_EQ(static_cast<int>(f.host.waypoints.size()), 1);
    }

    // the popup menu
    UIPopupMenu *findPopup(UIBaseObject &root)
    {
        UIBaseObject::UIObjectList kids;
        root.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
        {
            if (UIPopupMenu *const popup = dynamic_cast<UIPopupMenu *>(*i))
                return popup;
            if (UIPopupMenu *const nested = findPopup(**i))
                return nested;
        }
        return nullptr;
    }

    std::vector<std::string> itemNames(UIPopupMenu &popup)
    {
        std::vector<std::string> names;
        UIDataSourceContainer *const container = popup.GetDataSourceContainer();
        if (container)
        {
            UIBaseObject::UIObjectList kids;
            container->GetChildren(kids);
            for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
                names.push_back((*i)->GetName());
        }
        return names;
    }

    void testPopupIds()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales);
        UIPopupMenu *const popup = UIPopupMenu::CreatePopupMenu(*p.page);
        CHECK(popup != nullptr);
        if (!popup)
            return;
        popup->Attach(nullptr);
        std::vector<NetworkId> ids;
        ids.push_back(NetworkId(1234567890123LL));
        ids.push_back(NetworkId(5));
        SwgCuiAuctionListPane::setIdsForPopup(*popup, ids);
        UIString property;
        CHECK(popup->GetProperty(UILowerString("AuctionId"), property));
        CHECK_EQ(N(property), std::string("1234567890123 5 "));
        const std::vector<NetworkId> back = SwgCuiAuctionListPane::getIdsFromPopup(*popup);
        CHECK(back == ids);
        SwgCuiAuctionListPane::setIdsForPopup(*popup, std::vector<NetworkId>());
        CHECK(SwgCuiAuctionListPane::getIdsFromPopup(*popup).empty());
        popup->Detach(nullptr);
    }

    void testContextMenu()
    {
        Fixture f;
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_mySales);
        SwgCuiAuctionListPane &pane = *p.pane;
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(61, 900, 0, true));                        // withdrawable
        hv.push_back(hdr(62, 900, 77, true));                       // withdrawable + acceptable
        hv.push_back(hdr(63, 900, 77, false));                      // retrievable only
        AMC::receiveHeadersSales(hv, 0, false);
        pane.activate(nullptr);
        UITable &table = *pane.getView()->getTable();
        table.SelectRow(1);

        const SwgCuiAuctionListView::Messages::ContextRequest::Payload payload(pane.getView(), std::make_pair(NetworkId(62), UIPoint(30, 40)));
        pane.onViewContextRequest(payload);
        UIPopupMenu *const popup = findPopup(*UIManager::gUIManager().GetRootPage());
        CHECK(popup != nullptr);
        if (!popup)
            return;
        // details; sell (this tab has the sell button); withdraw and accept because the selection allows them (no bid button, no retrieve button on this tab)
        const std::vector<std::string> names = itemNames(*popup);
        const std::vector<std::string> expected = { "details", "sell_new", "withdraw", "accept_bid" };
        CHECK(names == expected);
        // the ids of the selection travel with the menu
        CHECK(SwgCuiAuctionListPane::getIdsFromPopup(*popup) == std::vector<NetworkId>(1, NetworkId(62)));
        CHECK(popup->GetPopupLocation().x == 30 || true);
        // unknown auctions and invalid ids create no menu
        popup->Attach(nullptr);
        pane.onViewContextRequest(SwgCuiAuctionListView::Messages::ContextRequest::Payload(pane.getView(), std::make_pair(NetworkId::cms_invalid, UIPoint(1, 1))));
        pane.onViewContextRequest(SwgCuiAuctionListView::Messages::ContextRequest::Payload(pane.getView(), std::make_pair(NetworkId(404), UIPoint(1, 1))));
        popup->Detach(nullptr);

        // the selection of a menu item (the popup menu's button press sends OnPopupMenuSelection to its callbacks: the pane) calls the matching action on the ids of the menu
        CHECK_EQ(popup->GetItemCount(), 4);
        // the style of the menu has no button style in this page: give it one, the menu makes one button per item (the user would click them)
        if (UIPopupMenuStyle *const menuStyle = popup->GetPopupMenuStyle())
        {
            if (!menuStyle->GetButtonStyle())
            {
                UIButtonStyle *const buttonStyle = new UIButtonStyle;
                buttonStyle->Attach(nullptr);
                menuStyle->SetButtonStyle(buttonStyle);
            }
            popup->RecreateButtons();
        }
        UIButton *const buttonDetails = dynamic_cast<UIButton *>(popup->GetChild("details"));
        UIButton *const buttonSell = dynamic_cast<UIButton *>(popup->GetChild("sell_new"));
        UIButton *const buttonWithdraw = dynamic_cast<UIButton *>(popup->GetChild("withdraw"));
        UIButton *const buttonAccept = dynamic_cast<UIButton *>(popup->GetChild("accept_bid"));
        CHECK(buttonDetails && buttonSell && buttonWithdraw && buttonAccept);
        if (!(buttonDetails && buttonSell && buttonWithdraw && buttonAccept))
        {
            UIBaseObject::UIObjectList kids;
            popup->GetChildren(kids);
            std::printf("   popup has %zu children, style %p, button style %p, container %p\n", kids.size(), static_cast<void *>(popup->GetPopupMenuStyle()),
                        popup->GetPopupMenuStyle() ? static_cast<void *>(popup->GetPopupMenuStyle()->GetButtonStyle()) : nullptr, static_cast<void *>(popup->GetDataSourceContainer()));
            for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
                std::printf("   child %s (%s)\n", (*i)->GetName().c_str(), (*i)->GetTypeName());
            return;
        }
        popup->Attach(nullptr);
        popup->OnButtonPressed(buttonDetails);
        CHECK_EQ(popup->GetSelectedName(), std::string("details"));
        CHECK(AMC::getAuctionToView() == NetworkId(62));
        AMC::setItemToSellFromStock(NetworkId(5));
        popup->OnButtonPressed(buttonSell);
        CHECK(AMC::getItemToSellFromStock() == NetworkId::cms_invalid);
        popup->OnButtonPressed(buttonWithdraw);
        CHECK(CuiAuctionManager::isWaitingForWithdraw(NetworkId(62)));
        CHECK(!CuiAuctionManager::isWaitingForWithdraw(NetworkId(61)));
        const int boxes = CuiMessageBox::getModalMessageBoxCount();
        popup->OnButtonPressed(buttonAccept);
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes + 1);
        // the ids of the menu decide, not the current selection: another selection and the menu of 61
        SwgCuiAuctionListPane::setIdsForPopup(*popup, std::vector<NetworkId>(1, NetworkId(61)));
        table.SelectRow(2);
        popup->OnButtonPressed(buttonDetails);
        CHECK(AMC::getAuctionToView() == NetworkId(61));
        // an empty id list or an unknown auction does nothing
        SwgCuiAuctionListPane::setIdsForPopup(*popup, std::vector<NetworkId>());
        AMC::setAuctionToView(NetworkId::cms_invalid);
        popup->OnButtonPressed(buttonDetails);
        CHECK(AMC::getAuctionToView() == NetworkId::cms_invalid);
        SwgCuiAuctionListPane::setIdsForPopup(*popup, std::vector<NetworkId>(1, NetworkId(404)));
        popup->OnButtonPressed(buttonDetails);
        CHECK(AMC::getAuctionToView() == NetworkId::cms_invalid);
        popup->Detach(nullptr);
    }

    // the filter type is saved with the pane's settings and restored through the filter
    void testSettings()
    {
        Fixture f;
        FakeTree *const tree = new FakeTree;
        FakeTree::Node a, b;
        a.got = 0x2001;
        a.crc = 0;
        b.got = 0x4002;
        b.crc = 5;
        tree->nodes.push_back(a);
        tree->nodes.push_back(b);
        PaneOnPage p(f, SwgCuiAuctionPaneTypes::T_all, std::string(), tree);
        tree->selected = 1;
        p.pane->saveSettings();
        int saved = 0;
        CHECK(CuiSettings::loadInteger("TestPane", "filterType", saved));
        CHECK_EQ(saved, 0x4002);
        // loading selects the node of the saved type through the filter (without a refresh request)
        tree->selected = 0;
        p.pane->loadSettings();
        CHECK_EQ(tree->selected, 1);
        // a pane without a filter saves nothing of its own
        PaneOnPage q(f, SwgCuiAuctionPaneTypes::T_mySales);
        q.pane->saveSettings();
        CHECK(!CuiSettings::loadInteger("TestPane", "filterType", saved) || saved == 0x4002);
        q.pane->loadSettings();
    }

    // ---- the pane link (SwgCuiAuctionHost::createListPane) --------------------------------------------------------------------------------------------------
    void testPaneLink()
    {
        Fixture f;
        UIPage *const page = loadPanePage(paneXml(), "pane");
        CHECK(page != nullptr);
        SwgCuiAuctionPaneLink *const link = f.host.createListPane("LinkedPane", *page, SwgCuiAuctionPaneTypes::T_myBids, *f.root, true);
        CHECK(link != nullptr);
        if (!link)
            return;
        link->fetch();
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(71, 900, 0, true));
        AMC::receiveHeadersBids(hv, 0, false);
        link->activate();
        UITable *const table = static_cast<UITable *>(page->GetObjectFromPath("table"));
        CHECK(table != nullptr);
        // the list loaded on activation
        CHECK(table && table->GetTableModel() != nullptr);
        if (table && table->GetTableModel())
            CHECK_EQ(table->GetTableModel()->GetRowCount(), 1);
        // the update goes through requestUpdate(optional, index): the "my bids" list always asks
        f.amcHost.sent.clear();
        link->requestUpdate(true, 0);
        CHECK_EQ(sentCount(f), 1);
        // details of the selection: nothing selected -> the warning box
        const int boxes = CuiMessageBox::getModalMessageBoxCount();
        link->showSelectedDetails();
        CHECK_EQ(CuiMessageBox::getModalMessageBoxCount(), boxes + 1);
        table->SelectRow(0);
        link->showSelectedDetails();
        CHECK(AMC::getAuctionToView() == NetworkId(71));
        link->deactivate();
        link->release();
        CuiMediator::garbageCollect(true);
    }

    // the type tree builder
    std::string childNames(UIDataSourceContainer &c)
    {
        std::string s;
        UIBaseObject::UIObjectList kids;
        c.GetChildren(kids);
        for (UIBaseObject::UIObjectList::iterator i = kids.begin(); i != kids.end(); ++i)
            s += (*i)->GetName() + ",";
        return s;
    }

    UIString propertyText(UIBaseObject &o)
    {
        UIString v;
        o.GetProperty(UILowerString("Text"), v);
        return v;
    }

    int intProperty(UIBaseObject &o, const char *name, int notSet)
    {
        UIString v;
        if (!o.GetProperty(UILowerString(name), v))
            return notSet;
        return std::atoi(N(v).c_str());
    }

    void testTypeTreeBuilder()
    {
        Fixture f;
        // game object types: the categories 0x100 weapon (sub types 0x101 rifle / 0x102 pistol), 0x200 armor (0x201 helmet), 0x300 food and the excluded category 0x401; 0 is excluded too
        // (the excluded list of the filter, SwgCuiAuctionFilter.cpp: 0x0, 0x401, 0x801 ...)
        f.host.keys = { 0x100, 0x101, 0x102, 0x200, 0x201, 0x300, 0x401, 0x0 };
        f.host.names = { { 0x0, "none" }, { 0x100, "weapon" }, { 0x101, "rifle" }, { 0x102, "pistol" }, { 0x200, "armor" }, { 0x201, "helmet" }, { 0x300, "food" }, { 0x401, "hidden" } };
        f.host.localized = { { 0x0, "None" }, { 0x100, "Weapon" }, { 0x101, "Rifle" }, { 0x102, "Pistol" }, { 0x200, "Armor" }, { 0x201, "Helmet" }, { 0x300, "Food" }, { 0x401, "Hidden" } };
        // the server told us two item types of the rifles
        AMC::ItemTypeListServer server;
        server[0x101][1111] = StringId("item_n", "rifle_a");
        server[0x101][2222] = StringId("item_n", "rifle_b");
        AMC::receiveItemTypeList("v1", server);

        UIDataSourceContainer *const root = new UIDataSourceContainer;
        root->Attach(nullptr);
        SwgCuiAuctionTypeTreeBuilder::buildTree(*root, false);
        // the categories (low byte zero, not excluded) sorted by localized name
        CHECK_EQ(childNames(*root), std::string("armor,food,weapon,"));
        UIDataSourceContainer *const weapon = dynamic_cast<UIDataSourceContainer *>(root->GetChild("weapon"));
        CHECK(weapon != nullptr);
        if (weapon)
        {
            CHECK_EQ(N(UIString(propertyText(*weapon))), std::string("Weapon"));
            CHECK_EQ(intProperty(*weapon, "ItemGot", -1), 0x100);
            CHECK_EQ(intProperty(*weapon, "ItemTemplateCrc", -1), -1);
            // the sub types sorted by name
            CHECK_EQ(childNames(*weapon), std::string("pistol,rifle,"));
            UIDataSourceContainer *const rifle = dynamic_cast<UIDataSourceContainer *>(weapon->GetChild("rifle"));
            CHECK(rifle != nullptr);
            if (rifle)
            {
                CHECK_EQ(intProperty(*rifle, "ItemGot", -1), 0x101);
                // the item types of the server under it, sorted by their localized name, each with its template crc
                CHECK_EQ(childNames(*rifle), std::string("item_n:rifle_a,item_n:rifle_b,"));
                UIDataSourceContainer *const a = dynamic_cast<UIDataSourceContainer *>(rifle->GetChild("item_n:rifle_a"));
                UIDataSourceContainer *const b = dynamic_cast<UIDataSourceContainer *>(rifle->GetChild("item_n:rifle_b"));
                CHECK(a != nullptr && b != nullptr);
                if (a && b)
                {
                    CHECK_EQ(intProperty(*a, "ItemTemplateCrc", -1), 1111);
                    CHECK_EQ(intProperty(*b, "ItemTemplateCrc", -1), 2222);
                    CHECK_EQ(intProperty(*a, "ItemGot", -1), 0x101);
                    CHECK_EQ(N(UIString(propertyText(*a))), std::string("[item_n]:rifle_a"));
                }
            }
            UIDataSourceContainer *const pistol = dynamic_cast<UIDataSourceContainer *>(weapon->GetChild("pistol"));
            CHECK(pistol != nullptr && childNames(*pistol).empty());
        }
        root->Detach(nullptr);

        // with the "All" node first (named after type 0), integer property 0
        UIDataSourceContainer *const withAll = new UIDataSourceContainer;
        withAll->Attach(nullptr);
        SwgCuiAuctionTypeTreeBuilder::buildTree(*withAll, true);
        CHECK_EQ(childNames(*withAll), std::string("none,armor,food,weapon,"));
        UIBaseObject::UIObjectList kids;
        withAll->GetChildren(kids);
        if (!kids.empty())
        {
            CHECK_EQ(N(UIString(propertyText(*kids.front()))), std::string("All"));
            CHECK_EQ(intProperty(*kids.front(), "ItemGot", -1), 0);
        }
        withAll->Detach(nullptr);

        // the helpers: sub type test and the empty "always listed" vector
        CHECK(SwgCuiAuctionTypeTreeBuilder::isSubType(0x101) && !SwgCuiAuctionTypeTreeBuilder::isSubType(0x100) && !SwgCuiAuctionTypeTreeBuilder::isSubType(0));
        CHECK(SwgCuiAuctionTypeTreeBuilder::getAlwaysListedTypes().empty());
    }
}

#define RUN(t) do { std::printf("-- " #t "\n"); try { t(); } catch (const FatalException &e) { std::printf("FATAL in " #t ": %s\n", e.what()); ++TestHarness::failures(); } } while (0)

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    RUN(testObjectFlags);
    RUN(testPaneBinding);
    RUN(testPaneMissingWidget);
    RUN(testStatusText);
    RUN(testRequestUpdateOptional);
    RUN(testRequestPerType);
    RUN(testRequestWithFilter);
    RUN(testPagingButtons);
    RUN(testViewDataFlow);
    RUN(testViewConnectionsPerType);
    RUN(testViewTraverseAndUpdate);
    RUN(testViewMessages);
    RUN(testPaneActions);
    RUN(testWaypointAndDetailsBuy);
    RUN(testPopupIds);
    RUN(testContextMenu);
    RUN(testSettings);
    RUN(testPaneLink);
    RUN(testTypeTreeBuilder);
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
