// CommerceTypes.cpp -- see CommerceTypes.h.
#include "CommerceTypes.h"

// NetMapLocation: put / get
void put(Archive::ByteStream &target, const NetMapLocation &v)
{
    Archive::put(target, v.locationId);
    Archive::put(target, v.locationName);
    Archive::put(target, v.x);
    Archive::put(target, v.y);
    Archive::put(target, v.category);
    Archive::put(target, v.subCategory);
    Archive::put(target, v.flags);
}
void get(Archive::ReadIterator &source, NetMapLocation &v)
{
    Archive::get(source, v.locationId);
    Archive::get(source, v.locationName);
    Archive::get(source, v.x);
    Archive::get(source, v.y);
    Archive::get(source, v.category);
    Archive::get(source, v.subCategory);
    Archive::get(source, v.flags);
}

// NetAuctionItemDataDetails: put / get -
void put(Archive::ByteStream &target, const NetAuctionItemDataDetails &v)
{
    Archive::put(target, v.itemId);
    Archive::put(target, v.userDescription);
    Archive::put(target, static_cast<uint32_t>(v.propertyList.size()));
    for (const auto &p : v.propertyList)
    {
        Archive::put(target, p.first);
        Archive::put(target, p.second);
    }
    Archive::put(target, v.templateName);
    Archive::put(target, v.appearanceString);
}
void get(Archive::ReadIterator &source, NetAuctionItemDataDetails &v)
{
    Archive::get(source, v.itemId);
    Archive::get(source, v.userDescription);
    // helper: clears the list, reads the count as a SIGNED int and loops `for (i = 0; i < count; ++i)`, so a
    // negative count yields an empty list and the rest of the element is still read.
    v.propertyList.clear();
    int32_t count = 0;
    Archive::get(source, count);
    // every pair needs at least 6 bytes (u16 length + u32 count), so the original would throw while reading anyway
    if (count > 0 && static_cast<uint32_t>(count) > source.getSize())
        throw Archive::ReadException("NetAuctionItemDataDetails - property count exceeds stream");
    if (count > 0)
        v.propertyList.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i)
    {
        std::pair<std::string, std::u16string> p;
        Archive::get(source, p.first);
        Archive::get(source, p.second);
        v.propertyList.push_back(std::move(p));
    }
    Archive::get(source, v.templateName);
    Archive::get(source, v.appearanceString);
}

// NetAuctionPalettizedHeader: put / get
bool NetAuctionPalettizedHeader::operator==(const NetAuctionPalettizedHeader &o) const
{
    return itemId == o.itemId && itemNameKey == o.itemNameKey && highBid == o.highBid && timer == o.timer && byte14 == o.byte14 &&
           locationKey == o.locationKey && ownerId == o.ownerId && ownerNameKey == o.ownerNameKey && highBidderId == o.highBidderId &&
           highBidderNameKey == o.highBidderNameKey && maxProxyBid == o.maxProxyBid && myBid == o.myBid && itemType == o.itemType &&
           resourceContainerClassCrc == o.resourceContainerClassCrc && flags == o.flags;
}
void put(Archive::ByteStream &target, const NetAuctionPalettizedHeader &v)
{
    Archive::put(target, v.itemId);
    Archive::put(target, v.itemNameKey);
    Archive::put(target, v.highBid);
    Archive::put(target, v.timer);
    Archive::put(target, v.byte14);
    Archive::put(target, v.locationKey);
    Archive::put(target, v.ownerId);
    Archive::put(target, v.ownerNameKey);
    Archive::put(target, v.highBidderId);
    Archive::put(target, v.highBidderNameKey);
    Archive::put(target, v.maxProxyBid);
    Archive::put(target, v.myBid);
    Archive::put(target, v.itemType);
    Archive::put(target, v.resourceContainerClassCrc);
    Archive::put(target, v.flags);
}
void get(Archive::ReadIterator &source, NetAuctionPalettizedHeader &v)
{
    Archive::get(source, v.itemId);
    Archive::get(source, v.itemNameKey);
    Archive::get(source, v.highBid);
    Archive::get(source, v.timer);
    Archive::get(source, v.byte14);
    Archive::get(source, v.locationKey);
    Archive::get(source, v.ownerId);
    Archive::get(source, v.ownerNameKey);
    Archive::get(source, v.highBidderId);
    Archive::get(source, v.highBidderNameKey);
    Archive::get(source, v.maxProxyBid);
    Archive::get(source, v.myBid);
    Archive::get(source, v.itemType);
    Archive::get(source, v.resourceContainerClassCrc);
    Archive::get(source, v.flags);
}

bool NetAuctionItemDataHeader::operator==(const NetAuctionItemDataHeader &o) const
{
    return itemId == o.itemId && itemName == o.itemName && minBid == o.minBid && highBid == o.highBid && timer == o.timer && byte20 == o.byte20 &&
           location == o.location && ownerId == o.ownerId && ownerName == o.ownerName && highBidderId == o.highBidderId &&
           highBidderName == o.highBidderName && maxProxyBid == o.maxProxyBid && myBid == o.myBid && itemType == o.itemType &&
           resourceContainerClassCrc == o.resourceContainerClassCrc && flags == o.flags;
}

