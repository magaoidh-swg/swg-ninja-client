#include "AuctionManagerClient.h"

#include "AuctionManager.h"
#include "AuctionManagerClientHistory.h"
#include "AuctionManagerClientListener.h"
#include "AuctionMessages.h"
#include "ClientLoginMessages.h"
#include "CuiStringIdsAuction.h"
#include "Fatal.h"
#include "InstallTimer.h"
#include "Random.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdlib>
#include <cstring>
#include <list>

namespace
{
    typedef AuctionManagerClient::DataVector DataVector;
    typedef AuctionManagerClient::AuctionHeaderVector AuctionHeaderVector;
    typedef AuctionManagerClient::Data Data;

    AuctionManagerClient::Host *s_host = nullptr;

    AuctionManagerClient::Host &host()
    {
        if (!s_host)
            Fatal("AuctionManagerClient: no Host installed (AuctionManagerClient::setHost)");
        return *s_host;
    }

    const Unicode::String &emptyString()
    {
        static const Unicode::String s_empty;
        return s_empty;
    }

    float s_timeSinceDecrementAuctionTimes = 0.0f;

    DataVector s_dataVectors[AuctionManagerClient::T_numTypes];
    int s_currentIndices[AuctionManagerClient::T_numTypes];
    bool s_hasMoreAuctions[AuctionManagerClient::T_numTypes];

    typedef std::map<NetworkId, AuctionManagerClient::Details> DetailsMap;
    DetailsMap s_details;

    typedef std::map<NetworkId, ClientObject *> ObjectMap;
    // DEVIATION: the original holds Watcher<ClientObject> (nulled when the object is deleted anywhere); this map holds the raw pointer
    // the Host returned and nothing nulls it.  The objects are created here for display only (never added to the world) and the original deletes
    // them only in reset() / pruneObjects(), which go through Host::destroyObject; a Host that deletes such an object elsewhere leaves a dangling
    // entry.  Switching to Watcher<Object> needs the complete ClientObject type and a real object behind every Host result.
    ObjectMap s_objects;

    std::string ms_marketRegionName;

    // The pre-CU client's maximum bid (the getter returns the immediate 20000).
    const int s_maxBid = 20000;
    const int s_createCost = 5;

    AuctionManagerClient::ItemTypeList s_itemTypeList;
    std::string s_itemTypeListVersion;

    CachedNetworkId ms_marketObjectId;
    NetworkId ms_auctionToBidOn;
    NetworkId ms_auctionToView;
    NetworkId ms_auctionToSetPriceOn;
    NetworkId ms_itemToSellFromStock;
    bool ms_atCommodityMarket = false;
    bool ms_atVendor = false;
    bool ms_playerOwnsVendor = false;
    bool s_listRequestOutstanding[AuctionManagerClient::T_numTypes];
    bool s_listValid[AuctionManagerClient::T_numTypes];

    // the function-local request sequence numbers (requestAuctions .. requestLocations)
    unsigned char s_sequenceAll = 0, s_sequenceSales = 0, s_sequenceBids = 0, s_sequenceAvailable = 0;
    unsigned char s_sequenceVendorSelling = 0, s_sequenceVendorOffers = 0, s_sequenceVendorStockroom = 0, s_sequenceLocations = 0;

    unsigned char nextSequence(unsigned char &sequence)
    {
        ++sequence;
        if (!sequence)
            ++sequence;
        return sequence;
    }

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListAllChanged::Payload &, AuctionManagerClient::Messages::ListAllChanged> listAllChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListSalesChanged::Payload &, AuctionManagerClient::Messages::ListSalesChanged> listSalesChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListBidsChanged::Payload &, AuctionManagerClient::Messages::ListBidsChanged> listBidsChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListAvailableChanged::Payload &, AuctionManagerClient::Messages::ListAvailableChanged> listAvailableChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListVendorSellingChanged::Payload &, AuctionManagerClient::Messages::ListVendorSellingChanged> listVendorSellingChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListVendorOffersChanged::Payload &, AuctionManagerClient::Messages::ListVendorOffersChanged> listVendorOffersChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListVendorStockroomChanged::Payload &, AuctionManagerClient::Messages::ListVendorStockroomChanged> listVendorStockroomChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ListVendorLocationChanged::Payload &, AuctionManagerClient::Messages::ListVendorLocationChanged> listVendorLocationChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::DetailsReceived::Payload &, AuctionManagerClient::Messages::DetailsReceived> detailsReceived;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::CreateAuctionResponse::Payload &, AuctionManagerClient::Messages::CreateAuctionResponse> createAuctionResponse;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::BidResponse::Payload &, AuctionManagerClient::Messages::BidResponse> bidResponse;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::CancelLiveAuctionResponse::Payload &, AuctionManagerClient::Messages::CancelLiveAuctionResponse> cancelLiveAuctionResponse;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::AuctionToViewChanged::Payload &, AuctionManagerClient::Messages::AuctionToViewChanged> auctionToViewChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::AuctionToBidOnChanged::Payload &, AuctionManagerClient::Messages::AuctionToBidOnChanged> auctionToBidOnChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::TraverseAuctionToView::Payload &, AuctionManagerClient::Messages::TraverseAuctionToView> traverseAuctionToView;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::Retrieved::Payload &, AuctionManagerClient::Messages::Retrieved> retrieved;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::RetrieveRequested::Payload &, AuctionManagerClient::Messages::RetrieveRequested> retrieveRequested;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::WithdrawRequested::Payload &, AuctionManagerClient::Messages::WithdrawRequested> withdrawRequested;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::AcceptBidResponse::Payload &, AuctionManagerClient::Messages::AcceptBidResponse> acceptBid;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::AuctionToSetPriceOnChanged::Payload &, AuctionManagerClient::Messages::AuctionToSetPriceOnChanged> auctionToSetPriceOnChanged;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::VendorOwnerResponse::Payload &, AuctionManagerClient::Messages::VendorOwnerResponse> vendorOwnerResponse;
        MessageDispatch::Transceiver<const AuctionManagerClient::Messages::ItemTypeListChanged::Payload &, AuctionManagerClient::Messages::ItemTypeListChanged> itemTypeListChanged;
    }

    // simulateHeaders (single player only)
    // The loop draws a random number per list entry until it is not divisible by four (the entry is only passed over then; the original's loop does not advance on a "skip" draw), copies the entries of the list that are not instant sales with a 1-in-6
    // chance, then adds random() % 6 made-up headers.  Every draw is the original's, in the original's order.
    void simulateHeaders(int type, AuctionHeaderVector &ahv, bool selfOwner, bool zeroTimer, int startingIndex)
    {
        const DataVector &dv = s_dataVectors[type];

        NetworkId selfId;
        NetworkId playerId;
        if (host().getPlayerId(playerId))
            selfId = playerId;

        for (DataVector::const_iterator it = dv.begin(); it != dv.end();)
        {
            const int r = Random::random();
            if (r % 4 == 0)
                continue;

            if (it->header.byte20 == 0 && Random::random() % 6 == 0)
            {
                AuctionManagerClient::Header header = it->header;
                if (zeroTimer)
                    header.timer = 0;
                if (selfOwner)
                    header.ownerId = selfId.getValue();
                ahv.push_back(header);
            }
            ++it;
        }

        const int numNew = Random::random() % 6;
        for (int i = 0; i < numNew; ++i)
        {
            ahv.push_back(AuctionManagerClientData::constructSimulationHeader());
            if (zeroTimer)
                ahv.back().timer = 0;
            if (selfOwner)
                ahv.back().ownerId = selfId.getValue();
        }

        s_currentIndices[type] = startingIndex;
        s_hasMoreAuctions[type] = (Random::random() % 3) != 0;
    }

    void decrementTimeouts(DataVector &dv, int timeToDecrement)
    {
        for (DataVector::iterator it = dv.begin(); it != dv.end(); ++it)
        {
            if (timeToDecrement < it->header.timer)
                it->header.timer -= timeToDecrement;
            else
                it->header.timer = 0;
        }
    }

    void localizeInto(const StringId &id, Unicode::String &out) { id.localize(out); }

    Unicode::String decode(const std::string &narrow) { return StringId::decodeString(Unicode::narrowToWide(narrow)); }
}

