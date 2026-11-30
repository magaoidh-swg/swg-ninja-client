// AuctionManagerClientData.h -- one entry of an AuctionManagerClient list: the auction header the server sent, the details received on request,
// and the id of the market the auction is in.
//
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTDATA_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENTDATA_H

#include "CommerceTypes.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <string>

namespace AuctionHeader
{
    const int32_t FLAG_PREMIUM_AUCTION = 1 << 10;
    const int32_t FLAG_ACTIVE = 1 << 11;
    const int32_t FLAG_VENDOR_TRANSFER = 1 << 12;
    const int32_t FLAG_MAGIC_ITEM = 1 << 13;
    const int32_t FLAG_OFFERED_ITEM = 1 << 14;

    inline int32_t &flags(NetAuctionItemDataHeader &h) { return h.resourceContainerClassCrc; }            // header+0x68
    inline int32_t flags(const NetAuctionItemDataHeader &h) { return h.resourceContainerClassCrc; }
    inline bool isActive(const NetAuctionItemDataHeader &h) { return (flags(h) & FLAG_ACTIVE) != 0; }
    inline NetworkId itemId(const NetAuctionItemDataHeader &h) { return NetworkId(h.itemId); }
    inline NetworkId ownerId(const NetAuctionItemDataHeader &h) { return NetworkId(h.ownerId); }
    inline NetworkId highBidderId(const NetAuctionItemDataHeader &h) { return NetworkId(h.highBidderId); }
}

class AuctionManagerClientData
{
public:
    typedef NetAuctionItemDataHeader Header;
    typedef NetAuctionItemDataDetails Details;

    AuctionManagerClientData();

    bool hasDetails;
    int receiptTime;
    Header header;
    Details details;
    NetworkId locationId;

    static Header constructSimulationHeader();
    void simulateDetails(const NetworkId &id);
    void constructLocalizedName(Unicode::String &str) const;
    void setDetails(const Details &details);
    void setHeader(const Header &header);
};

// identities: Unicode::String is std::u16string since (these were the conversions between the two former representations)
Unicode::String toUnicodeString(const std::u16string &s);
std::u16string toU16String(const Unicode::String &s);

#endif
