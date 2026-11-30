// CuiChatRoomGameBinding.cpp -- CuiChatRoomManager::Host on top of the game services, the listener adapter and the CuiManagerManager steps (see CuiChatRoomBindings.h).
#include "CuiChatRoomBindings.h"

#include "CuiManagerManager.h"
#include "CuiManagersHost.h"
#include "GameNetwork.h"
#include "CuiChatRoomManager.h"
#include "CuiChatRoomManagerListener.h"
#include "CuiPreferences.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"

namespace
{
    // the chat system listener (receiveMessage) calls the CuiChatRoomManager statics directly in the original;
    // the reconstruction keeps the two libraries apart through CuiChatRoomManagerListener::RoomManager, and this adapter is that call, one to one.
    class RoomManagerAdapter : public CuiChatRoomManagerListener::RoomManager
    {
    public:
        void requestRoomsRefresh() override { CuiChatRoomManager::requestRoomsRefresh(); }
        void receiveRoomList(const std::vector<ChatRoomData> &rooms) override { CuiChatRoomManager::receiveRoomList(rooms); }
        void receiveRoomQueryResults(const ChatQueryRoomResults &msg) override { CuiChatRoomManager::receiveRoomQueryResults(msg); }
        void receiveOnEnteredRoom(const ChatOnEnteredRoom &msg) override { CuiChatRoomManager::receiveOnEnteredRoom(msg); }
        void receiveFailedEnterRoom(uint32_t sequence, uint32_t result) override { CuiChatRoomManager::receiveFailedEnterRoom(sequence, result); }
        void receiveOnLeaveRoom(const ChatOnLeaveRoom &msg) override { CuiChatRoomManager::receiveOnLeaveRoom(msg); }
        void receiveChatRoomMessage(const ChatRoomMessage &msg) override { CuiChatRoomManager::receiveChatRoomMessage(msg); }
        void receiveOnCreateRoom(uint32_t sequence, uint32_t result, const ChatRoomData &room) override
        {
            CuiChatRoomManager::receiveOnCreateRoom(sequence, result, room);
        }
        void receiveOnDestroyRoom(const ChatAvatarId &destroyer, uint32_t result, uint32_t roomId, uint32_t sequence) override
        {
            CuiChatRoomManager::receiveOnDestroyRoom(destroyer, result, roomId, sequence);
        }
        void receiveOnAddModeratorToRoom(const ChatOnAddModeratorToRoom &msg) override { CuiChatRoomManager::receiveOnAddModeratorToRoom(msg); }
        void receiveOnRemoveModeratorFromRoom(const ChatOnRemoveModeratorFromRoom &msg) override
        {
            CuiChatRoomManager::receiveOnRemoveModeratorFromRoom(msg);
        }
        void receiveChatOnReceiveRoomInvitation(const ChatOnReceiveRoomInvitation &msg) override
        {
            CuiChatRoomManager::receiveChatOnReceiveRoomInvitation(msg);
        }
        void receiveChatOnSendRoomMessage(uint32_t result, uint32_t sequence) override { CuiChatRoomManager::receiveChatOnSendRoomMessage(result, sequence); }
        void receiveOnInviteToRoom(uint32_t result, uint32_t sequence) override { CuiChatRoomManager::receiveOnInviteToRoom(result, sequence); }
        void receiveOnUninviteFromRoom(uint32_t result, uint32_t sequence) override { CuiChatRoomManager::receiveOnUninviteFromRoom(result, sequence); }
        void receiveOnBanAvatarFromRoom(const ChatOnBanAvatarFromRoom &msg) override { CuiChatRoomManager::receiveOnBanAvatarFromRoom(msg); }
        void receiveOnUnbanAvatarFromRoom(const ChatOnUnbanAvatarFromRoom &msg) override { CuiChatRoomManager::receiveOnUnbanAvatarFromRoom(msg); }
    };

    RoomManagerAdapter s_roomManagerAdapter;

    class GameHost : public CuiChatRoomManager::Host
    {
    public:
        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override                                                                       // GameNetwork::send
        {
            if (GameNetwork::isInstalled())
                GameNetwork::send(message, reliable);
            else
                CuiManagersHost::get().sendNetworkMessage(message, reliable);      // logs UNIMPLEMENTED: no network, the message is not sent
        }
        std::string getSceneId() override { return Game::getSceneId(); }
        void sendFakeSystemMessage(const Unicode::String &message) override { CuiSystemMessageManager::sendFakeSystemMessage(message); }
        bool getAutoJoinChatRoomOnCreate() override { return CuiPreferences::getAutoJoinChatRoomOnCreate(); }
        void installListener() override { CuiChatRoomBindings::installListener(); }
        void removeListener() override { CuiChatRoomBindings::removeListener(); }
    };

    GameHost *s_gameHost = nullptr;
}

namespace CuiChatRoomBindings
{
    void installManagerHost()
    {
        if (s_gameHost)
            return;
        s_gameHost = new GameHost;
        CuiChatRoomManager::setHost(s_gameHost);
    }

    void removeManagerHost()
    {
        if (!s_gameHost)
            return;
        CuiChatRoomManager::setHost(nullptr);
        delete s_gameHost;
        s_gameHost = nullptr;
    }

    void installListener()
    {
        if (CuiChatRoomManagerListener::isInstalled())
            return;
        CuiChatRoomManagerListener::setRoomManager(&s_roomManagerAdapter);
        CuiChatRoomManagerListener::install();
    }

    void removeListener()
    {
        if (CuiChatRoomManagerListener::isInstalled())
            CuiChatRoomManagerListener::remove();
        CuiChatRoomManagerListener::setRoomManager(nullptr);
    }

    void bindManagerManagerSteps()
    {
        // CuiChatRoomManager::install (in the list of CuiManagerManager::install) installs the listener through the game host
        // CuiChatRoomManager::remove (in the list) removes it
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa27ad0, [](const CuiManagerManager::StepArgs &) {
            installManagerHost();
            CuiChatRoomManager::install();
        });
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa27ae0, [](const CuiManagerManager::StepArgs &) { CuiChatRoomManager::remove(); });
    }
}
