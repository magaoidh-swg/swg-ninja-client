// commercemanagers_unit_test.cpp -- behaviour of AuctionManagerClient / Listener / History / AuctionManager::separateLocation / AuctionManagerClientData:
// known answers worked out by hand and from the wire format of the commerce messages.  The tests cover the object path with a fake
// object service, the Listener's dispatch of real packed messages, the wire form of the item type list and the sequence number rules.
#include "AuctionManager.h"
#include "AuctionManagerClient.h"
#include "AuctionManagerClientHistory.h"
#include "AuctionManagerClientListener.h"
#include "AuctionMessages.h"
#include "ClientLoginMessages.h"
#include "Emitter.h"
#include "Fatal.h"
#include "PerThreadData.h"
#include "GameMessageEnvelope.h"
#include "ItemTypeListArchive.h"
#include "Random.h"
#include "Receiver.h"
#include "TestHost.h"
#include "TestTaps.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    int g_checks = 0;

    void check(bool ok, const char *what, int line)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("FAIL line %d: %s\n", line, what);
        }
    }
    template <class A, class B>
    void checkEq(const A &a, const B &b, const char *what, int line)
    {
        ++g_checks;
        if (!(a == b))
        {
            ++g_failures;
            std::printf("FAIL line %d: %s\n", line, what);
        }
    }
