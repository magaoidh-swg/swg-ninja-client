// CuiAuctionManager.cpp -- see CuiAuctionManager.h.
#include "CuiAuctionManager.h"

#include "AuctionMessages.h"
#include "ClientObject.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsAuction.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Fatal.h"
#include "IntangibleObject.h"
#include "NetworkIdManager.h"
#include "Transceiver.h"
#include "UIString.h"

#include <cstdio>
#include <set>

namespace
{
    // ---- the file statics of the original (CuiAuctionManager.cpp) ----------------------------------------------------------------------------------------------
    CuiMessageBox *s_acceptBidBox = nullptr;
    CuiMessageBox *s_rejectBox = nullptr;
    CuiMessageBox *s_confirmWithdrawBox = nullptr;    // never created in this build: handleWithdraw does not ask
    CuiMessageBox *s_confirmRejectBox = nullptr;
    CuiMessageBox *s_confirmAcceptBidBox = nullptr;   // never created in this build: handleAcceptBid is disabled
    CuiMessageBox *s_sellBox = nullptr;
    CuiMessageBox *s_waitingVendorIdBox = nullptr;
    CuiMessageBox *s_waitingAuctionIdBox = nullptr;

    NetworkId s_waitingVendorId;
    NetworkId s_waitingAuctionId;
    NetworkId s_waitingSellId;
    NetworkId s_waitingRejectId;
    NetworkId s_waitingAcceptId;
    NetworkId s_confirmingAcceptBid;
    NetworkId s_confirmingReject;
    NetworkId s_confirmingWithdraw;

    std::string s_auctionMediatorName;
    std::string s_vendorMediatorName;

    std::set<NetworkId> s_waitingRetrieveIds;
    std::set<NetworkId> s_waitingWithdrawIds;

    NetworkId s_lastContainerItemId;

    int s_vendorTimeout = 604800;
    int s_singlePlayerOwner = 0;                      // the function-local "static int owner" of handleStartVendor
    bool s_debugVendorTimeout = false;                // DebugFlags "ClientUserInterface" / "vendorTimeout"

