// ClientSecureTradeManager.h -- the client side of the player-to-player secure trade (request, item/money offers, accept, verify).
//
// Seams (the Host): the original reaches Game::getPlayer()->getController()->appendMessage (CM_secureTrade 0x115, flags 0x23),
// GameNetwork::send, NetworkIdManager::getObjectById with the ClientObject virtuals asCreatureObject (slot 0x5C) /
// asShipObject (slot 0x74) / getLocalizedName, CuiStringVariablesManager::process and
// CuiSystemMessageManager::sendFakeSystemMessage directly.
#ifndef SWG_CLIENT_GAME_COMMERCE_CLIENTSECURETRADEMANAGER_H
#define SWG_CLIENT_GAME_COMMERCE_CLIENTSECURETRADEMANAGER_H

#include "Object.h"   // Watcher<Object> (CachedNetworkId) needs the complete type
#include "CachedNetworkId.h"
#include "NetworkId.h"
#include "Receiver.h"
#include "StringId.h"
#include "Unicode.h"

#include <utility>
#include <vector>

class GameNetworkMessage;

class ClientSecureTradeManager
{
public:
    struct Messages
    {
        struct AbortTrade { typedef bool Payload; };
        struct BeginTrade { typedef bool Payload; };
        struct AddItem { typedef std::pair<bool, NetworkId> Payload; };      // bool true = self
        struct RemoveItem { typedef std::pair<bool, NetworkId> Payload; };   // bool true = self
        struct GiveMoney { typedef int Payload; };
        struct Accept { typedef bool Payload; };
        struct RequestVerify { typedef bool Payload; };
        struct Complete { typedef bool Payload; };
        struct Requested { typedef NetworkId Payload; };
        struct RequestDenied { typedef NetworkId Payload; };
        struct RequestDeniedBusy { typedef NetworkId Payload; };
        struct RequestDeniedUnreachable { typedef NetworkId Payload; };
    };

    // MessageQueueSecureTrade::TradeMessageId (the values the manager sends: 0 request, 2 accept, 3 deny).
    enum TradeMessageId
    {
        TMI_RequestTrade,
        TMI_TradeRequested,
        TMI_AcceptTrade,
        TMI_DeniedTrade,
        TMI_DeniedPlayerBusy,
        TMI_DeniedPlayerUnreachable,
        TMI_RequestTradeReversed
    };

    // What the manager needs to know about an object id (NetworkIdManager::getObjectById + the ClientObject virtuals).
    struct ObjectInfo
    {
        ObjectInfo() : exists(false), isCreature(false), isShip(false), localizedName() {}
        bool exists;                      // getObjectById returned an object
        bool isCreature;                  // asCreatureObject() != 0   (vtable slot 0x5C)
        bool isShip;                      // asShipObject() != 0       (vtable slot 0x74)
        Unicode::String localizedName;    // ClientObject::getLocalizedName
    };

    class Host
    {
    public:
        virtual ~Host() {}
        virtual ObjectInfo getObjectInfo(const NetworkId &id) = 0;
        // Game::getPlayer()->getController()->appendMessage(0x115, 0.0f, new MessageQueueSecureTrade(id, initiator, recipient), 0x23)
        virtual void appendSecureTradeMessage(TradeMessageId id, const NetworkId &initiator, const NetworkId &recipient) = 0;
        virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) = 0;           // GameNetwork::send
        virtual Unicode::String process(const StringId &id, const Unicode::String &oob, const Unicode::String &actor,
                                        const Unicode::String &target) = 0;                                // CuiStringVariablesManager::process
        virtual void sendSystemMessage(const Unicode::String &text) = 0;                                   // sendFakeSystemMessage(text, false)
    };

    static void setHost(Host *host);
    static Host *getHost();

    static void install();
    static bool isInstalled();
    static void remove();

    // Outbound messages
    static bool initiateTrade(const NetworkId &player, const NetworkId &item, bool findme);
    static void denyTradeRequest();
    static void acceptTradeRequest();
    static void addItem(const NetworkId &item);
    static void giveMoney(int amount);
    static void acceptTrade();
    static void unacceptTrade();
    static void verifyTrade();
    static void denyTrade();
    static void abortTrade();

    // Incoming messages
    static void onTradeRequested(const NetworkId &initiator);
    static void onTradeRequestDenied(const NetworkId &recipient);
    static void onTradeRequestDeniedPlayerBusy(const NetworkId &recipient);
    static void onTradeRequestDeniedPlayerUnreachable(const NetworkId &recipient);

    typedef std::vector<CachedNetworkId> CachedNetworkIdVector;

    static void getItems(CachedNetworkIdVector &selfItems, CachedNetworkIdVector &otherItems);
    static void getMoney(int &self, int &other);
    static void getAccepted(bool &self, bool &other);
    static const CachedNetworkId &getOther();
    static const CachedNetworkId &getRequestInitiator();

    static void onBeginTrade(const NetworkId &other);
    static void onAddItem(const NetworkId &item);
    static void onAddItemFailed(const NetworkId &item);
    static void onRemoveItem(const NetworkId &item);
    static void onGiveMoney(int amount);
    static void onAcceptTrade(bool accept);
    static void onRequestVerification();
    static void onVerifyTrade();
    static void onDenyTrade();
    static void onTradeComplete();
    static void onAbortTrade();
    static void onObjectCreated(const CachedNetworkId &id);

    // The receiver the manager registers with the message dispatcher (ClientSecureTradeManager::TestReceiver).
    // GameNetworkMessage is not a MessageBase in this build, so the dispatcher hands the raw packed message through
    // the GameMessageEnvelope below (the original safe_casts the MessageBase to the GameNetworkMessage and reads its byte stream).
    class TestReceiver : public MessageDispatch::Receiver
    {
    public:
        void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    };

    static TestReceiver *getReceiver();

    // test access to file statics without a public getter; resetAllForTests also clears the flags and ids that reset leaves alone
    struct TestAccess
    {
        static bool tradeInProgress();
        static bool playerIsInitiator();
        static std::vector<NetworkId> waitingForObjects();
        static NetworkId initiateItemId();
        static void resetAllForTests();
    };

private:
    static void invalidateAcceptance();
    static void reset();

    ClientSecureTradeManager();
    ~ClientSecureTradeManager();
};

#endif
