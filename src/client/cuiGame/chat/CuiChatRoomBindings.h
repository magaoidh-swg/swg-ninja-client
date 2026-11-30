// CuiChatRoomBindings.h -- wiring of the chat room manager to the rest of the client.
//   installChatHostBinding  makes CuiChatHost::sendToRoom / findChatRoomShortPath / enterChatRoom
//                            call the reconstructed CuiChatRoomManager; every other CuiChatHost member keeps going to the host that was installed before
//   registerNetworkHandlers  the server's chat room messages -> CuiChatRoomManager (the listener does this in the retail client)
//   installManagerHost  gives CuiChatRoomManager the real services: GameNetwork::send, Game::getSceneId, CuiSystemMessageManager and
//                            CuiPreferences::getAutoJoinChatRoomOnCreate
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMBINDINGS_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMBINDINGS_H

namespace CuiChatRoomBindings
{
    void installChatHostBinding();
    void removeChatHostBinding();
    bool isChatHostBindingInstalled();

    void installManagerHost();
    void removeManagerHost();

    // routes the server's chat room messages to CuiChatRoomManager::handleServerMessage through GroundSceneMessages::addExternalHandler; call it after
    // GroundSceneMessages::clearExternalHandlers() (SetupClientGame).  The chat room types GroundSceneMessages::registerAll only parses (regNoop) are replaced by these
    // external handlers in every GroundSceneMessages created afterwards.  The client does NOT use this path: it runs the retail listener below.
    // Only one of the two may be enabled, or every room message is applied twice.
    void registerNetworkHandlers();

    // The retail path: CuiChatRoomManagerListener with CuiChatRoomManager as its RoomManager.  installManagerHost's
    // host calls these from CuiChatRoomManager::install / remove (Host::installListener / removeListener).
    void installListener();
    void removeListener();

    // CuiManagerManager steps (installManagerHost + CuiChatRoomManager::install) and (CuiChatRoomManager::remove)
    void bindManagerManagerSteps();
}

#endif
