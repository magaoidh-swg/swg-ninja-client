// Core3Commerce.h -- TEST-ONLY writers and readers of the commerce packets exactly as the Core3 server (MMOCoreORB/src/server/zone) writes and reads them.
// Every function names the Core3 file and the packet class it follows.  The writers produce the packed message the client's GameMessageEnvelope carries
// (u16 operand count, u32 crc, members -- Core3's BaseMessage insertShort(count); insertInt(crc); ...); the reader is Core3's Message::parseXxx over a packed client message.
#ifndef SWG_TESTS_W17_05_CORE3COMMERCE_H
#define SWG_TESTS_W17_05_CORE3COMMERCE_H

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace Core3
{
    struct Packet
    {
        std::vector<uint8_t> b;
        void insertByte(unsigned v) { b.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v) { insertByte(v & 0xff); insertByte((v >> 8) & 0xff); }
        void insertInt(uint32_t v) { insertShort(v & 0xffff); insertShort(v >> 16); }
        void insertLong(uint64_t v) { insertInt(static_cast<uint32_t>(v & 0xffffffffull)); insertInt(static_cast<uint32_t>(v >> 32)); }
        void insertFloat(float f) { uint32_t v; std::memcpy(&v, &f, 4); insertInt(v); }
        void insertAscii(const std::string &s) { insertShort(static_cast<unsigned>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
        void insertUnicode(const std::u16string &s)
        {
            insertInt(static_cast<uint32_t>(s.size()));
            for (size_t i = 0; i < s.size(); ++i)
                insertShort(s[i]);
        }
    };

    // Message::parseXxx over a packed client message; the packet header (operand count, crc) is read by the zone packet handler before parse() runs
    struct Reader
    {
        explicit Reader(const std::vector<uint8_t> &bytes) : m_bytes(bytes), m_offset(0), m_operands(0), m_crc(0), m_ok(true)
        {
            m_operands = parseShort();
            m_crc = parseInt();
        }
        uint8_t parseByte() { if (m_offset + 1 > m_bytes.size()) { m_ok = false; return 0; } return m_bytes[m_offset++]; }
        uint16_t parseShort() { const uint16_t lo = parseByte(); const uint16_t hi = parseByte(); return static_cast<uint16_t>(lo | (hi << 8)); }
        uint32_t parseInt() { const uint32_t lo = parseShort(); const uint32_t hi = parseShort(); return lo | (hi << 16); }
        uint64_t parseLong() { const uint64_t lo = parseInt(); const uint64_t hi = parseInt(); return lo | (hi << 32); }
        std::string parseAscii()
        {
            const unsigned n = parseShort();
            std::string s;
            for (unsigned i = 0; i < n; ++i)
                s.push_back(static_cast<char>(parseByte()));
            return s;
        }
        std::u16string parseUnicode()
        {
            const unsigned n = parseInt();
            std::u16string s;
            for (unsigned i = 0; i < n && m_ok; ++i)
                s.push_back(static_cast<char16_t>(parseShort()));
            return s;
        }
        void shiftOffset(size_t n) { m_offset += n; if (m_offset > m_bytes.size()) m_ok = false; }
        size_t remaining() const { return m_bytes.size() - m_offset; }
        bool ok() const { return m_ok; }
        unsigned operands() const { return m_operands; }
        uint32_t crc() const { return m_crc; }

    private:
        const std::vector<uint8_t> &m_bytes;
        size_t m_offset;
        unsigned m_operands;
        uint32_t m_crc;
        bool m_ok;
    };

    // ---- zone/packets/trade/*.h -----------------------------------------------------------------------------------------------------------------------------------
    inline std::vector<uint8_t> beginTradeMessage(uint64_t playerId)               // BeginTradeMessage.h:11
    {
        Packet p; p.insertShort(0x02); p.insertInt(0x325932D8); p.insertLong(playerId); return p.b;
    }
    inline std::vector<uint8_t> addItemMessage(uint64_t itemId)                    // AddItemMessage.h:11
    {
        Packet p; p.insertShort(1); p.insertInt(0x1E8D1356); p.insertLong(itemId); return p.b;
    }
    inline std::vector<uint8_t> giveMoneyMessage(uint32_t money)                   // GiveMoneyMessage.h:11
    {
        Packet p; p.insertShort(2); p.insertInt(0xD1527EE8); p.insertInt(money); return p.b;
    }
    inline std::vector<uint8_t> acceptTransactionMessage()                         // AcceptTransactionMessage.h:11
    {
        Packet p; p.insertShort(1); p.insertInt(0xB131CA17); return p.b;
    }
    inline std::vector<uint8_t> unAcceptTransactionMessage()                       // UnAcceptTransactionMessage.h:11
    {
        Packet p; p.insertShort(1); p.insertInt(0xE81E4382); return p.b;
    }
    inline std::vector<uint8_t> tradeCompleteMessage()                             // TradeCompleteMessage.h:11
    {
        Packet p; p.insertShort(0x01); p.insertInt(0xC542038B); return p.b;
    }
    inline std::vector<uint8_t> abortTradeMessage()                                // AbortTradeMessage.h:11
    {
        Packet p; p.insertShort(1); p.insertInt(0x9CA80F98); return p.b;
    }

    // ---- zone/packets/auction/*.h ---------------------------------------------------------------------------------------------------------------------------------
    // IsVendorOwnerResponseMessage.h: rights 0 own vendor / 1 someone else's / 2 the galaxy's bazaar, errorCode 0 ok, 1 auctioneer issue
    inline std::vector<uint8_t> isVendorOwnerResponse(uint64_t vendorId, int rights, int errorCode, const std::string &uid)
    {
        Packet p; p.insertShort(3); p.insertInt(0xCE04173E);
        p.insertInt(static_cast<uint32_t>(rights));
        p.insertInt(static_cast<uint32_t>(errorCode));
        p.insertLong(vendorId);
        p.insertAscii(uid);
        p.insertShort(0x64);
        return p.b;
    }
    // BidAuctionResponseMessage.h:30 / ItemSoldMessage.h (= CreateAuctionResponseMessage, 0x0E61CC92) / RetrieveAuctionItemResponseMessage.h / AcceptAuctionResponseMessage.h
    inline std::vector<uint8_t> bidAuctionResponse(uint64_t id, int status)
    {
        Packet p; p.insertShort(0x03); p.insertInt(0x8FCBEF4A); p.insertLong(id); p.insertInt(static_cast<uint32_t>(status)); return p.b;
    }
    inline std::vector<uint8_t> itemSoldMessage(uint64_t id, int status)
    {
        Packet p; p.insertShort(3); p.insertInt(0x0E61CC92); p.insertLong(id); p.insertInt(static_cast<uint32_t>(status)); return p.b;
    }
    inline std::vector<uint8_t> retrieveAuctionItemResponse(uint64_t id, int status)
    {
        Packet p; p.insertShort(0x03); p.insertInt(0x9499EF8C); p.insertLong(id); p.insertInt(static_cast<uint32_t>(status)); return p.b;
    }
    inline std::vector<uint8_t> cancelLiveAuctionResponse(uint64_t id, int status)   // CancelLiveAuctionResponseMessage.h:20
    {
        Packet p; p.insertShort(0x04); p.insertInt(0x7DA2246C); p.insertLong(id); p.insertInt(static_cast<uint32_t>(status)); p.insertByte(0); return p.b;
    }
    inline std::vector<uint8_t> acceptAuctionResponse(uint64_t id, uint32_t error)
    {
        Packet p; p.insertShort(0x03); p.insertInt(0xC58A446E); p.insertLong(id); p.insertInt(error); return p.b;
    }
    // AttributeListMessage.h:46 (the constructor "For bazaar/vendor items", sent by AuctionManagerImplementation::getItemAttributes 1921): the description, the attribute
    // pairs, then the template file and the customization string
    struct Attribute { std::string name; std::u16string value; };
    inline std::vector<uint8_t> getAuctionDetailsResponse(uint64_t auctionId, const std::u16string &description, const std::vector<Attribute> &attributes,
                                                         const std::string &templateFile, const std::string &customization)
    {
        Packet p; p.insertShort(2); p.insertInt(0xFE0E644B); p.insertLong(auctionId); p.insertUnicode(description);
        p.insertInt(static_cast<uint32_t>(attributes.size()));
        for (size_t i = 0; i < attributes.size(); ++i)
        {
            p.insertAscii(attributes[i].name);
            p.insertUnicode(attributes[i].value);
        }
        p.insertAscii(templateFile);
        p.insertAscii(customization);
        return p.b;
    }
    // CommoditiesItemTypeListResponse.h:14
    inline std::vector<uint8_t> commoditiesItemTypeListResponse()
    {
        Packet p; p.insertShort(0x02); p.insertInt(0xD4E937FC); p.insertAscii("Core3.0"); p.insertInt(0); return p.b;
    }


    // ---- zone/objects/player/sui: SuiBoxImplementation::generateHeader / generateBody / generateFooter + SuiCreatePageMessage -------------------------------------------------
    // SuiBankTransferBoxImplementation::generateMessage (SuiBankTransferBoxImplementation.cpp:11): the page "Script.transfer" the bank terminal's use opens, handler
    // "handleDepositWithdraw", two subscribed properties (the two text inputs), the footer of type 1.  addSetting turns an empty value into one space.
    struct SuiOption { std::string variable, setting, value; };
    inline std::vector<uint8_t> suiCreatePageMessage(uint32_t pageId, const std::string &scriptClass, const std::string &handler,
                                                     const std::vector<std::pair<std::string, std::string> > &headers, const std::vector<SuiOption> &options,
                                                     uint64_t usingObjectId, int footerType)
    {
        Packet p;
        p.insertShort(0x02);
        p.insertInt(0xD44B7259);                                   // SuiCreatePageMessage.h:21
        p.insertInt(pageId);
        p.insertAscii(scriptClass);
        const size_t optionCountOffset = p.b.size();
        p.insertInt(0);                                            // option count, patched below
        unsigned optionCount = 2;                                  // "Header and footer"
        for (int i = 0; i < 2; ++i)                                // SuiBoxImplementation::generateHeader: the header is repeated twice
        {
            p.insertByte(5);
            p.insertInt(0);
            p.insertInt(static_cast<uint32_t>(3 + 2 * headers.size()));
            p.insertShort(0);
            p.insertShort(1);
            p.insertByte(static_cast<unsigned>(9 + i));
            p.insertAscii(handler);
            for (size_t k = 0; k < headers.size(); ++k)
            {
                p.insertAscii(headers[k].first);
                p.insertAscii(headers[k].second);
            }
        }
        for (size_t k = 0; k < options.size(); ++k)                // generateBody -> insertOption (type 3)
        {
            p.insertByte(3);
            ++optionCount;
            p.insertInt(1);
            std::u16string value;
            for (size_t c = 0; c < options[k].value.size(); ++c)
                value.push_back(static_cast<char16_t>(static_cast<unsigned char>(options[k].value[c])));
            p.insertUnicode(value);
            p.insertInt(2);
            p.insertAscii(options[k].variable);
            p.insertAscii(options[k].setting);
        }
        // generateFooter -> insertFooter(usingObjectID, distance, type)
        p.insertLong(usingObjectId);
        if (footerType == 0)
        {
            p.insertFloat(0.0f);
            p.insertLong(0);
        }
        else
        {
            p.insertInt(0x7F7FFFFF);
            p.insertInt(0x7F7FFFFF);
            p.insertInt(0x7F7FFFFF);
            p.insertInt(0);
        }
        for (int k = 0; k < 4; ++k)                                // insertInt(optionOffset, optionCount)
            p.b[optionCountOffset + k] = static_cast<uint8_t>((optionCount >> (8 * k)) & 0xff);
        return p.b;
    }

    inline std::vector<uint8_t> suiBankTransferBox(uint32_t pageId, int cash, int bank, uint64_t bankTerminalId)
    {
        std::vector<std::pair<std::string, std::string> > headers;
        headers.push_back(std::make_pair(std::string("transaction.txtInputFrom"), std::string("Text")));
        headers.push_back(std::make_pair(std::string("transaction.txtInputTo"), std::string("Text")));
        std::vector<SuiOption> o;
        const SuiOption o1 = { "bg.caption.lblTitle", "Text", "@base_player:bank_title" };          o.push_back(o1);
        const SuiOption o2 = { "Prompt.lblPrompt", "Text", "@base_player:bank_prompt" };             o.push_back(o2);
        const SuiOption o3 = { "transaction.lblFrom", "Text", "Cash" };                              o.push_back(o3);
        const SuiOption o4 = { "transaction.lblTo", "Text", "Bank" };                                o.push_back(o4);
        const SuiOption o5 = { "transaction.lblStartingFrom", "Text", std::to_string(cash) };        o.push_back(o5);
        const SuiOption o6 = { "transaction.lblStartingTo", "Text", std::to_string(bank) };          o.push_back(o6);
        const SuiOption o7 = { "transaction.txtInputFrom", "Text", std::to_string(cash) };           o.push_back(o7);
        const SuiOption o8 = { "transaction.txtInputTo", "Text", std::to_string(bank) };             o.push_back(o8);
        const SuiOption o9 = { "transaction", "ConversionRatioFrom", "1" };                          o.push_back(o9);
        const SuiOption o10 = { "transaction", "ConversionRatioTo", "1" };                           o.push_back(o10);
        return suiCreatePageMessage(pageId, "Script.transfer", "handleDepositWithdraw", headers, o, bankTerminalId, 1);
    }

    // AuctionQueryHeadersResponseMessage.h: one listed item as AuctionManagerImplementation::fillAuctionQueryHeadersResponseMessage 1580 hands it over
    struct ListedItem
    {
        uint64_t itemId, ownerId, buyerId;
        std::u16string name;
        std::string vendorUid, ownerName, bidderName;
        int price, expireSeconds, proxy, itemType, options, accessFee;
        bool isAuction;
        bool forSale;      // AuctionItem::FORSALE (no bidder yet)
    };
    inline std::vector<uint8_t> auctionQueryHeadersResponse(int counter, int screen, const std::vector<ListedItem> &items, int offset, bool continues)
    {
        Packet p;
        p.insertShort(0x08);
        p.insertInt(0xFA500E52);
        p.insertInt(static_cast<uint32_t>(counter));
        p.insertInt(static_cast<uint32_t>(screen));
        // addItemToList: the sorted, duplicate free location list (SortedVector<String> with setNoDuplicateInsertPlan): vendor uid, owner name, bidder name or ""
        std::vector<std::string> locations;
        struct Local { static void put(std::vector<std::string> &v, const std::string &s)
        {
            size_t i = 0;
            while (i < v.size() && v[i] < s) ++i;
            if (i < v.size() && v[i] == s) return;
            v.insert(v.begin() + i, s);
        } };
        for (size_t i = 0; i < items.size(); ++i)
        {
            Local::put(locations, items[i].vendorUid);
            Local::put(locations, items[i].ownerName);
            if (items[i].isAuction && items[i].forSale)
                Local::put(locations, "");
            else
                Local::put(locations, items[i].bidderName);
        }
        // dumpLocationList
        p.insertInt(static_cast<uint32_t>(locations.size()));
        for (size_t i = 0; i < locations.size(); ++i)
            p.insertAscii(locations[i]);
        // dumpItemNameList
        p.insertInt(static_cast<uint32_t>(items.size()));
        for (size_t i = 0; i < items.size(); ++i)
            p.insertUnicode(items[i].name);
        // dumpItemInfoList
        struct Find { static unsigned index(const std::vector<std::string> &v, const std::string &s)
        {
            for (size_t i = 0; i < v.size(); ++i)
                if (v[i] == s) return static_cast<unsigned>(i);
            return 0;
        } };
        p.insertInt(static_cast<uint32_t>(items.size()));
        for (size_t i = 0; i < items.size(); ++i)
        {
            const ListedItem &it = items[i];
            p.insertLong(it.itemId);                                  // item id
            p.insertByte(static_cast<unsigned>(i));                   // List item String number
            p.insertInt(static_cast<uint32_t>(it.price));             // item cost
            p.insertInt(static_cast<uint32_t>(it.expireSeconds));
            p.insertByte(it.isAuction ? 0 : 1);
            p.insertShort(Find::index(locations, it.vendorUid));
            p.insertLong(it.ownerId);                                 // seller ID
            p.insertShort(Find::index(locations, it.ownerName));
            if (it.isAuction && it.forSale)
            {
                p.insertLong(0);
                p.insertShort(Find::index(locations, ""));
            }
            else
            {
                p.insertLong(it.buyerId);                             // buyer ID
                p.insertShort(Find::index(locations, it.bidderName));
            }
            p.insertInt(static_cast<uint32_t>(it.proxy));
            p.insertInt(static_cast<uint32_t>(it.price));             // my bid defaults to the price
            p.insertInt(static_cast<uint32_t>(it.itemType));
            p.insertInt(static_cast<uint32_t>(it.options));           // getAuctionOptions() | 0x800 for the owner's items on sale
            p.insertInt(static_cast<uint32_t>(it.accessFee));
        }
        p.insertShort(static_cast<unsigned>(offset));                 // Item list start offset
        p.insertByte(continues ? 1 : 0);                              // more to come?
        return p.b;
    }
}

#endif