// ---- Host ------------------------------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::setHost(Host *host) { s_host = host; }
AuctionManagerClient::Host *AuctionManagerClient::getHost() { return s_host; }

// ItemTypeNameListLessCompare (the std::set comparator: toLower, <, ==, then the pair compare)
bool AuctionManagerClient::ItemTypeNameListLessCompare::operator()(const std::pair<Unicode::String, std::pair<int, std::string> > &s1,
                                                                    const std::pair<Unicode::String, std::pair<int, std::string> > &s2) const
{
    const Unicode::String lowerCase1 = Unicode::toLower(s1.first);
    const Unicode::String lowerCase2 = Unicode::toLower(s2.first);

    if (lowerCase1 < lowerCase2)
        return true;
    else if (lowerCase1 == lowerCase2)
        return s1.second < s2.second;

    return false;
}

// ---- install / remove / reset ----------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::install()
{
    InstallTimer const installTimer("AuctionManagerClient::install");

    AuctionManagerClientListener::install();
    reset();
}

// the ExitChain callback registered by Game::install: reset, then the Listener's remove
void AuctionManagerClient::remove()
{
    reset();
    AuctionManagerClientListener::remove();
}

void AuctionManagerClient::reset()
{
    for (ObjectMap::iterator it = s_objects.begin(); it != s_objects.end(); ++it)
    {
        if (it->second)
            host().destroyObject(it->second);
    }

    for (int i = 0; i < T_numTypes; ++i)
    {
        s_listRequestOutstanding[i] = false;
        s_listValid[i] = false;
        s_dataVectors[i].clear();
        s_currentIndices[i] = 0;
        s_hasMoreAuctions[i] = false;
    }

    s_details.clear();
    s_objects.clear();

    ms_atCommodityMarket = false;
    ms_atVendor = false;
    ms_playerOwnsVendor = false;

    ms_marketObjectId = NetworkId::cms_invalid;
    ms_auctionToBidOn = NetworkId::cms_invalid;
    ms_auctionToView = NetworkId::cms_invalid;
    ms_auctionToSetPriceOn = NetworkId::cms_invalid;
}

void AuctionManagerClient::resetAllForTests()
{
    for (ObjectMap::iterator it = s_objects.begin(); it != s_objects.end(); ++it)
        if (it->second && s_host)
            s_host->destroyObject(it->second);
    s_objects.clear();
    for (int i = 0; i < T_numTypes; ++i)
    {
        s_listRequestOutstanding[i] = false;
        s_listValid[i] = false;
        s_dataVectors[i].clear();
        s_currentIndices[i] = 0;
        s_hasMoreAuctions[i] = false;
    }
    s_details.clear();
    s_itemTypeList.clear();
    s_itemTypeListVersion.clear();
    ms_marketRegionName.clear();
    s_timeSinceDecrementAuctionTimes = 0.0f;
    ms_atCommodityMarket = false;
    ms_atVendor = false;
    ms_playerOwnsVendor = false;
    ms_marketObjectId = NetworkId::cms_invalid;
    ms_auctionToBidOn = NetworkId::cms_invalid;
    ms_auctionToView = NetworkId::cms_invalid;
    ms_auctionToSetPriceOn = NetworkId::cms_invalid;
    ms_itemToSellFromStock = NetworkId::cms_invalid;
    s_sequenceAll = s_sequenceSales = s_sequenceBids = s_sequenceAvailable = 0;
    s_sequenceVendorSelling = s_sequenceVendorOffers = s_sequenceVendorStockroom = s_sequenceLocations = 0;
}

// ---- list bookkeeping ------------------------------------------------------------------------------------------------------------------------------
AuctionManagerClient::Data *AuctionManagerClient::findAuction(DataVector &dv, const NetworkId &itemId)
{
    for (DataVector::iterator it = dv.begin(); it != dv.end(); ++it)
    {
        if (it->header.itemId == itemId.getValue())
            return &*it;
    }
    return 0;
}

AuctionManagerClient::Data *AuctionManagerClient::findAuction(const NetworkId &itemId)
{
    for (int i = 0; i < T_numTypes; ++i)
    {
        Data *const data = findAuction(s_dataVectors[i], itemId);
        if (data)
            return data;
    }
    return 0;
}

bool AuctionManagerClient::removeAuction(int type, const NetworkId &itemId)
{
    DataVector &dv = s_dataVectors[type];
    for (DataVector::iterator it = dv.begin(); it != dv.end(); ++it)
    {
        if (it->header.itemId == itemId.getValue())
        {
            dv.erase(it);
            fireListChanged(type);
            return true;
        }
    }
    return false;
}

bool AuctionManagerClient::removeAuction(const NetworkId &itemId)
{
    bool retval = false;
    for (int i = 0; i < T_numTypes; ++i)
        retval = removeAuction(i, itemId) || retval;
    return retval;
}