#define CHECK(c) check((c), #c, __LINE__)
#define CHECK_EQ(a, b) checkEq((a), (b), #a " == " #b, __LINE__)

    using namespace CommerceTest;
    typedef AuctionManagerClient AMC;

    NetAuctionItemDataHeader hdr(int64_t id, int64_t owner = 0, int64_t highBidder = 0, int32_t flags = 0, int32_t timer = 100,
                                 const std::string &location = "tatooine.mos_eisley.Market.5000#100,200", const std::u16string &name = u"item")
    {
        NetAuctionItemDataHeader h;
        h.itemId = id;
        h.itemName = name;
        h.timer = timer;
        h.location = location;
        h.ownerId = owner;
        h.ownerName = "owner";
        h.highBidderId = highBidder;
        h.highBidderName = "bidder";
        h.resourceContainerClassCrc = flags;   // header+0x68: the flags word of this client
        return h;
    }

    struct Fixture
    {
        TestHost host;
        std::vector<std::string> events;
        Taps *taps;
        Fixture() : taps(nullptr)
        {
            installLocalization();
            AMC::resetAllForTests();
            AuctionManagerClientHistory::clear();
            AMC::setHost(&host);
            host.sceneId = "tatooine";
            taps = new Taps(events);
        }
        ~Fixture()
        {
            delete taps;
            AMC::resetAllForTests();
            AMC::setHost(nullptr);
        }
        std::string eventLog() const
        {
            std::string s;
            for (size_t i = 0; i < events.size(); ++i)
                s += events[i] + "|";
            return s;
        }
    };

    std::string loc(const std::string &s) { return "[ui_auc]:" + s; }

    // ---- AuctionManager::separateLocation / location helpers -----------------------------------------------------------------------------------
    void testSeparateLocation()
    {
        std::string planet, region, name;
        NetworkId id;
        int x = -1, z = -1;
        CHECK(AuctionManager::separateLocation("tatooine.mos_eisley.Some Bazaar.1234567#12,-34", planet, region, name, id, x, z));
        CHECK_EQ(planet, std::string("tatooine"));
        CHECK_EQ(region, std::string("mos_eisley"));
        CHECK_EQ(name, std::string("Some Bazaar"));
        CHECK_EQ(id.getValue(), 1234567LL);
        CHECK_EQ(x, 12);
        CHECK_EQ(z, -34);

        // no position part: x and z are zeroed
        x = 9;
        z = 9;
        CHECK(AuctionManager::separateLocation("naboo.theed.Vendor.42#", planet, region, name, id, x, z));
        CHECK_EQ(id.getValue(), 42LL);
        CHECK_EQ(x, 0);
        CHECK_EQ(z, 0);

        // the LAST '#' separates the position; a position without a comma leaves x / z at 0
        CHECK(AuctionManager::separateLocation("a.b.c.7#5", planet, region, name, id, x, z));
        CHECK_EQ(x, 0);
        CHECK_EQ(z, 0);
        CHECK(AuctionManager::separateLocation("a.b.c.7#1#3,4", planet, region, name, id, x, z));
        CHECK_EQ(x, 3);
        CHECK_EQ(z, 4);

        // a location without '#' is NOT split at all by the original (the part before the '#' stays empty): token count 0 -> invalid
        CHECK(!AuctionManager::separateLocation("tatooine.mos_eisley.Name.5", planet, region, name, id, x, z));

        // wrong token count -> false (and a warning)
        CHECK(!AuctionManager::separateLocation("a.b.c#1,2", planet, region, name, id, x, z));
        CHECK(!AuctionManager::separateLocation("", planet, region, name, id, x, z));
        CHECK(!AuctionManager::separateLocation("a.b.c.d.e#1,2", planet, region, name, id, x, z));
    }

    void testLocationUtils()
    {
        CHECK_EQ(AMC::getLocationString("tatooine.x.y.1#10,20"), std::string("tatooine.x.y.1"));
        CHECK_EQ(AMC::getLocationString("no pound"), std::string("no pound"));
        CHECK_EQ(AMC::getLocationString(""), std::string(""));
        CHECK_EQ(AMC::getLocationString("a#b#c"), std::string("a#b"));
        float x = 9, y = 9, z = 9;
        AMC::getCoordinatesVector("loc#123,-45", x, y, z);
        CHECK(x == 123.0f && y == 0.0f && z == -45.0f);
        AMC::getCoordinatesVector("loc#123", x, y, z);
        CHECK(x == 0.0f && y == 0.0f && z == 0.0f);
        AMC::getCoordinatesVector("loc,123#5", x, y, z);   // the comma before the pound does not count
        CHECK(x == 0.0f && z == 0.0f);
    }

    // ---- history ------------------------------------------------------------------------------------------------------------------------------------
    void testHistory()
    {
        AuctionManagerClientHistory::clear();
        bool v = false;
        CHECK(!AuctionManagerClientHistory::bidRemove(NetworkId(5), v));
        AuctionManagerClientHistory::bidAdd(NetworkId(5), true);
        AuctionManagerClientHistory::bidAdd(NetworkId(5), false);   // overwrite
        CHECK(AuctionManagerClientHistory::bidRemove(NetworkId(5), v));
        CHECK(!v);
        CHECK(!AuctionManagerClientHistory::bidRemove(NetworkId(5), v));   // removed
        AuctionManagerClientHistory::saleAdd(NetworkId(6), true);
        bool a = false;
        CHECK(!AuctionManagerClientHistory::bidRemove(NetworkId(6), a));   // separate maps
        CHECK(AuctionManagerClientHistory::saleRemove(NetworkId(6), a));
        CHECK(a);
    }

    // ---- lists ----------------------------------------------------------------------------------------------------------------------------------------
    void testHeaders()
    {
        Fixture f;
        AMC::Header a = hdr(1, 100, 0, 0x800, 50), b = hdr(2, 100, 0, 0x800, 60);
        AMC::AuctionHeaderVector v;
        v.push_back(a);
        v.push_back(b);
        AMC::receiveHeaders(v, 7, true);
        AMC::DataVector dv;
        int idx = -1;
        bool more = false;
        AMC::getAuctions(AMC::T_all, dv, idx, more);
        CHECK_EQ(dv.size(), size_t(2));
        CHECK_EQ(idx, 7);
        CHECK(more);
        CHECK(AMC::isListValid(AMC::T_all));
        CHECK(!AMC::isListRequestOutstanding(AMC::T_all));
        CHECK_EQ(f.eventLog(), std::string("listAll:|"));
        // the market id is parsed out of the location by Data::setHeader
        CHECK_EQ(dv[0].locationId.getValue(), 5000LL);

        // the same item in another list: only the volatile header is refreshed in lists of OTHER types, the answered list is replaced
        AMC::AuctionHeaderVector sales;
        sales.push_back(hdr(2, 100, 77, 0x800, 5));
        f.events.clear();
        AMC::receiveHeadersSales(sales, 0, false);
        AMC::getAuctions(AMC::T_all, dv);
        CHECK_EQ(dv.size(), size_t(2));
        CHECK_EQ(dv[1].header.highBidderId, 77LL);   // refreshed in T_all
        CHECK_EQ(dv[1].header.timer, 5);
        AMC::getAuctions(AMC::T_mySales, dv, idx, more);
        CHECK_EQ(dv.size(), size_t(1));
        CHECK_EQ(idx, 0);
        CHECK(!more);
        CHECK_EQ(f.eventLog(), std::string("listSales:|"));

        // single player: the index / more flags are not touched
        f.host.singlePlayer = true;
        AMC::AuctionHeaderVector none;
        AMC::receiveHeaders(none, 99, true);
        AMC::getAuctions(AMC::T_all, dv, idx, more);
        CHECK_EQ(dv.size(), size_t(0));
        CHECK_EQ(idx, 7);
        CHECK(more);
    }

    void testDetails()
    {
        Fixture f;
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(11, 100));
        AMC::receiveHeaders(v, 0, false);
        AMC::receiveHeadersAvailable(v, 0, false);
        f.events.clear();

        AMC::Details d;
        d.itemId = 11;
        d.userDescription = u"a fine item";
        d.templateName = "object/tangible/x.iff";
        d.appearanceString = "app";
        AMC::receiveDetails(d);
        CHECK_EQ(f.events.size(), size_t(1));   // one event, for the LAST list the auction is in
        CHECK(f.events[0].find("details:{has=1") == 0);

        // an auction received later gets the details attached
        AMC::AuctionHeaderVector again;
        again.push_back(hdr(11, 100));
        AMC::receiveHeadersSales(again, 0, false);
        AMC::DataVector dv;
        AMC::getAuctions(AMC::T_mySales, dv);
        CHECK(dv[0].hasDetails);
        CHECK_EQ(dv[0].details.templateName, std::string("object/tangible/x.iff"));

        // profanity filter
        f.host.profanity = true;
        f.events.clear();
        AMC::receiveDetails(d);
        AMC::getAuctions(AMC::T_mySales, dv);
        CHECK_EQ(dv[0].details.userDescription, std::u16string(u"A FINE ITEM"));
        // details of an unknown auction: stored (for later headers) but nothing is emitted
        f.events.clear();
        d.itemId = 12345;
        AMC::receiveDetails(d);
        CHECK(f.events.empty());
    }

    // ---- server answers -------------------------------------------------------------------------------------------------------------------------------
    void testCreateResponse()
    {
        Fixture f;
        AMC::sellItem(NetworkId(1), NetworkId(10), 100, false, 3600, Unicode::narrowToWide("desc"), false, false);   // auction
        AMC::sellItem(NetworkId(1), NetworkId(11), 100, true, 3600, Unicode::narrowToWide("desc"), false, false);    // instant sale
        CHECK_EQ(f.host.sent.size(), size_t(2));
        f.events.clear();
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_OK);
        CHECK_EQ(f.events[0], "createResponse:10,0," + hexOf(u"[ui_auc]:create_auction_successful"));
        AMC::receiveCreateAuctionResponse(NetworkId(11), AMC::ar_OK);
        CHECK_EQ(f.events[1], "createResponse:11,0," + hexOf(u"[ui_auc]:create_sale_successful"));
        // not in the history any more: it counts as a sale
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_NOT_ALLOWED);
        CHECK_EQ(f.events[2], "createResponse:10,21," + hexOf(u"[ui_auc]:err_create_sale_not_allowed"));
        AMC::sellItem(NetworkId(1), NetworkId(10), 100, false, 3600, Unicode::narrowToWide("d"), false, false);
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_NOT_ENOUGH_MONEY);
        CHECK_EQ(f.events[3], "createResponse:10,9," + hexOf(widen(processText("ui_auc", "err_create_auction_not_enough_money_prose", Unicode::String(), Unicode::String(), Unicode::String(), 5, 0))));
        AMC::sellItem(NetworkId(1), NetworkId(10), 100, false, 3600, Unicode::narrowToWide("d"), false, false);
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_BID_TOO_HIGH);
        CHECK_EQ(f.events[4], "createResponse:10,14," + hexOf(widen(processText("ui_auc", "err_create_auction_bid_too_high", Unicode::String(), Unicode::String(), Unicode::String(), 20000, 0))));
        // unknown code -> the "unknown" text of the sale / auction
        AMC::receiveCreateAuctionResponse(NetworkId(10), 7);
        CHECK_EQ(f.events[5], "createResponse:10,7," + hexOf(u"[ui_auc]:err_create_sale_unknown"));
        // vendor codes ignore the history
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_TOO_MANY_VENDORS);
        CHECK_EQ(f.events[6], "createResponse:10,24," + hexOf(u"[ui_auc]:err_create_sale_too_many_vendors"));
        AMC::receiveCreateAuctionResponse(NetworkId(10), AMC::ar_VENDOR_DEACTIVATED);
        CHECK_EQ(f.events[7], "createResponse:10,16," + hexOf(u"[ui_auc]:err_vendor_deactivated"));
    }

    void testBidResponse()
    {
        Fixture f;
        f.host.playerPresent = true;
        f.host.playerId = 500;
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(20, 100, 0, 0x800, 40, "tatooine.mos_eisley.Market.5000#100,200"));
        AMC::receiveHeaders(v, 0, false);

        // a plain bid: the high bidder becomes the player, the lists that hold the item fire
        AMC::makeBid(NetworkId(20), 1000, 2000, false);
        f.events.clear();
        AMC::receiveBidResponse(NetworkId(20), AMC::ar_OK);
        CHECK_EQ(f.events[0], "listAll:");
        CHECK_EQ(f.events[1], "bidResponse:20,0," + hexOf(u"[ui_auc]:bid_successful"));
        AMC::DataVector dv;
        AMC::getAuctions(AMC::T_all, dv);
        CHECK_EQ(dv[0].header.highBidderId, 500LL);

        // a buy-now at a bazaar terminal in another city: the galaxy text, the item moves to the available list, inactive, timer 0, player is the winner
        AMC::setMarketRegionName("anchorhead");
        AMC::makeBid(NetworkId(20), 1000, 0, true);
        AMC::setAuctionToView(NetworkId(20));
        f.events.clear();
        f.host.log.clear();
        AMC::receiveBidResponse(NetworkId(20), AMC::ar_OK);
        const std::string prose = processText("ui_auc", "buy_successful_galaxy_prose", Unicode::String(), widen("mos_eisley"), widen("[planet_n]:tatooine"), 0, 0);
        CHECK_EQ(f.events[0], "listAll:");                     // removeAuction
        CHECK_EQ(f.events[1], "listAvailable:");               // addAuction(T_available)
        CHECK_EQ(f.events[3].substr(0, 12), std::string("bidResponse:"));
        CHECK(f.events[3].find(hexOf(widen(prose))) != std::string::npos);
        CHECK_EQ(f.events[2], "viewChanged:0");                // the item to view is cleared
        CHECK_EQ(f.host.log.size(), size_t(1));
        CHECK_EQ(f.host.log[0], std::string("retrieve:20"));
        AMC::getAuctions(AMC::T_available, dv);
        CHECK_EQ(dv.size(), size_t(1));
        CHECK_EQ(dv[0].header.highBidderId, 500LL);
        CHECK_EQ(dv[0].header.timer, 0);
        CHECK(!AuctionHeader::isActive(dv[0].header));
        AMC::getAuctions(AMC::T_all, dv);
        CHECK(dv.empty());

        // error texts
        f.events.clear();
        AMC::makeBid(NetworkId(21), 5, 5, true);
        AMC::receiveBidResponse(NetworkId(21), AMC::ar_BID_OUTBID);
        CHECK_EQ(f.events[0], "bidResponse:21,23," + hexOf(u"[ui_auc]:err_buy_invalid"));
        AMC::makeBid(NetworkId(21), 5, 5, false);
        AMC::receiveBidResponse(NetworkId(21), AMC::ar_BID_OUTBID);
        CHECK_EQ(f.events[1], "bidResponse:21,23," + hexOf(u"[ui_auc]:err_bid_outbid"));
        AMC::receiveBidResponse(NetworkId(21), 3000);   // unknown: empty text
        CHECK_EQ(f.events[2], std::string("bidResponse:21,3000,"));
    }

    void testCancelRetrieveAccept()
    {
        Fixture f;
        f.host.playerPresent = true;
        f.host.playerId = 500;
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(30, 500, 77, 0x800, 40));
        AMC::receiveHeadersSales(v, 0, false);
        f.events.clear();
        AMC::receiveCancelLiveAuctionResponse(NetworkId(30), AMC::ar_OK);
        CHECK_EQ(f.events[0], "listSales:");
        CHECK_EQ(f.events[1], "listAvailable:");
        CHECK_EQ(f.events[2], "cancelResponse:30,0," + hexOf(u"[ui_auc]:cancel_successful"));
        AMC::DataVector dv;
        AMC::getAuctions(AMC::T_available, dv);
        CHECK_EQ(dv[0].header.highBidderId, 0LL);   // the high bidder is cleared by a cancel
        CHECK(!AuctionHeader::isActive(dv[0].header));
        CHECK(AMC::isItemRetrievable(NetworkId(30)));
        CHECK(!AMC::isItemWithdrawable(NetworkId(30)));

        // at a vendor the player owns the item goes to the stockroom
        AMC::setIsAtVendor(true, true);
        AMC::AuctionHeaderVector v2;
        v2.push_back(hdr(31, 500, 0, 0x800, 40));
        AMC::receiveHeadersVendorSelling(v2, 0, false);
        f.events.clear();
        AMC::receiveCancelLiveAuctionResponse(NetworkId(31), AMC::ar_OK);
        AMC::getAuctions(AMC::T_vendorStockroom, dv);
        CHECK_EQ(dv.size(), size_t(1));
        CHECK(AMC::isInStockroom(NetworkId(31)));

        f.events.clear();
        AMC::receiveRetrieveResponse(NetworkId(30), AMC::ar_OK);
        CHECK_EQ(f.events[0], "listAvailable:");
        CHECK_EQ(f.events[1], "retrieved:30,0," + hexOf(u"[ui_auc]:retrieve_successful"));
        AMC::receiveRetrieveResponse(NetworkId(30), AMC::ar_INVENTORY_FULL);
        CHECK_EQ(f.events[2], "retrieved:30,12," + hexOf(u"[ui_auc]:err_inventory_full"));
        AMC::receiveAcceptAuctionResponseMessage(NetworkId(31), AMC::ar_INVALID_BID);
        CHECK_EQ(f.events[3], "acceptBid:31,10," + hexOf(u"[ui_auc]:err_accept_bid_no_bids"));
        AMC::receiveAcceptAuctionResponseMessage(NetworkId(31), AMC::ar_OK);
        CHECK(!AMC::isInStockroom(NetworkId(31)));
    }

    void testPredicates()
    {
        Fixture f;
        // no player: all false
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(40, 500, 0, 0x800));       // owner = player, active, no bidder
        v.push_back(hdr(41, 500, 77, 0x800));      // owner = player, active, bidder 77
        v.push_back(hdr(42, 100, 500, 0));         // high bidder = player, ended
        v.push_back(hdr(43, 100, 500, 0x800));     // high bidder = player, active
        AMC::receiveHeaders(v, 0, false);
        CHECK(!AMC::isItemRetrievable(NetworkId(42)));
        f.host.playerPresent = true;
        f.host.playerId = 500;
        CHECK(!AMC::isItemRetrievable(NetworkId(40)));
        CHECK(AMC::isItemRetrievable(NetworkId(42)));
        CHECK(!AMC::isItemRetrievable(NetworkId(43)));
        CHECK(AMC::isItemWithdrawable(NetworkId(40)));
        CHECK(!AMC::isItemWithdrawable(NetworkId(42)));
        CHECK(!AMC::isItemAcceptable(NetworkId(40)));      // nobody bid
        CHECK(AMC::isItemAcceptable(NetworkId(41)));
        CHECK(!AMC::isItemAcceptable(NetworkId(43)));      // not the owner
        CHECK(!AMC::isItemAcceptable(NetworkId(999)));     // unknown
        AMC::Data d;
        CHECK(AMC::getAuctionData(NetworkId(41), d));
        CHECK_EQ(d.header.highBidderId, 77LL);
        CHECK(!AMC::getAuctionData(NetworkId(999), d));
    }

    void testFlagsAndStateRules()
    {
        Fixture f;
        bool owns = true;
        AMC::setIsAtCommodityMarket(true);
        CHECK(AMC::isAtCommodityMarket());
        CHECK(!AMC::isAtVendor(owns));
        CHECK(!owns);
        AMC::setIsAtVendor(true, true);
        CHECK(!AMC::isAtCommodityMarket());
        CHECK(AMC::isAtVendor(owns));
        CHECK(owns);
        AMC::setIsAtCommodityMarket(true);
        CHECK(!AMC::isAtVendor(owns));
        CHECK(!owns);   // setIsAtCommodityMarket(true) -> setIsAtVendor(false, false)
        AMC::setIsAtCommodityMarket(false);
        CHECK(!AMC::isAtCommodityMarket());

        // selection state + events
        f.events.clear();
        AMC::setAuctionToBidOn(NetworkId(5));
        AMC::setAuctionToSetPriceOn(NetworkId(6));
        AMC::setAuctionToView(NetworkId(7));
        AMC::traverseAuctionToView(true);
        CHECK_EQ(f.eventLog(), std::string("bidOnChanged:5|setPriceOnChanged:6|viewChanged:7|traverse:1|"));
        CHECK_EQ(AMC::getAuctionToBidOn().getValue(), 5LL);
        CHECK_EQ(AMC::getAuctionToSetPriceOn().getValue(), 6LL);
        CHECK_EQ(AMC::getAuctionToView().getValue(), 7LL);
        AMC::setItemToSellFromStock(NetworkId(77));
        CHECK_EQ(AMC::getItemToSellFromStock().getValue(), 77LL);
        AMC::setMarketObjectId(NetworkId(888));
        CHECK_EQ(AMC::getMarketObjectId().getValue(), 888LL);
        // reset clears the selections and the market, but NOT the item to sell from stock (the original never resets it)
        AMC::reset();
        CHECK_EQ(AMC::getAuctionToBidOn().getValue(), 0LL);
        CHECK_EQ(AMC::getMarketObjectId().getValue(), 0LL);
        CHECK_EQ(AMC::getItemToSellFromStock().getValue(), 77LL);

        // market location strings
        std::string planet, city, market;
        CHECK(!AMC::getMarketLocationStrings(planet, city, market));   // no market object
        f.host.marketName = "Big Market";
        AMC::setMarketRegionName("anchorhead");
        CHECK(AMC::getMarketLocationStrings(planet, city, market));
        CHECK_EQ(planet, std::string("tatooine"));
        CHECK_EQ(city, std::string("anchorhead"));
        CHECK_EQ(market, std::string("Big Market"));
        f.host.singlePlayer = true;
        CHECK(AMC::getMarketLocationStrings(planet, city, market));
        CHECK_EQ(planet, std::string("planetMercury"));
        CHECK_EQ(city, std::string("atlantis"));
        CHECK_EQ(market, std::string("Jack's Big-Ass Market"));
    }

    void testUpdate()
    {
        Fixture f;
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(50, 0, 0, 0, 10));
        v.push_back(hdr(51, 0, 0, 0, 2));
        AMC::receiveHeaders(v, 0, false);
        AMC::receiveHeadersVendorOffers(v, 0, false);
        AMC::update(0.4f);
        AMC::update(0.4f);
        AMC::DataVector dv;
        AMC::getAuctions(AMC::T_all, dv);
        CHECK_EQ(dv[0].header.timer, 10);          // not yet a second
        AMC::update(0.4f);                         // 1.2 s: decrement by 1, 0.2 s remain (float)
        AMC::getAuctions(AMC::T_all, dv);
        CHECK_EQ(dv[0].header.timer, 9);
        CHECK_EQ(dv[1].header.timer, 1);
        AMC::update(5.0f);                         // 5.2 s: decrement by 5, clamped at 0
        AMC::getAuctions(AMC::T_all, dv);
        CHECK_EQ(dv[0].header.timer, 4);
        CHECK_EQ(dv[1].header.timer, 0);
        AMC::getAuctions(AMC::T_vendorOffers, dv);   // only all / sales / bids tick
        CHECK_EQ(dv[0].header.timer, 10);
    }

    // ---- requests ---------------------------------------------------------------------------------------------------------------------------------------
    void testRequests()
    {
        Fixture f;
        AMC::setMarketObjectId(NetworkId(4242));
        const Unicode::String all = widen("all"), any = widen("any");

        // requestSales: sequence 1, location galaxy, search type 3, container = the market, offset = the current index
        const unsigned char seq = AMC::requestSales(-1);
        CHECK_EQ(int(seq), 1);
        CHECK(AMC::isListRequestOutstanding(AMC::T_mySales));
        CHECK_EQ(f.host.sent.size(), size_t(1));
        {
            Archive::ByteStream bs(f.host.sent[0].bytes.data(), f.host.sent[0].bytes.size());
            Archive::ReadIterator it(bs);
            AuctionQueryHeadersMessage m(it);
            CHECK_EQ(m.getLocationSearchType(), 0);
            CHECK_EQ(m.getRequestId(), 1);
            CHECK_EQ(m.getSearchType(), 3);
            CHECK_EQ(m.getContainer(), 4242LL);
            CHECK(!m.getMyVendorsOnly());
            CHECK_EQ(int(m.getQueryOffset()), 0);
            CHECK(f.host.sent[0].reliable);
        }

        // the market flags: requestAvailable at a vendor the player owns
        AMC::setIsAtVendor(true, true);
        AMC::requestAvailable(5);
        {
            const SentMessage &s = f.host.sent[1];
            Archive::ByteStream bs(s.bytes.data(), s.bytes.size());
            Archive::ReadIterator it(bs);
            AuctionQueryHeadersMessage m(it);
            CHECK_EQ(m.getLocationSearchType(), 3);   // ALS_Market (not at a commodity market)
            CHECK_EQ(m.getSearchType(), 5);
            CHECK(m.getMyVendorsOnly());
            CHECK_EQ(int(m.getQueryOffset()), 5);
        }

        AMC::requestAuctions(2, 100, 200, all, any, 1, 99, true, 10);
        {
            Archive::ByteStream bs(f.host.sent[2].bytes.data(), f.host.sent[2].bytes.size());
            Archive::ReadIterator it(bs);
            AuctionQueryHeadersMessage m(it);
            CHECK_EQ(m.getLocationSearchType(), 2);
            CHECK_EQ(m.getSearchType(), 2);
            CHECK_EQ(m.getItemType(), 100);
            CHECK_EQ(m.getItemTemplateId(), 200);
            CHECK(m.getTextFilterAll() == u"all");
            CHECK(m.getTextFilterAny() == u"any");
            CHECK_EQ(m.getPriceFilterMin(), 1);
            CHECK_EQ(m.getPriceFilterMax(), 99);
            CHECK(m.getPriceFilterIncludesFee());
            CHECK(!m.getMyVendorsOnly());
            CHECK_EQ(int(m.getQueryOffset()), 10);
        }
        // search types of the vendor queries
        AMC::requestVendorSelling(true, 1, 0, 0, all, any, 0, 0, false, 0);
        AMC::requestVendorOffers(false, 1, 0, 0, all, any, 0, 0, false, 0);
        AMC::requestVendorOffers(true, 1, 0, 0, all, any, 0, 0, false, 0);
        AMC::requestVendorStockroom(1, 0, 0, all, any, 0, 0, false, 0);
        AMC::requestLocations(1, 0, 0, all, any, 0, 0, false, 0);
        const int expectedTypes[] = {7, 6, 9, 8, 7};
        for (int i = 0; i < 5; ++i)
        {
            const SentMessage &s = f.host.sent[3 + static_cast<size_t>(i)];
            Archive::ByteStream bs(s.bytes.data(), s.bytes.size());
            Archive::ReadIterator it(bs);
            AuctionQueryHeadersMessage m(it);
            CHECK_EQ(m.getSearchType(), expectedTypes[i]);
        }
        CHECK(AMC::isListRequestOutstanding(AMC::T_location));

        // sequence numbers: one byte per request kind, never 0
        for (int i = 0; i < 300; ++i)
        {
            const unsigned char s = AMC::requestBids(0);
            CHECK(s != 0);
        }
        // a request that carries a negative offset uses the current index of the list
        AMC::AuctionHeaderVector ahv;
        AMC::receiveHeadersBids(ahv, 17, false);
        AMC::requestBids(-1);
        {
            const SentMessage &s = f.host.sent.back();
            Archive::ByteStream bs(s.bytes.data(), s.bytes.size());
            Archive::ReadIterator it(bs);
            AuctionQueryHeadersMessage m(it);
            CHECK_EQ(int(m.getQueryOffset()), 17);
        }

        // details request / bid / withdraw / retrieve messages
        f.host.sent.clear();
        AMC::requestDetails(NetworkId(99));
        AMC::makeBid(NetworkId(98), 77, 88, false);
        AMC::withdrawItem(NetworkId(97));
        AMC::retrieve(NetworkId(96), NetworkId(95));
        CHECK_EQ(f.host.sent.size(), size_t(4));
        {
            Archive::ByteStream bs(f.host.sent[1].bytes.data(), f.host.sent[1].bytes.size());
            Archive::ReadIterator it(bs);
            BidAuctionMessage m(it);
            CHECK_EQ(m.getItemId(), 98LL);
            CHECK_EQ(m.getBid(), 77);
            CHECK_EQ(m.getMaxProxyBid(), 88);
        }
        {
            Archive::ByteStream bs(f.host.sent[3].bytes.data(), f.host.sent[3].bytes.size());
            Archive::ReadIterator it(bs);
            RetrieveAuctionItemMessage m(it);
            CHECK_EQ(m.getItemId(), 96LL);
            CHECK_EQ(m.getContainerId(), 95LL);
        }
        CHECK(f.eventLog().find("withdrawRequested:97|retrieveRequested:96|") != std::string::npos);

        // sellItem: instant sale / auction messages
        f.host.sent.clear();
        AMC::sellItem(NetworkId(1), NetworkId(2), 300, true, 86400, widen("d1"), true, true);
        AMC::sellItem(NetworkId(1), NetworkId(2), 300, false, 86400, widen("d2"), true, true);
        {
            Archive::ByteStream bs(f.host.sent[0].bytes.data(), f.host.sent[0].bytes.size());
            Archive::ReadIterator it(bs);
            CreateImmediateAuctionMessage m(it);
            CHECK_EQ(m.getItemId(), 2LL);
            CHECK_EQ(m.getContainerId(), 1LL);
            CHECK_EQ(m.getPrice(), 300);
            CHECK_EQ(m.getAuctionLength(), 86400);
            CHECK(m.getUserDescription() == u"d1");
        }
        {
            Archive::ByteStream bs(f.host.sent[1].bytes.data(), f.host.sent[1].bytes.size());
            Archive::ReadIterator it(bs);
            CreateAuctionMessage m(it);
            CHECK_EQ(m.getMinimumBid(), 300);
            CHECK(m.getUserDescription() == u"d2");
        }
    }

    void testSinglePlayerSimulation()
    {
        Fixture f;
        f.host.singlePlayer = true;
        f.host.playerPresent = true;
        f.host.playerId = 321;
        Random::install(1234);
        AMC::requestSales(3);
        CHECK(f.host.sent.empty());   // nothing is sent in single player
        CHECK(AMC::isListValid(AMC::T_mySales));
        AMC::DataVector dv;
        int idx = 0;
        bool more = false;
        AMC::getAuctions(AMC::T_mySales, dv, idx, more);
        CHECK(dv.size() <= 5);
        for (size_t i = 0; i < dv.size(); ++i)
            CHECK_EQ(dv[i].header.ownerId, 321LL);   // selfOwner
        // the simulated ids start at 600000000 and never repeat
        Random::remove();
    }

    // ---- the object path (fake object service) --------------------------------------------------------------------------------------------------------
    void testObjects()
    {
        Fixture f;
        f.host.createReturnsNull = false;
        AMC::AuctionHeaderVector v;
        v.push_back(hdr(60, 0, 0, 0, 10));
        v.push_back(hdr(61, 0, 0, 0, 10));
        AMC::receiveHeaders(v, 0, false);
        CHECK(AMC::getClientObjectForAuction(NetworkId(60)) == 0);   // no details yet: nothing created
        CHECK(f.host.log.empty());

        AMC::Details d;
        d.itemId = 60;
        d.templateName = "object/tangible/x.iff";
        d.appearanceString = "";
        AMC::receiveDetails(d);
        ClientObject *o1 = AMC::getClientObjectForAuction(NetworkId(60));
        CHECK(o1 != 0);
        CHECK_EQ(f.host.log.size(), size_t(3));                      // create, name, baselines (no customization data)
        CHECK_EQ(f.host.log[0], std::string("create:object/tangible/x.iff"));
        CHECK(AMC::getClientObjectForAuction(NetworkId(60)) == o1);  // cached
        CHECK_EQ(f.host.log.size(), size_t(3));

        d.itemId = 61;
        d.appearanceString = "cust";
        AMC::receiveDetails(d);
        f.host.log.clear();
        ClientObject *o2 = AMC::getClientObjectForAuction(NetworkId(61));
        CHECK(o2 != 0 && o2 != o1);
        CHECK_EQ(f.host.log.size(), size_t(4));
        CHECK(f.host.log[2].find("customize:") == 0);                // customization before endBaselines
        CHECK(f.host.log[3].find("baselines:") == 0);

        // a header list that no longer holds an item prunes (destroys) its object
        f.host.log.clear();
        AMC::AuctionHeaderVector rest;
        rest.push_back(hdr(61, 0, 0, 0, 10));
        AMC::receiveHeaders(rest, 0, false);
        CHECK_EQ(f.host.log.size(), size_t(1));
        CHECK_EQ(f.host.log[0], "destroy:" + TestHost::objectTag(o1));
        // reset destroys the rest
        f.host.log.clear();
        AMC::reset();
        CHECK_EQ(f.host.log.size(), size_t(1));
        CHECK_EQ(f.host.log[0], "destroy:" + TestHost::objectTag(o2));

        // a failing createObject: warning, a null entry is cached
        AMC::receiveHeaders(v, 0, false);
        AMC::receiveDetails(d);
        f.host.createReturnsNull = true;
        f.host.log.clear();
        CHECK(AMC::getClientObjectForAuction(NetworkId(61)) == 0);
        CHECK(AMC::getClientObjectForAuction(NetworkId(61)) == 0);
        CHECK_EQ(f.host.log.size(), size_t(1));                      // the second call finds the cached (null) entry
    }

    // ---- the Listener: real packed messages through the dispatcher ------------------------------------------------------------------------------------
    template <class Msg>
    void deliver(const Msg &message)
    {
        const GameMessageEnvelope envelope(message);
        MessageDispatch::Receiver *r = AuctionManagerClientListener::getReceiver();
        CHECK(r != 0);
        MessageDispatch::Emitter emitter;
        r->receiveMessage(emitter, envelope);
    }

    void testListener()
    {
        Fixture f;
        f.host.playerPresent = true;
        f.host.playerId = 500;
        AuctionManagerClientListener::install();
        CHECK(AuctionManagerClientListener::getReceiver() != 0);

        // headers by search type
        const struct { int type; const char *tags; } cases[] = {
            {2, "listAll:|"}, {3, "listSales:|"}, {4, "listBids:|"}, {5, "listAvailable:|"}, {6, "listVendorOffers:|"},
            {7, "listVendorSelling:|listLocation:|"}, {8, "listVendorStockroom:|"}, {9, "listVendorOffers:|"}, {0, ""}, {1, ""}, {10, ""}};
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            f.events.clear();
            std::vector<NetAuctionItemDataHeader> hs;
            hs.push_back(hdr(70 + static_cast<int64_t>(i)));
            deliver(AuctionQueryHeadersResponseMessage(3, cases[i].type, hs, 12, true));
            CHECK_EQ(f.eventLog(), std::string(cases[i].tags));
        }

        // responses
        f.events.clear();
        deliver(CreateAuctionResponseMessage(81, AMC::ar_OK));
        deliver(CancelLiveAuctionResponseMessage(82, AMC::ar_INVALID_ITEM_ID));
        deliver(AcceptAuctionResponseMessage(83, AMC::ar_OK));
        deliver(BidAuctionResponseMessage(84, AMC::ar_INVALID_ITEM_ID));
        deliver(RetrieveAuctionItemResponseMessage(85, AMC::ar_INVALID_ITEM_ID));
        deliver(IsVendorOwnerResponseMessage(86, "Vendor Name", 1, 0, 100));
        CHECK_EQ(f.events.size(), size_t(6));
        CHECK(f.events[0].find("createResponse:81,0,") == 0);
        CHECK(f.events[1].find("cancelResponse:82,2,") == 0);
        CHECK(f.events[2].find("acceptBid:83,0,") == 0);
        CHECK(f.events[3].find("bidResponse:84,2,") == 0);
        CHECK(f.events[4].find("retrieved:85,2,") == 0);
        CHECK_EQ(f.events[5], std::string("vendorOwner:86,1,0,Vendor Name"));

        // details
        NetAuctionItemDataDetails nd;
        nd.itemId = 70;
        nd.templateName = "t";
        f.events.clear();
        deliver(GetAuctionDetailsResponse(nd));
        CHECK_EQ(f.events.size(), size_t(1));   // auction 70 is still in the "all" list: one details event

        // the item type list: wire form + sorting + change notification once per version
        AMC::ItemTypeListServer server;
        server[1][100] = StringId("ui_auc", "Beta");
        server[1][101] = StringId("ui_auc", "alpha");
        server[1][102] = StringId("ui_auc", "Alpha");
        server[2][5] = StringId("ui_auc", "zed");
        f.events.clear();
        deliver(GenericValueTypeMessage<std::pair<std::string, AMC::ItemTypeListServer> >("CommoditiesItemTypeListResponse",
                                                                                           std::make_pair(std::string("v1"), server)));
        CHECK_EQ(f.eventLog(), std::string("itemTypeList:v1|"));
        CHECK_EQ(AMC::getItemTypeListVersion(), std::string("v1"));
        const AMC::ItemTypeNameList &list = AMC::getItemTypeNameList(1);
        CHECK_EQ(list.size(), size_t(3));
        std::vector<std::string> order;
        for (AMC::ItemTypeNameList::const_iterator i = list.begin(); i != list.end(); ++i)
            order.push_back(hexOf(toU16String(i->first)) + "/" + std::to_string(i->second.first) + "/" + i->second.second);
        // case-insensitive order; equal lower-case names are ordered by the (key, canonical string) pair
        CHECK_EQ(order[0], std::string("[ui_auc]:alpha/101/ui_auc:alpha"));
        CHECK_EQ(order[1], std::string("[ui_auc]:Alpha/102/ui_auc:Alpha"));
        CHECK_EQ(order[2], std::string("[ui_auc]:Beta/100/ui_auc:Beta"));
        CHECK(AMC::getItemTypeNameList(99).empty());
        // the same version again: ignored
        f.events.clear();
        deliver(GenericValueTypeMessage<std::pair<std::string, AMC::ItemTypeListServer> >("CommoditiesItemTypeListResponse",
                                                                                           std::make_pair(std::string("v1"), AMC::ItemTypeListServer())));
        CHECK(f.events.empty());
        CHECK_EQ(AMC::getItemTypeNameList(1).size(), size_t(3));

        // the request message carries the version we hold
        f.host.sent.clear();
        AMC::requestItemTypeList();
        CHECK_EQ(f.host.sent.size(), size_t(1));
        {
            Archive::ByteStream bs(f.host.sent[0].bytes.data(), f.host.sent[0].bytes.size());
            Archive::ReadIterator it(bs);
            GenericValueTypeMessage<std::string> m("CommoditiesItemTypeListRequest", it);
            CHECK_EQ(m.getValue(), std::string("v1"));
        }

        // wrong message types and a non-envelope message are ignored
        f.events.clear();
        deliver(GetAuctionDetails(5));
        CHECK(f.events.empty());

        AuctionManagerClientListener::remove();
        CHECK(AuctionManagerClientListener::getReceiver() == 0);
    }

    void testLocalizeLocation()
    {
        Fixture f;
        Unicode::String result;
        CHECK(AMC::localizeLocation("tatooine.mos_eisley.Some Bazaar.5#1,2", result, true, true));
        CHECK_EQ(dump(result), std::string("[planet_n]:tatooine, mos_eisley, Some Bazaar"));
        result.clear();
        CHECK(AMC::localizeLocation("tatooine.mos_eisley.Some Bazaar.5#1,2", result, true, false));
        CHECK_EQ(dump(result), std::string("[planet_n]:tatooine, mos_eisley"));
        result.clear();
        CHECK(AMC::localizeLocation("tatooine.mos_eisley.Some Bazaar.5#1,2", result, false, true));
        const std::u16string full = result.empty() ? std::u16string() : toU16String(result);
        CHECK(full.find(u"[ui_auc]:loc_planet: \\>128\\#pcontrast1 [planet_n]:tatooine\\>000\\#.\n") == 0);
        CHECK(full.find(u"[ui_auc]:loc_region: \\>128\\#pcontrast1 mos_eisley\\>000\\#.\n") != std::u16string::npos);
        CHECK(full.find(u"[ui_auc]:loc_market_name: \\>128\\#pcontrast1 Some Bazaar\\>000\\#.\n") != std::u16string::npos);
        // an invalid location: the three-argument form still reports success (the original ignores separateLocation's result) with empty parts
        result.clear();
        CHECK(AMC::localizeLocation("garbage", result, true, true));
        CHECK(result.empty());
    }
}


#define RUN(f)                      \
    do {                            \
        std::printf("-- %s\n", #f); \
        f();                        \
    } while (0)

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink([](int, const char *) {});   // warnings are expected (invalid locations, unhandled codes)
    RUN(testSeparateLocation);
    RUN(testLocationUtils);
    RUN(testHistory);
    RUN(testHeaders);
    RUN(testDetails);
    RUN(testCreateResponse);
    RUN(testBidResponse);
    RUN(testCancelRetrieveAccept);
    RUN(testPredicates);
    RUN(testFlagsAndStateRules);
    RUN(testUpdate);
    RUN(testRequests);
    RUN(testSinglePlayerSimulation);
    RUN(testObjects);
    RUN(testListener);
    RUN(testLocalizeLocation);
    std::printf("commercemanagers_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
