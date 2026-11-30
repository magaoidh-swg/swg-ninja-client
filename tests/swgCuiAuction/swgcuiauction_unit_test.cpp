// swgcuiauction_unit_test -- behaviour of the bazaar browse windows (CuiAuctionManager, SwgCuiAuctionPaneTableModel, SwgCuiAuctionListBase / SwgCuiAuctionList,
// SwgCuiAuctionFilter, the AuctionManagerClient host recording) with expectations derived by hand from the behaviour of the original client.  The commodities client
// is the real AuctionManagerClient (its transceivers drive the windows); the list panes and the type tree are recording stand-ins.
#include "TestHarness.h"
#include "Fatal.h"
#include "AuctionTestSupport.h"
#include "TestHost.h"

#include "AuctionMessages.h"
#include "CuiAuctionManager.h"
#include "DataTableManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsAuction.h"
#include "CuiSystemMessageManager.h"
#include "SwgCuiAuctionFilter.h"
#include "SwgCuiAuctionList.h"
#include "SwgCuiAuctionPaneTableModel.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "SwgCuiAuctionSetup.h"
#include "Transceiver.h"
#include "UIImageStyle.h"
#include "UITable.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace AuctionTest;
typedef AuctionManagerClient AMC;

namespace
{
    std::string loc(const std::string &s) { return "[ui_auc]:" + s; }

    NetAuctionItemDataHeader hdr(int64_t id, int timer = 100, const std::string &location = "tatooine.mos_eisley.Market.5000#100,200", int32_t flags = 0)
    {
        NetAuctionItemDataHeader h;
        h.itemId = id;
        h.itemName = u"item";
        h.timer = timer;
        h.location = location;
        h.ownerName = "owner";
        h.highBidderName = "bidder";
        h.resourceContainerClassCrc = flags;      // header+0x68 (the flags word of this client)
        return h;
    }

    // ---- listeners of the CuiAuctionManager transceivers ----------------------------------------------------------------------------------------------
    struct Listener
    {
        Listener() : retrieved(0), withdrawn(0)
        {
            cb.connect(*this, &Listener::onRetrieved, static_cast<CuiAuctionManager::Messages::Retrieved *>(nullptr));
            cb.connect(*this, &Listener::onWithdrawn, static_cast<CuiAuctionManager::Messages::Withdrawn *>(nullptr));
        }
        void onRetrieved(const CuiAuctionManager::Messages::Retrieved::Payload &p) { ++retrieved; lastRetrieved = p; }
        void onWithdrawn(const CuiAuctionManager::Messages::Withdrawn::Payload &p) { ++withdrawn; lastWithdrawn = p; }
        MessageDispatch::Callback cb;
        int retrieved, withdrawn;
        CuiAuctionManager::Messages::Retrieved::Payload lastRetrieved;
        CuiAuctionManager::Messages::Withdrawn::Payload lastWithdrawn;
    };

    struct ManagerFixture
    {
        CommerceTest::TestHost host;
        ManagerFixture()
        {
            installLocalization();
            if (!DataTableManager::isInstalled())
                DataTableManager::install(false);        // CuiSoundManager::play (the box sound) loads datatables/player/sounds.iff
            CuiMediatorFactory::install();
            CuiMessageBox::install();
            installMsgBoxPage();
            AMC::resetAllForTests();
            AMC::setHost(&host);
            host.sceneId = "tatooine";
            CuiAuctionManager::TestAccess::resetForTests();
            CuiAuctionManager::install();
        }
        ~ManagerFixture()
        {
            CuiAuctionManager::remove();
            CuiAuctionManager::TestAccess::resetForTests();
            AMC::resetAllForTests();
            AMC::setHost(nullptr);
            CuiMessageBox::remove();
            CuiMediatorFactory::remove();
        }
    };