void AuctionManagerClient::addAuction(int type, const Data &data)
{
    Data *const olddata = findAuction(s_dataVectors[type], NetworkId(data.header.itemId));
    if (olddata)
        *olddata = data;
    else
        s_dataVectors[type].push_back(data);

    fireListChanged(type);
}

void AuctionManagerClient::fireListChanged(int type)
{
    switch (type)
    {
    case T_all: Transceivers::listAllChanged.emitMessage(0); break;
    case T_mySales: Transceivers::listSalesChanged.emitMessage(0); break;
    case T_myBids: Transceivers::listBidsChanged.emitMessage(0); break;
    case T_available: Transceivers::listAvailableChanged.emitMessage(0); break;
    case T_vendorSelling: Transceivers::listVendorSellingChanged.emitMessage(0); break;
    case T_vendorOffers: Transceivers::listVendorOffersChanged.emitMessage(0); break;
    case T_vendorStockroom: Transceivers::listVendorStockroomChanged.emitMessage(0); break;
    case T_location: Transceivers::listVendorLocationChanged.emitMessage(0); break;
    }
}

bool AuctionManagerClient::isInStockroom(const NetworkId &itemId) { return findAuction(s_dataVectors[T_vendorStockroom], itemId) != 0; }

bool AuctionManagerClient::isItemRetrievable(const NetworkId &itemId)
{
    NetworkId playerId;
    if (!host().getPlayerId(playerId))
        return false;

    const Data *const data = findAuction(itemId);
    if (data)
    {
        if (data->header.ownerId == playerId.getValue() || data->header.highBidderId == playerId.getValue())
        {
            if (!AuctionHeader::isActive(data->header))
                return true;
        }
    }
    return false;
}

bool AuctionManagerClient::isItemWithdrawable(const NetworkId &itemId)
{
    NetworkId playerId;
    if (!host().getPlayerId(playerId))
        return false;

    const Data *const data = findAuction(itemId);
    if (data)
    {
        if (data->header.ownerId == playerId.getValue() && AuctionHeader::isActive(data->header))
            return true;
    }
    return false;
}

bool AuctionManagerClient::isItemAcceptable(const NetworkId &itemId)
{
    NetworkId playerId;
    if (!host().getPlayerId(playerId))
        return false;

    const Data *const data = findAuction(itemId);
    if (data)
        return data->header.ownerId == playerId.getValue() && data->header.highBidderId != 0 && data->header.highBidderId != playerId.getValue() &&
               AuctionHeader::isActive(data->header);

    return false;
}

void AuctionManagerClient::pruneObjects()
{
    for (ObjectMap::iterator it = s_objects.begin(); it != s_objects.end();)
    {
        const NetworkId &id = it->first;
        if (!findAuction(id))
        {
            if (it->second)
                host().destroyObject(it->second);
            s_objects.erase(it++);
        }
        else
            ++it;
    }
}

ClientObject *AuctionManagerClient::getClientObjectForAuction(const NetworkId &itemId)
{
    const ObjectMap::iterator it = s_objects.find(itemId);
    if (it != s_objects.end())
        return it->second;

    Data *const data = findAuction(itemId);
    if (data && data->hasDetails)
    {
        ClientObject *const obj = host().createObject(data->details.templateName);

        if (!obj)
            Warning("Could not create auction object for [%s]", data->details.templateName.c_str());
        else
        {
            Unicode::String objectName;
            data->constructLocalizedName(objectName);
            host().setObjectName(obj, objectName);

            if (!data->details.appearanceString.empty())
                host().loadCustomization(obj, data->details.appearanceString);

            host().endBaselines(obj);
        }

        s_objects.insert(std::make_pair(itemId, obj));
        return obj;
    }

    return 0;
}

// ---- header lists ----------------------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::receiveHeaders(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_all, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersSales(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_mySales, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersBids(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_myBids, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersAvailable(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_available, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersVendorSelling(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_vendorSelling, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersVendorOffers(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_vendorOffers, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersVendorStockroom(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_vendorStockroom, ahv, queryOffset, hasMorePages); }
void AuctionManagerClient::receiveHeadersLocation(const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages) { handleReceiveHeaders(T_location, ahv, queryOffset, hasMorePages); }

// the list of the answered type is replaced (details already received are re-attached); in every other list the volatile fields of
// entries with the same item id are refreshed
void AuctionManagerClient::handleReceiveHeaders(int type, const AuctionHeaderVector &ahv, int queryOffset, bool hasMorePages)
{
    for (int i = 0; i < T_numTypes; ++i)
    {
        DataVector &dv = s_dataVectors[i];

        if (i == type)
        {
            dv.clear();
            dv.reserve(ahv.size());

            if (!host().getSinglePlayer())
            {
                s_currentIndices[i] = queryOffset;
                s_hasMoreAuctions[i] = hasMorePages;
            }

            for (AuctionHeaderVector::const_iterator it = ahv.begin(); it != ahv.end(); ++it)
            {
                AuctionManagerClientData data;
                data.setHeader(*it);

                const DetailsMap::const_iterator dmi = s_details.find(NetworkId(data.header.itemId));
                if (dmi != s_details.end())
                    data.setDetails(dmi->second);

                dv.push_back(data);
            }
            continue;
        }

        for (AuctionHeaderVector::const_iterator it = ahv.begin(); it != ahv.end(); ++it)
        {
            Data *const data = findAuction(dv, NetworkId(it->itemId));
            if (data)
                data->header = *it;
        }
    }

    pruneObjects();
    s_listRequestOutstanding[type] = false;
    s_listValid[type] = true;
    fireListChanged(type);
}

void AuctionManagerClient::receiveDetails(const Details &details)
{
    Data *theData = 0;

    s_details[NetworkId(details.itemId)] = details;

    for (int i = 0; i < T_numTypes; ++i)
    {
        DataVector &dv = s_dataVectors[i];

        Data *const data = findAuction(dv, NetworkId(details.itemId));
        if (data)
        {
            data->setDetails(details);

            if (host().isProfanityFiltered())
                data->details.userDescription = toU16String(host().filterText(toUnicodeString(data->details.userDescription)));

            theData = data;
        }
    }

    if (theData)
        Transceivers::detailsReceived.emitMessage(*theData);
}

