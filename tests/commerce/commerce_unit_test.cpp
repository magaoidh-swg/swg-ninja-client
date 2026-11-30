// commerce_unit_test.cpp -- unit tests of the commerce / customer-service / survey / consent message classes
// (src/shared/network/messages/commerce).
//
// What is checked, per message class:
//   1. the wire bytes of pack() equal a vector written by an INDEPENDENT little-endian writer (Writer below) that follows the
//      member order recovered from the original constructors (u16 member count incl. type, u32 type, members);
//   2. the type word equals the Core3 constant (tests/network/core3_opcodes.inc, copied from the server sources) where Core3
//      knows the message, otherwise an independent bitwise CRC-32/BZIP2 of the class name;
//   3. unpacking the bytes with the ReadIterator constructor yields the same getter values and consumes every byte, and
//      re-packing reproduces the bytes;
//   4. malformed input (truncated stream) throws Archive::ReadException instead of reading out of bounds.
// Plus: the AuctionQueryHeadersResponseMessage palette logic (dedup, 16-bit indices, decode) and the 0xFFFF string escape.
#include "CommerceMessages.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                     \
    do                                                                  \
    {                                                                   \
        ++g_checks;                                                     \
        if (!(cond))                                                    \
        {                                                               \
            ++g_failures;                                               \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)

    typedef std::vector<uint8_t> Bytes;
    Bytes bytesOf(const Archive::ByteStream &b) { return Bytes(b.getBuffer(), b.getBuffer() + b.getSize()); }

    // independent bitwise CRC-32/BZIP2 (MSB first, poly 0x04C11DB7, init ~0, final ~) -- the SWG message-type hash
    uint32_t crcOf(const char *s)
    {
        uint32_t crc = 0xFFFFFFFFu;
        for (; *s; ++s)
        {
            crc ^= static_cast<uint32_t>(static_cast<uint8_t>(*s)) << 24;
            for (int i = 0; i < 8; ++i)
                crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
        }
        return ~crc;
    }

    struct Core3Op
    {
        const char *name;
        uint32_t value;
        const char *source;
        bool inExe;
    };
    const Core3Op kCore3[] = {
#include "core3_opcodes.inc" // { "Name", constant, "Core3 source:line", name present in the original executable }
    };

    uint32_t expectedType(const char *name)
    {
        for (const Core3Op &o : kCore3)
            if (!std::strcmp(o.name, name))
                return o.value;
        return crcOf(name);
    }
    bool knownToCore3(const char *name)
    {
        for (const Core3Op &o : kCore3)
            if (!std::strcmp(o.name, name))
                return true;
        return false;
    }

    // little-endian writer, independent of Archive::put
    struct Writer
    {
        Bytes b;
        Writer &u8(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); return *this; }
        Writer &u16(uint32_t v) { u8(v); u8(v >> 8); return *this; }
        Writer &u32(uint32_t v) { u16(v); u16(v >> 16); return *this; }
        Writer &i32(int32_t v) { return u32(static_cast<uint32_t>(v)); }
        Writer &u64(uint64_t v) { u32(static_cast<uint32_t>(v)); u32(static_cast<uint32_t>(v >> 32)); return *this; }
        Writer &i64(int64_t v) { return u64(static_cast<uint64_t>(v)); }
        Writer &f32(float v) { uint32_t u; std::memcpy(&u, &v, 4); return u32(u); }
        Writer &str(const std::string &s) { u16(static_cast<uint32_t>(s.size())); for (char c : s) u8(static_cast<uint8_t>(c)); return *this; }
        Writer &ustr(const std::u16string &s) { u32(static_cast<uint32_t>(s.size())); for (char16_t c : s) u16(c); return *this; }
        Writer &header(unsigned memberCount, const char *name) { u16(memberCount + 1); u32(expectedType(name)); return *this; }
    };

    // pack must equal `expect`; unpack must consume everything and re-pack identically; truncated input must throw
    template <typename T>
    void checkWire(const T &msg, const Writer &expect, const char *name)
    {
        const Bytes packed = bytesOf(msg.pack());
        if (packed != expect.b)
        {
            std::printf("FAIL %s: wire bytes differ (got %zu bytes, expected %zu)\n", name, packed.size(), expect.b.size());
            ++g_failures;
        }
        ++g_checks;
        CHECK(msg.GameNetworkMessage::getType() == expectedType(name));
        // unpack
        Archive::ByteStream bs(expect.b.data(), expect.b.size());
        Archive::ReadIterator it(bs);
        T copy(it);
        CHECK(it.getSize() == 0);
        CHECK(bytesOf(copy.pack()) == expect.b);
        // truncated stream
        for (size_t cut : {size_t(0), size_t(3), expect.b.size() > 8 ? expect.b.size() - 1 : size_t(5)})
        {
            if (cut >= expect.b.size())
                continue;
            bool threw = false;
            try
            {
                Archive::ByteStream shortBs(expect.b.data(), cut);
                Archive::ReadIterator sit(shortBs);
                T bad(sit);
            }
            catch (const Archive::ReadException &)
            {
                threw = true;
            }
            if (!threw)
            {
                std::printf("FAIL %s: truncated input (%zu of %zu bytes) did not throw\n", name, cut, expect.b.size());
                ++g_failures;
            }
            ++g_checks;
        }
    }

    template <typename T>
    T roundTripCopy(const T &msg)
    {
        Archive::ByteStream bs = msg.pack();
        Archive::ReadIterator it(bs);
        return T(it);
    }

    const std::u16string kU1 = u"Smuggler's Blaster";
    const std::u16string kU2 = u"é中文";

    // ---------------------------------------------------------------------------------------------------------------
    void testMapLocations()
    {
        AddMapLocationMessage add("tatooine", 0x0001000000000123LL, kU1, 1234.5f, -77.25f, 7, 9);
        Writer w;
        w.header(7, "AddMapLocationMessage").str("tatooine").i64(0x0001000000000123LL).ustr(kU1).f32(1234.5f).f32(-77.25f).u8(7).u8(9);
        checkWire(add, w, "AddMapLocationMessage");
        AddMapLocationMessage a2 = roundTripCopy(add);
        CHECK(a2.getPlanetName() == "tatooine" && a2.getLocationId() == 0x0001000000000123LL && a2.getLocationName() == kU1);
        CHECK(a2.getLocationX() == 1234.5f && a2.getLocationY() == -77.25f && a2.getCategory() == 7 && a2.getSubCategory() == 9);

        GetMapLocationsMessage get("naboo", 3, -4, 5);
        Writer g;
        g.header(4, "GetMapLocationsMessage").str("naboo").i32(3).i32(-4).i32(5);
        checkWire(get, g, "GetMapLocationsMessage");
        GetMapLocationsMessage g2 = roundTripCopy(get);
        CHECK(g2.getPlanetName() == "naboo" && g2.getCacheVersionStatic() == 3 && g2.getCacheVersionDynamic() == -4 && g2.getCacheVersionPersist() == 5);

        NetMapLocation l1;
        l1.locationId = 42; l1.locationName = kU1; l1.x = 1; l1.y = 2; l1.category = 3; l1.subCategory = 4; l1.flags = 2;
        NetMapLocation l2;
        l2.locationId = -7; l2.locationName = kU2; l2.x = -1.5f; l2.y = 1e6f; l2.category = 255; l2.subCategory = 0; l2.flags = 1;
        std::vector<NetMapLocation> stat = {l1, l2}, dyn, pers = {l2};
        GetMapLocationsResponseMessage resp("corellia", stat, dyn, pers, 10, 20, 30);
        Writer r;
        r.header(7, "GetMapLocationsResponseMessage").str("corellia");
        r.u32(2).i64(42).ustr(kU1).f32(1).f32(2).u8(3).u8(4).u8(2);
        r.i64(-7).ustr(kU2).f32(-1.5f).f32(1e6f).u8(255).u8(0).u8(1);
        r.u32(0);
        r.u32(1).i64(-7).ustr(kU2).f32(-1.5f).f32(1e6f).u8(255).u8(0).u8(1);
        r.i32(10).i32(20).i32(30);
        checkWire(resp, r, "GetMapLocationsResponseMessage");
        GetMapLocationsResponseMessage r2 = roundTripCopy(resp);
        CHECK(r2.getMapLocationsStatic() == stat && r2.getMapLocationsDynamic().empty() && r2.getMapLocationsPersist() == pers);
        CHECK(r2.getVersionStatic() == 10 && r2.getVersionDynamic() == 20 && r2.getVersionPersist() == 30);
    }

    // ---------------------------------------------------------------------------------------------------------------
    void testAuctionRequests()
    {
        GetAuctionDetails gd(0x1122334455667788LL);
        Writer w1;
        w1.header(1, "GetAuctionDetails").i64(0x1122334455667788LL);
        checkWire(gd, w1, "GetAuctionDetails");
        CHECK(roundTripCopy(gd).getItem() == 0x1122334455667788LL);

        AuctionQueryHeadersMessage q(3, 0x5566, 17, 4, 0x2000, 99, u"blaster", u"rifle pistol", -5, 100000, true, true, 0xBEEF);
        Writer w2;
        w2.header(13, "AuctionQueryHeadersMessage").i32(3).i32(17).i32(4).i32(0x2000).i32(99).ustr(u"blaster").ustr(u"rifle pistol").i32(-5).i32(100000);
        w2.u8(1).i64(0x5566).u8(1).u16(0xBEEF);
        checkWire(q, w2, "AuctionQueryHeadersMessage");
        AuctionQueryHeadersMessage q2 = roundTripCopy(q);
        CHECK(q2.getLocationSearchType() == 3 && q2.getRequestId() == 17 && q2.getSearchType() == 4 && q2.getItemType() == 0x2000);
        CHECK(q2.getItemTemplateId() == 99 && q2.getTextFilterAll() == u"blaster" && q2.getTextFilterAny() == u"rifle pistol");
        CHECK(q2.getPriceFilterMin() == -5 && q2.getPriceFilterMax() == 100000 && q2.getPriceFilterIncludesFee() && q2.getContainer() == 0x5566);
        CHECK(q2.getMyVendorsOnly() && q2.getQueryOffset() == 0xBEEF);

        BidAuctionMessage bid(77, 1000, 2500);
        Writer w3;
        w3.header(3, "BidAuctionMessage").i64(77).i32(1000).i32(2500);
        checkWire(bid, w3, "BidAuctionMessage");
        BidAuctionMessage b2 = roundTripCopy(bid);
        CHECK(b2.getItemId() == 77 && b2.getBid() == 1000 && b2.getMaxProxyBid() == 2500);

        CreateAuctionMessage ca(11, 12, 500, 86400, kU1, true);
        Writer w4;
        w4.header(6, "CreateAuctionMessage").i64(11).i64(12).i32(500).i32(86400).ustr(kU1).u8(1);
        checkWire(ca, w4, "CreateAuctionMessage");
        CreateAuctionMessage c2 = roundTripCopy(ca);
        CHECK(c2.getItemId() == 11 && c2.getContainerId() == 12 && c2.getMinimumBid() == 500 && c2.getAuctionLength() == 86400);
        CHECK(c2.getUserDescription() == kU1 && c2.isPremium());

        CreateImmediateAuctionMessage ci(21, 22, 900, 3600, kU2, false, true);
        Writer w5;
        w5.header(7, "CreateImmediateAuctionMessage").i64(21).i64(22).i32(900).i32(3600).ustr(kU2).u8(0).u8(1);
        checkWire(ci, w5, "CreateImmediateAuctionMessage");
        CreateImmediateAuctionMessage i2 = roundTripCopy(ci);
        CHECK(i2.getItemId() == 21 && i2.getContainerId() == 22 && i2.getPrice() == 900 && i2.getAuctionLength() == 3600);
        CHECK(i2.getUserDescription() == kU2 && !i2.isPremium() && i2.isVendorTransfer());

        CancelLiveAuctionMessage cl(31);
        Writer w6;
        w6.header(1, "CancelLiveAuctionMessage").i64(31);
        checkWire(cl, w6, "CancelLiveAuctionMessage");
        CHECK(roundTripCopy(cl).getItemId() == 31);

        RetrieveAuctionItemMessage ri(41, 42);
        Writer w7;
        w7.header(2, "RetrieveAuctionItemMessage").i64(41).i64(42);
        checkWire(ri, w7, "RetrieveAuctionItemMessage");
        RetrieveAuctionItemMessage ri2 = roundTripCopy(ri);
        CHECK(ri2.getItemId() == 41 && ri2.getContainerId() == 42);

        IsVendorOwnerMessage iv(51);
        Writer w8;
        w8.header(1, "IsVendorOwnerMessage").i64(51);
        checkWire(iv, w8, "IsVendorOwnerMessage");
        CHECK(roundTripCopy(iv).getContainerId() == 51);
    }

    void testAuctionResponses()
    {
        RetrieveAuctionItemResponseMessage rr(61, 5);
        Writer w1;
        w1.header(2, "RetrieveAuctionItemResponseMessage").i64(61).i32(5);
        checkWire(rr, w1, "RetrieveAuctionItemResponseMessage");
        CHECK(roundTripCopy(rr).getItemId() == 61 && roundTripCopy(rr).getResult() == 5);

        CreateAuctionResponseMessage cr(62, -6);
        Writer w2;
        w2.header(2, "CreateAuctionResponseMessage").i64(62).i32(-6);
        checkWire(cr, w2, "CreateAuctionResponseMessage");
        CHECK(roundTripCopy(cr).getResult() == -6);

        BidAuctionResponseMessage br(63, 7);
        Writer w3;
        w3.header(2, "BidAuctionResponseMessage").i64(63).i32(7);
        checkWire(br, w3, "BidAuctionResponseMessage");
        CHECK(roundTripCopy(br).getItemId() == 63);

        AcceptAuctionResponseMessage ar(64, 8);
        Writer w4;
        w4.header(2, "AcceptAuctionResponseMessage").i64(64).i32(8);
        checkWire(ar, w4, "AcceptAuctionResponseMessage");
        CHECK(roundTripCopy(ar).getResult() == 8);

        CancelLiveAuctionResponseMessage cl(65, 9, true);
        Writer w5;
        w5.header(3, "CancelLiveAuctionResponseMessage").i64(65).i32(9).u8(1);
        checkWire(cl, w5, "CancelLiveAuctionResponseMessage");
        CancelLiveAuctionResponseMessage cl2 = roundTripCopy(cl);
        CHECK(cl2.getItemId() == 65 && cl2.getResult() == 9 && cl2.isVendorRefusal());

        IsVendorOwnerResponseMessage vo(66, "bazaar@tatooine", 1, 0, 100);
        Writer w6;
        w6.header(5, "IsVendorOwnerResponseMessage").i32(1).i32(0).i64(66).str("bazaar@tatooine").u16(100);
        checkWire(vo, w6, "IsVendorOwnerResponseMessage");
        IsVendorOwnerResponseMessage vo2 = roundTripCopy(vo);
        CHECK(vo2.getOwnerResult() == 1 && vo2.getResult() == 0 && vo2.getContainerId() == 66 && vo2.getMarketName() == "bazaar@tatooine" && vo2.getMaxPageSize() == 100);

        NetAuctionItemDataDetails d;
        d.itemId = 67;
        d.userDescription = kU1;
        d.propertyList = {{"damage", u"10-20"}, {"speed", kU2}};
        d.templateName = "object/weapon/ranged/pistol/shared_pistol_dl44.iff";
        d.appearanceString = "appearance/wp_pistol.app";
        GetAuctionDetailsResponse gd(d);
        Writer w7;
        w7.header(1, "GetAuctionDetailsResponse").i64(67).ustr(kU1).u32(2).str("damage").ustr(u"10-20").str("speed").ustr(kU2);
        w7.str(d.templateName).str(d.appearanceString);
        checkWire(gd, w7, "GetAuctionDetailsResponse");
        CHECK(roundTripCopy(gd).getDetails() == d);
    }

    void testAuctionHeaders()
    {
        NetAuctionItemDataHeader h1, h2, h3;
        h1.itemId = 1001; h1.itemName = u"Rifle"; h1.highBid = 500; h1.timer = 3600; h1.byte20 = 1; h1.location = "Mos Eisley";
        h1.ownerId = 11; h1.ownerName = "Alice"; h1.highBidderId = 12; h1.highBidderName = "Bob"; h1.maxProxyBid = 600; h1.myBid = 0;
        h1.itemType = 4096; h1.resourceContainerClassCrc = 0x1234; h1.flags = 0x0802;
        h2 = h1; h2.itemId = 1002; h2.itemName = u"Pistol"; h2.highBidderName = "Alice"; // shares owner name with h1
        h3 = h1; h3.itemId = 1003; h3.location = "Bestine"; // shares item name with h1
        std::vector<NetAuctionItemDataHeader> headers = {h1, h2, h3};
        AuctionQueryHeadersResponseMessage m(77, 2, headers, 0x0102, true);
        // palettes: wide {Rifle, Pistol}; narrow in first-use order per header: location, ownerName, highBidderName
        //   h1: Mos Eisley(0) Alice(1) Bob(2); h2: Mos Eisley(0) Alice(1) Alice(1); h3: Bestine(3) Alice(1) Bob(2)
        const std::vector<std::string> narrow = {"Mos Eisley", "Alice", "Bob", "Bestine"};
        const std::vector<std::u16string> wide = {u"Rifle", u"Pistol"};
        CHECK(m.getStringPalette() == narrow);
        CHECK(m.getWideStringPalette() == wide);
        Writer w;
        w.header(7, "AuctionQueryHeadersResponseMessage").i32(77).i32(2);
        w.u32(4); for (const auto &s : narrow) w.str(s);
        w.u32(2); for (const auto &s : wide) w.ustr(s);
        w.u32(3);
        struct Row { int64_t id; int name; int loc, own, hb; };
        const Row rows[] = {{1001, 0, 0, 1, 2}, {1002, 1, 0, 1, 1}, {1003, 0, 3, 1, 2}};
        for (const Row &r : rows)
        {
            w.i64(r.id).u8(r.name).i32(500).i32(3600).u8(1).u16(r.loc).i64(11).u16(r.own).i64(12).u16(r.hb);
            w.i32(600).i32(0).i32(4096).i32(0x1234).i32(0x0802);
        }
        w.u16(0x0102).u8(1);
        checkWire(m, w, "AuctionQueryHeadersResponseMessage");
        AuctionQueryHeadersResponseMessage m2 = roundTripCopy(m);
        CHECK(m2.getRequestId() == 77 && m2.getTypeFlag() == 2 && m2.getQueryOffset() == 0x0102 && m2.getHasMorePages());
        CHECK(m2.getAuctionData() == headers);
        // empty list
        AuctionQueryHeadersResponseMessage e(1, 0, std::vector<NetAuctionItemDataHeader>(), 0, false);
        Writer we;
        we.header(7, "AuctionQueryHeadersResponseMessage").i32(1).i32(0).u32(0).u32(0).u32(0).u16(0).u8(0);
        checkWire(e, we, "AuctionQueryHeadersResponseMessage");
        // out-of-range palette keys do not read out of bounds
        Writer wb;
        wb.header(7, "AuctionQueryHeadersResponseMessage").i32(1).i32(0).u32(0).u32(0).u32(1);
        wb.i64(5).u8(9).i32(0).i32(0).u8(0).u16(9).i64(0).u16(9).i64(0).u16(9).i32(0).i32(0).i32(0).i32(0).i32(0).u16(0).u8(0);
        Archive::ByteStream bs(wb.b.data(), wb.b.size());
        Archive::ReadIterator it(bs);
        AuctionQueryHeadersResponseMessage bad(it);
        CHECK(bad.getAuctionData().size() == 1 && bad.getAuctionData()[0].itemName.empty() && bad.getAuctionData()[0].location.empty());
    }

    // ---------------------------------------------------------------------------------------------------------------
    void testTrade()
    {
        BeginTradeMessage bt(0x0100000000000099LL);
        Writer w1;
        w1.header(1, "BeginTradeMessage").i64(0x0100000000000099LL);
        checkWire(bt, w1, "BeginTradeMessage");
        CHECK(roundTripCopy(bt).getPlayerId() == 0x0100000000000099LL);

        AddItemMessage ai(5);
        Writer w2;
        w2.header(1, "AddItemMessage").i64(5);
        checkWire(ai, w2, "AddItemMessage");
        CHECK(roundTripCopy(ai).getNetworkId() == 5);

        AddItemFailedMessage af(6);
        Writer w3;
        w3.header(1, "AddItemFailedMessage").i64(6);
        checkWire(af, w3, "AddItemFailedMessage");
        CHECK(roundTripCopy(af).getNetworkId() == 6);

        RemoveItemMessage ri(7);
        Writer w4;
        w4.header(1, "RemoveItemMessage").i64(7);
        checkWire(ri, w4, "RemoveItemMessage");
        CHECK(roundTripCopy(ri).getNetworkId() == 7);

        GiveMoneyMessage gm(-1234);
        Writer w5;
        w5.header(1, "GiveMoneyMessage").i32(-1234);
        checkWire(gm, w5, "GiveMoneyMessage");
        CHECK(roundTripCopy(gm).getAmount() == -1234);

        // messages without members: 6 bytes (count 1, type)
        { Writer w; w.header(0, "AbortTradeMessage"); checkWire(AbortTradeMessage(), w, "AbortTradeMessage"); }
        { Writer w; w.header(0, "TradeCompleteMessage"); checkWire(TradeCompleteMessage(), w, "TradeCompleteMessage"); }
        { Writer w; w.header(0, "AcceptTransactionMessage"); checkWire(AcceptTransactionMessage(), w, "AcceptTransactionMessage"); }
        { Writer w; w.header(0, "UnAcceptTransactionMessage"); checkWire(UnAcceptTransactionMessage(), w, "UnAcceptTransactionMessage"); }
        { Writer w; w.header(0, "VerifyTradeMessage"); checkWire(VerifyTradeMessage(), w, "VerifyTradeMessage"); }
        { Writer w; w.header(0, "DenyTradeMessage"); checkWire(DenyTradeMessage(), w, "DenyTradeMessage"); }
        { Writer w; w.header(0, "BeginVerificationMessage"); checkWire(BeginVerificationMessage(), w, "BeginVerificationMessage"); }

        VerifyPlayerNameMessage vp(kU2, 88);
        Writer w6;
        w6.header(2, "VerifyPlayerNameMessage").ustr(kU2).i64(88);
        checkWire(vp, w6, "VerifyPlayerNameMessage");
        VerifyPlayerNameMessage vp2 = roundTripCopy(vp);
        CHECK(vp2.getPlayerName() == kU2 && vp2.getSourceNetworkId() == 88);
    }

    // ---------------------------------------------------------------------------------------------------------------
    void testCustomerService()
    {
        GetTicketsMessage gt(5, 20);
        Writer w1;
        w1.header(3, "GetTicketsMessage").u32(5).u32(20).u32(0);
        checkWire(gt, w1, "GetTicketsMessage");
        GetTicketsMessage gt2 = roundTripCopy(gt);
        CHECK(gt2.getStart() == 5 && gt2.getCount() == 20 && gt2.getStationId() == 0);

        CreateTicketMessage ct("Luke", 2, 3, kU1, kU2, u"Griefer", "en", true);
        Writer w2;
        w2.header(9, "CreateTicketMessage").str("Luke").u32(2).u32(3).ustr(kU1).ustr(kU2).ustr(u"Griefer").str("en").u32(0).u8(1);
        checkWire(ct, w2, "CreateTicketMessage");
        CreateTicketMessage ct2 = roundTripCopy(ct);
        CHECK(ct2.getCharacterName() == "Luke" && ct2.getCategory() == 2 && ct2.getSubCategory() == 3 && ct2.getDetails() == kU1);
        CHECK(ct2.getHiddenDetails() == kU2 && ct2.getHarassingPlayerName() == u"Griefer" && ct2.getLanguage() == "en" && ct2.isBug());

        GetCommentsMessage gc(1234);
        Writer w3;
        w3.header(1, "GetCommentsMessage").u32(1234);
        checkWire(gc, w3, "GetCommentsMessage");
        CHECK(roundTripCopy(gc).getTicketId() == 1234);

        CancelTicketMessage cn(1235, kU1);
        Writer w4;
        w4.header(3, "CancelTicketMessage").u32(1235).ustr(kU1).u32(0);
        checkWire(cn, w4, "CancelTicketMessage");
        CancelTicketMessage cn2 = roundTripCopy(cn);
        CHECK(cn2.getTicketId() == 1235 && cn2.getComment() == kU1 && cn2.getStationId() == 0);

        AppendCommentMessage ap(1236, "Leia", kU2);
        Writer w5;
        w5.header(4, "AppendCommentMessage").u32(1236).str("Leia").ustr(kU2).u32(0);
        checkWire(ap, w5, "AppendCommentMessage");
        AppendCommentMessage ap2 = roundTripCopy(ap);
        CHECK(ap2.getTicketId() == 1236 && ap2.getCharacterName() == "Leia" && ap2.getComment() == kU2);

        // responses
        CreateTicketResponseMessage cr(0, 99);
        Writer w6;
        w6.header(2, "CreateTicketResponseMessage").i32(0).u32(99);
        checkWire(cr, w6, "CreateTicketResponseMessage");
        CHECK(roundTripCopy(cr).getTicketId() == 99);
        CancelTicketResponseMessage cx(-1, 100);
        Writer w7;
        w7.header(2, "CancelTicketResponseMessage").i32(-1).u32(100);
        checkWire(cx, w7, "CancelTicketResponseMessage");
        CHECK(roundTripCopy(cx).getResult() == -1);
        AppendCommentResponseMessage ac(2, 101);
        Writer w8;
        w8.header(2, "AppendCommentResponseMessage").i32(2).u32(101);
        checkWire(ac, w8, "AppendCommentResponseMessage");
        CHECK(roundTripCopy(ac).getTicketId() == 101);

        NetCsTicket t1;
        t1.categoryId = 1; t1.subCategoryId = 2; t1.characterName = "Han"; t1.details = kU1; t1.language = "en"; t1.ticketId = 555;
        t1.modifiedDate = 1130000000LL; t1.read = 1; t1.closed = 0;
        NetCsTicket t2 = t1;
        t2.ticketId = 556; t2.characterName.assign(300, 'x'); t2.closed = 1; t2.modifiedDate = -2;
        GetTicketsResponseMessage gtr(0, 2, {t1, t2});
        Writer w9;
        w9.header(3, "GetTicketsResponseMessage").i32(0).u32(2).u32(2);
        for (const NetCsTicket &t : {t1, t2})
            w9.u32(t.categoryId).u32(t.subCategoryId).str(t.characterName).ustr(t.details).str(t.language).u32(t.ticketId).i64(t.modifiedDate).u8(t.read).u8(t.closed);
        checkWire(gtr, w9, "GetTicketsResponseMessage");
        GetTicketsResponseMessage gtr2 = roundTripCopy(gtr);
        CHECK(gtr2.getTotalNumTickets() == 2 && gtr2.getTickets().size() == 2 && gtr2.getTickets()[0] == t1 && gtr2.getTickets()[1] == t2);

        NetCsComment c1;
        c1.ticketId = 555; c1.commentId = 1; c1.fromCsr = 1; c1.comment = kU2; c1.commentorName = "CSR_Bob";
        GetCommentsResponseMessage gcr(0, {c1});
        Writer w10;
        w10.header(2, "GetCommentsResponseMessage").i32(0).u32(1).u32(555).u32(1).u8(1).ustr(kU2).str("CSR_Bob");
        checkWire(gcr, w10, "GetCommentsResponseMessage");
        CHECK(roundTripCopy(gcr).getComments()[0] == c1);

        GetArticleResponseMessage gar(0, kU1);
        Writer w11;
        w11.header(2, "GetArticleResponseMessage").i32(0).ustr(kU1);
        checkWire(gar, w11, "GetArticleResponseMessage");
        CHECK(roundTripCopy(gar).getArticle() == kU1);

        NetCsSearchResult s1;
        s1.title = kU1; s1.id = "KB-1"; s1.matchPercent = 87;
        SearchKnowledgeBaseResponseMessage skb(0, {s1});
        Writer w12;
        w12.header(2, "SearchKnowledgeBaseResponseMessage").i32(0).u32(1).ustr(kU1).str("KB-1").u16(87);
        checkWire(skb, w12, "SearchKnowledgeBaseResponseMessage");
        CHECK(roundTripCopy(skb).getSearchResults()[0] == s1);
    }

    // ---------------------------------------------------------------------------------------------------------------
    void testSurveyConsent()
    {
        NetSurveyDataItem s1, s2;
        s1.x = 100.5f; s1.y = 0; s1.z = -200.25f; s1.efficiency = 0.75f;
        s2.x = -1; s2.y = 2; s2.z = 3; s2.efficiency = 1;
        SurveyMessage sm({s1, s2});
        Writer w1;
        w1.header(1, "SurveyMessage").u32(2).f32(100.5f).f32(0).f32(-200.25f).f32(0.75f).f32(-1).f32(2).f32(3).f32(1);
        checkWire(sm, w1, "SurveyMessage");
        SurveyMessage sm2 = roundTripCopy(sm);
        CHECK(sm2.getData().size() == 2 && sm2.getData()[0] == s1 && sm2.getData()[1] == s2);

        NetResourceListDataItem r1;
        r1.resourceName = "Ketsoi"; r1.resourceId = 0x0123456789LL; r1.parentClassName = "mineral_gem";
        ResourceListForSurveyMessage rl({r1}, "mineral", 0x777);
        Writer w2;
        w2.header(3, "ResourceListForSurveyMessage").u32(1).str("Ketsoi").i64(0x0123456789LL).str("mineral_gem").str("mineral").i64(0x777);
        checkWire(rl, w2, "ResourceListForSurveyMessage");
        ResourceListForSurveyMessage rl2 = roundTripCopy(rl);
        CHECK(rl2.getData().size() == 1 && rl2.getData()[0] == r1 && rl2.getType() == "mineral" && rl2.getSurveyToolId() == 0x777);

        NetProsePackage p;
        p.stringId.table = "ui"; p.stringId.text = "consent_q"; p.stringId.textIndex = 0;
        p.actor.id = 9; p.actor.stringId.table = "a"; p.actor.stringId.text = "b"; p.actor.stringId.textIndex = 0; p.actor.text = kU1;
        p.target.id = -9; p.target.text = kU2;
        p.other.stringId.text = "o";
        p.digitInteger = -12345; p.digitFloatBits = 0x40490fdb; p.complexGrammar = 1;
        ConsentRequestMessage cq(p, 31);
        Writer w3;
        w3.header(2, "ConsentRequestMessage");
        w3.str("ui").u32(0).str("consent_q");                                  // StringId: table, textIndex, text
        w3.i64(9).str("a").u32(0).str("b").ustr(kU1);                          // actor
        w3.i64(-9).str("").u32(0).str("").ustr(kU2);                           // target
        w3.i64(0).str("").u32(0).str("o").ustr(u"");                           // other
        w3.i32(-12345).u32(0x40490fdb).u8(1);
        w3.i32(31);
        checkWire(cq, w3, "ConsentRequestMessage");
        ConsentRequestMessage cq2 = roundTripCopy(cq);
        CHECK(cq2.getQuestion() == p && cq2.getId() == 31);
        // StringId::textIndex is written but DISCARDED on read (the original ends its get with setTextIndex(0))
        NetProsePackage q = p;
        q.stringId.textIndex = 7;
        q.other.stringId.textIndex = 9;
        ConsentRequestMessage cq3 = roundTripCopy(ConsentRequestMessage(q, 1));
        CHECK(cq3.getQuestion().stringId.textIndex == 0 && cq3.getQuestion().other.stringId.textIndex == 0);
        CHECK(cq3.getQuestion().stringId.table == "ui" && cq3.getQuestion().other.stringId.text == "o");

        PermissionListCreateMessage pl({u"Alice", kU2}, {}, u"Guild Hall");
        Writer w4;
        w4.header(3, "PermissionListCreateMessage").u32(2).ustr(u"Alice").ustr(kU2).u32(0).ustr(u"Guild Hall");
        checkWire(pl, w4, "PermissionListCreateMessage");
        PermissionListCreateMessage pl2 = roundTripCopy(pl);
        CHECK(pl2.getCurrentMembers().size() == 2 && pl2.getNearbyPeople().empty() && pl2.getListName() == u"Guild Hall");

        ConsentResponseMessage cs(0x55, 4, true);
        Writer w5;
        w5.header(3, "ConsentResponseMessage").i64(0x55).i32(4).u8(1);
        checkWire(cs, w5, "ConsentResponseMessage");
        ConsentResponseMessage cs2 = roundTripCopy(cs);
        CHECK(cs2.getNetworkId() == 0x55 && cs2.getId() == 4 && cs2.getResponse());
    }

    void testStringEscape()
    {
        // a 70000 character name uses the 0xFFFF escape (u16 0xFFFF + u32 length); verify with a ticket message
        std::string longName(70000, 'n');
        GetTicketsResponseMessage* unused = nullptr;
        (void)unused;
        CreateTicketMessage ct(longName, 1, 1, u"", u"", u"", "en");
        Writer w;
        w.header(9, "CreateTicketMessage").u16(0xFFFF).u32(70000);
        for (char c : longName)
            w.u8(static_cast<uint8_t>(c));
        w.u32(1).u32(1).ustr(u"").ustr(u"").ustr(u"").str("en").u32(0).u8(0);
        checkWire(ct, w, "CreateTicketMessage");
        CHECK(roundTripCopy(ct).getCharacterName() == longName);
        // 0xFFFE long names still use the plain u16
        CreateTicketMessage c2(std::string(0xFFFE, 'q'), 1, 1, u"", u"", u"", "en");
        CHECK(bytesOf(c2.pack()).size() == 6 + 2 + 0xFFFE + 8 + 12 + 2 + 2 + 4 + 1);
    }

    void testTypes()
    {
        // every message class name present in Core3 matches its constant; the rest are covered by the independent CRC
        const char *names[] = {"AddMapLocationMessage", "GetMapLocationsMessage", "GetMapLocationsResponseMessage", "GetAuctionDetails",
                               "GetAuctionDetailsResponse", "AuctionQueryHeadersMessage", "AuctionQueryHeadersResponseMessage",
                               "BidAuctionMessage", "BidAuctionResponseMessage", "CreateAuctionMessage", "CreateImmediateAuctionMessage",
                               "CreateAuctionResponseMessage", "CancelLiveAuctionMessage", "CancelLiveAuctionResponseMessage",
                               "RetrieveAuctionItemMessage", "RetrieveAuctionItemResponseMessage", "AcceptAuctionResponseMessage",
                               "IsVendorOwnerMessage", "IsVendorOwnerResponseMessage", "BeginTradeMessage", "AbortTradeMessage",
                               "AddItemMessage", "AddItemFailedMessage", "RemoveItemMessage", "GiveMoneyMessage", "TradeCompleteMessage",
                               "AcceptTransactionMessage", "UnAcceptTransactionMessage", "VerifyTradeMessage", "DenyTradeMessage",
                               "BeginVerificationMessage", "VerifyPlayerNameMessage", "GetTicketsMessage", "GetTicketsResponseMessage",
                               "CreateTicketMessage", "CreateTicketResponseMessage", "GetCommentsMessage", "GetCommentsResponseMessage",
                               "CancelTicketMessage", "CancelTicketResponseMessage", "AppendCommentMessage", "AppendCommentResponseMessage",
                               "GetArticleResponseMessage", "SearchKnowledgeBaseResponseMessage", "ConsentResponseMessage", "SurveyMessage",
                               "ResourceListForSurveyMessage", "ConsentRequestMessage", "PermissionListCreateMessage"};
        int known = 0;
        for (const char *n : names)
        {
            CHECK(GameNetworkMessage::calculateType(n) == crcOf(n));
            if (knownToCore3(n))
            {
                ++known;
                CHECK(GameNetworkMessage::calculateType(n) == expectedType(n));
            }
        }
        std::printf("  type words: %zu names, %d with a Core3 constant\n", sizeof(names) / sizeof(names[0]), known);
    }
}

int main()
{
    testTypes();
    testMapLocations();
    testAuctionRequests();
    testAuctionResponses();
    testAuctionHeaders();
    testTrade();
    testCustomerService();
    testSurveyConsent();
    testStringEscape();
    std::printf("commerce_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