    const int c_gotDataManufacturingSchematic = 0x802;   // the comparison constant

    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiAuctionManager::Messages::Retrieved::Payload &, CuiAuctionManager::Messages::Retrieved> retrieved;
        MessageDispatch::Transceiver<const CuiAuctionManager::Messages::Withdrawn::Payload &, CuiAuctionManager::Messages::Withdrawn> withdrawn;
    }

    AuctionManagerClient::Host *host()
    {
        return AuctionManagerClient::getHost();
    }

    bool getSinglePlayer()
    {
        AuctionManagerClient::Host *const h = host();
        if (!h)
        {
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                std::fprintf(stderr, "UNIMPLEMENTED: CuiAuctionManager: no AuctionManagerClient::Host installed (Game::getSinglePlayer / GameNetwork::send)\n");
            }
            return false;
        }
        return h->getSinglePlayer();
    }

    void sendIsVendorOwner(const NetworkId &id)
    {
        AuctionManagerClient::Host *const h = host();
        if (!h)
            return;
        const IsVendorOwnerMessage msg(id.getValue());
        h->sendNetworkMessage(msg, true);                   // GameNetwork::send
    }

    // closeMessageBox of a box that may be absent
    void closeBox(CuiMessageBox *box)
    {
        if (box)
            box->closeMessageBox();
    }

    // the Closed receiver of a message box (MyCallback::onMessageBoxClosed, the 0x44 byte receiver)
    class MyCallback : public MessageDispatch::Callback
    {
    public:
        MyCallback()
        {
            connect(*this, &MyCallback::onItemRetrieved, static_cast<AuctionManagerClient::Messages::Retrieved *>(nullptr));
            connect(*this, &MyCallback::onAcceptBid, static_cast<AuctionManagerClient::Messages::AcceptBidResponse *>(nullptr));
            connect(*this, &MyCallback::onWithdraw, static_cast<AuctionManagerClient::Messages::CancelLiveAuctionResponse *>(nullptr));
            connect(*this, &MyCallback::onCreateAuctionResponse, static_cast<AuctionManagerClient::Messages::CreateAuctionResponse *>(nullptr));
            connect(*this, &MyCallback::onVendorOwnerResponse, static_cast<AuctionManagerClient::Messages::VendorOwnerResponse *>(nullptr));
        }

        void onCreateAuctionResponse(const AuctionManagerClient::Messages::CreateAuctionResponse::Payload &payload) { CuiAuctionManager::handleOnSell(payload); }
        void onItemRetrieved(const AuctionManagerClient::Messages::Retrieved::Payload &payload) { CuiAuctionManager::handleOnItemRetrieved(payload); }
        void onAcceptBid(const AuctionManagerClient::Messages::AcceptBidResponse::Payload &payload) { CuiAuctionManager::handleOnAcceptBid(payload); }
        void onWithdraw(const AuctionManagerClient::Messages::CancelLiveAuctionResponse::Payload &payload) { CuiAuctionManager::handleOnWithdraw(payload); }

        // the vendor and the auction start handshake share the response message; the waiting id says which one asked
        void onVendorOwnerResponse(const AuctionManagerClient::Messages::VendorOwnerResponse::Payload &payload)
        {
            if (s_waitingVendorId == payload.first)
                CuiAuctionManager::handleOnStartVendor(payload.first, payload.second.first.first, payload.second.first.second, payload.second.second);
            else if (s_waitingAuctionId == payload.first)
                CuiAuctionManager::handleOnStartAuction(payload.first, payload.second.first.second, payload.second.second);
        }

        // the receiver compares the box against the statics in this order
        void onMessageBoxClosed(const CuiMessageBox &box)
        {
            if (&box == s_acceptBidBox)
            {
                s_waitingAcceptId = NetworkId::cms_invalid;
                s_acceptBidBox = nullptr;
            }
            else if (&box == s_rejectBox)
            {
                s_waitingRejectId = NetworkId::cms_invalid;
                s_rejectBox = nullptr;
            }
            else if (&box == s_sellBox)
            {
                s_waitingSellId = NetworkId::cms_invalid;
                s_sellBox = nullptr;
            }
            else if (&box == s_confirmAcceptBidBox)
            {
                if (box.completedAffirmative())
                    CuiAuctionManager::handleAcceptBid(s_confirmingAcceptBid, true);
                s_confirmingAcceptBid = NetworkId::cms_invalid;
            }
            else if (&box == s_confirmWithdrawBox)
            {
                if (box.completedAffirmative())
                    CuiAuctionManager::handleWithdraw(s_confirmingWithdraw, true);
                s_confirmingWithdraw = NetworkId::cms_invalid;
            }
            else if (&box == s_confirmRejectBox)
            {
                if (box.completedAffirmative())
                    CuiAuctionManager::handleReject(s_confirmingReject, true);
                s_confirmingReject = NetworkId::cms_invalid;
            }
        }
    };

    MyCallback *s_callback = nullptr;

    // the vendor waiting box closed (callback function of CuiMessageBox::createMessageBox)
    void onMessageBoxVendorStartWaiting(const CuiMessageBox &box)
    {
        if (s_waitingVendorIdBox == &box)
        {
            s_waitingVendorIdBox = nullptr;
            if (box.getCompletedButtonType() == CuiMessageBox::GBT_Close)
                s_waitingVendorId = NetworkId::cms_invalid;
        }
    }

    void onMessageBoxAuctionStartWaiting(const CuiMessageBox &box)
    {
        if (s_waitingAuctionIdBox == &box)
        {
            s_waitingAuctionIdBox = nullptr;
            if (box.getCompletedButtonType() == CuiMessageBox::GBT_Close)
                s_waitingAuctionId = NetworkId::cms_invalid;
        }
    }

    // the "close and close next frame" that handleStartVendor / handleStartAuction run on the other window and on the one about to be opened
    void closeMediatorByName(const char *name)
    {
        CuiMediator *const mediator = CuiMediatorFactory::get(name, false);
        if (mediator)
        {
            mediator->close();                                                     // vtable +8
            mediator->closeNextFrame();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiAuctionManager::install()
{
    s_callback = new MyCallback;                                                   // the 0x10 byte callback + five 0x44 byte receivers

    bool debugVendorTimeout = s_debugVendorTimeout;                                // DebugFlags::registerFlag(flag, "ClientUserInterface", "vendorTimeout")
    if (debugVendorTimeout)
        s_vendorTimeout = 30;
}

void CuiAuctionManager::remove()
{
    delete s_callback;
    s_callback = nullptr;
}

bool CuiAuctionManager::isInstalled() { return s_callback != nullptr; }

void CuiAuctionManager::handleItemRetrieve(const NetworkId &itemId)
{
    const AuctionManagerClientData *const data = AuctionManagerClient::findAuction(itemId);
    if (!data)
    {
        Warning("CuiAuctionManager invalid item to retrieve [%s]", itemId.getValueString().c_str());
        return;
    }

    std::string market_planet;
    std::string market_city;
    std::string market_name;
    AuctionManagerClient::getMarketLocationStrings(market_planet, market_city, market_name);

    std::string item_planet;
    std::string item_region;
    std::string item_marketName;
    NetworkId item_marketId;

    if (!AuctionManagerClient::separateLocation(data->header.location, item_planet, item_region, item_marketName, item_marketId))
    {
        Warning("CuiAuctionManager bad");
        return;
    }

    if (market_planet != item_planet || market_city != item_region)
    {
        Unicode::String localizedLocation;
        AuctionManagerClient::localizeLocation(data->header.location, localizedLocation, true, false);
        Unicode::String result;
        CuiStringVariablesManager::process(CuiStringIdsAuction::err_retrieve_not_at_location_prose(), Unicode::String(), Unicode::String(), localizedLocation, result);
        CuiMessageBox::createInfoBox(result);
        return;
    }

    s_waitingRetrieveIds.insert(itemId);
    AuctionManagerClient::retrieve(itemId, item_marketId);
}

void CuiAuctionManager::handleAcceptBid(const NetworkId &, bool)
{
    //-- temp fix for the commodities market accept bid exploit
    CuiMessageBox::createInfoBox(UIUnicode::narrowToWide("Temporarily disabled. Please wait for the auction to expire."));
}

void CuiAuctionManager::handleWithdraw(const NetworkId &itemId, bool)
{
    s_waitingWithdrawIds.insert(itemId);
    AuctionManagerClient::withdrawItem(itemId);
}

void CuiAuctionManager::handleGenericSell(const NetworkId &itemId, int price, int seconds, bool instant, const Unicode::String &desc, const StringId &sid, bool isPremium,
                                          bool isVendorStockroomTransfer)
{
    Object *const object = NetworkIdManager::getObjectById(itemId);
    if (object)
    {
        IntangibleObject *const intangible = dynamic_cast<IntangibleObject *>(object);
        if (intangible && intangible->getGameObjectType() != c_gotDataManufacturingSchematic)              // != 0x802
        {
            CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_sell_cannot_sell_intangible().localize());
            return;
        }
    }

    AuctionManagerClient::sellItem(AuctionManagerClient::getMarketObjectId(), itemId, price, instant, seconds, desc, isPremium, isVendorStockroomTransfer);

    closeBox(s_sellBox);

    s_waitingSellId = itemId;

    s_sellBox = CuiMessageBox::createMessageBox(sid.localize(), nullptr, true, false);
    if (s_sellBox)                                                                                          // (the original box factory never fails; this one returns null without a /MsgBox page)
    {
        s_sellBox->setRunner(true, true);
        s_callback->connect(s_sellBox->getTransceiverClosed(), *s_callback, &MyCallback::onMessageBoxClosed);
    }
}

void CuiAuctionManager::handleAuctionSale(const NetworkId &itemId, int price, int seconds, bool instant, const Unicode::String &desc, bool confirmed, bool isPremium)
{
    if (confirmed)
        handleGenericSell(itemId, price, seconds, instant, desc, CuiStringIdsAuction::waiting_sell(), isPremium, false);
}

void CuiAuctionManager::handleVendorSale(const NetworkId &itemId, int price, const Unicode::String &desc, bool confirmed, bool isPremium, bool isVendorStockroomTransfer)
{
    if (confirmed)
        handleGenericSell(itemId, price, s_vendorTimeout, true, desc, CuiStringIdsAuction::waiting_vendor_sell(), isPremium, isVendorStockroomTransfer);
}

void CuiAuctionManager::handleReject(const NetworkId &itemId, bool confirmed)
{
    if (confirmed)
    {
        AuctionManagerClient::withdrawItem(itemId);
        closeBox(s_rejectBox);
        s_waitingRejectId = itemId;
        return;                                                                                             // (the waiting box is commented out in the original source)
    }

    s_confirmingReject = itemId;
    s_confirmingAcceptBid = NetworkId::cms_invalid;
    s_confirmingWithdraw = NetworkId::cms_invalid;

    s_confirmRejectBox = CuiMessageBox::createYesNoBox(CuiStringIdsAuction::confirm_reject().localize(), nullptr, true);
    if (s_confirmRejectBox)
        s_callback->connect(s_confirmRejectBox->getTransceiverClosed(), *s_callback, &MyCallback::onMessageBoxClosed);
}

bool CuiAuctionManager::isWaitingForRetrieve(const NetworkId &id) { return s_waitingRetrieveIds.find(id) != s_waitingRetrieveIds.end(); }

// the set's size field
int CuiAuctionManager::getOutstandingRetrieveRequestCount() { return static_cast<int>(s_waitingRetrieveIds.size()); }

bool CuiAuctionManager::isWaitingForWithdraw(const NetworkId &id) { return s_waitingWithdrawIds.find(id) != s_waitingWithdrawIds.end(); }

// the set's size field
int CuiAuctionManager::getOutstandingWithdrawRequestCount() { return static_cast<int>(s_waitingWithdrawIds.size()); }

void CuiAuctionManager::handleOnItemRetrieved(const Messages::Retrieved::Payload &payload)
{
    if (!isWaitingForRetrieve(payload.first))
        return;

    const int code = payload.second.first;
    if (code == AuctionManagerClient::ar_OK || code == AuctionManagerClient::ar_ITEM_NOLONGER_EXISTS || code == AuctionManagerClient::ar_INVALID_ITEM_REIMBURSAL)
        CuiSystemMessageManager::sendFakeSystemMessage(payload.second.second, false);
    else
        CuiMessageBox::createInfoBox(payload.second.second);

    s_waitingRetrieveIds.erase(payload.first);
    Transceivers::retrieved.emitMessage(payload);
}

void CuiAuctionManager::handleOnAcceptBid(const std::pair<NetworkId, ResultInfo> &payload)
{
    if (s_waitingAcceptId != payload.first)
        return;

    closeBox(s_acceptBidBox);

    if (payload.second.first == AuctionManagerClient::ar_OK)
        CuiSystemMessageManager::sendFakeSystemMessage(payload.second.second, false);
    else
        CuiMessageBox::createInfoBox(payload.second.second);
}

void CuiAuctionManager::handleOnWithdraw(const Messages::Withdrawn::Payload &payload)
{
    if (!isWaitingForWithdraw(payload.first))
        return;

    if (payload.second.first == AuctionManagerClient::ar_OK)
        CuiSystemMessageManager::sendFakeSystemMessage(payload.second.second, false);
    else
        CuiMessageBox::createInfoBox(payload.second.second);

    s_waitingWithdrawIds.erase(payload.first);
    Transceivers::withdrawn.emitMessage(payload);
}

void CuiAuctionManager::handleOnReject(const std::pair<NetworkId, ResultInfo> &payload)
{
    if (s_waitingRejectId != payload.first)
        return;

    closeBox(s_rejectBox);

    if (payload.second.first == AuctionManagerClient::ar_OK)
        CuiSystemMessageManager::sendFakeSystemMessage(payload.second.second, false);
    else
        CuiMessageBox::createInfoBox(payload.second.second);
}

void CuiAuctionManager::handleOnSell(const std::pair<NetworkId, ResultInfo> &payload)
{
    if (s_waitingSellId != payload.first)
        return;

    closeBox(s_sellBox);

    if (payload.second.first == AuctionManagerClient::ar_OK)
        CuiSystemMessageManager::sendFakeSystemMessage(payload.second.second, false);
    else
        CuiMessageBox::createInfoBox(payload.second.second);
}

void CuiAuctionManager::handleStartVendor(const NetworkId &vendorId, const std::string &mediatorName)
{
    AuctionManagerClient::reset();
    if (!s_auctionMediatorName.empty())
        closeMediatorByName(s_auctionMediatorName.c_str());
    closeMediatorByName(mediatorName.c_str());

    s_waitingVendorId = vendorId;
    s_vendorMediatorName = mediatorName;

    closeBox(s_waitingVendorIdBox);
    closeBox(s_waitingAuctionIdBox);

    s_waitingVendorIdBox = CuiMessageBox::createMessageBox(CuiStringIdsAuction::waiting_vendor_owner().localize(), &onMessageBoxVendorStartWaiting, true, false);
    if (s_waitingVendorIdBox)
        s_waitingVendorIdBox->setRunner(true, true);

    if (getSinglePlayer())
    {
        handleOnStartVendor(vendorId, s_singlePlayerOwner, AuctionManagerClient::ar_OK, std::string("planet.region.name.id.location"));

        if (++s_singlePlayerOwner > IsVendorOwnerResponseMessage::vor_HasNoOwner)
            s_singlePlayerOwner = 0;
    }
    else
        sendIsVendorOwner(vendorId);
}

void CuiAuctionManager::handleOnStartVendor(const NetworkId &vendorId, int ownerCode, int resultCode, const std::string &marketFullName)
{
    if (s_waitingVendorId != vendorId)
        return;

    closeBox(s_waitingVendorIdBox);
    closeBox(s_waitingAuctionIdBox);

    if (resultCode != AuctionManagerClient::ar_OK)
    {
        CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_vendor_terminal_error().localize());
        return;
    }

    if (ownerCode == IsVendorOwnerResponseMessage::vor_HasNoOwner)
    {
        CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_vendor_terminal_no_owner().localize());
        return;
    }

    std::string planet;
    std::string name;
    std::string regionName;
    NetworkId dummyId;

    if (!AuctionManagerClient::separateLocation(marketFullName, planet, regionName, name, dummyId))
    {
        Warning("CuiAuctionManager handleOnStartVendor bad location.");
        return;
    }

    AuctionManagerClient::setMarketObjectId(vendorId);
    AuctionManagerClient::setMarketRegionName(regionName);
    AuctionManagerClient::setIsAtVendor(true, ownerCode == IsVendorOwnerResponseMessage::vor_IsOwner);

    CuiMediatorFactory::activateInWorkspace(s_vendorMediatorName.c_str(), false, true);
}