// ---- server answers --------------------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::receiveCreateAuctionResponse(const NetworkId &id, int resultCode)
{
    s_details.erase(id);

    bool wasAuction = false;
    AuctionManagerClientHistory::saleRemove(id, wasAuction);

    Unicode::String str;

    switch (resultCode)
    {
    case ar_OK:
        localizeInto(wasAuction ? CuiStringIdsAuction::create_auction_successful() : CuiStringIdsAuction::create_sale_successful(), str);
        break;
    case ar_INVALID_AUCTIONER:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_invalid_auctioner() : CuiStringIdsAuction::err_create_sale_invalid_auctioner(), str);
        break;
    case ar_INVALID_ITEM_ID:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_invalid_item() : CuiStringIdsAuction::err_create_sale_invalid_item(), str);
        break;
    case ar_INVALID_CONTAINER_ID:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_invalid_container() : CuiStringIdsAuction::err_create_sale_invalid_container(), str);
        break;
    case ar_INVALID_MINIMUM_BID:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_invalid_price() : CuiStringIdsAuction::err_create_sale_invalid_price(), str);
        break;
    case ar_INVALID_AUCTION_LENGTH:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_invalid_length() : CuiStringIdsAuction::err_create_sale_invalid_length(), str);
        break;
    case ar_ITEM_ALREADY_AUCTIONED:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_already_auctioned() : CuiStringIdsAuction::err_create_sale_already_auctioned(), str);
        break;
    case ar_NOT_ITEM_OWNER:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_not_owner() : CuiStringIdsAuction::err_create_sale_not_owner(), str);
        break;
    case ar_IN_TRADE:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_in_trade() : CuiStringIdsAuction::err_create_sale_in_trade(), str);
        break;
    case ar_IN_CRATE:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_in_crate() : CuiStringIdsAuction::err_create_sale_in_crate(), str);
        break;
    case ar_NOT_ALLOWED:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_not_allowed() : CuiStringIdsAuction::err_create_sale_not_allowed(), str);
        break;
    case ar_NOT_EMPTY:
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_not_empty() : CuiStringIdsAuction::err_create_sale_not_empty(), str);
        break;
    case ar_TOO_MANY_VENDORS:
        localizeInto(CuiStringIdsAuction::err_create_sale_too_many_vendors(), str);
        break;
    case ar_TOO_MANY_VENDOR_ITEMS:
        localizeInto(CuiStringIdsAuction::err_create_sale_too_many_vendor_items(), str);
        break;
    case ar_NOT_ENOUGH_MONEY:
        str = host().process(wasAuction ? CuiStringIdsAuction::err_create_auction_not_enough_money_prose() : CuiStringIdsAuction::err_create_sale_not_enough_money_prose(),
                             emptyString(), emptyString(), emptyString(), s_createCost, 0.0f);
        break;
    case ar_TOO_MANY_AUCTIONS:
        localizeInto(CuiStringIdsAuction::err_too_many_auctions(), str);
        break;
    case ar_BID_TOO_HIGH:
        str = host().process(wasAuction ? CuiStringIdsAuction::err_create_auction_bid_too_high() : CuiStringIdsAuction::err_create_sale_bid_too_high(),
                             emptyString(), emptyString(), emptyString(), getMaxBid(), 0.0f);
        break;
    case ar_VENDOR_DEACTIVATED:
        localizeInto(CuiStringIdsAuction::err_vendor_deactivated(), str);
        break;
    default:
        Warning("AuctionManagerClient::receiveCreateAuctionResponse unhandled result %d", resultCode);
        localizeInto(wasAuction ? CuiStringIdsAuction::err_create_auction_unknown() : CuiStringIdsAuction::err_create_sale_unknown(), str);
        break;
    }

    Transceivers::createAuctionResponse.emitMessage(Messages::CreateAuctionResponse::Payload(id, Messages::ResultInfo(resultCode, str)));
}

void AuctionManagerClient::receiveBidResponse(const NetworkId &id, int resultCode)
{
    bool wasBuying = false;
    AuctionManagerClientHistory::bidRemove(id, wasBuying);

    NetworkId playerId = NetworkId::cms_invalid;
    {
        NetworkId pid;
        if (host().getPlayerId(pid))
            playerId = pid;
    }

    Unicode::String str;

    switch (resultCode)
    {
    case ar_OK:
        if (wasBuying)
        {
            bool playerOwns = false;
            const bool isVendor = isAtVendor(playerOwns);

            const Data *const data = findAuction(id);
            if (!isVendor)
            {
                if (!data)
                {
                    localizeInto(CuiStringIdsAuction::buy_successful_local(), str);
                }
                else
                {
                    std::string planet, region, name;
                    NetworkId marketId;
                    separateLocation(data->header.location, planet, region, name, marketId);

                    std::string marketPlanet, marketRegion, marketName;
                    getMarketLocationStrings(marketPlanet, marketRegion, marketName);

                    if (marketPlanet == planet && marketRegion == region)
                        localizeInto(CuiStringIdsAuction::buy_successful_local(), str);
                    else if (marketPlanet == planet)
                        str = host().process(CuiStringIdsAuction::buy_successful_planet_prose(), emptyString(), decode(region), emptyString(), 0, 0.0f);
                    else
                        str = host().process(CuiStringIdsAuction::buy_successful_galaxy_prose(), emptyString(), decode(region), StringId("planet_n", planet).localize(), 0, 0.0f);
                }
            }
            else
            {
                if (playerOwns)
                {
                    if (!data)
                    {
                        localizeInto(CuiStringIdsAuction::buy_vendor_owner_successful_local(), str);
                    }
                    else
                    {
                        std::string planet, region, name;
                        NetworkId marketId;
                        separateLocation(data->header.location, planet, region, name, marketId);

                        std::string marketPlanet, marketRegion, marketName;
                        getMarketLocationStrings(marketPlanet, marketRegion, marketName);

                        if (marketId == getMarketObjectId().getNetworkId())
                            localizeInto(CuiStringIdsAuction::buy_vendor_owner_successful_local(), str);
                        else
                            str = host().process(CuiStringIdsAuction::buy_vendor_owner_successful_remote(), decode(marketName), decode(region),
                                                 StringId("planet_n", planet).localize(), 0, 0.0f);
                    }
                }
                else
                {
                    localizeInto(CuiStringIdsAuction::buy_vendor_buyer_successful(), str);
                }
            }

            {
                Data oldData;
                bool oldDataSet = false;

                for (int i = 0; i < T_numTypes; ++i)
                {
                    Data *const found = findAuction(s_dataVectors[i], id);
                    if (found && !oldDataSet)
                    {
                        oldData = *found;
                        oldData.header.highBidderId = playerId.getValue();
                        oldData.header.timer = 0;
                        AuctionHeader::flags(oldData.header) &= ~AuctionHeader::FLAG_ACTIVE;
                        oldDataSet = true;
                        break;
                    }
                }

                removeAuction(id);

                if (oldDataSet)
                {
                    if (isVendor && playerOwns)
                        addAuction(T_vendorStockroom, oldData);
                    else
                        addAuction(T_available, oldData);
                }
            }
        }
        else
        {
            localizeInto(CuiStringIdsAuction::bid_successful(), str);

            for (int i = 0; i < T_numTypes; ++i)
            {
                Data *const data = findAuction(s_dataVectors[i], id);
                if (data)
                {
                    data->header.highBidderId = playerId.getValue();
                    fireListChanged(i);
                }
            }
        }

        if (getAuctionToView() == id)
            setAuctionToView(NetworkId::cms_invalid);

        if (wasBuying)
            host().handleItemRetrieve(id);

        break;
    case ar_INVALID_AUCTIONER:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_invalid_auctioner() : CuiStringIdsAuction::err_bid_invalid_auctioner(), str);
        break;
    case ar_INVALID_ITEM_ID:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_invalid_item() : CuiStringIdsAuction::err_bid_invalid_item(), str);
        break;
    case ar_INVALID_CONTAINER_ID:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_invalid_container() : CuiStringIdsAuction::err_bid_invalid_container(), str);
        break;
    case ar_NOT_ENOUGH_MONEY:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_not_enough_money() : CuiStringIdsAuction::err_bid_not_enough_money(), str);
        break;
    case ar_INVALID_BID:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_invalid() : CuiStringIdsAuction::err_bid_invalid(), str);
        break;
    case ar_BID_OUTBID:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_invalid() : CuiStringIdsAuction::err_bid_outbid(), str);
        break;
    case ar_BID_REJECTED:
        localizeInto(wasBuying ? CuiStringIdsAuction::err_buy_rejected() : CuiStringIdsAuction::err_bid_rejected(), str);
        break;
    case ar_BID_TOO_HIGH:
        str = host().process(CuiStringIdsAuction::err_bid_bid_too_high(), emptyString(), emptyString(), emptyString(), getMaxBid(), 0.0f);
        break;
    default:
        Warning("AuctionManagerClient::receiveBidResponse unhandled result %d", resultCode);
        break;
    }

    Transceivers::bidResponse.emitMessage(Messages::BidResponse::Payload(id, Messages::ResultInfo(resultCode, str)));
}