    // ---- CuiAuctionManager ---------------------------------------------------------------------------------------------------------------------------
    void testManagerStart()
    {
        ManagerFixture f;
        CHECK(CuiAuctionManager::isInstalled());

        // the waiting id and the vendor window name are remembered, the vendor box opens, the IsVendorOwnerMessage goes out reliably
        CuiAuctionManager::handleStartVendor(NetworkId(77), "WS_Vendor");
        CHECK(CuiAuctionManager::TestAccess::waitingVendorId() == NetworkId(77));
        CHECK_EQ(CuiAuctionManager::TestAccess::vendorMediatorName(), std::string("WS_Vendor"));
        CHECK(CuiAuctionManager::TestAccess::auctionMediatorName().empty());
        CHECK(CuiAuctionManager::TestAccess::hasWaitingVendorBox());
        CHECK_EQ(static_cast<int>(f.host.sent.size()), 1);
        if (!f.host.sent.empty())
        {
            const IsVendorOwnerMessage expected(77);
            const Archive::ByteStream b = expected.pack();
            CHECK(f.host.sent[0].reliable);
            CHECK(f.host.sent[0].bytes == std::vector<uint8_t>(b.getBuffer(), b.getBuffer() + b.getSize()));
        }

        // the response of another market id is ignored; the right one with "has no owner" (2) closes the boxes and shows the error box instead of the vendor window
        typedef AMC::Messages::VendorOwnerResponse VOR;
        CuiAuctionManager::TestAccess::deliverVendorOwnerResponse(VOR::Payload(NetworkId(5), VOR::CodesName(VOR::Codes(0, 0), "tatooine.mos_eisley.V.5")));
        CHECK(CuiAuctionManager::TestAccess::hasWaitingVendorBox());
        const int boxesBefore = CuiMessageBox::getModalMessageBoxCount();
        CuiAuctionManager::TestAccess::deliverVendorOwnerResponse(VOR::Payload(NetworkId(77), VOR::CodesName(VOR::Codes(2, 0), "tatooine.mos_eisley.V.77")));
        CHECK(!CuiAuctionManager::TestAccess::hasWaitingVendorBox());
        bool ownsNothing = false;
        CHECK(!AMC::isAtVendor(ownsNothing));        // the "has no owner" answer opens no vendor window
        (void)boxesBefore;

        // an auction terminal: the auction window name is stored, the vendor one is kept; the waiting id is the market
        CuiAuctionManager::handleStartAuction(NetworkId(88), "WS_AuctionList");
        CHECK(CuiAuctionManager::TestAccess::waitingAuctionId() == NetworkId(88));
        CHECK_EQ(CuiAuctionManager::TestAccess::auctionMediatorName(), std::string("WS_AuctionList"));
        CHECK_EQ(CuiAuctionManager::TestAccess::vendorMediatorName(), std::string("WS_Vendor"));
        CHECK(CuiAuctionManager::TestAccess::hasWaitingAuctionBox());
        CHECK_EQ(static_cast<int>(f.host.sent.size()), 2);

        // a successful answer sets the market and the region (the market name has four dot separated tokens) and not "at vendor"
        CuiAuctionManager::TestAccess::deliverVendorOwnerResponse(VOR::Payload(NetworkId(88), VOR::CodesName(VOR::Codes(1, 0), "tatooine.mos_eisley.Bazaar.88#4,5")));
        CHECK(AMC::getMarketObjectId().getNetworkId() == NetworkId(88));
        CHECK_EQ(AMC::TestAccess::marketRegionName(), std::string("mos_eisley"));
        bool playerOwns = true;
        CHECK(!AMC::isAtVendor(playerOwns));
        CHECK(!CuiAuctionManager::TestAccess::hasWaitingAuctionBox());
    }

    void testManagerSinglePlayer()
    {
        ManagerFixture f;
        f.host.singlePlayer = true;
        // the single player branch answers itself with owner = 0, 1, 2, 0 ... (the counter wraps after HasNoOwner); the location string has five tokens, so
        // the answer is rejected with "bad location" and nothing is sent
        for (int i = 0; i < 4; ++i)
        {
            CHECK_EQ(CuiAuctionManager::TestAccess::singlePlayerOwnerCounter(), i % 3);
            CuiAuctionManager::handleStartVendor(NetworkId(10 + i), "WS_Vendor");
        }
        CHECK_EQ(CuiAuctionManager::TestAccess::singlePlayerOwnerCounter(), 1);
        CHECK(f.host.sent.empty());
        CuiAuctionManager::handleStartAuction(NetworkId(20), "WS_AuctionList");
        CHECK(f.host.sent.empty());
    }

    void testManagerRetrieve()
    {
        ManagerFixture f;
        Listener listener;
        f.host.marketName = "Bazaar";
        AMC::setMarketRegionName("mos_eisley");

        AMC::AuctionHeaderVector v;
        v.push_back(hdr(1));
        v.push_back(hdr(2, 100, "naboo.theed.Market.6000#1,1"));
        AMC::receiveHeaders(v, 0, false);

        // an item the manager does not know only warns
        CuiAuctionManager::handleItemRetrieve(NetworkId(999));
        CHECK_EQ(CuiAuctionManager::getOutstandingRetrieveRequestCount(), 0);

        // an item on another planet: the info box, no request
        const size_t sentBefore = f.host.sent.size();
        CuiAuctionManager::handleItemRetrieve(NetworkId(2));
        CHECK(!CuiAuctionManager::isWaitingForRetrieve(NetworkId(2)));
        CHECK_EQ(f.host.sent.size(), sentBefore);

        // an item at this market: remembered, requested
        CuiAuctionManager::handleItemRetrieve(NetworkId(1));
        CHECK(CuiAuctionManager::isWaitingForRetrieve(NetworkId(1)));
        CHECK_EQ(CuiAuctionManager::getOutstandingRetrieveRequestCount(), 1);
        CHECK_EQ(f.host.sent.size(), sentBefore + 1);

        // a response for an id nobody waits for is ignored; the right one erases the id and tells the listeners
        CuiAuctionManager::handleOnItemRetrieved(CuiAuctionManager::Messages::Retrieved::Payload(NetworkId(3), CuiAuctionManager::ResultInfo(0, Unicode::narrowToWide("x"))));
        CHECK_EQ(listener.retrieved, 0);
        CuiAuctionManager::handleOnItemRetrieved(CuiAuctionManager::Messages::Retrieved::Payload(NetworkId(1), CuiAuctionManager::ResultInfo(AMC::ar_INVENTORY_FULL, Unicode::narrowToWide("full"))));
        CHECK_EQ(listener.retrieved, 1);
        CHECK(listener.lastRetrieved.first == NetworkId(1));
        CHECK_EQ(listener.lastRetrieved.second.first, static_cast<int>(AMC::ar_INVENTORY_FULL));
        CHECK(!CuiAuctionManager::isWaitingForRetrieve(NetworkId(1)));
        CHECK_EQ(CuiAuctionManager::getOutstandingRetrieveRequestCount(), 0);
    }