void CuiAuctionManager::handleStartAuction(const NetworkId &marketId, const std::string &mediatorName)
{
    AuctionManagerClient::reset();
    if (!s_vendorMediatorName.empty())
        closeMediatorByName(s_vendorMediatorName.c_str());
    closeMediatorByName(mediatorName.c_str());

    s_waitingAuctionId = marketId;
    s_auctionMediatorName = mediatorName;

    closeBox(s_waitingAuctionIdBox);
    closeBox(s_waitingVendorIdBox);

    s_waitingAuctionIdBox = CuiMessageBox::createMessageBox(CuiStringIdsAuction::waiting_auction_info().localize(), &onMessageBoxAuctionStartWaiting, true, false);
    if (s_waitingAuctionIdBox)
        s_waitingAuctionIdBox->setRunner(true, true);

    if (getSinglePlayer())
        handleOnStartAuction(marketId, AuctionManagerClient::ar_OK, std::string("planet.region.name.id.location"));
    else
        sendIsVendorOwner(marketId);
}

void CuiAuctionManager::handleOnStartAuction(const NetworkId &marketId, int resultCode, const std::string &marketFullName)
{
    if (s_waitingAuctionId != marketId)
        return;

    closeBox(s_waitingAuctionIdBox);
    closeBox(s_waitingVendorIdBox);

    if (resultCode != AuctionManagerClient::ar_OK)
    {
        CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_auction_terminal_error().localize());
        return;
    }

    std::string planet;
    std::string name;
    std::string regionName;
    NetworkId dummyId;

    if (!AuctionManagerClient::separateLocation(marketFullName, planet, regionName, name, dummyId))
    {
        Warning("CuiAuctionManager handleOnStartAuction bad location.");
        return;
    }

    AuctionManagerClient::setMarketObjectId(marketId);
    AuctionManagerClient::setMarketRegionName(regionName);
    AuctionManagerClient::setIsAtVendor(false, false);

    CuiMediatorFactory::activateInWorkspace(s_auctionMediatorName.c_str(), false, true);
}

