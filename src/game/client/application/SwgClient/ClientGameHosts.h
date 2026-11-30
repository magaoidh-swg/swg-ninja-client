// ClientGameHosts.h -- the production hosts the client application installs for the network facing managers.
//
//   CuiManagersHost: the local player, the command queue, CuiSettings, the info box, the object lookups and the workspace activation are answered by
//     Game (getPlayer, getPlayerObject, getPlayerCreature, single player, elapsed time),
//     ClientCommandQueue, CuiSettings, CuiMessageBox::createInfoBox, NetworkIdManager::getObjectById,
//     ContainerInterface::getContainedByObject, CreatureObject::getInventory / getDatapad and
//     CuiMediatorFactory::activateInWorkspace.  The members that are not implemented keep the logging defaults of CuiManagersHost
//     (CuiActionManager, the client effects, the mail export, the group scan, the chat window line, ...).  Many managers reach Game only through this host
//     (CuiCraftManager, CuiInventoryManager, CuiSkillManager, the customer service host, the chat system host, the travel / structure / datapad
//     screens), so before this host they all saw "no player".
//   ClientSecureTradeManager::Host: the object lookups, the MessageQueueSecureTrade request (0x115) on the player's controller, GameNetwork::send,
//     CuiStringVariablesManager::process and CuiSystemMessageManager::sendFakeSystemMessage.
//
#ifndef SWG_SWGCLIENT_CLIENTGAMEHOSTS_H
#define SWG_SWGCLIENT_CLIENTGAMEHOSTS_H

namespace ClientGameHosts
{
    // CuiManagersHost::setHost with the production host (idempotent)
    void installManagersHost();
    void removeManagersHost();

    // ClientSecureTradeManager::setHost + ClientSecureTradeManager::install (called by SetupClientGame; the manager adds its
    // own ExitChain entry)
    void installSecureTradeManager();

    // (the bazaar / vendor windows' SwgCuiAuctionHost is in ClientScreenHosts (MiscScreenHosts.cpp))
}

#endif