void AuctionManagerClient::receiveRetrieveResponse(const NetworkId &id, int resultCode)
{
    Unicode::String str;

    switch (resultCode)
    {
    case ar_OK:
        localizeInto(CuiStringIdsAuction::retrieve_successful(), str);
        removeAuction(id);
        s_details.erase(id);
        break;
    case ar_INVALID_AUCTIONER: localizeInto(CuiStringIdsAuction::err_retrieve_invalid_auctioner(), str); break;
    case ar_INVALID_ITEM_ID: localizeInto(CuiStringIdsAuction::err_retrieve_invalid_item(), str); break;
    case ar_INVALID_CONTAINER_ID: localizeInto(CuiStringIdsAuction::err_retrieve_invalid_container(), str); break;
    case ar_NOT_ITEM_OWNER: localizeInto(CuiStringIdsAuction::err_retrieve_not_owner(), str); break;
    case ar_INVENTORY_FULL: localizeInto(CuiStringIdsAuction::err_inventory_full(), str); break;
    case ar_ITEM_NOLONGER_EXISTS: localizeInto(CuiStringIdsAuction::err_retrieve_item_does_not_exist(), str); break;
    case ar_INVALID_ITEM_REIMBURSAL: localizeInto(CuiStringIdsAuction::err_retrieve_reimbursed(), str); break;
    default:
        Warning("AuctionManagerClient::receiveRetrieveResponse unhandled result %d", resultCode);
        break;
    }

    Transceivers::retrieved.emitMessage(Messages::Retrieved::Payload(id, Messages::ResultInfo(resultCode, str)));
}

void AuctionManagerClient::receiveCancelLiveAuctionResponse(const NetworkId &id, int resultCode)
{
    Unicode::String str;

    switch (resultCode)
    {
    case ar_OK:
        localizeInto(CuiStringIdsAuction::cancel_successful(), str);

        {
            bool playerOwns = false;
            const bool isVendor = isAtVendor(playerOwns);

            Data oldData;
            bool oldDataSet = false;

            for (int i = 0; i < T_numTypes; ++i)
            {
                Data *const data = findAuction(s_dataVectors[i], id);
                if (data && !oldDataSet)
                {
                    oldData = *data;
                    oldData.header.highBidderId = NetworkId::cms_invalid.getValue();
                    oldData.header.timer = 0;
                    AuctionHeader::flags(oldData.header) &= ~AuctionHeader::FLAG_ACTIVE;
                    oldDataSet = true;
                    break;
                }
            }

            removeAuction(id);

            if (oldDataSet)
            {
                if (isVendor && playerOwns)
                    addAuction(T_vendorStockroom, oldData);
                else
                    addAuction(T_available, oldData);
            }
        }
        break;
    case ar_INVALID_AUCTIONER: localizeInto(CuiStringIdsAuction::err_cancel_invalid_auctioner(), str); break;
    case ar_INVALID_ITEM_ID: localizeInto(CuiStringIdsAuction::err_cancel_invalid_item(), str); break;
    case ar_NOT_ITEM_OWNER: localizeInto(CuiStringIdsAuction::err_cancel_not_owner(), str); break;
    case ar_AUCTION_ALREADY_COMPLETED: localizeInto(CuiStringIdsAuction::err_cancel_auction_already_completed(), str); break;
    default:
        Warning("AuctionManagerClient::receiveCancelLiveAuctionResponse unhandled result %d", resultCode);
        break;
    }

    Transceivers::cancelLiveAuctionResponse.emitMessage(Messages::CancelLiveAuctionResponse::Payload(id, Messages::ResultInfo(resultCode, str)));
}

void AuctionManagerClient::receiveAcceptAuctionResponseMessage(const NetworkId &id, int resultCode)
{
    Unicode::String str;

    switch (resultCode)
    {
    case ar_OK:
        localizeInto(CuiStringIdsAuction::accept_bid_successful(), str);
        removeAuction(id);
        s_details.erase(id);
        break;
    case ar_INVALID_AUCTIONER: localizeInto(CuiStringIdsAuction::err_accept_bid_invalid_auctioner(), str); break;
    case ar_INVALID_ITEM_ID: localizeInto(CuiStringIdsAuction::err_accept_bid_invalid_item(), str); break;
    case ar_NOT_ITEM_OWNER: localizeInto(CuiStringIdsAuction::err_accept_bid_not_owner(), str); break;
    case ar_INVALID_BID: localizeInto(CuiStringIdsAuction::err_accept_bid_no_bids(), str); break;
    case ar_AUCTION_ALREADY_COMPLETED: localizeInto(CuiStringIdsAuction::err_accept_bid_auction_already_complete(), str); break;
    default:
        Warning("AuctionManagerClient::receiveAcceptAuctionResponseMessage unhandled result %d", resultCode);
        break;
    }

    Transceivers::acceptBid.emitMessage(Messages::AcceptBidResponse::Payload(id, Messages::ResultInfo(resultCode, str)));
}