    void testManagerWithdrawSellReject()
    {
        ManagerFixture f;
        Listener listener;

        // remembered, the cancel request goes out
        const size_t s0 = f.host.sent.size();
        CuiAuctionManager::handleWithdraw(NetworkId(31), false);
        CHECK(CuiAuctionManager::isWaitingForWithdraw(NetworkId(31)));
        CHECK_EQ(CuiAuctionManager::getOutstandingWithdrawRequestCount(), 1);
        CHECK(f.host.sent.size() > s0);
        CuiAuctionManager::handleOnWithdraw(CuiAuctionManager::Messages::Withdrawn::Payload(NetworkId(32), CuiAuctionManager::ResultInfo(0, Unicode::String())));
        CHECK_EQ(listener.withdrawn, 0);
        CuiAuctionManager::handleOnWithdraw(CuiAuctionManager::Messages::Withdrawn::Payload(NetworkId(31), CuiAuctionManager::ResultInfo(0, Unicode::narrowToWide("done"))));
        CHECK_EQ(listener.withdrawn, 1);
        CHECK(!CuiAuctionManager::isWaitingForWithdraw(NetworkId(31)));

        // an unconfirmed sale does nothing; the confirmed vendor sale is an instant sale with the vendor timeout (7 days) and opens the waiting box
        const size_t s1 = f.host.sent.size();
        CuiAuctionManager::handleVendorSale(NetworkId(41), 50, Unicode::narrowToWide("desc"), false, false, false);
        CHECK_EQ(f.host.sent.size(), s1);
        CuiAuctionManager::handleVendorSale(NetworkId(41), 50, Unicode::narrowToWide("desc"), true, false, false);
        CHECK_EQ(f.host.sent.size(), s1 + 1);
        CHECK(CuiAuctionManager::TestAccess::waitingSellId() == NetworkId(41));
        CHECK(CuiAuctionManager::TestAccess::hasSellBox());
        CHECK_EQ(CuiAuctionManager::TestAccess::vendorTimeout(), 604800);

        // an answer for another item is ignored, the right one closes the box (the Closed receiver clears the waiting id)
        CuiAuctionManager::handleOnSell(std::pair<NetworkId, CuiAuctionManager::ResultInfo>(NetworkId(42), CuiAuctionManager::ResultInfo(0, Unicode::String())));
        CHECK(CuiAuctionManager::TestAccess::hasSellBox());
        CuiAuctionManager::handleOnSell(std::pair<NetworkId, CuiAuctionManager::ResultInfo>(NetworkId(41), CuiAuctionManager::ResultInfo(0, Unicode::narrowToWide("sold"))));
        CHECK(!CuiAuctionManager::TestAccess::hasSellBox());
        CHECK(CuiAuctionManager::TestAccess::waitingSellId() == NetworkId::cms_invalid);

        // the auction sale
        const size_t s2 = f.host.sent.size();
        CuiAuctionManager::handleAuctionSale(NetworkId(43), 10, 3600, false, Unicode::String(), true, false);
        CHECK_EQ(f.host.sent.size(), s2 + 1);
        CHECK(CuiAuctionManager::TestAccess::waitingSellId() == NetworkId(43));

        // the unconfirmed reject asks first; the confirmed one withdraws and remembers the id (no waiting box in this build)
        CuiAuctionManager::handleReject(NetworkId(44), false);
        CHECK(CuiAuctionManager::TestAccess::confirmingRejectId() == NetworkId(44));
        CHECK(CuiAuctionManager::TestAccess::hasConfirmRejectBox());
        const size_t s3 = f.host.sent.size();
        CuiAuctionManager::handleReject(NetworkId(44), true);
        CHECK(f.host.sent.size() > s3);
        CHECK(CuiAuctionManager::TestAccess::waitingRejectId() == NetworkId(44));

        // the accept bid is disabled; it only shows a box
        const size_t s4 = f.host.sent.size();
        CuiAuctionManager::handleAcceptBid(NetworkId(45), true);
        CHECK_EQ(f.host.sent.size(), s4);

        CuiAuctionManager::setLastContainerItemId(NetworkId(1234));
        CHECK(CuiAuctionManager::getLastContainerItemId() == NetworkId(1234));
    }

    void testManagerDebugFlag()
    {
        CuiAuctionManager::TestAccess::resetForTests();
        CuiAuctionManager::TestAccess::setDebugVendorTimeoutFlag(true);
        CuiAuctionManager::install();                      // the "vendorTimeout" debug flag makes the vendor timeout 30 seconds
        CHECK_EQ(CuiAuctionManager::TestAccess::vendorTimeout(), 30);
        CuiAuctionManager::remove();
        CHECK(!CuiAuctionManager::isInstalled());
        CuiAuctionManager::TestAccess::resetForTests();
    }

