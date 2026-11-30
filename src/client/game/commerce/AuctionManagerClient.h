// AuctionManagerClient.h -- the client side of the commodities market (bazaar terminals and vendors): the lists the server sent, the
// request / bid / sell / withdraw / retrieve messages, the result texts of the server answers and the change notifications (transceivers).
//
// The Transceivers (each 0x38 bytes): lists all / sales / bids / available / vendorSelling /
// vendorOffers / vendorStockroom / location; detailsReceived, createAuctionResponse,
// bidResponse, cancelLiveAuctionResponse, auctionToViewChanged, auctionToBidOnChanged, auctionToSetPriceOnChanged,
// traverseAuctionToView, retrieved, retrieveRequested, withdrawRequested, acceptBid,
// vendorOwnerResponse, itemTypeListChanged.
//
// Seams (the Host): the original reaches Game (single player flag, getPlayer, scene id, profanity filter),
// GameNetwork::send, the object system (ObjectTemplate::createObject with the AsynchronousLoader disabled around it,
// ClientObject::setObjectName, TangibleObject customization / CustomizationData::loadLocalDataFromString,
// the endBaselines virtual +0x7C, the object destructor), TextManager::filterText, CuiStringVariablesManager::process
// and CuiAuctionManager::handleItemRetrieve directly.
#ifndef SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENT_H
#define SWG_CLIENT_GAME_COMMERCE_AUCTIONMANAGERCLIENT_H

#include "AuctionManagerClientData.h"
#include "Object.h"   // Watcher<Object> (CachedNetworkId) needs the complete type
#include "CachedNetworkId.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class GameNetworkMessage;

class AuctionManagerClient
{
public:
    typedef AuctionManagerClientData Data;
    typedef std::vector<Data> DataVector;
    typedef NetAuctionItemDataHeader Header;
    typedef NetAuctionItemDataDetails Details;
    typedef std::vector<NetAuctionItemDataHeader> AuctionHeaderVector;

    // same display string: compare on the item's crc / canonical name, so same-named items always appear in the same order
    struct ItemTypeNameListLessCompare
    {
        bool operator()(const std::pair<Unicode::String, std::pair<int, std::string> > &s1, const std::pair<Unicode::String, std::pair<int, std::string> > &s2) const;
    };

    typedef std::set<std::pair<Unicode::String, std::pair<int, std::string> >, ItemTypeNameListLessCompare> ItemTypeNameList;
    typedef std::map<int, ItemTypeNameList> ItemTypeList;

    typedef std::map<int, StringId> ItemTypeNameListServer;
    typedef std::map<int, ItemTypeNameListServer> ItemTypeListServer;

    struct Messages
    {
        typedef std::pair<int, Unicode::String> ResultInfo;

        struct ListAllChanged { typedef unsigned char Payload; };
        struct ListSalesChanged { typedef unsigned char Payload; };
        struct ListBidsChanged { typedef unsigned char Payload; };
        struct ListAvailableChanged { typedef unsigned char Payload; };
        struct ListVendorSellingChanged { typedef unsigned char Payload; };
        struct ListVendorOffersChanged { typedef unsigned char Payload; };
        struct ListVendorStockroomChanged { typedef unsigned char Payload; };
        struct ListVendorLocationChanged { typedef unsigned char Payload; };
        struct DetailsReceived { typedef AuctionManagerClientData Payload; };
        struct CreateAuctionResponse { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct BidResponse { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct CancelLiveAuctionResponse { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct AuctionToViewChanged { typedef NetworkId Payload; };
        struct AuctionToBidOnChanged { typedef NetworkId Payload; };
        struct AuctionToSetPriceOnChanged { typedef NetworkId Payload; };
        struct TraverseAuctionToView { typedef bool Payload; };
        struct Retrieved { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct RetrieveRequested { typedef NetworkId Payload; };
        struct WithdrawRequested { typedef NetworkId Payload; };
        struct AcceptBidResponse { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct VendorOwnerResponse
        {
            typedef std::pair<int, int> Codes;
            typedef std::pair<Codes, std::string> CodesName;
            typedef std::pair<NetworkId, CodesName> Payload;
        };
        struct ItemTypeListChanged { typedef std::string Payload; };
    };

    enum AuctionListType
    {
        T_all,
        T_mySales,
        T_myBids,
        T_available,
        T_vendorSelling,
        T_vendorOffers,
        T_vendorStockroom,
        T_location,
        T_numTypes
    };