// NetCsTicket: put / get -
bool NetCsTicket::operator==(const NetCsTicket &o) const
{
    return categoryId == o.categoryId && subCategoryId == o.subCategoryId && characterName == o.characterName && details == o.details &&
           language == o.language && ticketId == o.ticketId && modifiedDate == o.modifiedDate && read == o.read && closed == o.closed;
}
void put(Archive::ByteStream &target, const NetCsTicket &v)
{
    Archive::put(target, v.categoryId);
    Archive::put(target, v.subCategoryId);
    Archive::put(target, v.characterName);
    Archive::put(target, v.details);
    Archive::put(target, v.language);
    Archive::put(target, v.ticketId);
    Archive::put(target, v.modifiedDate);
    Archive::put(target, v.read);
    Archive::put(target, v.closed);
}
void get(Archive::ReadIterator &source, NetCsTicket &v)
{
    Archive::get(source, v.categoryId);
    Archive::get(source, v.subCategoryId);
    Archive::get(source, v.characterName);
    Archive::get(source, v.details);
    Archive::get(source, v.language);
    Archive::get(source, v.ticketId);
    Archive::get(source, v.modifiedDate);
    Archive::get(source, v.read);
    Archive::get(source, v.closed);
}

// NetCsComment: put / get
void put(Archive::ByteStream &target, const NetCsComment &v)
{
    Archive::put(target, v.ticketId);
    Archive::put(target, v.commentId);
    Archive::put(target, v.fromCsr);
    Archive::put(target, v.comment);
    Archive::put(target, v.commentorName);
}
void get(Archive::ReadIterator &source, NetCsComment &v)
{
    Archive::get(source, v.ticketId);
    Archive::get(source, v.commentId);
    Archive::get(source, v.fromCsr);
    Archive::get(source, v.comment);
    Archive::get(source, v.commentorName);
}

// NetCsSearchResult: put / get -
void put(Archive::ByteStream &target, const NetCsSearchResult &v)
{
    Archive::put(target, v.title);
    Archive::put(target, v.id);
    Archive::put(target, v.matchPercent);
}
void get(Archive::ReadIterator &source, NetCsSearchResult &v)
{
    Archive::get(source, v.title);
    Archive::get(source, v.id);
    Archive::get(source, v.matchPercent);
}

// NetSurveyDataItem: put / get (four raw dwords) -
void put(Archive::ByteStream &target, const NetSurveyDataItem &v)
{
    Archive::put(target, v.x);
    Archive::put(target, v.y);
    Archive::put(target, v.z);
    Archive::put(target, v.efficiency);
}
void get(Archive::ReadIterator &source, NetSurveyDataItem &v)
{
    Archive::get(source, v.x);
    Archive::get(source, v.y);
    Archive::get(source, v.z);
    Archive::get(source, v.efficiency);
}

// NetResourceListDataItem: put / get (inside)
void put(Archive::ByteStream &target, const NetResourceListDataItem &v)
{
    Archive::put(target, v.resourceName);
    Archive::put(target, v.resourceId);
    Archive::put(target, v.parentClassName);
}
void get(Archive::ReadIterator &source, NetResourceListDataItem &v)
{
    Archive::get(source, v.resourceName);
    Archive::get(source, v.resourceId);
    Archive::get(source, v.parentClassName);
}

// NetStringId: put / get -
void put(Archive::ByteStream &target, const NetStringId &v)
{
    Archive::put(target, v.table);
    Archive::put(target, v.textIndex);
    Archive::put(target, v.text);
}
void get(Archive::ReadIterator &source, NetStringId &v)
{
    uint32_t index = 0;
    Archive::get(source, v.table);
    Archive::get(source, index); // read and DISCARDED: the original's get ends with setTextIndex(0) -- "getting the
    Archive::get(source, v.text);
    v.textIndex = 0;
}

// NetProseParticipant: put / get -
void put(Archive::ByteStream &target, const NetProseParticipant &v)
{
    Archive::put(target, v.id);
    put(target, v.stringId);
    Archive::put(target, v.text);
}
void get(Archive::ReadIterator &source, NetProseParticipant &v)
{
    Archive::get(source, v.id);
    get(source, v.stringId);
    Archive::get(source, v.text);
}

// NetProsePackage: put / get -
void put(Archive::ByteStream &target, const NetProsePackage &v)
{
    put(target, v.stringId);
    put(target, v.actor);
    put(target, v.target);
    put(target, v.other);
    Archive::put(target, v.digitInteger);
    Archive::put(target, v.digitFloatBits);
    Archive::put(target, v.complexGrammar);
}
void get(Archive::ReadIterator &source, NetProsePackage &v)
{
    get(source, v.stringId);
    get(source, v.actor);
    get(source, v.target);
    get(source, v.other);
    Archive::get(source, v.digitInteger);
    Archive::get(source, v.digitFloatBits);
    Archive::get(source, v.complexGrammar);
}