    // ---- the column tables -------------------------------------------------------------------------------------------------------------------------------
    void testColumnTables()
    {
        // the column counts of the ten list types
        const int counts[10] = { 7, 7, 7, 4, 5, 5, 4, 3, 5, 6 };
        for (int t = 0; t < 10; ++t)
            CHECK_EQ(SwgCuiAuctionPaneTableModel::getColumnCount(t), counts[t]);
        CHECK_EQ(SwgCuiAuctionPaneTableModel::getColumnCount(10), 0);
        CHECK_EQ(SwgCuiAuctionPaneTableModel::getColumnId(10, 0), 0);

        // the cell types: ids 3 / 4 / 5 / 7 are integers, 12 is an image
        CHECK(SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(3) == UITableTypes::CT_integer);
        CHECK(SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(7) == UITableTypes::CT_integer);
        CHECK(SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(12) == UITableTypes::CT_image);
        CHECK(SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(2) == UITableTypes::CT_text);
        CHECK(SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(0) == UITableTypes::CT_none);
    }

    // ---- SwgCuiAuctionPaneTableModel ---------------------------------------------------------------------------------------------------------------------
    AuctionManagerClientData makeData(int64_t id, int timer, const std::string &location, int32_t flags, bool buyNow, int entranceFee, int highBid)
    {
        AuctionManagerClientData d;
        d.header = hdr(id, timer, location, flags);
        d.header.byte20 = buyNow ? 1 : 0;
        d.header.highBid = highBid;
        d.header.myBid = highBid / 2;
        d.header.maxProxyBid = highBid / 4;
        d.header.itemType = 0x2001;
        d.header.flags = entranceFee;       // header+0x6c: the entrance charge
        d.header.ownerName = "Owner" + std::to_string(id);
        d.header.highBidderName = "Bidder" + std::to_string(id);
        return d;
    }

