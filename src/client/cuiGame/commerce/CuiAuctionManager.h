// CuiAuctionManager.h -- the user interface side of the commodities market (bazaar terminals and vendors): the vendor / auction start handshake (IsVendorOwnerMessage and
// its response), item retrieval, withdrawing, selling and the waiting message boxes, plus the Retrieved / Withdrawn notifications the list windows listen to.
//
#ifndef SWG_CLIENT_CUIGAME_COMMERCE_CUIAUCTIONMANAGER_H
#define SWG_CLIENT_CUIGAME_COMMERCE_CUIAUCTIONMANAGER_H

#include "AuctionManagerClient.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <string>
#include <utility>

class CuiAuctionManager
{
public:
    typedef std::pair<int, Unicode::String> ResultInfo;

    struct Messages
    {
        struct Retrieved { typedef std::pair<NetworkId, ResultInfo> Payload; };
        struct Withdrawn { typedef std::pair<NetworkId, ResultInfo> Payload; };
    };

    static void install();
    static void remove();

    static void handleItemRetrieve(const NetworkId &itemId);
    static void handleAcceptBid(const NetworkId &itemId, bool confirmed);        // the original takes no arguments: the "disabled" box only
    static void handleWithdraw(const NetworkId &itemId, bool confirmed);         // confirmed is not read
    static void handleAuctionSale(const NetworkId &itemId, int price, int seconds, bool instant, const Unicode::String &desc, bool confirmed, bool isPremium);
    static void handleVendorSale(const NetworkId &itemId, int price, const Unicode::String &desc, bool confirmed, bool isPremium, bool isVendorStockroomTransfer);
    static void handleReject(const NetworkId &itemId, bool confirmed);

    static void handleStartVendor(const NetworkId &vendorId, const std::string &mediatorName);
    static void handleStartAuction(const NetworkId &marketId, const std::string &mediatorName);

    static void handleOnItemRetrieved(const Messages::Retrieved::Payload &payload);
    static void handleOnAcceptBid(const std::pair<NetworkId, ResultInfo> &payload);
    static void handleOnWithdraw(const Messages::Withdrawn::Payload &payload);
    static void handleOnReject(const std::pair<NetworkId, ResultInfo> &payload);
    static void handleOnSell(const std::pair<NetworkId, ResultInfo> &payload);

    static void handleOnStartVendor(const NetworkId &vendorId, int ownerCode, int resultCode, const std::string &marketFullName);
    static void handleOnStartAuction(const NetworkId &marketId, int resultCode, const std::string &marketFullName);

    static bool isWaitingForRetrieve(const NetworkId &id);
    static int getOutstandingRetrieveRequestCount();
    static bool isWaitingForWithdraw(const NetworkId &id);
    static int getOutstandingWithdrawRequestCount();

    static void setLastContainerItemId(const NetworkId &itemId);
    static const NetworkId &getLastContainerItemId();

    static bool isInstalled();

    // ---- test access ---------------------------------------------------------------------------------------------------------------------------------------------
    struct TestAccess
    {
        static NetworkId waitingVendorId();
        static NetworkId waitingAuctionId();
        static NetworkId waitingSellId();
        static NetworkId waitingRejectId();
        static NetworkId waitingAcceptId();
        static NetworkId confirmingRejectId();
        static const std::string &vendorMediatorName();
        static const std::string &auctionMediatorName();
        static int vendorTimeout();
        static int singlePlayerOwnerCounter();
        static bool hasSellBox();
        static bool hasWaitingVendorBox();
        static bool hasWaitingAuctionBox();
        static bool hasConfirmRejectBox();
        static void deliverVendorOwnerResponse(const AuctionManagerClient::Messages::VendorOwnerResponse::Payload &payload);   // the callback without the transceiver
        static void setDebugVendorTimeoutFlag(bool on);   // DebugFlags::registerFlag("ClientUserInterface", "vendorTimeout") is read by install: plain static here
        static void resetForTests();
    };

private:
    CuiAuctionManager();
    static void handleGenericSell(const NetworkId &itemId, int price, int seconds, bool instant, const Unicode::String &desc, const StringId &sid, bool isPremium,
                                  bool isVendorStockroomTransfer);
};

#endif