void AuctionManagerClient::receiveVendorOwnerResponseMessage(int ownerResult, int resultCode, const NetworkId &containerId, const std::string &marketName)
{
    const Messages::VendorOwnerResponse::CodesName cn(Messages::VendorOwnerResponse::Codes(ownerResult, resultCode), marketName);
    Transceivers::vendorOwnerResponse.emitMessage(Messages::VendorOwnerResponse::Payload(containerId, cn));
}

void AuctionManagerClient::receiveItemTypeList(const std::string &itemTypeListVersion, const ItemTypeListServer &itemTypeList)
{
    if (s_itemTypeListVersion != itemTypeListVersion)
    {
        s_itemTypeListVersion = itemTypeListVersion;

        s_itemTypeList.clear();

        for (ItemTypeListServer::const_iterator iter = itemTypeList.begin(); iter != itemTypeList.end(); ++iter)
        {
            ItemTypeNameList &itemTypeNameList = s_itemTypeList[iter->first];

            for (ItemTypeNameListServer::const_iterator iter2 = iter->second.begin(); iter2 != iter->second.end(); ++iter2)
                itemTypeNameList.insert(std::make_pair(iter2->second.localize(), std::make_pair(iter2->first, iter2->second.getCanonicalRepresentation())));
        }

        Transceivers::itemTypeListChanged.emitMessage(s_itemTypeListVersion);
    }
}

// ---- queries ---------------------------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::getAuctions(AuctionListType alt, DataVector &dv)
{
    int currentIndex = 0;
    bool hasMoreAuctions = false;
    getAuctions(alt, dv, currentIndex, hasMoreAuctions);
}

void AuctionManagerClient::getAuctions(AuctionListType alt, DataVector &dv, int &currentIndex, bool &hasMoreAuctions)
{
    if (alt >= T_all && alt < T_numTypes)
    {
        dv = s_dataVectors[alt];
        currentIndex = s_currentIndices[alt];
        hasMoreAuctions = s_hasMoreAuctions[alt];
    }
}

unsigned char AuctionManagerClient::requestDetails(const NetworkId &itemId)
{
    const GetAuctionDetails msg(itemId.getValue());
    host().sendNetworkMessage(msg, true);

    if (host().getSinglePlayer())
    {
        Data *const data = findAuction(itemId);
        if (data)
        {
            data->simulateDetails(itemId);
            AuctionManagerClient::receiveDetails(data->details);
        }
    }

    return 0;
}

// The five query functions share the message building; each keeps its own request sequence (one per type), search type and
// "my vendors only" flag.
namespace
{
    void sendQuery(int locationSearchType, unsigned char sequence, int searchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                   const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax, bool priceFilterIncludesFee, bool myVendorsOnly, int startingIndex)
    {
        const AuctionQueryHeadersMessage msg(locationSearchType, ms_marketObjectId.getNetworkId().getValue(), sequence, searchType, objectType, objectTemplateId,
                                             toU16String(textFilterAll), toU16String(textFilterAny), priceFilterMin, priceFilterMax, priceFilterIncludesFee,
                                             myVendorsOnly, static_cast<uint16_t>(startingIndex));
        host().sendNetworkMessage(msg, true);
    }
}

unsigned char AuctionManagerClient::requestAuctions(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                                    const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax, bool priceFilterIncludesFee,
                                                    int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_all];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_all, ahv, false, false, startingIndex);
        receiveHeaders(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceAll);
    sendQuery(locationSearchType, sequence, AST_ByAll, objectType, objectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax,
              priceFilterIncludesFee, false, startingIndex);
    s_listRequestOutstanding[T_all] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestSales(int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_mySales];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_mySales, ahv, true, false, startingIndex);
        receiveHeadersSales(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceSales);
    sendQuery(ALS_Galaxy, sequence, AST_ByPlayerSales, 0, 0, emptyString(), emptyString(), 0, 0, false, false, startingIndex);
    s_listRequestOutstanding[T_mySales] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestBids(int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_myBids];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_myBids, ahv, false, false, startingIndex);
        receiveHeadersBids(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceBids);
    sendQuery(ALS_Galaxy, sequence, AST_ByPlayerBids, 0, 0, emptyString(), emptyString(), 0, 0, false, false, startingIndex);
    s_listRequestOutstanding[T_myBids] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestAvailable(int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_available];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_available, ahv, true, true, startingIndex);
        receiveHeadersAvailable(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceAvailable);
    const int loc = isAtCommodityMarket() ? ALS_Galaxy : ALS_Market;
    sendQuery(loc, sequence, AST_ByPlayerStockroom, 0, 0, emptyString(), emptyString(), 0, 0, false, ms_playerOwnsVendor, startingIndex);
    s_listRequestOutstanding[T_available] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestVendorSelling(bool sellerView, int locationSearchType, int objectType, int objectTemplateId,
                                                         const Unicode::String &textFilterAll, const Unicode::String &textFilterAny, int priceFilterMin,
                                                         int priceFilterMax, bool priceFilterIncludesFee, int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_vendorSelling];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_vendorSelling, ahv, sellerView, true, startingIndex);
        receiveHeadersVendorSelling(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceVendorSelling);
    sendQuery(locationSearchType, sequence, AST_ByVendorSelling, objectType, objectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax,
              priceFilterIncludesFee, ms_playerOwnsVendor, startingIndex);
    s_listRequestOutstanding[T_vendorSelling] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestVendorOffers(bool playerOffers, int locationSearchType, int objectType, int objectTemplateId,
                                                        const Unicode::String &textFilterAll, const Unicode::String &textFilterAny, int priceFilterMin,
                                                        int priceFilterMax, bool priceFilterIncludesFee, int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_vendorOffers];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_vendorOffers, ahv, playerOffers, true, startingIndex);
        receiveHeadersVendorOffers(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceVendorOffers);
    sendQuery(locationSearchType, sequence, playerOffers ? AST_ByPlayerOffersToVendor : AST_ByVendorOffers, objectType, objectTemplateId, textFilterAll,
              textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, ms_playerOwnsVendor, startingIndex);
    s_listRequestOutstanding[T_vendorOffers] = true;
    return sequence;
}