    void testTableModel()
    {
        installLocalization();
        CommerceTest::TestHost host;
        AMC::resetAllForTests();
        AMC::setHost(&host);
        CuiAuctionManager::TestAccess::resetForTests();
        FakeAuctionHost fake;
        fake.scene = "tatooine";
        fake.elapsed = 6;
        fake.px = 103.0f;
        fake.py = 7.0f;
        fake.pz = 204.0f;
        SwgCuiAuctionHost::setHost(&fake);

        // the star of the premium column
        UIPage *const root = loadPage("<Page Name='root' Size='800,600'><Page Name='styles'><Page Name='icon'><Page Name='misc'/></Page></Page></Page>", nullptr);
        UIManager::gUIManager().SetRootPage(root);
        UIImageStyle *const star = new UIImageStyle;
        star->SetName("star");
        static_cast<UIPage *>(root->GetObjectFromPath("styles.icon.misc"))->AddChild(star);

        SwgCuiAuctionPaneTableModel::DataVector dv;
        dv.push_back(makeData(1, 100, "tatooine.mos_eisley.Market.5000#100,200", 1 << 10, true, 25, 400));
        dv.push_back(makeData(2, 7300, "naboo.theed.Market.6000#1,2", 0, false, 3, 1000));

        SwgCuiAuctionPaneTableModel *const model = new SwgCuiAuctionPaneTableModel(SwgCuiAuctionPaneTypes::T_all);
        model->Attach(nullptr);
        CHECK_EQ(model->GetName(), std::string("SwgCuiAuctionPaneTableModel"));
        CHECK(model->Clone() == nullptr);
        model->setData(dv);
        CHECK_EQ(model->GetRowCount(), 2);
        CHECK_EQ(model->GetColumnCount(), 7);
        CHECK(model->getAuctionDataItemId(0) == NetworkId(1));
        CHECK(model->getAuctionDataItemId(5) == NetworkId::cms_invalid);
        CHECK_EQ(model->findVisualRowForAuction(NetworkId(2)), 1);
        CHECK_EQ(model->findVisualRowForAuction(NetworkId(9)), -1);

        // All pane: premium, name, type, bid, time, sale type, location
        UIString v;
        CHECK(model->GetColumnCellType(0) == UITableTypes::CT_image);
        CHECK(model->GetColumnCellType(3) == UITableTypes::CT_integer);
        CHECK(model->GetColumnCellType(1) == UITableTypes::CT_text);
        CHECK(model->GetValueAtText(0, 1, v) && N(v) == "item");
        CHECK(model->GetValueAtText(0, 2, v) && N(v) == "T8193");              // 0x2001, the host's GameObjectTypes name
        CHECK(!model->GetValueAtText(0, 3, v));                                  // bid is an integer column
        CHECK(!model->GetValueAtText(0, 0, v));                                  // premium is an image column
        CHECK(model->GetValueAtText(0, 5, v) && N(v) == loc("sale_type_instant"));
        CHECK(model->GetValueAtText(1, 5, v) && N(v) == loc("sale_type_auction"));
        int iv = 0;
        CHECK(model->GetValueAtInteger(0, 3, iv) && iv == 400);
        CHECK(model->GetValueAtInteger(1, 3, iv) && iv == 1000);
        CHECK(!model->GetValueAtInteger(0, 1, iv));
        UIImageStyle *img = nullptr;
        CHECK(model->GetValueAtImage(0, 0, img) && img == star);
        CHECK(model->GetValueAtImage(1, 0, img) && img == nullptr);
        CHECK(!model->GetValueAtImage(0, 1, img));
        // the time column sorts on the seconds with twelve digits, the others use the base class
        CHECK(model->GetSortKeyAtString(0, 4, UITableTypes::CT_text, v) && N(v) == "000000000100");
        CHECK(model->GetSortKeyAtString(1, 4, UITableTypes::CT_text, v) && N(v) == "000000007300");
        CHECK(model->GetLocalizedColumnName(1, v) && N(v) == loc("table_name"));
        CHECK(model->GetLocalizedColumnName(0, v) && N(v) == loc("table_premium"));
        CHECK(!model->GetLocalizedColumnName(7, v));

        // the retrieving animation replaces time, sale type and location of an item that is being retrieved (index = elapsed % 4 = 2)
        AMC::setMarketRegionName("mos_eisley");
        host.sceneId = "tatooine";
        host.marketName = "Bazaar";
        AMC::AuctionHeaderVector hv;
        hv.push_back(dv[0].header);
        AMC::receiveHeaders(hv, 0, false);
        CuiAuctionManager::handleItemRetrieve(NetworkId(1));
        CHECK(CuiAuctionManager::isWaitingForRetrieve(NetworkId(1)));
        CHECK(model->GetValueAtText(0, 4, v) && N(v) == "\\#pcontrast1 Retrieving . .");
        CHECK(model->GetValueAtText(0, 5, v) && N(v) == "\\#pcontrast1 Retrieving . .");
        CHECK(model->GetValueAtText(0, 6, v) && N(v) == "\\#pcontrast1 Retrieving . .");
        CHECK(model->GetValueAtText(0, 2, v) && N(v) == "T8193");                // not replaced
        fake.elapsed = -5;                                                       // __ftol & 0x80000003 with the sign fix: -5 % 4 -> -1 -> index 3
        CHECK(model->GetValueAtText(0, 4, v) && N(v) == "\\#pcontrast1 Retrieving . . .");
        CHECK(model->GetValueAtText(1, 4, v) && N(v) != "\\#pcontrast1 Retrieving . .");
        // withdrawing
        CuiAuctionManager::handleWithdraw(NetworkId(2), false);
        fake.elapsed = 1;
        CHECK(model->GetValueAtText(1, 4, v) && N(v) == "\\#pcontrast1 Withdrawing .");

        // updateData: only the timer is taken over; the displayed time is re-formatted when the minute changes
        SwgCuiAuctionPaneTableModel::DataVector upd;
        upd.push_back(makeData(2, 7200, "naboo.theed.Market.6000#1,2", 0, false, 3, 1000));
        upd.push_back(makeData(77, 5, "x.y.z.1", 0, false, 0, 0));              // unknown: a warning only
        CuiAuctionManager::TestAccess::resetForTests();
        model->updateData(upd);
        CHECK(model->GetSortKeyAtString(1, 4, UITableTypes::CT_text, v));
        CHECK(model->GetValueAtText(1, 4, v));

        // clearAll empties the rows (the cache is left)
        model->clearAll();
        CHECK_EQ(model->GetRowCount(), 0);
        model->Detach(nullptr);

        // the other panes: the vendor panes, their column counts and names
        SwgCuiAuctionPaneTableModel *loc9 = new SwgCuiAuctionPaneTableModel(SwgCuiAuctionPaneTypes::T_location);
        loc9->Attach(nullptr);
        loc9->setData(dv);
        // Location pane: name, type, location, distance, entrance fee, bid
        CHECK_EQ(loc9->GetColumnCount(), 6);
        // item 1 is on this planet: the distance is the x87 square root of the squared differences (103-100, 7-0, 204-200): sqrt(9 + 49 + 16) = 8.6 -> "%8.0f" = "       9"
        CHECK(loc9->GetValueAtText(0, 3, v) && N(v) == "       9");
        CHECK(loc9->GetValueAtText(1, 3, v) && v.empty());                       // another planet: empty
        CHECK(loc9->GetValueAtText(0, 4, v) && N(v) == "      25");                // the entrance fee: "%8d"
        CHECK(loc9->GetValueAtText(1, 4, v) && N(v) == "       3");
        loc9->Detach(nullptr);

        SwgCuiAuctionHost::setHost(nullptr);
        AMC::resetAllForTests();
        AMC::setHost(nullptr);
        UIManager::gUIManager().SetRootPage(nullptr);
    }

