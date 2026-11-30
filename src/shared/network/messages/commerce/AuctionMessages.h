// AuctionMessages.h -- bazaar / vendor (commodities) request and response messages, plus IsVendorOwner(Response).
//
// Wire = u16 memberCount (incl. type), u32 type (Crc of the class name), members in addVariable order.  "mem" = the member
// sequence, "build" = the constructor that takes values (with its parameter order); the offsets are those of the original object.
//
//  Requests (client -> server)
//   GetAuctionDetails  mem: NetworkId item +0x38
//   AuctionQueryHeadersMessage
//        mem: i32 locationSearchType +0x38, i32 requestId +0x40, i32 searchType +0x48, i32 itemType +0x50, i32 itemTemplateId
//        +0x58, Unicode textFilterAll +0x60, Unicode textFilterAny +0x70, i32 priceFilterMin +0x80, i32 priceFilterMax +0x88,
//        bool priceFilterIncludesFee +0x90, NetworkId container +0x98, bool myVendorsOnly +0xA8, u16 queryOffset +0xB0.
//        build parameter order: (locationSearchType, container, requestId, searchType, itemType, itemTemplateId,
//        textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, myVendorsOnly, queryOffset).
//   BidAuctionMessage
//        mem: NetworkId itemId +0x38, i32 bid +0x48, i32 maxProxyBid +0x50.
//   CreateAuctionMessage
//        mem: NetworkId itemId +0x38, NetworkId containerId +0x48, i32 minimumBid +0x58, i32 auctionLength +0x60, Unicode
//        userDescription +0x68, bool premium +0x78.
//   CreateImmediateAuctionMessage
//        mem: as CreateAuction (price instead of minimumBid) + bool vendorTransfer +0x80.
//   CancelLiveAuctionMessage  mem: NetworkId itemId
//   RetrieveAuctionItemMessage  mem: NetworkId itemId, NetworkId containerId
//   IsVendorOwnerMessage  mem: NetworkId containerId
//  Responses (server -> client)
//   RetrieveAuctionItemResponseMessage  mem: NetworkId itemId, i32 result
//   IsVendorOwnerResponseMessage
//        mem: i32 ownerResult +0x38, i32 result +0x40, NetworkId containerId +0x48, std::string marketName +0x58, u16
//        maxPageSize +0x68; build (containerId, marketName, ownerResult, result, maxPageSize).
//   GetAuctionDetailsResponse  mem: ItemDataDetails
//   CreateAuctionResponseMessage  mem: NetworkId itemId, i32 result
//   CancelLiveAuctionResponseMessage  mem: NetworkId itemId, i32 result, bool vendorRefusal
//   BidAuctionResponseMessage  mem: NetworkId itemId, i32 result
//   AuctionQueryHeadersResponseMessage
//        mem: i32 requestId +0x38, i32 typeFlag +0x40, AutoArray<std::string> narrow palette +0x48, AutoArray<Unicode> wide
//        palette +0x58, AutoArray<PalettizedItemDataHeader> +0x68, [in-memory vector<ItemDataHeader> +0x78, not on the wire],
//        u16 queryOffset +0x84, bool hasMorePages +0x8C.  build palettizes with palettizeAuctionData (palette
//        index lookup in the narrow and the wide palette: linear search, append when absent); the unpack ctor
//        runs decodeAuctionData after AutoByteStream::unpack.
//   AcceptAuctionResponseMessage  mem: NetworkId itemId, i32 result
//
// The i32 "result" is the server's AuctionResult code; it is kept as a plain int32 here (there is no enum for it).
#ifndef SWG_NETWORK_MESSAGES_COMMERCE_AUCTIONMESSAGES_H
#define SWG_NETWORK_MESSAGES_COMMERCE_AUCTIONMESSAGES_H

#include "CommerceTypes.h"