unsigned char AuctionManagerClient::requestVendorStockroom(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                                           const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax,
                                                           bool priceFilterIncludesFee, int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_vendorStockroom];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_vendorStockroom, ahv, true, true, startingIndex);
        receiveHeadersVendorStockroom(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceVendorStockroom);
    sendQuery(locationSearchType, sequence, AST_ByVendorStockroom, objectType, objectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax,
              priceFilterIncludesFee, ms_playerOwnsVendor, startingIndex);
    s_listRequestOutstanding[T_vendorStockroom] = true;
    return sequence;
}

// single player: this build simulates (and receives) the T_all list here, like the original
unsigned char AuctionManagerClient::requestLocations(int locationSearchType, int objectType, int objectTemplateId, const Unicode::String &textFilterAll,
                                                     const Unicode::String &textFilterAny, int priceFilterMin, int priceFilterMax, bool priceFilterIncludesFee,
                                                     int startingIndex)
{
    if (startingIndex < 0)
        startingIndex = s_currentIndices[T_location];

    if (host().getSinglePlayer())
    {
        AuctionHeaderVector ahv;
        simulateHeaders(T_all, ahv, false, false, startingIndex);
        receiveHeaders(ahv, startingIndex, false);
        return 0;
    }

    const unsigned char sequence = nextSequence(s_sequenceLocations);
    sendQuery(locationSearchType, sequence, AST_ByVendorSelling, objectType, objectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax,
              priceFilterIncludesFee, false, startingIndex);
    s_listRequestOutstanding[T_location] = true;
    return sequence;
}

void AuctionManagerClient::requestItemTypeList()
{
    const GenericValueTypeMessage<std::string> msg("CommoditiesItemTypeListRequest", s_itemTypeListVersion);
    host().sendNetworkMessage(msg, true);
}

const AuctionManagerClient::ItemTypeNameList &AuctionManagerClient::getItemTypeNameList(int got)
{
    static ItemTypeNameList emptyList;

    const ItemTypeList::const_iterator iter = s_itemTypeList.find(got);
    if (iter != s_itemTypeList.end())
        return iter->second;

    return emptyList;
}

const std::string &AuctionManagerClient::getItemTypeListVersion() { return s_itemTypeListVersion; }

bool AuctionManagerClient::isListRequestOutstanding(AuctionListType alt) { return alt >= T_all && alt < T_numTypes ? s_listRequestOutstanding[alt] : false; }
bool AuctionManagerClient::isListValid(AuctionListType alt) { return alt >= T_all && alt < T_numTypes ? s_listValid[alt] : false; }

bool AuctionManagerClient::getAuctionData(const NetworkId &itemId, Data &_data)
{
    const Data *const data = findAuction(itemId);
    if (data)
    {
        _data = *data;
        return true;
    }
    return false;
}

// ---- outgoing actions ------------------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::makeBid(const NetworkId &itemId, int bid, int proxyBid, bool isBuying)
{
    AuctionManagerClientHistory::bidAdd(itemId, isBuying);

    const BidAuctionMessage msg(itemId.getValue(), bid, proxyBid);
    host().sendNetworkMessage(msg, true);
}

void AuctionManagerClient::sellItem(const NetworkId &container, const NetworkId &item, int bid, bool instantSale, int timeLimitSecs, const Unicode::String &desc,
                                    bool isPremium, bool isVendorStockroomTransfer)
{
    AuctionManagerClientHistory::saleAdd(item, !instantSale);

    if (instantSale)
    {
        const CreateImmediateAuctionMessage msg(item.getValue(), container.getValue(), bid, timeLimitSecs, toU16String(desc), isPremium, isVendorStockroomTransfer);
        host().sendNetworkMessage(msg, true);
    }
    else
    {
        const CreateAuctionMessage msg(item.getValue(), container.getValue(), bid, timeLimitSecs, toU16String(desc), isPremium);
        host().sendNetworkMessage(msg, true);
    }
}

void AuctionManagerClient::withdrawItem(const NetworkId &itemId)
{
    const CancelLiveAuctionMessage msg(itemId.getValue());
    host().sendNetworkMessage(msg, true);

    Transceivers::withdrawRequested.emitMessage(itemId);
}

void AuctionManagerClient::retrieve(const NetworkId &itemId, const NetworkId &marketId)
{
    const RetrieveAuctionItemMessage msg(itemId.getValue(), marketId.getValue());
    host().sendNetworkMessage(msg, true);
    Transceivers::retrieveRequested.emitMessage(itemId);
}

// ---- market / selection state ----------------------------------------------------------------------------------------------------------------------
void AuctionManagerClient::setMarketObjectId(const NetworkId &id) { ms_marketObjectId = id; }

void AuctionManagerClient::setMarketRegionName(const std::string &regionName) { ms_marketRegionName = regionName; }

const CachedNetworkId &AuctionManagerClient::getMarketObjectId() { return ms_marketObjectId; }

bool AuctionManagerClient::getMarketLocationStrings(std::string &planet, std::string &city, std::string &market)
{
    if (host().getSinglePlayer())
    {
        planet = "planetMercury";
        city = "atlantis";
        market = "Jack's Big-Ass Market";
        return true;
    }

    std::string name;
    if (host().getMarketObjectName(ms_marketObjectId.getNetworkId(), name))
    {
        planet = host().getSceneId();
        city = ms_marketRegionName;
        market = name;
        return true;
    }

    return false;
}

void AuctionManagerClient::setAuctionToBidOn(const NetworkId &auctionToBidOn)
{
    ms_auctionToBidOn = auctionToBidOn;
    Transceivers::auctionToBidOnChanged.emitMessage(auctionToBidOn);
}
const NetworkId &AuctionManagerClient::getAuctionToBidOn() { return ms_auctionToBidOn; }

void AuctionManagerClient::setAuctionToSetPriceOn(const NetworkId &auctionToSetPriceOn)
{
    ms_auctionToSetPriceOn = auctionToSetPriceOn;
    Transceivers::auctionToSetPriceOnChanged.emitMessage(auctionToSetPriceOn);
}
const NetworkId &AuctionManagerClient::getAuctionToSetPriceOn() { return ms_auctionToSetPriceOn; }

void AuctionManagerClient::setAuctionToView(const NetworkId &auctionToView)
{
    ms_auctionToView = auctionToView;
    Transceivers::auctionToViewChanged.emitMessage(auctionToView);
}
const NetworkId &AuctionManagerClient::getAuctionToView() { return ms_auctionToView; }

