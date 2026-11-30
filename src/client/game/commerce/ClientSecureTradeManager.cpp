// ClientSecureTradeManager.cpp -- see ClientSecureTradeManager.h.
#include "ClientSecureTradeManager.h"

#include "CuiStringIdsTrade.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "Transceiver.h"
#include "TradeMessages.h"

#include <algorithm>

namespace
{
    // the twelve process-wide transceivers (AddItem, RemoveItem, GiveMoney, Accept, ...)
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::AbortTrade::Payload &, ClientSecureTradeManager::Messages::AbortTrade> abort;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::BeginTrade::Payload &, ClientSecureTradeManager::Messages::BeginTrade> beginTrade;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::AddItem::Payload &, ClientSecureTradeManager::Messages::AddItem> addItem;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::RemoveItem::Payload &, ClientSecureTradeManager::Messages::RemoveItem> removeItem;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::GiveMoney::Payload &, ClientSecureTradeManager::Messages::GiveMoney> giveMoney;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::Accept::Payload &, ClientSecureTradeManager::Messages::Accept> accept;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::RequestVerify::Payload &, ClientSecureTradeManager::Messages::RequestVerify> requestVerify;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::Complete::Payload &, ClientSecureTradeManager::Messages::Complete> complete;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::Requested::Payload &, ClientSecureTradeManager::Messages::Requested> requested;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::RequestDenied::Payload &, ClientSecureTradeManager::Messages::RequestDenied> requestDenied;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::RequestDeniedBusy::Payload &, ClientSecureTradeManager::Messages::RequestDeniedBusy> requestDeniedBusy;
        MessageDispatch::Transceiver<const ClientSecureTradeManager::Messages::RequestDeniedUnreachable::Payload &, ClientSecureTradeManager::Messages::RequestDeniedUnreachable>
            requestDeniedUnreachable;
    }

    ClientSecureTradeManager::Host *s_host = nullptr;
    ClientSecureTradeManager::TestReceiver *s_receiver = nullptr;
    bool s_installed = false;

    CachedNetworkId s_tradeRequestId;
    CachedNetworkId s_initiateItemId;
    CachedNetworkId s_otherId;
    ClientSecureTradeManager::CachedNetworkIdVector s_itemsSelf;
    ClientSecureTradeManager::CachedNetworkIdVector s_itemsOther;
    ClientSecureTradeManager::CachedNetworkIdVector s_waitingForObjects;
    int s_moneySelf = 0;
    int s_moneyOther = 0;
    bool s_okOther = false;
    bool s_okSelf = false;
    bool s_tradeInProgress = false;
    bool s_playerIsInitiator = false;

    const Unicode::String &emptyString()
    {
        static const Unicode::String s_empty;
        return s_empty;
    }

    bool containsId(const ClientSecureTradeManager::CachedNetworkIdVector &v, const NetworkId &id)
    {
        for (ClientSecureTradeManager::CachedNetworkIdVector::const_iterator i = v.begin(); i != v.end(); ++i)
            if (i->getNetworkId() == id)
                return true;
        return false;
    }

    // std::remove(begin, end, CachedNetworkId(id)) + erase: drops every element equal to id (inline copies of
    // the find / compact / destroy loops)
    void eraseAll(ClientSecureTradeManager::CachedNetworkIdVector &v, const NetworkId &id)
    {
        ClientSecureTradeManager::CachedNetworkIdVector::iterator newEnd = v.begin();
        for (ClientSecureTradeManager::CachedNetworkIdVector::iterator i = v.begin(); i != v.end(); ++i)
        {
            if (i->getNetworkId() == id)
                continue;
            if (newEnd != i)
                *newEnd = *i;
            ++newEnd;
        }
        v.erase(newEnd, v.end());
    }

    void send(const GameNetworkMessage &message)
    {
        s_host->sendNetworkMessage(message, true);   // GameNetwork::send(m, true)
    }
}

void ClientSecureTradeManager::setHost(Host *host) { s_host = host; }
ClientSecureTradeManager::Host *ClientSecureTradeManager::getHost() { return s_host; }
bool ClientSecureTradeManager::isInstalled() { return s_installed; }
ClientSecureTradeManager::TestReceiver *ClientSecureTradeManager::getReceiver() { return s_receiver; }

// the static function "reset" of the anonymous namespace
void ClientSecureTradeManager::reset()
{
    s_initiateItemId = NetworkId::cms_invalid;
    s_moneySelf = 0;
    s_moneyOther = 0;
    s_okOther = false;
    s_okSelf = false;
    s_itemsSelf.clear();
    s_itemsOther.clear();
    s_tradeRequestId = NetworkId::cms_invalid;
    s_waitingForObjects.clear();
}