    // from the jump tables of the receive*Response functions)
    enum AuctionResult
    {
        ar_OK = 0,
        ar_INVALID_AUCTIONER = 1,
        ar_INVALID_ITEM_ID = 2,
        ar_INVALID_CONTAINER_ID = 3,
        ar_INVALID_MINIMUM_BID = 4,
        ar_INVALID_AUCTION_LENGTH = 5,
        ar_ITEM_ALREADY_AUCTIONED = 6,
        ar_ITEM_NOT_IN_CONTAINER = 7,
        ar_NOT_ITEM_OWNER = 8,
        ar_NOT_ENOUGH_MONEY = 9,
        ar_INVALID_BID = 10,
        ar_BID_REJECTED = 11,
        ar_INVENTORY_FULL = 12,
        ar_TOO_MANY_AUCTIONS = 13,
        ar_BID_TOO_HIGH = 14,
        ar_AUCTION_ALREADY_COMPLETED = 15,
        ar_VENDOR_DEACTIVATED = 16,
        ar_ITEM_NOLONGER_EXISTS = 17,
        ar_INVALID_ITEM_REIMBURSAL = 18,
        ar_IN_TRADE = 19,
        ar_IN_CRATE = 20,
        ar_NOT_ALLOWED = 21,
        ar_NOT_EMPTY = 22,
        ar_BID_OUTBID = 23,
        ar_TOO_MANY_VENDORS = 24,
        ar_TOO_MANY_VENDOR_ITEMS = 25
    };

    // The AuctionQueryHeadersMessage search / location enums (values pushed by the request functions)
    enum SearchType
    {
        AST_ByCategory = 0,
        AST_ByLocation = 1,
        AST_ByAll = 2,
        AST_ByPlayerSales = 3,
        AST_ByPlayerBids = 4,
        AST_ByPlayerStockroom = 5,
        AST_ByVendorOffers = 6,
        AST_ByVendorSelling = 7,
        AST_ByVendorStockroom = 8,
        AST_ByPlayerOffersToVendor = 9
    };
    enum LocationSearch
    {
        ALS_Galaxy = 0,
        ALS_Planet = 1,
        ALS_Region = 2,
        ALS_Market = 3
    };

    // What the manager needs from the rest of the client (see the "Seams" paragraph above).
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool getSinglePlayer() = 0;                                   // Game::getSinglePlayer
        virtual bool getPlayerId(NetworkId &id) = 0;                          // Game::getPlayer != 0, id = its NetworkId
        virtual std::string getSceneId() = 0;                                 // Game::getSceneId
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) = 0;   // GameNetwork::send
        virtual bool isProfanityFiltered() = 0;                               // Game::isProfanityFiltered
        virtual Unicode::String filterText(const Unicode::String &text) = 0; // TextManager::filterText
        // dynamic_cast<ClientObject *>(ms_marketObjectId.getObject): the localized name (wideToNarrow(getLocalizedName)) or false
        virtual bool getMarketObjectName(const NetworkId &marketObjectId, std::string &name) = 0;
        // ObjectTemplate::createObject with the AsynchronousLoader disabled around the call
        virtual ClientObject *createObject(const std::string &templateName) = 0;
        virtual void setObjectName(ClientObject *object, const Unicode::String &name) = 0;                        // ClientObject::setObjectName
        virtual void loadCustomization(ClientObject *object, const std::string &appearanceString) = 0;           // dynamic_cast<TangibleObject *> + fetchCustomizationData + loadLocalDataFromString
        virtual void endBaselines(ClientObject *object) = 0;                                                      // the virtual at +0x7C
        virtual void destroyObject(ClientObject *object) = 0;                                                     // delete obj (the watcher already nulled by the Object destructor)
        // CuiStringVariablesManager::process: (stringId, oob, actor, target, digit_i, digit_f) -> result text
        virtual Unicode::String process(const StringId &id, const Unicode::String &oob, const Unicode::String &actor, const Unicode::String &target,
                                        int digitInteger, float digitFloat) = 0;
        virtual void handleItemRetrieve(const NetworkId &itemId) = 0;         // CuiAuctionManager::handleItemRetrieve
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static void remove();
    static void reset();
    static void pruneObjects();

