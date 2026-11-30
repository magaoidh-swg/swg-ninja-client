// AuctionMessages.cpp -- AuctionQueryHeadersResponseMessage (palettized wire form <-> in-memory headers).
// See AuctionMessages.h for the layout.
#include "AuctionMessages.h"

// build ctor
AuctionQueryHeadersResponseMessage::AuctionQueryHeadersResponseMessage(int32_t requestId, int32_t typeFlag, const AuctionHeaderVector &auctionData,
                                                                       uint16_t queryOffset, bool hasMorePages)
    : GameNetworkMessage("AuctionQueryHeadersResponseMessage"), m_requestId(requestId), m_typeFlag(typeFlag), m_auctionData(auctionData),
      m_queryOffset(queryOffset), m_hasMorePages(hasMorePages)
{
    palettizeAuctionData(); // between addVariable(wide palette) and addVariable(palettized): no effect on the order
    init();
}

// unpack ctor: addVariable x7, AutoByteStream::unpack, then decodeAuctionData
AuctionQueryHeadersResponseMessage::AuctionQueryHeadersResponseMessage(Archive::ReadIterator &source)
    : GameNetworkMessage("AuctionQueryHeadersResponseMessage")
{
    init();
    unpack(source);
    decodeAuctionData();
}

void AuctionQueryHeadersResponseMessage::init()
{
    addVariable(m_requestId);
    addVariable(m_typeFlag);
    addVariable(m_stringPalette);
    addVariable(m_wideStringPalette);
    addVariable(m_palettizedAuctionData);
    addVariable(m_queryOffset);
    addVariable(m_hasMorePages);
}

// The index of a string in its palette (narrow or wide): linear search of the palette (length compare, then element-wise
// equality), append when absent.  The index is a 16-bit value (the original masks its loop counter with 0xFFFF).
template <typename S>
static uint16_t paletteIndex(std::vector<S> &palette, const S &str)
{
    for (uint16_t i = 0; i < palette.size(); ++i)
        if (palette[i] == str)
            return i;
    palette.push_back(str);
    return static_cast<uint16_t>(palette.size() - 1);
}

void AuctionQueryHeadersResponseMessage::palettizeAuctionData()
{
    std::vector<std::string> narrow = m_stringPalette.get();
    std::vector<std::u16string> wide = m_wideStringPalette.get();
    std::vector<NetAuctionPalettizedHeader> out(m_auctionData.size());
    for (size_t k = 0; k < m_auctionData.size(); ++k)
    {
        const NetAuctionItemDataHeader &h = m_auctionData[k];
        NetAuctionPalettizedHeader &p = out[k];
        p.itemId = h.itemId;
        p.itemNameKey = static_cast<uint8_t>(paletteIndex(wide, h.itemName)); // the original keeps the low byte of the index
        p.highBid = h.highBid;
        p.timer = h.timer;
        p.byte14 = h.byte20;
        p.locationKey = paletteIndex(narrow, h.location);
        p.ownerId = h.ownerId;
        p.ownerNameKey = paletteIndex(narrow, h.ownerName);
        p.highBidderId = h.highBidderId;
        p.highBidderNameKey = paletteIndex(narrow, h.highBidderName);
        p.maxProxyBid = h.maxProxyBid;
        p.myBid = h.myBid;
        p.itemType = h.itemType;
        p.resourceContainerClassCrc = h.resourceContainerClassCrc;
        p.flags = h.flags;
    }
    m_stringPalette.set(narrow);
    m_wideStringPalette.set(wide);
    m_palettizedAuctionData.set(out);
}

// The original indexes the palettes unchecked (a corrupt message would read out of bounds); this version
// leaves the string empty for an out-of-range key instead of reading past the vector.
void AuctionQueryHeadersResponseMessage::decodeAuctionData()
{
    const std::vector<std::string> &narrow = m_stringPalette.get();
    const std::vector<std::u16string> &wide = m_wideStringPalette.get();
    const std::vector<NetAuctionPalettizedHeader> &pal = m_palettizedAuctionData.get();
    m_auctionData.assign(pal.size(), NetAuctionItemDataHeader());
    for (size_t k = 0; k < pal.size(); ++k)
    {
        const NetAuctionPalettizedHeader &p = pal[k];
        NetAuctionItemDataHeader &h = m_auctionData[k];
        h.itemId = p.itemId;
        if (p.itemNameKey < wide.size())
            h.itemName = wide[p.itemNameKey];
        h.highBid = p.highBid;
        h.timer = p.timer;
        h.byte20 = p.byte14;
        if (p.locationKey < narrow.size())
            h.location = narrow[p.locationKey];
        h.ownerId = p.ownerId;
        if (p.ownerNameKey < narrow.size())
            h.ownerName = narrow[p.ownerNameKey];
        h.highBidderId = p.highBidderId;
        if (p.highBidderNameKey < narrow.size())
            h.highBidderName = narrow[p.highBidderNameKey];
        h.maxProxyBid = p.maxProxyBid;
        h.myBid = p.myBid;
        h.itemType = p.itemType;
        h.resourceContainerClassCrc = p.resourceContainerClassCrc;
        h.flags = p.flags;
    }
}