void ClientSecureTradeManager::install()
{
    s_receiver = new TestReceiver;
    s_receiver->connectToMessage("BeginTradeMessage");
    s_receiver->connectToMessage("AbortTradeMessage");
    s_receiver->connectToMessage("AddItemMessage");
    s_receiver->connectToMessage("RemoveItemMessage");
    s_receiver->connectToMessage("GiveMoneyMessage");
    s_receiver->connectToMessage("TradeCompleteMessage");
    s_receiver->connectToMessage("AcceptTransactionMessage");
    s_receiver->connectToMessage("UnAcceptTransactionMessage");
    s_receiver->connectToMessage("VerifyTradeMessage");
    s_receiver->connectToMessage("DenyTradeMessage");
    s_receiver->connectToMessage("BeginVerificationMessage");
    s_receiver->connectToMessage("AddItemFailedMessage");
    reset();
    s_installed = true;
    ExitChain::add(&ClientSecureTradeManager::remove, "ClientSecureTradeManager::remove", 0, false);
}

void ClientSecureTradeManager::remove()
{
    reset();
    if (s_receiver)
    {
        s_receiver->disconnectAll();
        delete s_receiver;
    }
    s_receiver = nullptr;
    s_installed = false;
}

bool ClientSecureTradeManager::initiateTrade(const NetworkId &player, const NetworkId &item, bool)
{
    if (s_tradeRequestId == player)
    {
        // the player we are asked to trade with is the one who sent the pending request: accept it
        acceptTradeRequest();
    }
    else
    {
        if (s_tradeInProgress)
        {
            if (s_otherId.getNetworkId() == player)
            {
                addItem(item);
                return true;
            }

            const ObjectInfo target = s_host->getObjectInfo(player);
            const ObjectInfo other = s_host->getObjectInfo(s_otherId.getNetworkId());
            if (target.exists && other.exists)
            {
                s_host->sendSystemMessage(s_host->process(CuiStringIdsTrade::start_fail_target_other_prose(), emptyString(),
                                                          target.localizedName, other.localizedName));
                return false;
            }

            // try to get out of whatever bogus trade we are stuck in
            abortTrade();
            reset();
        }

        const ObjectInfo target = s_host->getObjectInfo(player);
        if (target.exists && target.isCreature)
        {
            s_host->appendSecureTradeMessage(TMI_RequestTrade, NetworkId::cms_invalid, player);
            s_playerIsInitiator = true;
        }
        else
        {
            // a ship object: the player may be trying to trade with the pilot, so give the special message
            const StringId &error = (target.exists && target.isShip) ? CuiStringIdsTrade::start_fail_target_ship()
                                                                      : CuiStringIdsTrade::start_fail_target_not_player();
            s_host->sendSystemMessage(error.localize());
            return false;
        }
    }

    reset();
    s_otherId = player;
    s_initiateItemId = item;
    return true;
}

void ClientSecureTradeManager::denyTradeRequest()
{
    s_host->appendSecureTradeMessage(TMI_DeniedTrade, NetworkId::cms_invalid, NetworkId::cms_invalid);
}

void ClientSecureTradeManager::acceptTradeRequest()
{
    s_playerIsInitiator = false;
    s_host->appendSecureTradeMessage(TMI_AcceptTrade, NetworkId::cms_invalid, NetworkId::cms_invalid);
    reset();
}

void ClientSecureTradeManager::addItem(const NetworkId &item)
{
    // don't add the item twice
    if (containsId(s_itemsSelf, item))
        return;

    const AddItemMessage m(item.getValue());
    send(m);

    invalidateAcceptance();
    s_itemsSelf.push_back(CachedNetworkId(item));

    Transceivers::addItem.emitMessage(Messages::AddItem::Payload(true, item));
}

void ClientSecureTradeManager::giveMoney(int amount)
{
    // a positive money total means money is going to the recipient
    s_moneySelf = amount;

    const GiveMoneyMessage m(amount);
    send(m);

    invalidateAcceptance();
    Transceivers::giveMoney.emitMessage(amount);
}

void ClientSecureTradeManager::acceptTrade()
{
    s_okSelf = true;
    const AcceptTransactionMessage m;
    send(m);
    Transceivers::accept.emitMessage(s_okOther);
}

void ClientSecureTradeManager::unacceptTrade()
{
    if (s_okSelf && s_okOther)
        denyTrade();

    s_okSelf = false;
    const UnAcceptTransactionMessage m;
    send(m);
    Transceivers::accept.emitMessage(s_okOther);
}