    static void receiveHeaders(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersSales(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersBids(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersAvailable(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersVendorSelling(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersVendorOffers(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersVendorStockroom(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void receiveHeadersLocation(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);
    static void handleReceiveHeaders(int type, const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages);

    static void receiveCreateAuctionResponse(const NetworkId &id, int resultCode);
    static void receiveBidResponse(const NetworkId &id, int resultCode);
    static void receiveCancelLiveAuctionResponse(const NetworkId &id, int resultCode);
    static void receiveAcceptAuctionResponseMessage(const NetworkId &id, int resultCode);
    static void receiveDetails(const Details &details);
    static void receiveRetrieveResponse(const NetworkId &id, int resultCode);
    static void receiveVendorOwnerResponseMessage(int ownerResult, int resultCode, const NetworkId &containerId, const std::string &marketName);
    static void receiveItemTypeList(const std::string &itemTypeListVersion, const ItemTypeListServer &itemTypeList);

    static void getAuctions(AuctionListType alt, DataVector &dv);
    static void getAuctions(AuctionListType alt, DataVector &dv, int &currentIndex, bool &hasMoreAuctions);

    static unsigned char requestDetails(const NetworkId &itemId);
    static unsigned char requestAuctions(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                         const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax, bool priceFilterIncludesFee,
                                         int startingIndex);
    static unsigned char requestSales(int startingIndex);
    static unsigned char requestBids(int startingIndex);
    static unsigned char requestAvailable(int startingIndex);
    static unsigned char requestVendorSelling(bool sellerView, int locationSearchType, int objectType, int objectTemplateId,
                                              const Unicode::String &textFilterAll, const Unicode::String &textFilterAny, int priceFilterMin,
                                              int priceFilterMax, bool priceFilterIncludesFee, int startingIndex);
    static unsigned char requestVendorOffers(bool playerOffers, int locationSearchType, int objectType, int objectTemplateId,
                                             const Unicode::String &textFilterAll, const Unicode::String &textFilterAny, int priceFilterMin,
                                             int priceFilterMax, bool priceFilterIncludesFee, int startingIndex);
    static unsigned char requestVendorStockroom(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                                const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax,
                                                bool priceFilterIncludesFee, int startingIndex);
    static unsigned char requestLocations(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                          const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax, bool priceFilterIncludesFee,
                                          int startingIndex);

    static void requestItemTypeList();
    static const ItemTypeNameList &getItemTypeNameList(int got);
    static const std::string &getItemTypeListVersion();

    static bool isListRequestOutstanding(AuctionListType alt);                                                       // inline reads
    static bool isListValid(AuctionListType alt);                                                                    // inline reads

    static bool getAuctionData(const NetworkId &itemId, Data &data);

    static void makeBid(const NetworkId &itemId, int bid, int proxyBid, bool isBuying);
    static void sellItem(const NetworkId &container, const NetworkId &item, int bid, bool instantSale, int timeLimitSecs, const Unicode::String &desc,
                         bool isPremium, bool isVendorStockroomTransfer);
    static void withdrawItem(const NetworkId &itemId);
    static void retrieve(const NetworkId &itemId, const NetworkId &marketId);

    static void setMarketObjectId(const NetworkId &id);
    static void setMarketRegionName(const std::string &regionName);
    static const CachedNetworkId &getMarketObjectId();
    static bool getMarketLocationStrings(std::string &planet, std::string &city, std::string &market);

    static void setAuctionToBidOn(const NetworkId &auctionToBidOn);
    static const NetworkId &getAuctionToBidOn();
    static void setAuctionToSetPriceOn(const NetworkId &auctionToSetPriceOn);
    static const NetworkId &getAuctionToSetPriceOn();
    static void setAuctionToView(const NetworkId &auctionToView);
    static const NetworkId &getAuctionToView();

    static ClientObject *getClientObjectForAuction(const NetworkId &auctionId);

    static Data *findAuction(DataVector &dv, const NetworkId &auctionId);
    static Data *findAuction(const NetworkId &auctionId);

    static void traverseAuctionToView(bool forward);

    static bool isAtCommodityMarket();
    static bool isAtVendor(bool &playerOwns);
    static void setIsAtCommodityMarket(bool atMarket);
    static void setIsAtVendor(bool atVendor, bool playerOwns);

    static void setItemToSellFromStock(const NetworkId &itemId);
    static const NetworkId &getItemToSellFromStock();

    static bool isInStockroom(const NetworkId &itemId);
    static bool isItemRetrievable(const NetworkId &itemId);
    static bool isItemWithdrawable(const NetworkId &itemId);
    static bool isItemAcceptable(const NetworkId &itemId);

    static bool localizeLocation(const std::string &location, Unicode::String &result, bool compactFormat, bool showObjectName);
    static bool localizeLocation(const std::string &location, Unicode::String &planet, Unicode::String &region, Unicode::String &objectName);
    static bool separateLocation(const std::string &location, std::string &planet, std::string &region, std::string &name, NetworkId &id);

    static void update(float elapsedTime);

    static int getMaxBid();

    // the two static helpers of the anonymous namespace AuctionManagerClientUtils
    static std::string getLocationString(const std::string &str);
    static void getCoordinatesVector(const std::string &str, float &x, float &y, float &z);

    // test isolation: the original never reinitialises its statics other than through reset(); this also forgets the item type list, the details
    // map, the request sequence numbers and the update timer
    static void resetAllForTests();

    // test access to file statics that have no public getter (the differential test compares them with the original's memory)
    struct TestAccess
    {
        static const std::map<NetworkId, Details> &details();     // s_details
        static const std::string &marketRegionName();             // ms_marketRegionName
        static float timeSinceDecrement();                        // s_timeSinceDecrementAuctionTimes
        static ClientObject *cachedObject(const NetworkId &id, bool &present);   // s_objects
        static size_t objectCount();
    static std::vector<int64_t> objectIds();       // the keys of s_objects, ascending
    };

private:
    static bool removeAuction(int type, const NetworkId &auctionId);
    static bool removeAuction(const NetworkId &auctionId);
    static void addAuction(int type, const Data &data);
    static void fireListChanged(int type);

    AuctionManagerClient();
};

#endif