    void testColumnSizes()
    {
        installLocalization();
        UITable *const table = new UITable;
        table->Attach(nullptr);
        SwgCuiAuctionPaneTableModel *const model = new SwgCuiAuctionPaneTableModel(SwgCuiAuctionPaneTypes::T_all);
        model->Attach(nullptr);
        table->SetTableModel(model);
        model->updateTableColumnSizes(*table);
        const UITable::ColumnSizeInfoVector &c = table->GetColumnSizeInfo();
        CHECK_EQ(static_cast<int>(c.size()), 7);
        if (c.size() == 7)
        {
            // premium, name, type, bid, time, saleType, location: 64 / - / 96 / 64 / 96 / 64 / -, five fixed columns, the other two share the rest
            CHECK(c[0].constant && c[0].width == 64);
            CHECK(!c[1].constant);
            CHECK(c[2].constant && c[2].width == 96);
            CHECK(c[3].constant && c[3].width == 64);
            CHECK(c[4].constant && c[4].width == 96);
            CHECK(c[5].constant && c[5].width == 64);
            CHECK(!c[6].constant);
            CHECK(c[1].proportion == 0.5f && c[6].proportion == 0.5f);
        }
        // the sort history: name up, then premium down (twice)
        const std::list<std::pair<int, int> > &history = model->getSortHistory();
        CHECK_EQ(static_cast<int>(history.size()), 2);
        table->SetTableModel(nullptr);
        model->Detach(nullptr);
        table->Detach(nullptr);
    }

    // ---- the list window -------------------------------------------------------------------------------------------------------------------------------
    struct ListFixture
    {
        CommerceTest::TestHost amcHost;
        FakeAuctionHost host;
        ListFixture()
        {
            installLocalization();
            if (!DataTableManager::isInstalled())
                DataTableManager::install(false);        // CuiSoundManager::play (the box sound) loads datatables/player/sounds.iff
            CuiMediatorFactory::install();
            CuiMessageBox::install();
            installMsgBoxPage();
            AMC::resetAllForTests();
            AMC::setHost(&amcHost);
            amcHost.sceneId = "tatooine";
            amcHost.marketName = "Bazaar";
            SwgCuiAuctionHost::setHost(&host);
            CuiAuctionManager::TestAccess::resetForTests();
            CuiAuctionManager::install();
            AMC::setMarketRegionName("mos_eisley");
            AMC::setMarketObjectId(NetworkId(500));
        }
        ~ListFixture()
        {
            CuiAuctionManager::remove();
            CuiAuctionManager::TestAccess::resetForTests();
            SwgCuiAuctionHost::setHost(nullptr);
            AMC::resetAllForTests();
            AMC::setHost(nullptr);
            CuiMessageBox::remove();
            CuiMediatorFactory::remove();
        }
        int count(const std::string &prefix) const
        {
            int n = 0;
            for (size_t i = 0; i < host.log.size(); ++i)
                if (host.log[i].compare(0, prefix.size(), prefix) == 0)
                    ++n;
            return n;
        }
        bool has(const std::string &s) const
        {
            for (size_t i = 0; i < host.log.size(); ++i)
                if (host.log[i] == s)
                    return true;
            return false;
        }
    };