void AuctionManagerClient::traverseAuctionToView(bool forward) { Transceivers::traverseAuctionToView.emitMessage(forward); }

bool AuctionManagerClient::isAtCommodityMarket() { return ms_atCommodityMarket; }

bool AuctionManagerClient::isAtVendor(bool &playerOwns)
{
    playerOwns = ms_playerOwnsVendor;
    return ms_atVendor;
}

void AuctionManagerClient::setIsAtCommodityMarket(bool atMarket)
{
    ms_atCommodityMarket = atMarket;
    if (atMarket)
        setIsAtVendor(false, false);
}

void AuctionManagerClient::setIsAtVendor(bool atVendor, bool playerOwns)
{
    ms_playerOwnsVendor = playerOwns;
    ms_atVendor = atVendor;
    if (atVendor)
        setIsAtCommodityMarket(false);
}

void AuctionManagerClient::setItemToSellFromStock(const NetworkId &itemId) { ms_itemToSellFromStock = itemId; }
const NetworkId &AuctionManagerClient::getItemToSellFromStock() { return ms_itemToSellFromStock; }

// ---- locations -------------------------------------------------------------------------------------------------------------------------------------
bool AuctionManagerClient::separateLocation(const std::string &location, std::string &planet, std::string &region, std::string &name, NetworkId &id)
{
    int x = 0;
    int z = 0;
    return AuctionManager::separateLocation(location, planet, region, name, id, x, z);
}

bool AuctionManagerClient::localizeLocation(const std::string &location, Unicode::String &planet, Unicode::String &region, Unicode::String &objectName)
{
    std::string narrowPlanet;
    std::string narrowRegion;
    std::string narrowName;
    NetworkId id;

    AuctionManagerClient::separateLocation(location, narrowPlanet, narrowRegion, narrowName, id);

    if (!narrowPlanet.empty())
        planet = StringId("planet_n", narrowPlanet).localize();

    if (!narrowRegion.empty())
        region = StringId::decodeString(Unicode::narrowToWide(narrowRegion));

    if (!narrowName.empty())
        objectName = StringId::decodeString(Unicode::narrowToWide(narrowName));

    return true;
}

bool AuctionManagerClient::localizeLocation(const std::string &location, Unicode::String &result, bool compactFormat, bool showObjectName)
{
    Unicode::String planet;
    Unicode::String region;
    Unicode::String objectName;

    if (!localizeLocation(location, planet, region, objectName))
    {
        result = Unicode::narrowToWide(location);
        return false;
    }

    if (compactFormat)
    {
        if (!planet.empty())
            result += planet;

        if (!region.empty())
        {
            if (!result.empty())
            {
                result.push_back(',');
                result.push_back(' ');
            }
            result += region;
        }

        if (showObjectName)
        {
            if (!objectName.empty())
            {
                if (!result.empty())
                {
                    result.push_back(',');
                    result.push_back(' ');
                }
                result += objectName;
            }
        }
    }
    else
    {
        static const Unicode::String contrast = Unicode::narrowToWide("\\#pcontrast1 ");   // "\\#pcontrast1 "
        static const Unicode::String indent = Unicode::narrowToWide(": \\>128");
        static const Unicode::String endl = Unicode::narrowToWide("\\>000\\#.\n");
        result += CuiStringIdsAuction::loc_planet().localize() + indent + contrast + planet + endl;
        result += CuiStringIdsAuction::loc_region().localize() + indent + contrast + region + endl;

        if (showObjectName)
            result += CuiStringIdsAuction::loc_market_name().localize() + indent + contrast + objectName + endl;
    }

    return true;
}

std::string AuctionManagerClient::getLocationString(const std::string &str)
{
    const size_t poundPos = str.rfind('#');
    if (poundPos != std::string::npos)
        return str.substr(0, poundPos);
    return str;
}

void AuctionManagerClient::getCoordinatesVector(const std::string &str, float &x, float &y, float &z)
{
    char tmp[512];
    std::strcpy(tmp, str.c_str());
    char *poundLoc = std::strstr(tmp, "#");
    if (poundLoc != NULL)
    {
        char *commaLoc = std::strstr(poundLoc, ",");
        if (commaLoc != NULL)
        {
            const int xi = std::atoi(poundLoc + 1);
            const int zi = std::atoi(commaLoc + 1);
            x = static_cast<float>(xi);
            y = 0.0f;
            z = static_cast<float>(zi);
            return;
        }
    }
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
}

// ---- per-frame -------------------------------------------------------------------------------------------------------------------------------------
// x87: fld / fadd / fst [timer] / fcomp 1.0 compares the sum still in the register.  The retail process runs with the 24 bit precision
// control (Direct3D), where that register value is the single precision sum, so float arithmetic reproduces it.  At PC_53 (the differential test's
// default) the comparison sees the unrounded sum: a sum just below 1 that rounds up to 1.0f does not decrement there (not reproduced here).
void AuctionManagerClient::update(float elapsedTime)
{
    s_timeSinceDecrementAuctionTimes += elapsedTime;

    if (s_timeSinceDecrementAuctionTimes >= 1.0f)
    {
        const int decrement = static_cast<int>(s_timeSinceDecrementAuctionTimes);

        decrementTimeouts(s_dataVectors[T_myBids], decrement);
        decrementTimeouts(s_dataVectors[T_mySales], decrement);
        decrementTimeouts(s_dataVectors[T_all], decrement);

        s_timeSinceDecrementAuctionTimes -= static_cast<float>(decrement);
    }
}

int AuctionManagerClient::getMaxBid() { return s_maxBid; }

const std::map<NetworkId, AuctionManagerClient::Details> &AuctionManagerClient::TestAccess::details() { return s_details; }
const std::string &AuctionManagerClient::TestAccess::marketRegionName() { return ms_marketRegionName; }
float AuctionManagerClient::TestAccess::timeSinceDecrement() { return s_timeSinceDecrementAuctionTimes; }
ClientObject *AuctionManagerClient::TestAccess::cachedObject(const NetworkId &id, bool &present)
{
    const ObjectMap::const_iterator it = s_objects.find(id);
    present = it != s_objects.end();
    return present ? it->second : 0;
}
size_t AuctionManagerClient::TestAccess::objectCount() { return s_objects.size(); }
std::vector<int64_t> AuctionManagerClient::TestAccess::objectIds()
{
    std::vector<int64_t> ids;
    for (ObjectMap::const_iterator it = s_objects.begin(); it != s_objects.end(); ++it)
        ids.push_back(it->first.getValue());
    return ids;
}
