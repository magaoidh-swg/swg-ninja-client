// w17_05_core3_wire_test -- the commerce packets as the Core3 server writes and reads them, against the client.
//
//   client -> server  the messages the client's managers send (ClientSecureTradeManager, AuctionManagerClient) are read with Core3's own parse sequences (they follow the
//                     callback classes, see Core3Commerce.h): the secure trade request controller message 0x115 (ItemDropTradeCallback: shiftOffset(16) then the target), the trade
//                     messages, the bazaar query / details / bid / create / withdraw / retrieve messages, IsVendorOwnerMessage.  The values read must be the values sent and no
//                     byte may be left over.
//   server -> client  packets written the way Core3 writes them (BaseMessage insertXxx) are emitted through MessageDispatch exactly as ClientGameNetworkConnection::onReceive
//                     does (GameMessageEnvelope with the crc): the secure trade session (BeginTradeMessage, AddItemMessage, GiveMoneyMessage, Accept / UnAccept, TradeComplete,
//                     AbortTrade) through ClientSecureTradeManager's receiver; IsVendorOwnerResponse, AuctionQueryHeadersResponse (palettes, the options word, the access fee),
//                     the details (AttributeListMessage's bazaar constructor), the bid / sale / retrieve / cancel / accept answers and CommoditiesItemTypeListResponse through
//                     AuctionManagerClientListener into AuctionManagerClient.
// No install, no GPU.
#include "TestHarness.h"

#include "Core3Commerce.h"

#include "../commerceManagers/TestHost.h"
#include "../commerceManagers/TestTaps.h"

