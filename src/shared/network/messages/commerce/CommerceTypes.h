// CommerceTypes.h -- wire value types of the commerce / customer-service / survey / consent messages, with their
// Archive::put / Archive::get (the element functions that AutoArray<T> / AutoVariable<T> call).
//
// The types, with the element size of the original where it is known and the wire fields in order:
//   NetMapLocation                 AutoArray element, 0x20 bytes.  NetworkId, Unicode, f32 x, f32 y, u8 category,
//                                  u8 subCategory, u8 flags.
//   NetAuctionItemDataDetails      AutoVariable value.  NetworkId, Unicode description, u32 count + {std::string, Unicode}*,
//                                  std::string templateName, std::string appearanceString.
//   NetAuctionPalettizedHeader     AutoArray element, 0x48 bytes.
//   NetAuctionItemDataHeader       in-memory (0x70 bytes), never on the wire: AuctionQueryHeadersResponseMessage
//                                  palettizeAuctionData / decodeAuctionData convert it.
//   NetCsTicket                    AutoArray element, 0x40 bytes.
//   NetCsComment                   AutoArray element.
//   NetCsSearchResult              AutoArray element.
//   NetSurveyDataItem              AutoArray element.
//   NetResourceListDataItem        AutoArray element.
//   NetStringId                    std::string table, u32 textIndex, std::string text.
//   NetProseParticipant            NetworkId, StringId, Unicode.
//   NetProsePackage                AutoVariable value.  StringId, 3 x Participant (actor, target, other), i32, i32/f32, u8.
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_COMMERCETYPES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_COMMERCETYPES_H

#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Declares the ReadIterator constructor of a message class (init adds the members, then AutoByteStream::unpack).
#define SWG_COMMERCEMSG_UNPACK_CTOR(Class, Name)                              \
    explicit Class(Archive::ReadIterator &source) : GameNetworkMessage(Name)  \
    {                                                                         \
        init();                                                               \
        unpack(source);                                                       \
    }

// ---- map locations ------------------------------------------------------------------------------------------------
struct NetMapLocation
{
    int64_t locationId = 0;
    std::u16string locationName;
    float x = 0.0f, y = 0.0f;
    uint8_t category = 0;
    uint8_t subCategory = 0;
    uint8_t flags = 0;
    bool operator==(const NetMapLocation &o) const
    {
        return locationId == o.locationId && locationName == o.locationName && x == o.x && y == o.y && category == o.category &&
               subCategory == o.subCategory && flags == o.flags;
    }
};
void put(Archive::ByteStream &target, const NetMapLocation &v);
void get(Archive::ReadIterator &source, NetMapLocation &v);

// ---- auctions -----------------------------------------------------------------------------------------------------
struct NetAuctionItemDataDetails
{
    int64_t itemId = 0;
    std::u16string userDescription;
    std::vector<std::pair<std::string, std::u16string>> propertyList; // (attribute name, value)
    std::string templateName;
    std::string appearanceString;
    bool operator==(const NetAuctionItemDataDetails &o) const
    {
        return itemId == o.itemId && userDescription == o.userDescription && propertyList == o.propertyList &&
               templateName == o.templateName && appearanceString == o.appearanceString;
    }
};
void put(Archive::ByteStream &target, const NetAuctionItemDataDetails &v);
void get(Archive::ReadIterator &source, NetAuctionItemDataDetails &v);

// Wire form of one auction header: strings are replaced by indices into the two palettes of the response message.
// Offsets are those of the original 0x48-byte element.
struct NetAuctionPalettizedHeader
{
    int64_t itemId = 0;                    // +0x00
    uint8_t itemNameKey = 0;               // +0x08 index into the wide-string palette
    int32_t highBid = 0;                   // +0x0C
    int32_t timer = 0;                     // +0x10
    uint8_t byte14 = 0;                    // +0x14 a u8 whose meaning is not known
    uint16_t locationKey = 0;              // +0x16 index into the narrow-string palette
    int64_t ownerId = 0;                   // +0x18
    uint16_t ownerNameKey = 0;             // +0x20
    int64_t highBidderId = 0;              // +0x28
    uint16_t highBidderNameKey = 0;        // +0x30
    int32_t maxProxyBid = 0;               // +0x34
    int32_t myBid = 0;                     // +0x38
    int32_t itemType = 0;                  // +0x3C
    int32_t resourceContainerClassCrc = 0; // +0x40
    int32_t flags = 0;                     // +0x44
    bool operator==(const NetAuctionPalettizedHeader &o) const;
};
void put(Archive::ByteStream &target, const NetAuctionPalettizedHeader &v);
void get(Archive::ReadIterator &source, NetAuctionPalettizedHeader &v);