void CuiAuctionManager::setLastContainerItemId(const NetworkId &itemId) { s_lastContainerItemId = itemId; }

const NetworkId &CuiAuctionManager::getLastContainerItemId() { return s_lastContainerItemId; }

// ---- test access -----------------------------------------------------------------------------------------------------------------------------------------
NetworkId CuiAuctionManager::TestAccess::waitingVendorId() { return s_waitingVendorId; }
NetworkId CuiAuctionManager::TestAccess::waitingAuctionId() { return s_waitingAuctionId; }
NetworkId CuiAuctionManager::TestAccess::waitingSellId() { return s_waitingSellId; }
NetworkId CuiAuctionManager::TestAccess::waitingRejectId() { return s_waitingRejectId; }
NetworkId CuiAuctionManager::TestAccess::waitingAcceptId() { return s_waitingAcceptId; }
NetworkId CuiAuctionManager::TestAccess::confirmingRejectId() { return s_confirmingReject; }
const std::string &CuiAuctionManager::TestAccess::vendorMediatorName() { return s_vendorMediatorName; }
const std::string &CuiAuctionManager::TestAccess::auctionMediatorName() { return s_auctionMediatorName; }
int CuiAuctionManager::TestAccess::vendorTimeout() { return s_vendorTimeout; }
int CuiAuctionManager::TestAccess::singlePlayerOwnerCounter() { return s_singlePlayerOwner; }
bool CuiAuctionManager::TestAccess::hasSellBox() { return s_sellBox != nullptr; }
bool CuiAuctionManager::TestAccess::hasWaitingVendorBox() { return s_waitingVendorIdBox != nullptr; }
bool CuiAuctionManager::TestAccess::hasWaitingAuctionBox() { return s_waitingAuctionIdBox != nullptr; }
bool CuiAuctionManager::TestAccess::hasConfirmRejectBox() { return s_confirmRejectBox != nullptr; }
void CuiAuctionManager::TestAccess::deliverVendorOwnerResponse(const AuctionManagerClient::Messages::VendorOwnerResponse::Payload &payload)
{
    if (s_callback)
        s_callback->onVendorOwnerResponse(payload);
}
void CuiAuctionManager::TestAccess::setDebugVendorTimeoutFlag(bool on) { s_debugVendorTimeout = on; }
void CuiAuctionManager::TestAccess::resetForTests()
{
    s_acceptBidBox = s_rejectBox = s_confirmWithdrawBox = s_confirmRejectBox = s_confirmAcceptBidBox = s_sellBox = s_waitingVendorIdBox = s_waitingAuctionIdBox = nullptr;
    s_waitingVendorId = s_waitingAuctionId = s_waitingSellId = s_waitingRejectId = s_waitingAcceptId = NetworkId::cms_invalid;
    s_confirmingAcceptBid = s_confirmingReject = s_confirmingWithdraw = NetworkId::cms_invalid;
    s_auctionMediatorName.clear();
    s_vendorMediatorName.clear();
    s_waitingRetrieveIds.clear();
    s_waitingWithdrawIds.clear();
    s_lastContainerItemId = NetworkId::cms_invalid;
    s_vendorTimeout = 604800;
    s_singlePlayerOwner = 0;
    s_debugVendorTimeout = false;
}