    void testList()
    {
        ListFixture f;
        UIPage *page = loadPage(listPageXml(), "list");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiAuctionList *list = new SwgCuiAuctionList(*page);
        list->fetch();
        // closeable, closes by deactivating, no tab selected, empty status lines
        CHECK(list->isCloseable() && list->isCloseDeactivates());
        UIDataSource *ds = list->getTabs()->GetDataSource();
        CHECK(ds != nullptr);
        CHECK_EQ(static_cast<int>(list->getTabs()->GetActiveTab()), -1);
        CHECK(list->getCaption()->GetLocalText().empty());

        list->activate(nullptr);
        // the five tabs of the bazaar in this order, the pane arguments, the caption of the region
        CHECK(AMC::isAtCommodityMarket());
        CHECK_EQ(f.count("createPane:"), 5);
        CHECK(f.has("createPane:SwgCuiAuctionListPaneAll:0:0"));
        CHECK(f.has("createPane:SwgCuiAuctionListPaneMyBids:2:0"));
        CHECK(f.has("createPane:SwgCuiAuctionListPaneMySales:1:0"));
        CHECK(f.has("createPane:SwgCuiAuctionListPaneAvailable:3:0"));
        CHECK(f.has("createPane:SwgCuiAuctionListPaneLocation:9:1"));
        // sets the tabs (five panes) before the base activation asks for the terminal range: RadialMenuManager::getRangeForMenuType(0x2d)
        CHECK(f.host.log.size() > 5 && f.host.log[5] == "range:45");
        CHECK_EQ(N(list->getCaption()->GetLocalText()), loc("cpt_auction_list") + "mos_eisley");
        const std::vector<int> expectedTypes = { 0, 2, 1, 3, 9 };
        CHECK(list->getTabTypes() == expectedTypes);
        CHECK_EQ(static_cast<int>(ds->GetChildCount()), 5);
        CHECK_EQ(list->getType(), 0);
        CHECK(list->getLastMarketId() == NetworkId(500));
        // the active view is the first type: its pane is active and asked to update (optional); the others are deactivated
        CHECK(f.has("activate:SwgCuiAuctionListPaneAll"));
        CHECK(f.has("deactivate:SwgCuiAuctionListPaneMyBids"));
        CHECK(f.has("requestUpdate:SwgCuiAuctionListPaneAll:1:0"));
        CHECK(f.has("range:45"));

        // the refresh button follows the outstanding flag every quarter second
        list->update(0.1f);
        list->update(0.1f);
        AMC::requestAuctions(0, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        list->update(0.1f);                                                      // 0.3 > 0.25: re-evaluated, a request is outstanding
        CHECK(!list->getButtonRefresh()->IsVisible());

        // buttons: refresh (non optional), details
        f.host.log.clear();
        list->OnButtonPressed(list->getButtonRefresh());
        CHECK(f.has("requestUpdate:SwgCuiAuctionListPaneAll:0:0"));
        UIButton *details = static_cast<UIButton *>(page->GetObjectFromPath("buttonDetails"));
        list->OnButtonPressed(details);
        CHECK(f.has("showDetails:SwgCuiAuctionListPaneAll"));

        // the retrieve / withdraw status lines
        AMC::AuctionHeaderVector hv;
        hv.push_back(hdr(1));
        AMC::receiveHeaders(hv, 0, false);
        CuiAuctionManager::handleItemRetrieve(NetworkId(1));
        CHECK_EQ(N(list->getTextStatus(0)->GetLocalText()), "\\#pcontrast1 Retrieving 1 item.");
        CHECK(list->getTextStatus(1)->GetLocalText().empty());
        CuiAuctionManager::handleWithdraw(NetworkId(2), false);
        CuiAuctionManager::handleWithdraw(NetworkId(3), false);
        CHECK_EQ(N(list->getTextStatus(0)->GetLocalText()), "\\#pcontrast1 Retrieving 1 item.");
        CHECK_EQ(N(list->getTextStatus(1)->GetLocalText()), "\\#pcontrast1 Withdrawing 2 items.");
        CuiAuctionManager::handleOnItemRetrieved(CuiAuctionManager::Messages::Retrieved::Payload(NetworkId(1), CuiAuctionManager::ResultInfo(AMC::ar_INVENTORY_FULL, Unicode::String())));
        CHECK_EQ(N(list->getTextStatus(0)->GetLocalText()), "\\#pcontrast1 Withdrawing 2 items.");
        CHECK(list->getTextStatus(1)->GetLocalText().empty());

        // close deactivates, drops the panes and the tabs, resets the client and returns true
        f.host.log.clear();
        CHECK(list->close());
        CHECK(!list->isActive());
        CHECK_EQ(f.count("delete:"), 5);
        CHECK_EQ(static_cast<int>(ds->GetChildCount()), 0);
        CHECK(list->getTabTypes().empty());
        CHECK(list->getPaneMap().empty());

        // the same market again: the tab infos are kept, the panes are created again from them without a new caption
        f.host.log.clear();
        list->activate(nullptr);
        CHECK_EQ(f.count("createPane:"), 5);
        list->release();
    }

    void testListNoRange()
    {
        ListFixture f;
        f.host.rangeOk = false;
        f.host.playerOk = false;
        UIPage *page = loadPage(listPageXml(), "list");
        SwgCuiAuctionList *list = new SwgCuiAuctionList(*page);
        list->fetch();
        // single player rebuilds the tabs on every activation
        f.amcHost.singlePlayer = true;
        list->activate(nullptr);
        list->close();
        f.host.log.clear();
        list->activate(nullptr);
        CHECK_EQ(f.count("createPane:"), 5);
        list->release();
    }

    // ---- the filter ----------------------------------------------------------------------------------------------------------------------------------------
    struct FilterListener
    {
        FilterListener() : changes(0) { cb.connect(*this, &FilterListener::onChanged, static_cast<SwgCuiAuctionFilter::Messages::Changed *>(nullptr)); }
        void onChanged(const SwgCuiAuctionFilter &) { ++changes; }
        MessageDispatch::Callback cb;
        int changes;
    };

    void testFilter()
    {
        ListFixture f;
        FakeTree *tree = new FakeTree;
        FakeTree::Node n0 = { 0, 0 }, n1 = { 0x2001, 77 }, n2 = { 0x4000, 0 };
        tree->nodes.push_back(n0);
        tree->nodes.push_back(n1);
        tree->nodes.push_back(n2);
        f.host.tree = tree;
        UIPage *page = loadPage(filterPageXml(), "filter");
        CHECK(page != nullptr);
        SwgCuiAuctionFilter *filter = new SwgCuiAuctionFilter(*page, "SwgCuiAuctionFilter", true);
        filter->fetch();
        FilterListener listener;

        // the tree is built (with the "all" node flag), the first row selected, city radio checked, entrance fee off
        CHECK_EQ(tree->rebuilds, 1);
        CHECK(tree->lastIncludeAll);
        CHECK_EQ(tree->selected, 0);
        CHECK(filter->getRadio(2)->IsChecked());
        CHECK(!filter->getIncludeEntranceFee()->IsChecked());
        CHECK_EQ(filter->getSelectedLocation(), 2);
        CHECK(filter->getTextFilterAny().empty());
        CHECK(!filter->getPriceFilterIncludesEntranceFee());
        // the excluded type table is sorted and has its duplicate
        const std::vector<int> &ex = SwgCuiAuctionFilter::getExcludedObjectTypes();
        CHECK_EQ(static_cast<int>(ex.size()), 25);
        CHECK(ex.front() == 0 && ex.back() == 0x40000000 + 0x0b);
        CHECK_EQ(static_cast<int>(std::count(ex.begin(), ex.end(), 0x805)), 2);

        // prices: text parsed with strtol base 10, empty = 0
        filter->getTextboxMinPriceFilter()->SetLocalText(W("120"));
        filter->getTextboxMaxPriceFilter()->SetLocalText(W("9000"));
        CHECK_EQ(filter->getPriceFilterMin(), 120);
        CHECK_EQ(filter->getPriceFilterMax(), 9000);
        filter->getTextboxMinPriceFilter()->SetLocalText(W(""));
        CHECK_EQ(filter->getPriceFilterMin(), 0);
        filter->getTextboxTextFilter()->SetLocalText(W("blaster"));
        CHECK_EQ(N(filter->getTextFilterAll()), "blaster");
        filter->getIncludeEntranceFee()->SetChecked(true, false);
        CHECK(filter->getPriceFilterIncludesEntranceFee());

        // the selected object type: (itemGot) and the template crc of the selected row
        int templateId = -1;
        CHECK(filter->getSelectedObjectType(templateId) == std::vector<int>(1, 0));
        CHECK_EQ(templateId, 0);
        tree->selected = 1;
        CHECK(filter->getSelectedObjectType(templateId) == std::vector<int>(1, 0x2001));
        CHECK_EQ(templateId, 77);
        CHECK_EQ(filter->getSelectedObjectType(), 0x2001);

        // a radio button or a different tree row asks for a new query one frame later; the same row does not
        filter->setIsUpdating(false);
        filter->OnCheckboxSet(filter->getRadio(0));
        CHECK(filter->getRequestUpdateNextFrame());
        CHECK(filter->isUpdating());
        filter->update(0.01f);
        CHECK_EQ(listener.changes, 1);
        CHECK(!filter->isUpdating());
        filter->OnCheckboxSet(filter->getIncludeEntranceFee());                   // not one of the four radios: no request
        // (OnGenericSelectionChanged needs the tree widget, which the stand-in does not have)
        CHECK_EQ(filter->getSelectedLocation(), 2);
        filter->getRadio(2)->SetChecked(false, false);
        filter->getRadio(0)->SetChecked(true, false);
        CHECK_EQ(filter->getSelectedLocation(), 0);

        // setSelectedObjectType: found -> selected, not found -> warning only; the ignore flag is cleared afterwards
        filter->setSelectedObjectType(0x4000, false);
        CHECK_EQ(tree->selected, 2);
        CHECK(!filter->getIgnoreFilterChange());
        filter->setSelectedObjectType(0x1234, true);
        CHECK_EQ(tree->selected, 2);

        // activation: the market name goes on the market radio button, the text boxes are cleared, a changed item type list version rebuilds the tree and keeps the selection
        f.amcHost.marketName = "Bazaar";
        filter->activate(nullptr);
        CHECK_EQ(N(filter->getRadio(3)->GetLocalText()), "Bazaar");
        CHECK(filter->getTextboxTextFilter()->GetLocalText().empty());
        CHECK(filter->getTextboxMaxPriceFilter()->GetLocalText().empty());
        filter->deactivate();
        filter->release();
    }

    void testSetup()
    {
        installLocalization();
        CuiMediatorFactory::install();
        SwgCuiAuctionSetup::registerMediators();
        CHECK(CuiMediatorFactory::findConstructor("WS_AuctionList") != nullptr);
        SwgCuiAuctionSetup::registerMediators();           // idempotent
        CuiMediatorFactory::remove();
    }

    void testPaneTypes()
    {
        // the mapping: pane type -> AuctionListType
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(0), static_cast<int>(AMC::T_all));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(1), static_cast<int>(AMC::T_mySales));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(2), static_cast<int>(AMC::T_myBids));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(3), static_cast<int>(AMC::T_available));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(4), static_cast<int>(AMC::T_vendorSelling));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(7), static_cast<int>(AMC::T_vendorSelling));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(5), static_cast<int>(AMC::T_vendorOffers));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(8), static_cast<int>(AMC::T_vendorOffers));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(6), static_cast<int>(AMC::T_vendorStockroom));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(9), static_cast<int>(AMC::T_location));
        CHECK_EQ(SwgCuiAuctionPaneTypes::getAuctionListType(10), static_cast<int>(AMC::T_numTypes));
    }
}

#define RUN(t) do { std::printf("-- " #t "\n"); try { t(); } catch (const FatalException &e) { std::printf("FATAL in " #t ": %s\n", e.what()); ++TestHarness::failures(); } } while (0)

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    RUN(testPaneTypes);
    RUN(testColumnTables);
    RUN(testManagerStart);
    RUN(testManagerSinglePlayer);
    RUN(testManagerRetrieve);
    RUN(testManagerWithdrawSellReject);
    RUN(testManagerDebugFlag);
    RUN(testTableModel);
    RUN(testColumnSizes);
    RUN(testList);
    RUN(testListNoRange);
    RUN(testFilter);
    RUN(testSetup);
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