// ---- helper macro for the many "NetworkId [+ int]" messages ---------------------------------------------------------
#define SWG_COMMERCEMSG_ID_RESULT(Class)                                                                         \
    class Class : public GameNetworkMessage                                                                      \
    {                                                                                                            \
    public:                                                                                                      \
        Class(int64_t itemId, int32_t result) : GameNetworkMessage(#Class), m_itemId(itemId), m_result(result) \
        {                                                                                                        \
            init();                                                                                              \
        }                                                                                                        \
        SWG_COMMERCEMSG_UNPACK_CTOR(Class, #Class)                                                               \
        int64_t getItemId() const { return m_itemId.get(); }                                                     \
        int32_t getResult() const { return m_result.get(); }                                                     \
                                                                                                                 \
    private:                                                                                                     \
        void init() { addVariable(m_itemId); addVariable(m_result); }                                            \
        Archive::AutoVariable<int64_t> m_itemId;                                                                 \
        Archive::AutoVariable<int32_t> m_result;                                                                 \
    };

class GetAuctionDetails : public GameNetworkMessage
{
public:
    explicit GetAuctionDetails(int64_t item) : GameNetworkMessage("GetAuctionDetails"), m_itemId(item) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetAuctionDetails, "GetAuctionDetails")
    int64_t getItem() const { return m_itemId.get(); }

private:
    void init() { addVariable(m_itemId); }
    Archive::AutoVariable<int64_t> m_itemId;
};

class AuctionQueryHeadersMessage : public GameNetworkMessage
{
public:
    enum AuctionSearchType
    {
        AST_ByCategory, AST_ByLocation, AST_ByAll, AST_ByPlayerSales, AST_ByPlayerBids, AST_ByPlayerStockroom, AST_ByVendorOffers,
        AST_ByVendorSelling, AST_ByVendorStockroom, AST_ByPlayerOffersToVendor
    };
    enum AuctionLocationSearch { ALS_Galaxy, ALS_Planet, ALS_Region, ALS_Market };

    AuctionQueryHeadersMessage(int32_t locationSearchType, int64_t container, int32_t requestId, int32_t searchType, int32_t itemType,
                               int32_t itemTemplateId, const std::u16string &textFilterAll, const std::u16string &textFilterAny,
                               int32_t priceFilterMin, int32_t priceFilterMax, bool priceFilterIncludesFee, bool myVendorsOnly,
                               uint16_t queryOffset)
        : GameNetworkMessage("AuctionQueryHeadersMessage"), m_locationSearchType(locationSearchType), m_requestId(requestId),
          m_searchType(searchType), m_itemType(itemType), m_itemTemplateId(itemTemplateId), m_textFilterAll(textFilterAll),
          m_textFilterAny(textFilterAny), m_priceFilterMin(priceFilterMin), m_priceFilterMax(priceFilterMax),
          m_priceFilterIncludesFee(priceFilterIncludesFee), m_container(container), m_myVendorsOnly(myVendorsOnly),
          m_queryOffset(queryOffset)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(AuctionQueryHeadersMessage, "AuctionQueryHeadersMessage")
    int32_t getLocationSearchType() const { return m_locationSearchType.get(); }
    int32_t getRequestId() const { return m_requestId.get(); }
    int32_t getSearchType() const { return m_searchType.get(); }
    int32_t getItemType() const { return m_itemType.get(); }
    int32_t getItemTemplateId() const { return m_itemTemplateId.get(); }
    const std::u16string &getTextFilterAll() const { return m_textFilterAll.get(); }
    const std::u16string &getTextFilterAny() const { return m_textFilterAny.get(); }
    int32_t getPriceFilterMin() const { return m_priceFilterMin.get(); }
    int32_t getPriceFilterMax() const { return m_priceFilterMax.get(); }
    bool getPriceFilterIncludesFee() const { return m_priceFilterIncludesFee.get(); }
    int64_t getContainer() const { return m_container.get(); }
    bool getMyVendorsOnly() const { return m_myVendorsOnly.get(); }
    uint16_t getQueryOffset() const { return m_queryOffset.get(); }

private:
    void init()
    {
        addVariable(m_locationSearchType);
        addVariable(m_requestId);
        addVariable(m_searchType);
        addVariable(m_itemType);
        addVariable(m_itemTemplateId);
        addVariable(m_textFilterAll);
        addVariable(m_textFilterAny);
        addVariable(m_priceFilterMin);
        addVariable(m_priceFilterMax);
        addVariable(m_priceFilterIncludesFee);
        addVariable(m_container);
        addVariable(m_myVendorsOnly);
        addVariable(m_queryOffset);
    }
    Archive::AutoVariable<int32_t> m_locationSearchType, m_requestId, m_searchType, m_itemType, m_itemTemplateId;
    Archive::AutoVariable<std::u16string> m_textFilterAll, m_textFilterAny;
    Archive::AutoVariable<int32_t> m_priceFilterMin, m_priceFilterMax;
    Archive::AutoVariable<bool> m_priceFilterIncludesFee;
    Archive::AutoVariable<int64_t> m_container;
    Archive::AutoVariable<bool> m_myVendorsOnly;
    Archive::AutoVariable<uint16_t> m_queryOffset;
};

class BidAuctionMessage : public GameNetworkMessage
{
public:
    BidAuctionMessage(int64_t itemId, int32_t bid, int32_t maxProxyBid)
        : GameNetworkMessage("BidAuctionMessage"), m_itemId(itemId), m_bid(bid), m_maxProxyBid(maxProxyBid)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(BidAuctionMessage, "BidAuctionMessage")
    int64_t getItemId() const { return m_itemId.get(); }
    int32_t getBid() const { return m_bid.get(); }
    int32_t getMaxProxyBid() const { return m_maxProxyBid.get(); }

private:
    void init()
    {
        addVariable(m_itemId);
        addVariable(m_bid);
        addVariable(m_maxProxyBid);
    }
    Archive::AutoVariable<int64_t> m_itemId;
    Archive::AutoVariable<int32_t> m_bid, m_maxProxyBid;
};

class CreateAuctionMessage : public GameNetworkMessage
{
public:
    CreateAuctionMessage(int64_t itemId, int64_t containerId, int32_t minimumBid, int32_t auctionLength, const std::u16string &userDescription,
                         bool premium)
        : GameNetworkMessage("CreateAuctionMessage"), m_itemId(itemId), m_containerId(containerId), m_minimumBid(minimumBid),
          m_auctionLength(auctionLength), m_userDescription(userDescription), m_premium(premium)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(CreateAuctionMessage, "CreateAuctionMessage")
    int64_t getItemId() const { return m_itemId.get(); }
    int64_t getContainerId() const { return m_containerId.get(); }
    int32_t getMinimumBid() const { return m_minimumBid.get(); }
    int32_t getAuctionLength() const { return m_auctionLength.get(); }
    const std::u16string &getUserDescription() const { return m_userDescription.get(); }
    bool isPremium() const { return m_premium.get(); }

private:
    void init()
    {
        addVariable(m_itemId);
        addVariable(m_containerId);
        addVariable(m_minimumBid);
        addVariable(m_auctionLength);
        addVariable(m_userDescription);
        addVariable(m_premium);
    }
    Archive::AutoVariable<int64_t> m_itemId, m_containerId;
    Archive::AutoVariable<int32_t> m_minimumBid, m_auctionLength;
    Archive::AutoVariable<std::u16string> m_userDescription;
    Archive::AutoVariable<bool> m_premium;
};

class CreateImmediateAuctionMessage : public GameNetworkMessage
{
public:
    CreateImmediateAuctionMessage(int64_t itemId, int64_t containerId, int32_t price, int32_t auctionLength, const std::u16string &userDescription,
                                  bool premium, bool vendorTransfer)
        : GameNetworkMessage("CreateImmediateAuctionMessage"), m_itemId(itemId), m_containerId(containerId), m_price(price),
          m_auctionLength(auctionLength), m_userDescription(userDescription), m_premium(premium), m_vendorTransfer(vendorTransfer)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(CreateImmediateAuctionMessage, "CreateImmediateAuctionMessage")
    int64_t getItemId() const { return m_itemId.get(); }
    int64_t getContainerId() const { return m_containerId.get(); }
    int32_t getPrice() const { return m_price.get(); }
    int32_t getAuctionLength() const { return m_auctionLength.get(); }
    const std::u16string &getUserDescription() const { return m_userDescription.get(); }
    bool isPremium() const { return m_premium.get(); }
    bool isVendorTransfer() const { return m_vendorTransfer.get(); }

private:
    void init()
    {
        addVariable(m_itemId);
        addVariable(m_containerId);
        addVariable(m_price);
        addVariable(m_auctionLength);
        addVariable(m_userDescription);
        addVariable(m_premium);
        addVariable(m_vendorTransfer);
    }
    Archive::AutoVariable<int64_t> m_itemId, m_containerId;
    Archive::AutoVariable<int32_t> m_price, m_auctionLength;
    Archive::AutoVariable<std::u16string> m_userDescription;
    Archive::AutoVariable<bool> m_premium, m_vendorTransfer;
};

class CancelLiveAuctionMessage : public GameNetworkMessage
{
public:
    explicit CancelLiveAuctionMessage(int64_t itemId) : GameNetworkMessage("CancelLiveAuctionMessage"), m_itemId(itemId) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(CancelLiveAuctionMessage, "CancelLiveAuctionMessage")
    int64_t getItemId() const { return m_itemId.get(); }

private:
    void init() { addVariable(m_itemId); }
    Archive::AutoVariable<int64_t> m_itemId;
};

class RetrieveAuctionItemMessage : public GameNetworkMessage
{
public:
    RetrieveAuctionItemMessage(int64_t itemId, int64_t containerId)
        : GameNetworkMessage("RetrieveAuctionItemMessage"), m_itemId(itemId), m_containerId(containerId)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(RetrieveAuctionItemMessage, "RetrieveAuctionItemMessage")
    int64_t getItemId() const { return m_itemId.get(); }
    int64_t getContainerId() const { return m_containerId.get(); }

private:
    void init()
    {
        addVariable(m_itemId);
        addVariable(m_containerId);
    }
    Archive::AutoVariable<int64_t> m_itemId, m_containerId;
};

class IsVendorOwnerMessage : public GameNetworkMessage
{
public:
    explicit IsVendorOwnerMessage(int64_t containerId) : GameNetworkMessage("IsVendorOwnerMessage"), m_containerId(containerId) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(IsVendorOwnerMessage, "IsVendorOwnerMessage")
    int64_t getContainerId() const { return m_containerId.get(); }

private:
    void init() { addVariable(m_containerId); }
    Archive::AutoVariable<int64_t> m_containerId;
};

// ---- responses ------------------------------------------------------------------------------------------------------
SWG_COMMERCEMSG_ID_RESULT(RetrieveAuctionItemResponseMessage)
SWG_COMMERCEMSG_ID_RESULT(CreateAuctionResponseMessage)
SWG_COMMERCEMSG_ID_RESULT(BidAuctionResponseMessage)
SWG_COMMERCEMSG_ID_RESULT(AcceptAuctionResponseMessage)

class IsVendorOwnerResponseMessage : public GameNetworkMessage
{
public:
    enum VendorOwnerResult { vor_IsOwner, vor_IsNotOwner, vor_HasNoOwner };
    IsVendorOwnerResponseMessage(int64_t containerId, const std::string &marketName, int32_t ownerResult, int32_t result, uint16_t maxPageSize)
        : GameNetworkMessage("IsVendorOwnerResponseMessage"), m_ownerResult(ownerResult), m_result(result), m_containerId(containerId),
          m_marketName(marketName), m_maxPageSize(maxPageSize)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(IsVendorOwnerResponseMessage, "IsVendorOwnerResponseMessage")
    int32_t getOwnerResult() const { return m_ownerResult.get(); }
    int32_t getResult() const { return m_result.get(); }
    int64_t getContainerId() const { return m_containerId.get(); }
    const std::string &getMarketName() const { return m_marketName.get(); }
    uint16_t getMaxPageSize() const { return m_maxPageSize.get(); }

private:
    void init()
    {
        addVariable(m_ownerResult);
        addVariable(m_result);
        addVariable(m_containerId);
        addVariable(m_marketName);
        addVariable(m_maxPageSize);
    }
    Archive::AutoVariable<int32_t> m_ownerResult, m_result;
    Archive::AutoVariable<int64_t> m_containerId;
    Archive::AutoVariable<std::string> m_marketName;
    Archive::AutoVariable<uint16_t> m_maxPageSize;
};

class GetAuctionDetailsResponse : public GameNetworkMessage
{
public:
    explicit GetAuctionDetailsResponse(const NetAuctionItemDataDetails &details) : GameNetworkMessage("GetAuctionDetailsResponse"), m_details(details) { init(); }
    SWG_COMMERCEMSG_UNPACK_CTOR(GetAuctionDetailsResponse, "GetAuctionDetailsResponse")
    const NetAuctionItemDataDetails &getDetails() const { return m_details.get(); }

private:
    void init() { addVariable(m_details); }
    Archive::AutoVariable<NetAuctionItemDataDetails> m_details;
};

class CancelLiveAuctionResponseMessage : public GameNetworkMessage
{
public:
    CancelLiveAuctionResponseMessage(int64_t itemId, int32_t result, bool vendorRefusal = false)
        : GameNetworkMessage("CancelLiveAuctionResponseMessage"), m_itemId(itemId), m_result(result), m_vendorRefusal(vendorRefusal)
    {
        init();
    }
    SWG_COMMERCEMSG_UNPACK_CTOR(CancelLiveAuctionResponseMessage, "CancelLiveAuctionResponseMessage")
    int64_t getItemId() const { return m_itemId.get(); }
    int32_t getResult() const { return m_result.get(); }
    bool isVendorRefusal() const { return m_vendorRefusal.get(); }

private:
    void init()
    {
        addVariable(m_itemId);
        addVariable(m_result);
        addVariable(m_vendorRefusal);
    }
    Archive::AutoVariable<int64_t> m_itemId;
    Archive::AutoVariable<int32_t> m_result;
    Archive::AutoVariable<bool> m_vendorRefusal;
};

// The wire carries the palettized headers; getAuctionData is the decoded in-memory form (decodeAuctionData).
class AuctionQueryHeadersResponseMessage : public GameNetworkMessage
{
public:
    typedef std::vector<NetAuctionItemDataHeader> AuctionHeaderVector;
    AuctionQueryHeadersResponseMessage(int32_t requestId, int32_t typeFlag, const AuctionHeaderVector &auctionData, uint16_t queryOffset, bool hasMorePages);
    explicit AuctionQueryHeadersResponseMessage(Archive::ReadIterator &source);
    int32_t getRequestId() const { return m_requestId.get(); }
    int32_t getTypeFlag() const { return m_typeFlag.get(); }
    const AuctionHeaderVector &getAuctionData() const { return m_auctionData; }
    uint16_t getQueryOffset() const { return m_queryOffset.get(); }
    bool getHasMorePages() const { return m_hasMorePages.get(); }
    const std::vector<std::string> &getStringPalette() const { return m_stringPalette.get(); }
    const std::vector<std::u16string> &getWideStringPalette() const { return m_wideStringPalette.get(); }
    const std::vector<NetAuctionPalettizedHeader> &getPalettizedAuctionData() const { return m_palettizedAuctionData.get(); }

private:
    void init();
    void palettizeAuctionData();
    void decodeAuctionData();

    Archive::AutoVariable<int32_t> m_requestId, m_typeFlag;
    Archive::AutoArray<std::string> m_stringPalette;
    Archive::AutoArray<std::u16string> m_wideStringPalette;
    Archive::AutoArray<NetAuctionPalettizedHeader> m_palettizedAuctionData;
    AuctionHeaderVector m_auctionData; // not a wire member
    Archive::AutoVariable<uint16_t> m_queryOffset;
    Archive::AutoVariable<bool> m_hasMorePages;
};

#endif