void ClientSecureTradeManager::verifyTrade()
{
    const VerifyTradeMessage m;
    send(m);
}

void ClientSecureTradeManager::denyTrade()
{
    s_okSelf = false;
    s_okOther = false;

    const DenyTradeMessage m;
    send(m);

    Transceivers::accept.emitMessage(s_okOther);
}

void ClientSecureTradeManager::abortTrade()
{
    const AbortTradeMessage m;
    send(m);
    const bool payload = true;
    Transceivers::abort.emitMessage(payload);
}

void ClientSecureTradeManager::TestReceiver::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    if (!envelope)
        return;

    if (message.isType("BeginTradeMessage"))
    {
        // upon receipt the client unchecks all ok boxes if a trade is in progress, or launches a new trade window
        Archive::ReadIterator ri = envelope->getReadIterator();
        const BeginTradeMessage msg(ri);
        onBeginTrade(NetworkId(msg.getPlayerId()));
    }
    else if (message.isType("AbortTradeMessage"))
    {
        onAbortTrade();
    }
    else if (message.isType("AddItemMessage"))
    {
        Archive::ReadIterator ri = envelope->getReadIterator();
        const AddItemMessage msg(ri);
        onAddItem(NetworkId(msg.getNetworkId()));
    }
    else if (message.isType("RemoveItemMessage"))
    {
        Archive::ReadIterator ri = envelope->getReadIterator();
        const RemoveItemMessage msg(ri);
        onRemoveItem(NetworkId(msg.getNetworkId()));
    }
    else if (message.isType("GiveMoneyMessage"))
    {
        Archive::ReadIterator ri = envelope->getReadIterator();
        const GiveMoneyMessage msg(ri);
        onGiveMoney(msg.getAmount());
    }
    else if (message.isType("TradeCompleteMessage"))
    {
        onTradeComplete();
    }
    else if (message.isType("AcceptTransactionMessage"))
    {
        onAcceptTrade(true);
    }
    else if (message.isType("UnAcceptTransactionMessage"))
    {
        onAcceptTrade(false);
    }
    else if (message.isType("VerifyTradeMessage"))
    {
        onVerifyTrade();
    }
    else if (message.isType("DenyTradeMessage"))
    {
        onDenyTrade();
    }
    else if (message.isType("BeginVerificationMessage"))
    {
        onRequestVerification();
    }
    else if (message.isType("AddItemFailedMessage"))
    {
        Archive::ReadIterator ri = envelope->getReadIterator();
        const AddItemFailedMessage msg(ri);
        onAddItemFailed(NetworkId(msg.getNetworkId()));
    }
}

void ClientSecureTradeManager::onTradeRequested(const NetworkId &initiator)
{
    s_tradeRequestId = initiator;
    Transceivers::requested.emitMessage(initiator);
}

void ClientSecureTradeManager::onTradeRequestDenied(const NetworkId &recipient) { Transceivers::requestDenied.emitMessage(recipient); }

void ClientSecureTradeManager::onTradeRequestDeniedPlayerBusy(const NetworkId &recipient) { Transceivers::requestDeniedBusy.emitMessage(recipient); }

void ClientSecureTradeManager::onTradeRequestDeniedPlayerUnreachable(const NetworkId &recipient)
{
    Transceivers::requestDeniedUnreachable.emitMessage(recipient);
}

void ClientSecureTradeManager::onBeginTrade(const NetworkId &other)
{
    if (s_otherId.getNetworkId() == NetworkId::cms_invalid)
    {
        // someone is starting a trade with us
        s_otherId = other;
        reset();
    }
    else if (s_otherId.getNetworkId() != other)
    {
        Warning("Begin trade with a bogus id");
        reset();
        s_otherId = NetworkId::cms_invalid;
        return;
    }
    else if (s_initiateItemId.getNetworkId() != NetworkId::cms_invalid)
    {
        // we started the trade by dragging an item onto the other player
        addItem(s_initiateItemId.getNetworkId());
    }

    s_tradeInProgress = true;
    const bool payload = true;
    Transceivers::beginTrade.emitMessage(payload);
}

void ClientSecureTradeManager::onAddItem(const NetworkId &item)
{
    // if the id cannot be resolved the object has not been created yet: wait for it
    if (!s_host->getObjectInfo(item).exists)
    {
        s_waitingForObjects.push_back(CachedNetworkId(item));
    }
    else
    {
        s_itemsOther.push_back(CachedNetworkId(item));
        Transceivers::addItem.emitMessage(Messages::AddItem::Payload(false, item));
        invalidateAcceptance();
    }
}