// In-memory auction header (0x70 bytes in the original): what AuctionQueryHeadersResponseMessage exposes after decode.
struct NetAuctionItemDataHeader
{
    int64_t itemId = 0;                    // +0x00
    std::u16string itemName;               // +0x08
    int32_t minBid = 0;                    // +0x14 (neither palettized nor decoded: stays 0 after decode)
    int32_t highBid = 0;                   // +0x18
    int32_t timer = 0;                     // +0x1C
    uint8_t byte20 = 0;                    // +0x20
    std::string location;                  // +0x24
    int64_t ownerId = 0;                   // +0x30
    std::string ownerName;                 // +0x38
    int64_t highBidderId = 0;              // +0x48
    std::string highBidderName;            // +0x50
    int32_t maxProxyBid = 0;               // +0x5C
    int32_t myBid = 0;                     // +0x60
    int32_t itemType = 0;                  // +0x64
    int32_t resourceContainerClassCrc = 0; // +0x68
    int32_t flags = 0;                     // +0x6C
    bool operator==(const NetAuctionItemDataHeader &o) const;
};

// ---- customer service ---------------------------------------------------------------------------------------------
struct NetCsTicket
{
    uint32_t categoryId = 0;
    uint32_t subCategoryId = 0;
    std::string characterName;
    std::u16string details;
    std::string language;
    uint32_t ticketId = 0;
    int64_t modifiedDate = 0;
    uint8_t read = 0;
    uint8_t closed = 0;
    bool operator==(const NetCsTicket &o) const;
};
void put(Archive::ByteStream &target, const NetCsTicket &v);
void get(Archive::ReadIterator &source, NetCsTicket &v);

struct NetCsComment
{
    uint32_t ticketId = 0;
    uint32_t commentId = 0;
    uint8_t fromCsr = 0;
    std::u16string comment;
    std::string commentorName;
    bool operator==(const NetCsComment &o) const
    {
        return ticketId == o.ticketId && commentId == o.commentId && fromCsr == o.fromCsr && comment == o.comment &&
               commentorName == o.commentorName;
    }
};
void put(Archive::ByteStream &target, const NetCsComment &v);
void get(Archive::ReadIterator &source, NetCsComment &v);

struct NetCsSearchResult
{
    std::u16string title;
    std::string id;
    uint16_t matchPercent = 0;
    bool operator==(const NetCsSearchResult &o) const { return title == o.title && id == o.id && matchPercent == o.matchPercent; }
};
void put(Archive::ByteStream &target, const NetCsSearchResult &v);
void get(Archive::ReadIterator &source, NetCsSearchResult &v);

// ---- survey -------------------------------------------------------------------------------------------------------
struct NetSurveyDataItem
{
    float x = 0, y = 0, z = 0; // location
    float efficiency = 0;
    bool operator==(const NetSurveyDataItem &o) const { return x == o.x && y == o.y && z == o.z && efficiency == o.efficiency; }
};
void put(Archive::ByteStream &target, const NetSurveyDataItem &v);
void get(Archive::ReadIterator &source, NetSurveyDataItem &v);

struct NetResourceListDataItem
{
    std::string resourceName;
    int64_t resourceId = 0;
    std::string parentClassName;
    bool operator==(const NetResourceListDataItem &o) const
    {
        return resourceName == o.resourceName && resourceId == o.resourceId && parentClassName == o.parentClassName;
    }
};
void put(Archive::ByteStream &target, const NetResourceListDataItem &v);
void get(Archive::ReadIterator &source, NetResourceListDataItem &v);

// ---- consent (ProsePackage) ---------------------------------------------------------------------------------------
struct NetStringId
{
    std::string table;
    std::string text;
    uint32_t textIndex = 0;
    bool operator==(const NetStringId &o) const { return table == o.table && text == o.text && textIndex == o.textIndex; }
};
void put(Archive::ByteStream &target, const NetStringId &v);
void get(Archive::ReadIterator &source, NetStringId &v);

struct NetProseParticipant
{
    int64_t id = 0;
    NetStringId stringId;
    std::u16string text;
    bool operator==(const NetProseParticipant &o) const { return id == o.id && stringId == o.stringId && text == o.text; }
};
void put(Archive::ByteStream &target, const NetProseParticipant &v);
void get(Archive::ReadIterator &source, NetProseParticipant &v);

struct NetProsePackage
{
    NetStringId stringId;
    NetProseParticipant actor, target, other;
    int32_t digitInteger = 0;
    uint32_t digitFloatBits = 0;
    uint8_t complexGrammar = 0;
    bool operator==(const NetProsePackage &o) const
    {
        return stringId == o.stringId && actor == o.actor && target == o.target && other == o.other && digitInteger == o.digitInteger &&
               digitFloatBits == o.digitFloatBits && complexGrammar == o.complexGrammar;
    }
};
void put(Archive::ByteStream &target, const NetProsePackage &v);
void get(Archive::ReadIterator &source, NetProsePackage &v);

#endif