#include "AuctionManagerClient.h"
#include "AuctionManagerClientListener.h"
#include "AuctionMessages.h"
#include "ClientSecureTradeManager.h"
#include "ControllerPayloads.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "ObjControllerMessages.h"
#include "PerThreadData.h"
#include "TradeMessages.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
    typedef AuctionManagerClient AMC;
    typedef ClientSecureTradeManager CSTM;

    // ---- the application message path ---------------------------------------------------------------------------------------------------------------------------------
    // ClientGameNetworkConnection::onReceive: the envelope of the packed message with its crc, emitted to every receiver connected to that message type
    void emitPacket(const std::vector<uint8_t> &packed)
    {
        const uint32_t crc = static_cast<uint32_t>(packed[2]) | (static_cast<uint32_t>(packed[3]) << 8) | (static_cast<uint32_t>(packed[4]) << 16) |
                             (static_cast<uint32_t>(packed[5]) << 24);
        Archive::ByteStream bytes(packed.data(), packed.size());
        GameMessageEnvelope envelope(static_cast<unsigned long>(crc), bytes);
        static MessageDispatch::Emitter emitter;
        emitter.emitMessage(envelope);
    }

    // ---- the secure trade host ------------------------------------------------------------------------------------------------------------------------------------------
    struct TradeHost : public CSTM::Host
    {
        std::set<int64_t> creatures;             // object ids that exist and are creatures
        std::set<int64_t> items;                 // object ids that exist (not creatures)
        struct Append { CSTM::TradeMessageId id; int64_t initiator; int64_t recipient; };
        std::vector<Append> appended;
        std::vector<CommerceTest::SentMessage> sent;
        std::vector<std::string> systemMessages;

        CSTM::ObjectInfo getObjectInfo(const NetworkId &id) override
        {
            CSTM::ObjectInfo info;
            if (creatures.count(id.getValue()))
            {
                info.exists = true;
                info.isCreature = true;
                info.localizedName = Unicode::narrowToWide("Player" + std::to_string(id.getValue()));
            }
            else if (items.count(id.getValue()))
            {
                info.exists = true;
                info.localizedName = Unicode::narrowToWide("Item" + std::to_string(id.getValue()));
            }
            return info;
        }
        void appendSecureTradeMessage(CSTM::TradeMessageId id, const NetworkId &initiator, const NetworkId &recipient) override
        {
            Append a;
            a.id = id;
            a.initiator = initiator.getValue();
            a.recipient = recipient.getValue();
            appended.push_back(a);
        }
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override
        {
            CommerceTest::SentMessage m;
            const Archive::ByteStream b = message.pack();
            m.bytes.assign(b.getBuffer(), b.getBuffer() + b.getSize());
            m.reliable = reliable;
            sent.push_back(m);
        }
        Unicode::String process(const StringId &id, const Unicode::String &, const Unicode::String &, const Unicode::String &) override
        {
            return Unicode::narrowToWide(id.getTable() + ":" + id.getText());
        }
        void sendSystemMessage(const Unicode::String &text) override { systemMessages.push_back(Unicode::wideToNarrow(text)); }
    };

    // the ObjControllerMessage the player's controller sends for appendMessage(0x115, 0, new MessageQueueSecureTrade(id, initiator, recipient), 0x23) -- the same payload
    // ClientGameHosts' SecureTradeHost builds
    std::vector<uint8_t> secureTradeWire(int64_t actor, const TradeHost::Append &a)
    {
        SecureTradeData *const data = new SecureTradeData;
        data->tradeMessage = static_cast<uint32_t>(a.id);
        data->initiator = a.initiator;
        data->recipient = a.recipient;
        const ObjControllerMessage wire(0x23, actor, std::shared_ptr<ControllerMessageData>(data));
        const Archive::ByteStream packed = wire.pack();
        return std::vector<uint8_t>(packed.getBuffer(), packed.getBuffer() + packed.getSize());
    }

    std::vector<uint8_t> bytesOf(const CommerceTest::SentMessage &m) { return m.bytes; }

    uint32_t crcOf(const char *name) { return GameNetworkMessage::calculateType(name); }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setReportSink([](int, const char *) {});
    CommerceTest::installLocalization();

    // =====================================================================================================================================================================
    // 1. the secure trade, client -> server
    // =====================================================================================================================================================================
    std::printf("-- secure trade: the client's messages read with Core3's parse\n");
    TradeHost trade;
    const int64_t kMe = 0x0000000100000010ll;
    const int64_t kThem = 0x0000000100000020ll;
    const int64_t kItemA = 0x0000000200000001ll;
    const int64_t kItemB = 0x0000000200000002ll;
    trade.creatures.insert(kThem);
    trade.items.insert(kItemA);
    trade.items.insert(kItemB);
    CSTM::setHost(&trade);
    CSTM::install();
    CSTM::TestAccess::resetAllForTests();

    {   // /trade on a player (CuiSecureTradeManager::initiateTrade -> ClientSecureTradeManager::initiateTrade): the request is controller message 0x115
        const bool started = CSTM::initiateTrade(NetworkId(kThem), NetworkId::cms_invalid, false);
        CHECK(started);
        CHECK_EQ(trade.appended.size(), static_cast<size_t>(1));
        if (trade.appended.size() == 1)
        {
            CHECK(trade.appended[0].id == CSTM::TMI_RequestTrade);
            const std::vector<uint8_t> wire = secureTradeWire(kMe, trade.appended[0]);
            Core3::Reader r(wire);
            // ObjectControllerMessageCallback::parse (ObjectControllerMessageCallback.cpp:15)
            CHECK_EQ(r.crc(), 0x80CE5E46u);
            const uint32_t priority = r.parseInt();
            const uint32_t type = r.parseInt();
            const uint64_t objectId = r.parseLong();
            CHECK_EQ(priority, 0x23u);
            CHECK_EQ(type, 0x115u);                                      // objectMessageControllerFactory: ItemDropTradeCallback is registered for 0x115 (ZonePacketHandler.cpp:199)
            CHECK_EQ(static_cast<int64_t>(objectId), kMe);
            // ItemDropTradeCallback::parse (ItemDropTradeCallback.h:28): message->shiftOffset(16); targetToTrade = message->parseLong();
            r.shiftOffset(16);
            const uint64_t target = r.parseLong();
            CHECK_EQ(static_cast<int64_t>(target), kThem);
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            CHECK(r.ok());
        }
        CHECK(CSTM::TestAccess::playerIsInitiator());
    }
    {   // a target that is not a creature: the start_fail_target_not_player message, nothing is sent
        trade.appended.clear();
        trade.systemMessages.clear();
        CSTM::TestAccess::resetAllForTests();
        CHECK(!CSTM::initiateTrade(NetworkId(kItemA), NetworkId::cms_invalid, false));
        CHECK(trade.appended.empty());
        CHECK_EQ(trade.systemMessages.size(), static_cast<size_t>(1));
        CSTM::TestAccess::resetAllForTests();
        CHECK(CSTM::initiateTrade(NetworkId(kThem), NetworkId::cms_invalid, false));
    }

    // Core3 answers the second request (the partner's /tradeAccept) with a BeginTradeMessage for each side
    std::printf("-- secure trade: the session, server -> client\n");
    {
        std::vector<std::string> events;
        CommerceTest::SentMessage dummy;
        (void)dummy;
        emitPacket(Core3::beginTradeMessage(static_cast<uint64_t>(kThem)));              // ItemDropTradeCallback.h:147
        CHECK(CSTM::TestAccess::tradeInProgress());
        CHECK(CSTM::getOther().getNetworkId() == NetworkId(kThem));
    }
    {   // the drag of an item onto the trade window: addItem -> AddItemMessage (read with Core3's AddItemMessageCallback::parse)
        trade.sent.clear();
        CSTM::addItem(NetworkId(kItemA));
        CHECK_EQ(trade.sent.size(), static_cast<size_t>(1));
        if (trade.sent.size() == 1)
        {
            std::vector<uint8_t> b = bytesOf(trade.sent[0]);
            Core3::Reader r(b);
            CHECK_EQ(r.crc(), 0x1E8D1356u);
            CHECK_EQ(static_cast<int64_t>(r.parseLong()), kItemA);
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            CHECK(trade.sent[0].reliable);
        }
        CSTM::CachedNetworkIdVector selfItems, otherItems;
        CSTM::getItems(selfItems, otherItems);
        CHECK_EQ(selfItems.size(), static_cast<size_t>(1));
    }
    {   // the partner offers an item: Core3 sends the object first (the client already knows it here) and then AddItemMessage (PlayerManagerImplementation.cpp:2786)
        emitPacket(Core3::addItemMessage(static_cast<uint64_t>(kItemB)));
        CSTM::CachedNetworkIdVector selfItems, otherItems;
        CSTM::getItems(selfItems, otherItems);
        CHECK_EQ(otherItems.size(), static_cast<size_t>(1));
        if (!otherItems.empty())
            CHECK(otherItems[0].getNetworkId() == NetworkId(kItemB));
    }
    {   // money both ways: GiveMoneyMessage (GiveMoneyMessageCallback::parse: parseInt) and the partner's amount
        trade.sent.clear();
        CSTM::giveMoney(321);
        CHECK_EQ(trade.sent.size(), static_cast<size_t>(1));
        if (trade.sent.size() == 1)
        {
            std::vector<uint8_t> b = bytesOf(trade.sent[0]);
            Core3::Reader r(b);
            CHECK_EQ(r.crc(), 0xD1527EE8u);
            CHECK_EQ(r.parseInt(), 321u);
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
        }
        emitPacket(Core3::giveMoneyMessage(55));
        int self = 0, other = 0;
        CSTM::getMoney(self, other);
        CHECK_EQ(self, 321);
        CHECK_EQ(other, 55);
    }
    {   // accept / unaccept: no payload on the wire (AcceptTransactionMessageCallback::parse is empty); the partner's accept shows
        trade.sent.clear();
        CSTM::acceptTrade();
        CSTM::unacceptTrade();
        CSTM::verifyTrade();
        CSTM::denyTrade();
        CHECK_EQ(trade.sent.size(), static_cast<size_t>(4));
        const uint32_t expected[4] = { 0xB131CA17u, 0xE81E4382u, 0x9AE247EEu, 0x6EC28670u };
        for (size_t i = 0; i < trade.sent.size() && i < 4; ++i)
        {
            std::vector<uint8_t> b = bytesOf(trade.sent[i]);
            Core3::Reader r(b);
            CHECK_EQ(r.crc(), expected[i]);
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
        }
        emitPacket(Core3::acceptTransactionMessage());
        bool me = true, them = false;
        CSTM::getAccepted(me, them);
        CHECK(!me);
        CHECK(them);
        emitPacket(Core3::unAcceptTransactionMessage());
        CSTM::getAccepted(me, them);
        CHECK(!them);
        // an item offer by the partner takes the accept back (invalidateAcceptance)
        emitPacket(Core3::acceptTransactionMessage());
        emitPacket(Core3::addItemMessage(static_cast<uint64_t>(kItemA)));
        CSTM::getAccepted(me, them);
        CHECK(!them);
    }
    {   // completion: TradeCompleteMessage ends the trade and clears the lists
        emitPacket(Core3::tradeCompleteMessage());
        CHECK(!CSTM::TestAccess::tradeInProgress());
        CSTM::CachedNetworkIdVector selfItems, otherItems;
        CSTM::getItems(selfItems, otherItems);
        CHECK(selfItems.empty() && otherItems.empty());
        int self = -1, other = -1;
        CSTM::getMoney(self, other);
        CHECK_EQ(self, 0);
        CHECK_EQ(other, 0);
    }
    {   // an abort from the server ends a new trade too
        CSTM::TestAccess::resetAllForTests();
        trade.appended.clear();
        CHECK(CSTM::initiateTrade(NetworkId(kThem), NetworkId::cms_invalid, false));
        emitPacket(Core3::beginTradeMessage(static_cast<uint64_t>(kThem)));
        CHECK(CSTM::TestAccess::tradeInProgress());
        trade.sent.clear();
        CSTM::abortTrade();
        CHECK_EQ(trade.sent.size(), static_cast<size_t>(1));
        if (trade.sent.size() == 1)
        {
            std::vector<uint8_t> b = bytesOf(trade.sent[0]);
            Core3::Reader r(b);
            CHECK_EQ(r.crc(), 0x9CA80F98u);
        }
        emitPacket(Core3::abortTradeMessage());
        CHECK(!CSTM::TestAccess::tradeInProgress());
    }
    CSTM::remove();
    CSTM::setHost(nullptr);

    // =====================================================================================================================================================================
    // 2. the bazaar, client -> server
    // =====================================================================================================================================================================
    std::printf("-- bazaar: the client's messages read with Core3's parse\n");
    CommerceTest::TestHost host;
    host.playerPresent = true;
    host.playerId = kMe;
    host.sceneId = "tatooine";
    AMC::setHost(&host);
    AMC::resetAllForTests();
    AMC::install();                                              // also installs AuctionManagerClientListener
    const int64_t kBazaar = 0x0000000300000001ll;
    AMC::setMarketObjectId(NetworkId(kBazaar));

    {   // requestAuctions: AuctionQueryHeadersMessageCallback::parse (AuctionQueryHeadersMessageCallback.h:35)
        host.sent.clear();
        const unsigned char sequence = AMC::requestAuctions(AMC::ALS_Planet, 0x2001, 77, Unicode::narrowToWide("rifle"), Unicode::String(), 10, 5000, true, 20);
        CHECK_EQ(host.sent.size(), static_cast<size_t>(1));
        if (host.sent.size() == 1)
        {
            Core3::Reader r(host.sent[0].bytes);
            CHECK_EQ(r.crc(), crcOf("AuctionQueryHeadersMessage"));
            const int locationType = static_cast<int>(r.parseInt());
            const int counter = static_cast<int>(r.parseInt());
            const int searchType = static_cast<int>(r.parseInt());
            const uint32_t itemCategory = r.parseInt();
            const int unk1 = static_cast<int>(r.parseInt());
            const std::u16string filterText = r.parseUnicode();
            const int unk2 = static_cast<int>(r.parseInt());
            const int minPrice = static_cast<int>(r.parseInt());
            const int maxPrice = static_cast<int>(r.parseInt());
            const bool includeEntranceFee = r.parseByte() != 0;
            const uint64_t vendorID = r.parseLong();
            const bool isVendor = r.parseByte() != 0;
            const int offset = r.parseShort();
            CHECK_EQ(locationType, 1);                                   // LT_PLANET
            CHECK_EQ(counter, static_cast<int>(sequence));
            CHECK_EQ(searchType, 2);                                     // ST_ALL
            CHECK_EQ(itemCategory, 0x2001u);
            CHECK_EQ(unk1, 77);
            CHECK(filterText == u"rifle");
            CHECK_EQ(unk2, 0);                                           // the second (any) filter is empty: its length word is what Core3 calls unk2
            CHECK_EQ(minPrice, 10);
            CHECK_EQ(maxPrice, 5000);
            CHECK(includeEntranceFee);
            CHECK_EQ(static_cast<int64_t>(vendorID), kBazaar);
            CHECK(!isVendor);
            CHECK_EQ(offset, 20);
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            CHECK(r.ok());
        }
    }
    {   // the other list requests: the search type and the vendor flag Core3 branches on
        struct Case { const char *name; int searchType; bool vendor; };
        host.sent.clear();
        AMC::requestSales(0);
        AMC::requestBids(0);
        AMC::requestAvailable(0);
        AMC::requestVendorSelling(true, AMC::ALS_Market, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        AMC::requestVendorOffers(true, AMC::ALS_Market, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        AMC::requestVendorStockroom(AMC::ALS_Market, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        AMC::requestLocations(AMC::ALS_Galaxy, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        CHECK_EQ(host.sent.size(), static_cast<size_t>(7));
        const int expected[7] = { 3, 4, 5, 7, 9, 8, 7 };     // ST_PLAYER_SALES, ST_PLAYER_BIDS, ST_PLAYER_STOCKROOM, ST_VENDOR_SELLING, ST_PLAYER_OFFERS_TO_VENDOR (playerOffers), ST_VENDOR_STOCKROOM, ST_VENDOR_SELLING
        for (size_t i = 0; i < host.sent.size() && i < 7; ++i)
        {
            Core3::Reader r(host.sent[i].bytes);
            CHECK_EQ(r.crc(), crcOf("AuctionQueryHeadersMessage"));
            r.parseInt();                                                // locationType
            r.parseInt();                                                // counter
            CHECK_EQ(static_cast<int>(r.parseInt()), expected[i]);       // searchType
            r.parseInt(); r.parseInt(); r.parseUnicode(); r.parseInt(); r.parseInt(); r.parseInt(); r.parseByte();
            r.parseLong(); r.parseByte(); r.parseShort();
            CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            CHECK(r.ok());
        }
    }
    {   // details, bid, sale (both forms), withdraw, retrieve, the item type list request, IsVendorOwnerMessage
        host.sent.clear();
        AMC::requestDetails(NetworkId(0x500));
        AMC::makeBid(NetworkId(0x501), 1200, 1500, false);
        AMC::sellItem(NetworkId(kBazaar), NetworkId(0x502), 900, false, 86400, Unicode::narrowToWide("a fine blaster"), true, false);
        AMC::sellItem(NetworkId(kBazaar), NetworkId(0x503), 450, true, 604800, Unicode::narrowToWide("cheap"), false, false);
        AMC::withdrawItem(NetworkId(0x504));
        AMC::retrieve(NetworkId(0x505), NetworkId(kBazaar));
        AMC::requestItemTypeList();
        const IsVendorOwnerMessage owner(kBazaar);
        {
            const Archive::ByteStream p = owner.pack();
            CommerceTest::SentMessage m;
            m.bytes.assign(p.getBuffer(), p.getBuffer() + p.getSize());
            m.reliable = true;
            host.sent.push_back(m);
        }
        CHECK_EQ(host.sent.size(), static_cast<size_t>(8));
        if (host.sent.size() == 8)
        {
            {   // GetAuctionDetailsCallback::parse
                Core3::Reader r(host.sent[0].bytes);
                CHECK_EQ(r.crc(), crcOf("GetAuctionDetails"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x500);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // BidAuctionMessageCallback::parse: long, int, int
                Core3::Reader r(host.sent[1].bytes);
                CHECK_EQ(r.crc(), crcOf("BidAuctionMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x501);
                CHECK_EQ(r.parseInt(), 1200u);
                CHECK_EQ(r.parseInt(), 1500u);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // CreateAuctionMessageCallback::parse: object, vendor, price, duration, description, premium
                Core3::Reader r(host.sent[2].bytes);
                CHECK_EQ(r.crc(), crcOf("CreateAuctionMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x502);
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), kBazaar);
                CHECK_EQ(r.parseInt(), 900u);
                CHECK_EQ(r.parseInt(), 86400u);
                CHECK(r.parseUnicode() == u"a fine blaster");
                CHECK_EQ(r.parseByte(), 1u);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // CreateImmediateAuctionMessageCallback::parse (the client adds the stockroom transfer flag behind the premium byte, which Core3 does not read)
                Core3::Reader r(host.sent[3].bytes);
                CHECK_EQ(r.crc(), crcOf("CreateImmediateAuctionMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x503);
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), kBazaar);
                CHECK_EQ(r.parseInt(), 450u);
                CHECK_EQ(r.parseInt(), 604800u);
                CHECK(r.parseUnicode() == u"cheap");
                CHECK_EQ(r.parseByte(), 0u);
                CHECK(r.ok());
            }
            {   // CancelLiveAuctionMessageCallback::parse: long
                Core3::Reader r(host.sent[4].bytes);
                CHECK_EQ(r.crc(), crcOf("CancelLiveAuctionMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x504);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // RetrieveAuctionItemMessageCallback::parse: item, bazaar
                Core3::Reader r(host.sent[5].bytes);
                CHECK_EQ(r.crc(), crcOf("RetrieveAuctionItemMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), 0x505);
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), kBazaar);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // CommoditiesItemTypeListRequestCallback::parse: ascii (the version the client holds)
                Core3::Reader r(host.sent[6].bytes);
                CHECK_EQ(r.crc(), crcOf("CommoditiesItemTypeListRequest"));
                const std::string version = r.parseAscii();
                CHECK(version.empty());
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
            {   // IsVendorOwnerMessageCallback::parse: long
                Core3::Reader r(host.sent[7].bytes);
                CHECK_EQ(r.crc(), crcOf("IsVendorOwnerMessage"));
                CHECK_EQ(static_cast<int64_t>(r.parseLong()), kBazaar);
                CHECK_EQ(r.remaining(), static_cast<size_t>(0));
            }
        }
    }

    // =====================================================================================================================================================================
    // 3. the bazaar, server -> client
    // =====================================================================================================================================================================
    std::printf("-- bazaar: Core3's packets through AuctionManagerClientListener\n");
    {
        std::vector<std::string> events;
        CommerceTest::Taps taps(events);

        // CommoditiesItemTypeListRequestCallback: version "Core3.0" and an empty list
        emitPacket(Core3::commoditiesItemTypeListResponse());
        CHECK(AMC::getItemTypeListVersion() == "Core3.0");

        // IsVendorOwnerResponseMessage for the bazaar terminal (the galaxy owns it: rights 2); the uid is AuctionTerminalDataComponent::updateUID's form
        events.clear();
        emitPacket(Core3::isVendorOwnerResponse(static_cast<uint64_t>(kBazaar), 2, 0, "tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800"));
        CHECK_EQ(events.size(), static_cast<size_t>(1));
        if (events.size() == 1)
            CHECK(events[0] == "vendorOwner:" + std::to_string(kBazaar) + ",2,0,tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800");

        // the answer to a for-sale list (AST_ByAll): three items, one of them the player's own on sale (0x800 withdraw), one with a bid
        std::vector<Core3::ListedItem> listed;
        {
            Core3::ListedItem a = { 0x70000001ull, kMe, 0, u"Sturdy Blaster", "tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800", "Me", "",
                                    1500, 7200, 0, 0x2001, 0x800, 0, false, false };
            Core3::ListedItem b = { 0x70000002ull, 0x80000001ull, 0, u"Fancy Hat", "tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800", "Seller", "",
                                    250, 90000, 0, 0x100, 0, 0, false, false };
            Core3::ListedItem c = { 0x70000003ull, 0x80000001ull, 0x80000002ull, u"Auctioned Rifle", "tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800", "Seller",
                                    "Bidder", 800, 3600, 900, 0x2001, 0x400, 5, true, false };
            listed.push_back(a);
            listed.push_back(b);
            listed.push_back(c);
        }
        const unsigned char seq = AMC::requestAuctions(AMC::ALS_Market, 0, 0, Unicode::String(), Unicode::String(), 0, 0, false, 0);
        events.clear();
        emitPacket(Core3::auctionQueryHeadersResponse(seq, AMC::AST_ByAll, listed, 0, true));
        CHECK_EQ(events.size(), static_cast<size_t>(1));
        if (!events.empty())
            CHECK(events[0] == "listAll:");
        AMC::DataVector all;
        int currentIndex = -1;
        bool more = false;
        AMC::getAuctions(AMC::T_all, all, currentIndex, more);
        CHECK_EQ(all.size(), static_cast<size_t>(3));
        CHECK_EQ(currentIndex, 0);
        CHECK(more);
        if (all.size() == 3)
        {
            CHECK_EQ(all[0].header.itemId, static_cast<int64_t>(0x70000001));
            CHECK(all[0].header.itemName == u"Sturdy Blaster");
            CHECK_EQ(all[0].header.highBid, 1500);
            CHECK_EQ(all[0].header.timer, 7200);
            CHECK_EQ(all[0].header.ownerId, kMe);
            CHECK(all[0].header.ownerName == "Me");
            CHECK(all[0].header.location == "tatooine.mos_eisley.Bazaar Terminal.12884901889#3520,-4800");
            CHECK_EQ(all[0].header.itemType, 0x2001);
            CHECK_EQ(all[0].header.resourceContainerClassCrc, 0x800);    // the options word (withdraw) -- the slot the client treats as its flags word
            CHECK_EQ(all[0].header.flags, 0);                            // the access fee
            CHECK_EQ(all[2].header.highBidderId, static_cast<int64_t>(0x80000002));
            CHECK(all[2].header.highBidderName == "Bidder");
            CHECK_EQ(all[2].header.maxProxyBid, 900);
            CHECK_EQ(all[2].header.flags, 5);                            // the access fee of the third item
            CHECK_EQ(all[2].header.resourceContainerClassCrc, 0x400);    // premium
        }
        // the player's own item on sale can be withdrawn; somebody else's cannot
        CHECK(AMC::isItemWithdrawable(NetworkId(0x70000001)));
        CHECK(!AMC::isItemWithdrawable(NetworkId(0x70000002)));

        // the details of the third item: GetAuctionDetailsResponse in AttributeListMessage's bazaar constructor
        events.clear();
        std::vector<Core3::Attribute> attributes;
        Core3::Attribute attr1 = { "damage", u"22 - 44" };
        Core3::Attribute attr2 = { "volume", u"1" };
        attributes.push_back(attr1);
        attributes.push_back(attr2);
        emitPacket(Core3::getAuctionDetailsResponse(0x70000003ull, u"nearly new", attributes, "object/weapon/ranged/rifle/shared_rifle_a280.iff", "private/index_color_1=3"));
        CHECK_EQ(events.size(), static_cast<size_t>(1));
        AMC::Data data;
        CHECK(AMC::getAuctionData(NetworkId(0x70000003), data));
        CHECK(data.hasDetails);
        CHECK(data.details.userDescription == u"nearly new");
        CHECK_EQ(data.details.propertyList.size(), static_cast<size_t>(2));
        CHECK(data.details.templateName == "object/weapon/ranged/rifle/shared_rifle_a280.iff");
        CHECK(data.details.appearanceString == "private/index_color_1=3");

        // the answers to bid / sale / retrieve / cancel / accept (statuses of Core3's *ResponseMessage classes)
        events.clear();
        emitPacket(Core3::bidAuctionResponse(0x70000003ull, 0));
        emitPacket(Core3::bidAuctionResponse(0x70000003ull, 9));                         // NOTENOUGHCREDITS
        emitPacket(Core3::itemSoldMessage(0x70000009ull, 0));
        emitPacket(Core3::itemSoldMessage(0x70000009ull, 14));                           // OVER20000
        emitPacket(Core3::retrieveAuctionItemResponse(0x70000002ull, 12));               // FULLINVENTORY
        emitPacket(Core3::cancelLiveAuctionResponse(0x70000001ull, 0));
        emitPacket(Core3::acceptAuctionResponse(0x70000003ull, 0));
        CHECK(!events.empty());
        size_t bid = 0, create = 0, retrieved = 0, cancel = 0, accept = 0;
        for (size_t i = 0; i < events.size(); ++i)
        {
            if (events[i].compare(0, 12, "bidResponse:") == 0) ++bid;
            if (events[i].compare(0, 15, "createResponse:") == 0) ++create;
            if (events[i].compare(0, 10, "retrieved:") == 0) ++retrieved;
            if (events[i].compare(0, 15, "cancelResponse:") == 0) ++cancel;
            if (events[i].compare(0, 10, "acceptBid:") == 0) ++accept;
        }
        CHECK_EQ(bid, static_cast<size_t>(2));
        CHECK_EQ(create, static_cast<size_t>(2));
        CHECK_EQ(retrieved, static_cast<size_t>(1));
        CHECK_EQ(cancel, static_cast<size_t>(1));
        CHECK_EQ(accept, static_cast<size_t>(1));
        for (size_t i = 0; i < events.size(); ++i)
            std::printf("   %s\n", events[i].c_str());
    }
    AMC::remove();
    AMC::setHost(nullptr);

    std::printf("w17_05_core3_wire_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