void ClientSecureTradeManager::onRemoveItem(const NetworkId &item)
{
    // first the waiting list, in case the create message has not arrived yet
    CachedNetworkIdVector::iterator i = s_waitingForObjects.begin();
    while (i != s_waitingForObjects.end() && !(i->getNetworkId() == item))
        ++i;
    if (i != s_waitingForObjects.end())
    {
        s_waitingForObjects.erase(i);
    }
    else
    {
        eraseAll(s_itemsOther, item);
        Transceivers::removeItem.emitMessage(Messages::RemoveItem::Payload(false, item));
        invalidateAcceptance();
    }
}

void ClientSecureTradeManager::onGiveMoney(int amount)
{
    s_moneyOther = amount;
    Transceivers::giveMoney.emitMessage(amount);
    invalidateAcceptance();
}

void ClientSecureTradeManager::onAcceptTrade(bool accept)
{
    s_okOther = accept;
    Transceivers::accept.emitMessage(accept);
}

void ClientSecureTradeManager::onObjectCreated(const CachedNetworkId &id)
{
    CachedNetworkIdVector::iterator i = s_waitingForObjects.begin();
    while (i != s_waitingForObjects.end() && !(i->getNetworkId() == id.getNetworkId()))
        ++i;
    if (i != s_waitingForObjects.end())
    {
        // the vector tail is shifted down and the last element destroyed (std::vector::erase)
        s_waitingForObjects.erase(i);
        onAddItem(id.getNetworkId());
    }
}

void ClientSecureTradeManager::onRequestVerification()
{
    const bool payload = true;
    Transceivers::requestVerify.emitMessage(payload);
}

void ClientSecureTradeManager::onVerifyTrade() {}

void ClientSecureTradeManager::onDenyTrade()
{
    s_okOther = false;
    s_okSelf = false;
    const bool payload = false;
    Transceivers::accept.emitMessage(payload);
}

void ClientSecureTradeManager::onTradeComplete()
{
    s_tradeInProgress = false;
    const bool payload = true;
    Transceivers::complete.emitMessage(payload);
    reset();
}

void ClientSecureTradeManager::onAbortTrade()
{
    s_tradeInProgress = false;
    const bool payload = true;
    Transceivers::abort.emitMessage(payload);
    reset();
}

void ClientSecureTradeManager::onAddItemFailed(const NetworkId &id)
{
    const ObjectInfo object = s_host->getObjectInfo(id);
    if (object.exists)
        s_host->sendSystemMessage(s_host->process(CuiStringIdsTrade::add_item_failed_prose(), emptyString(), object.localizedName, emptyString()));

    eraseAll(s_itemsSelf, id);
    Transceivers::addItem.emitMessage(Messages::AddItem::Payload(true, id));
}

void ClientSecureTradeManager::getItems(CachedNetworkIdVector &selfItems, CachedNetworkIdVector &otherItems)
{
    selfItems = s_itemsSelf;
    otherItems = s_itemsOther;
}

void ClientSecureTradeManager::getMoney(int &self, int &other)
{
    self = s_moneySelf;
    other = s_moneyOther;
}

void ClientSecureTradeManager::getAccepted(bool &self, bool &other)
{
    self = s_okSelf;
    other = s_okOther;
}

const CachedNetworkId &ClientSecureTradeManager::getOther() { return s_otherId; }

const CachedNetworkId &ClientSecureTradeManager::getRequestInitiator() { return s_tradeRequestId; }

void ClientSecureTradeManager::invalidateAcceptance()
{
    s_okSelf = false;
    s_okOther = false;
    Transceivers::accept.emitMessage(s_okOther);
}

bool ClientSecureTradeManager::TestAccess::tradeInProgress() { return s_tradeInProgress; }
bool ClientSecureTradeManager::TestAccess::playerIsInitiator() { return s_playerIsInitiator; }
std::vector<NetworkId> ClientSecureTradeManager::TestAccess::waitingForObjects()
{
    std::vector<NetworkId> r;
    for (ClientSecureTradeManager::CachedNetworkIdVector::const_iterator i = s_waitingForObjects.begin(); i != s_waitingForObjects.end(); ++i)
        r.push_back(i->getNetworkId());
    return r;
}
NetworkId ClientSecureTradeManager::TestAccess::initiateItemId() { return s_initiateItemId.getNetworkId(); }
void ClientSecureTradeManager::TestAccess::resetAllForTests()
{
    reset();
    s_otherId = NetworkId::cms_invalid;
    s_tradeInProgress = false;
    s_playerIsInitiator = false;
}
